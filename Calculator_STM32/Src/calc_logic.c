#include "calc_logic.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E  2.71828182845904523536
#endif

#define STACK_SZ      40
#define DISP_LEN      (CALC_MAX_EXPR_LEN * 5 + 1)   /* cel mai lung nume: "sqrt"/"acos" + '(' */
#define INFO_MAX      32                            /* caractere pe linia de informatii */

/* ====================================================================== */
/*  Starea calculatorului                                                 */
/* ====================================================================== */

static calc_saved_t S;                       /* tot ce se pastreaza dupa reset */

static char       expr_buf[CALC_MAX_EXPR_LEN + 1];
static char       disp_buf[DISP_LEN];
static char       res_buf[40];
static char       info_buf[64];
static double     res_val;                  /* valoarea afisata pe linia de rezultat */
static calc_err_t last_err;
static uint8_t    has_error;
static uint8_t    just_evaluated;
static uint32_t   change_cnt;

/* afisarea istoricului */
static uint8_t    hist_view;
static uint8_t    hist_pos;
static char       hist_disp[DISP_LEN];
static char       hist_res[40];
static char       hist_info[64];

/* ====================================================================== */
/*  Clasificarea simbolurilor                                             */
/* ====================================================================== */

static int is_func(char c)      { return c != 0 && strchr("sctijklgq", c) != NULL; }
static int is_const(char c)     { return c == 'p' || c == 'e' || c == 'a' || c == 'm'; }
static int is_hex_letter(char c){ return c >= 'A' && c <= 'F'; }
static int is_prg(void)         { return S.mode == CALC_MODE_PRG; }

static int base_radix(void)
{
    return S.base == CALC_BASE_HEX ? 16 : (S.base == CALC_BASE_BIN ? 2 : 10);
}

static int digit_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (is_hex_letter(c))     return c - 'A' + 10;
    return -1;
}

static int is_binop(char c, int prg)
{
    if (prg) return c != 0 && strchr("+-*/%&|x{}", c) != NULL;
    return c != 0 && strchr("+-*/^", c) != NULL;
}

static int is_postfix(char c, int prg)
{
    return !prg && (c == '!' || c == '%');
}

/* un simbol cu care poate incepe un operand (folosit si la inmultirea implicita) */
static int starts_operand(char c, int prg)
{
    if (isdigit((unsigned char)c) || c == '(' || is_const(c)) return 1;
    if (prg) return is_hex_letter(c) || c == '~';
    return c == '.' || is_func(c);
}

/* Prioritati: cu cat mai mare, cu atat se evalueaza mai devreme.
   'n' = minus unar (intern). Postfixele ! si % se aplica imediat. */
static int prec(char op, int prg)
{
    if (prg) {
        switch (op) {
            case '|': return 1;
            case 'x': return 2;
            case '&': return 3;
            case '{': case '}': return 4;
            case '+': case '-': return 5;
            case '*': case '/': case '%': return 6;
            case 'n': case '~': return 7;
            default:  return 0;
        }
    }
    switch (op) {
        case '+': case '-': return 1;
        case '*': case '/': return 2;
        case 'n': return 3;           /* -2^2 = -(2^2), 2*-3 = 2*(-3) */
        case '^': return 4;           /* asociativ la dreapta: 2^3^2 = 2^9 */
        default:  return 0;
    }
}

static int is_unary_op(char op) { return op == 'n' || op == '~'; }

/* ====================================================================== */
/*  Aritmetica pe cuvant (modul PRG)                                      */
/* ====================================================================== */

static uint64_t word_mask(void)
{
    return (S.word_bits >= 64) ? ~0ULL : ((1ULL << S.word_bits) - 1ULL);
}

/* aduce o valoare intreaga in domeniul cuvantului, cu semn (complement fata de 2) */
static double wrap_word(int64_t v)
{
    uint64_t u = (uint64_t)v & word_mask();
    if (u & (1ULL << (S.word_bits - 1)))
        return (double)((int64_t)u - (int64_t)(1ULL << S.word_bits));
    return (double)u;
}

static uint64_t word_unsigned(double v)
{
    return (uint64_t)(int64_t)v & word_mask();
}

/* conversie sigura double -> intreg (valorile din SCI pot fi oricat de mari) */
static int to_int(double v, int64_t *out)
{
    if (!isfinite(v) || fabs(v) > 9.0e15) return 0;
    *out = (int64_t)trunc(v);
    return 1;
}

/* ====================================================================== */
/*  Operatii                                                              */
/* ====================================================================== */

static double to_rad(double x)   { return S.angle_rad ? x : x * M_PI / 180.0; }
static double from_rad(double x) { return S.angle_rad ? x : x * 180.0 / M_PI; }
static double snap0(double v)    { return (fabs(v) < 1e-12) ? 0.0 : v; }

static double check_result(double r, int *err)
{
    if (isnan(r))      *err = CALC_ERR_DOMAIN;
    else if (isinf(r)) *err = CALC_ERR_OVERFLOW;
    return r;
}

static double apply_func(char f, double x, int *err)
{
    double r;
    switch (f) {
        case 's':
            if (!S.angle_rad && fmod(x, 180.0) == 0.0) return 0.0;
            r = snap0(sin(to_rad(x)));
            break;
        case 'c':
            if (!S.angle_rad && fmod(x - 90.0, 180.0) == 0.0) return 0.0;
            r = snap0(cos(to_rad(x)));
            break;
        case 't':
            if (!S.angle_rad) {
                if (fmod(x, 180.0) == 0.0) return 0.0;
                if (fmod(x - 90.0, 180.0) == 0.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            } else if (fabs(cos(x)) < 1e-12) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = snap0(tan(to_rad(x)));
            break;
        case 'i':
            if (x < -1.0 || x > 1.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = from_rad(asin(x));
            break;
        case 'j':
            if (x < -1.0 || x > 1.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = from_rad(acos(x));
            break;
        case 'k': r = from_rad(atan(x)); break;
        case 'l':
            if (x <= 0.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = log(x);
            break;
        case 'g':
            if (x <= 0.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = log10(x);
            break;
        case 'q':
            if (x < 0.0) { *err = CALC_ERR_DOMAIN; return 0.0; }
            r = sqrt(x);
            break;
        default: *err = CALC_ERR_SYNTAX; return 0.0;
    }
    return check_result(r, err);
}

static double apply_postfix(char op, double x, int *err)
{
    if (op == '%') return x / 100.0;
    /* factorial: doar intregi 0..170 (171! nu mai incape intr-un double) */
    if (x < 0.0 || x != floor(x)) { *err = CALC_ERR_DOMAIN; return 0.0; }
    if (x > 170.0)                { *err = CALC_ERR_OVERFLOW; return 0.0; }
    double r = 1.0;
    for (int k = 2; k <= (int)x; k++) r *= k;
    return r;
}

static double apply_unary(char op, double a, int *err)
{
    if (is_prg()) {
        int64_t x = (int64_t)a;
        return wrap_word(op == '~' ? ~x : -x);
    }
    (void)err;
    return -a;
}

static double apply_binary(char op, double a, double b, int *err)
{
    if (is_prg()) {
        int64_t x = (int64_t)a, y = (int64_t)b, r;
        switch (op) {
            case '+': r = x + y; break;
            case '-': r = x - y; break;
            case '*': r = x * y; break;
            case '/': if (y == 0) { *err = CALC_ERR_DIV0; return 0.0; } r = x / y; break;
            case '%': if (y == 0) { *err = CALC_ERR_DIV0; return 0.0; } r = x % y; break;
            case '&': r = x & y; break;
            case '|': r = x | y; break;
            case 'x': r = x ^ y; break;
            case '{': r = (y < 0 || y >= 64) ? 0 : (int64_t)((uint64_t)x << y); break;
            case '}': r = (y < 0 || y >= 64) ? 0 : (int64_t)(word_unsigned(a) >> y); break; /* deplasare logica */
            default:  *err = CALC_ERR_SYNTAX; return 0.0;
        }
        return wrap_word(r);
    }

    switch (op) {
        case '+': return check_result(a + b, err);
        case '-': return check_result(a - b, err);
        case '*': return check_result(a * b, err);
        case '/':
            if (b == 0.0) { *err = CALC_ERR_DIV0; return 0.0; }
            return check_result(a / b, err);
        case '^':
            if (a == 0.0 && b < 0.0) { *err = CALC_ERR_DIV0; return 0.0; }
            return check_result(pow(a, b), err);
        default:
            *err = CALC_ERR_SYNTAX;
            return 0.0;
    }
}

/* ====================================================================== */
/*  Evaluator: algoritmul Shunting-Yard, extins cu functii, operatori     */
/*  unari si postfix si inmultire implicita                               */
/* ====================================================================== */

/* Citeste un numar de la inceputul lui s; intoarce numarul de caractere consumate */
static size_t parse_number(const char *s, double *out, int *err)
{
    size_t i = 0;

    if (is_prg()) {
        int radix = base_radix();
        uint64_t v = 0;
        int d;
        while ((d = digit_value(s[i])) >= 0 && d < radix) {
            v = v * (uint64_t)radix + (uint64_t)d;
            if (v > 0xFFFFFFFFULL) { *err = CALC_ERR_OVERFLOW; return 0; }
            i++;
        }
        /* o cifra care nu apartine bazei (ex. '2' in BIN) */
        if (i == 0 || digit_value(s[i]) >= 0) { *err = CALC_ERR_SYNTAX; return 0; }
        *out = wrap_word((int64_t)v);
        return i;
    }

    int dots = 0, digits = 0;
    while (isdigit((unsigned char)s[i]) || s[i] == '.') {
        if (s[i] == '.') dots++; else digits++;
        i++;
    }
    if (dots > 1 || digits == 0) { *err = CALC_ERR_SYNTAX; return 0; }

    if (s[i] == 'E') {                         /* notatie stiintifica: 1.5E-3 */
        i++;
        if (s[i] == '-' || s[i] == '+') i++;
        if (!isdigit((unsigned char)s[i])) { *err = CALC_ERR_SYNTAX; return 0; }
        while (isdigit((unsigned char)s[i])) i++;
    }

    char buf[40];
    if (i >= sizeof(buf)) { *err = CALC_ERR_SYNTAX; return 0; }
    memcpy(buf, s, i);
    buf[i] = '\0';
    *out = strtod(buf, NULL);
    if (isinf(*out)) { *err = CALC_ERR_OVERFLOW; return 0; }
    return i;
}

static double const_value(char c, int *err)
{
    double v;
    switch (c) {
        case 'p': v = M_PI; break;
        case 'e': v = M_E;  break;
        case 'a': v = S.ans; break;
        case 'm': v = S.mem; break;
        default:  *err = CALC_ERR_SYNTAX; return 0.0;
    }
    if (is_prg()) {
        if (c == 'p' || c == 'e') { *err = CALC_ERR_SYNTAX; return 0.0; }
        int64_t iv;
        if (!to_int(v, &iv)) { *err = CALC_ERR_OVERFLOW; return 0.0; }
        return wrap_word(iv);
    }
    return v;
}

typedef struct {
    double vals[STACK_SZ];
    char   ops[STACK_SZ];
    int    vt, ot;
} eval_stacks_t;

/* aplica operatorul din varful stivei de operatori; 0 = succes */
static int reduce(eval_stacks_t *st, int *err)
{
    char op = st->ops[st->ot--];
    if (is_unary_op(op)) {
        if (st->vt < 0) { *err = CALC_ERR_SYNTAX; return 1; }
        st->vals[st->vt] = apply_unary(op, st->vals[st->vt], err);
    } else {
        if (st->vt < 1) { *err = CALC_ERR_SYNTAX; return 1; }
        double b = st->vals[st->vt--];
        double a = st->vals[st->vt];
        st->vals[st->vt] = apply_binary(op, a, b, err);
    }
    return *err != CALC_OK;
}

/* operator binar nou: reduce ce are prioritate mai mare (sau egala, daca e asociativ la stanga) */
static int push_binary(eval_stacks_t *st, char op, int prg, int *err)
{
    while (st->ot >= 0 && st->ops[st->ot] != '(' && !is_func(st->ops[st->ot])) {
        int pt = prec(st->ops[st->ot], prg), pn = prec(op, prg);
        if (pt > pn || (pt == pn && op != '^')) {
            if (reduce(st, err)) return 1;
        } else break;
    }
    if (st->ot >= STACK_SZ - 1) { *err = CALC_ERR_SYNTAX; return 1; }
    st->ops[++st->ot] = op;
    return 0;
}

/* dupa ce s-a scos '(' de pe stiva: daca dedesubt era o functie, o aplicam */
static int close_paren(eval_stacks_t *st, int *err)
{
    if (st->ot >= 0 && is_func(st->ops[st->ot])) {
        char f = st->ops[st->ot--];
        if (st->vt < 0) { *err = CALC_ERR_SYNTAX; return 1; }
        st->vals[st->vt] = apply_func(f, st->vals[st->vt], err);
    }
    return *err != CALC_OK;
}

static double evaluate(const char *e, int *err)
{
    eval_stacks_t st;
    st.vt = -1;
    st.ot = -1;
    int    prg = is_prg();
    int    expect_operand = 1;
    size_t i = 0, len = strlen(e);
    *err = CALC_OK;

#define FAIL(code)   do { *err = (code); return 0.0; } while (0)
#define PUSH_VAL(v)  do { if (st.vt >= STACK_SZ - 1) FAIL(CALC_ERR_SYNTAX); st.vals[++st.vt] = (v); } while (0)
#define PUSH_OP(o)   do { if (st.ot >= STACK_SZ - 1) FAIL(CALC_ERR_SYNTAX); st.ops[++st.ot] = (o); } while (0)

    if (len == 0) FAIL(CALC_ERR_SYNTAX);

    while (i < len) {
        char c = e[i];

        if (expect_operand) {
            if (isdigit((unsigned char)c) || c == '.' || (prg && is_hex_letter(c))) {
                double v = 0.0;
                size_t used = parse_number(e + i, &v, err);
                if (*err) return 0.0;
                PUSH_VAL(v);
                i += used;
                expect_operand = 0;
            } else if (is_const(c)) {
                double v = const_value(c, err);
                if (*err) return 0.0;
                PUSH_VAL(v);
                i++;
                expect_operand = 0;
            } else if (c == '(') {
                PUSH_OP('(');
                i++;
            } else if (is_func(c) && !prg) {
                if (e[i + 1] != '(') FAIL(CALC_ERR_SYNTAX);
                PUSH_OP(c);
                i++;                                   /* '(' urmeaza la pasul urmator */
            } else if (c == '-') {
                PUSH_OP('n');                          /* minus unar */
                i++;
            } else if (c == '+') {
                i++;                                   /* plus unar: ignorat */
            } else if (c == '~' && prg) {
                PUSH_OP('~');
                i++;
            } else {
                FAIL(CALC_ERR_SYNTAX);
            }
        } else {
            if (is_binop(c, prg)) {
                if (push_binary(&st, c, prg, err)) return 0.0;
                expect_operand = 1;
                i++;
            } else if (is_postfix(c, prg)) {
                st.vals[st.vt] = apply_postfix(c, st.vals[st.vt], err);
                if (*err) return 0.0;
                i++;
            } else if (c == ')') {
                while (st.ot >= 0 && st.ops[st.ot] != '(')
                    if (reduce(&st, err)) return 0.0;
                if (st.ot < 0) FAIL(CALC_ERR_SYNTAX);      /* ')' fara '(' */
                st.ot--;
                if (close_paren(&st, err)) return 0.0;
                i++;
            } else if (starts_operand(c, prg)) {
                /* inmultire implicita: 2pi, 3(4+1), (1+2)(3+4), 2sin(30), 2Ans */
                if (push_binary(&st, '*', prg, err)) return 0.0;
                expect_operand = 1;                     /* nu avansam: simbolul se citeste din nou */
            } else {
                FAIL(CALC_ERR_SYNTAX);
            }
        }
    }

    if (expect_operand) FAIL(CALC_ERR_SYNTAX);         /* expresia se termina cu un operator */

    /* parantezele ramase deschise se inchid automat, ca la calculatoarele stiintifice */
    while (st.ot >= 0) {
        if (st.ops[st.ot] == '(') {
            st.ot--;
            if (close_paren(&st, err)) return 0.0;
        } else if (reduce(&st, err)) {
            return 0.0;
        }
    }

    if (st.vt != 0) FAIL(CALC_ERR_SYNTAX);
    return st.vals[0];

#undef FAIL
#undef PUSH_VAL
#undef PUSH_OP
}

double calc_evaluate(const char *expr, int *err)
{
    double v = evaluate(expr, err);
    if (*err == CALC_OK && !is_prg() && !isfinite(v)) *err = CALC_ERR_OVERFLOW;
    return v;
}

/* ====================================================================== */
/*  Formatare                                                             */
/* ====================================================================== */

static void strip_zeros(char *s)
{
    if (!strchr(s, '.')) return;
    size_t n = strlen(s);
    while (n > 0 && s[n - 1] == '0') s[--n] = '\0';
    if (n > 0 && s[n - 1] == '.') s[--n] = '\0';
}

/* Rezultat zecimal pe maxim 15 caractere: 10 cifre semnificative, iar pentru
   numere foarte mari sau foarte mici notatie stiintifica (ex. 1.234568E+12). */
int calc_format_result(double val, char *out, size_t n)
{
    if (!isfinite(val)) {
        snprintf(out, n, "ERR");
        return 1;
    }
    if (val == 0.0) {
        snprintf(out, n, "0");
        return 0;
    }

    double a = fabs(val);
    if (a >= 1e-4 && a < 1e10) {
        int mag = (int)floor(log10(a));
        int dec = 9 - mag;
        if (dec < 0)  dec = 0;
        if (dec > 10) dec = 10;
        snprintf(out, n, "%.*f", dec, val);
        strip_zeros(out);
        if (strcmp(out, "-0") == 0) snprintf(out, n, "0");
    } else {
        char tmp[32];
        snprintf(tmp, sizeof(tmp), "%.6E", val);
        char *E = strchr(tmp, 'E');
        char exp_part[12] = "";
        if (E) {
            snprintf(exp_part, sizeof(exp_part), "%s", E);
            *E = '\0';
        }
        strip_zeros(tmp);
        snprintf(out, n, "%s%s", tmp, exp_part);
    }
    return 0;
}

static void format_bin(uint64_t u, int bits, char *out)
{
    for (int b = bits - 1; b >= 0; b--) *out++ = (u & (1ULL << b)) ? '1' : '0';
    *out = '\0';
}

static void format_prg(double v, calc_base_t base, char *out, size_t n)
{
    uint64_t u = word_unsigned(v);
    switch (base) {
        case CALC_BASE_HEX:
            snprintf(out, n, "0x%0*lX", S.word_bits / 4, (unsigned long)u);
            break;
        case CALC_BASE_BIN: {
            char b[40];
            format_bin(u, S.word_bits, b);
            snprintf(out, n, "%s", b);
            break;
        }
        default:
            snprintf(out, n, "%ld", (long)(int64_t)v);
            break;
    }
}

/* linia de informatii pentru o valoare (fara erori) */
static void format_info(double v, char *out, size_t n)
{
    if (is_prg()) {
        /* celelalte doua baze; linia are loc pentru INFO_MAX caractere (Font12) */
        uint64_t u = word_unsigned(v);
        char head[32], bin[40];
        size_t L;
        if (S.base == CALC_BASE_BIN) {
            snprintf(out, n, "D:%ld  H:0x%0*lX", (long)(int64_t)v, S.word_bits / 4, (unsigned long)u);
            return;
        }
        if (S.base == CALC_BASE_HEX) snprintf(head, sizeof(head), "D:%ld B:", (long)(int64_t)v);
        else                         snprintf(head, sizeof(head), "H:%0*lX B:", S.word_bits / 4, (unsigned long)u);
        L = strlen(head);
        int room = INFO_MAX - (int)L;           /* cate caractere raman pentru binar */
        if (room >= S.word_bits) {
            format_bin(u, S.word_bits, bin);
        } else {                               /* nu incape tot: ultimii biti, precedati de ".." */
            int k = room - 2;
            bin[0] = bin[1] = '.';
            format_bin(u & ((1ULL << k) - 1ULL), k, bin + 2);
        }
        snprintf(out, n, "%s%s", head, bin);
        return;
    }

    /* STD / SCI: ca in versiunea initiala, HEX pe 16 biti si binar pe 8 biti */
    if (!isfinite(v) || fabs(v) >= 2147483647.0) {
        snprintf(out, n, "HEX: --  (prea mare)");
        return;
    }
    long r = lround(v);
    char bin[9];
    format_bin((uint64_t)r & 0xFF, 8, bin);
    snprintf(out, n, "HEX:0x%04X  B8:%s", (unsigned int)(r & 0xFFFF), bin);
}

static void format_value(double v, char *out, size_t n)
{
    if (is_prg()) format_prg(v, (calc_base_t)S.base, out, n);
    else          calc_format_result(v, out, n);
}

static const char *err_message(calc_err_t e)
{
    switch (e) {
        case CALC_ERR_DIV0:     return "IMPARTIRE LA ZERO";
        case CALC_ERR_DOMAIN:   return "EROARE DE DOMENIU";
        case CALC_ERR_OVERFLOW: return "DEPASIRE (NUMAR PREA MARE)";
        default:                return "EROARE DE SINTAXA";
    }
}

static const char *tok_name(char t)
{
    switch (t) {
        case 's': return "sin";
        case 'c': return "cos";
        case 't': return "tan";
        case 'i': return "asin";
        case 'j': return "acos";
        case 'k': return "atan";
        case 'l': return "ln";
        case 'g': return "log";
        case 'q': return "sqrt";
        case 'p': return "pi";
        case 'a': return "Ans";
        case 'm': return "M";
        case 'x': return "^";      /* XOR in stilul limbajului C */
        case '{': return "<<";
        case '}': return ">>";
        default:  return NULL;
    }
}

static void build_display(const char *raw, char *out, size_t n)
{
    size_t k = 0;
    out[0] = '\0';
    for (const char *p = raw; *p && k + 1 < n; p++) {
        const char *name = tok_name(*p);
        if (name) {
            size_t L = strlen(name);
            if (k + L >= n) break;
            memcpy(out + k, name, L);
            k += L;
        } else {
            out[k++] = *p;
        }
    }
    out[k] = '\0';
}

/* ====================================================================== */
/*  Afisaj: rezultat + linia de informatii                                */
/* ====================================================================== */

static void show_value(double v)
{
    res_val = v;
    has_error = 0;
    format_value(v, res_buf, sizeof(res_buf));
    format_info(v, info_buf, sizeof(info_buf));
}

static void show_error(calc_err_t e)
{
    has_error = 1;
    last_err = e;
    snprintf(res_buf, sizeof(res_buf), "ERR");
    snprintf(info_buf, sizeof(info_buf), "%s", err_message(e));
}

static void touch_state(void) { change_cnt++; }

/* ====================================================================== */
/*  Istoric                                                               */
/* ====================================================================== */

static void hist_add(const char *expr, double v)
{
    memmove(&S.hist[1], &S.hist[0], sizeof(S.hist[0]) * (CALC_HIST_LEN - 1));
    memset(&S.hist[0], 0, sizeof(S.hist[0]));
    snprintf(S.hist[0].expr, sizeof(S.hist[0].expr), "%s", expr);
    S.hist[0].mode  = S.mode;
    S.hist[0].base  = S.base;
    S.hist[0].value = v;
    if (S.hist_count < CALC_HIST_LEN) S.hist_count++;
}

static void hist_delete(int pos)
{
    if (pos < 0 || pos >= S.hist_count) return;
    memmove(&S.hist[pos], &S.hist[pos + 1], sizeof(S.hist[0]) * (size_t)(CALC_HIST_LEN - 1 - pos));
    memset(&S.hist[CALC_HIST_LEN - 1], 0, sizeof(S.hist[0]));
    S.hist_count--;
}

/* pregateste textele afisate pentru intrarea curenta din istoric */
static void hist_render(void)
{
    const calc_hist_entry_t *h = &S.hist[hist_pos];
    build_display(h->expr, hist_disp, sizeof(hist_disp));

    if (h->mode == CALC_MODE_PRG) {
        format_prg(h->value, (calc_base_t)S.base, hist_res, sizeof(hist_res));
    } else {
        calc_format_result(h->value, hist_res, sizeof(hist_res));
    }
    static const char *const short_name[CALC_MODE_COUNT] = {"STD", "SCI", "PRG"};
    snprintf(hist_info, sizeof(hist_info), "ISTORIC %d/%d (%s) 8/2 = DEL",
             hist_pos + 1, S.hist_count, short_name[h->mode < CALC_MODE_COUNT ? h->mode : 0]);
}

/* incarca intrarea curenta din istoric in editor */
static void hist_load(void)
{
    const calc_hist_entry_t *h = &S.hist[hist_pos];
    if (h->mode < CALC_MODE_COUNT && h->mode != S.mode) { S.mode = h->mode; touch_state(); }
    if (h->mode == CALC_MODE_PRG && h->base < CALC_BASE_COUNT) S.base = h->base;
    snprintf(expr_buf, sizeof(expr_buf), "%s", h->expr);
    just_evaluated = 0;
    show_value(h->value);
    snprintf(info_buf, sizeof(info_buf), "INCARCAT DIN ISTORIC");
}

/* ====================================================================== */
/*  Editare                                                               */
/* ====================================================================== */

/* informatii despre numarul care se scrie acum (la sfarsitul expresiei) */
static void current_number(int *has_dot, int *has_exp)
{
    *has_dot = *has_exp = 0;
    int i = (int)strlen(expr_buf) - 1;
    while (i >= 0) {
        char c = expr_buf[i];
        if (isdigit((unsigned char)c))      { i--; }
        else if (c == '.')                  { *has_dot = 1; i--; }
        else if (c == 'E')                  { *has_exp = 1; i--; }
        else if ((c == '-' || c == '+') && i > 0 && expr_buf[i - 1] == 'E') { i--; }
        else break;
    }
}

static int append(const char *tokens)
{
    size_t len = strlen(expr_buf), add = strlen(tokens);
    if (len + add > CALC_MAX_EXPR_LEN) return 0;
    memcpy(expr_buf + len, tokens, add + 1);
    return 1;
}

int calc_key_allowed(char key)
{
    calc_mode_t m = (calc_mode_t)S.mode;
    int prg = (m == CALC_MODE_PRG), sci = (m == CALC_MODE_SCI);

    if (hist_view && (key == '8' || key == '2')) return 1;   /* navigare in istoric, in orice baza */

    switch (key) {
        case K_CLR: case K_MODE: case K_SHIFT: case K_MPLUS: case K_MMINUS:
        case K_MC: case K_HIST: case K_HPREV: case K_HNEXT: case K_DEL: case K_EQ:
        case K_ANS: case K_MR:
        case '+': case '-': case '*': case '/': case '(': case ')': case '%':
            return 1;
        case K_DRG:            return sci;
        case K_BASE: case K_WORD: return prg;
        case K_SQR: case '^':  return !prg;
        case '.': case 'q':    return !prg;
        case 'E':              return sci || (prg && S.base == CALC_BASE_HEX);
        case '!': case 'p': case 'e':
        case 's': case 'c': case 't': case 'i': case 'j': case 'k': case 'l': case 'g':
            return sci;
        case '&': case '|': case 'x': case '~': case '{': case '}':
            return prg;
        default:
            break;
    }
    if (key >= '0' && key <= '9') return !prg || (key - '0') < base_radix();
    if (is_hex_letter(key))       return prg && S.base == CALC_BASE_HEX;
    return 0;
}

static void clear_entry(void)
{
    expr_buf[0] = '\0';
    just_evaluated = 0;
    show_value(0.0);
}

static calc_event_t do_equals(void)
{
    if (expr_buf[0] == '\0') return CALC_EVT_NONE;

    int err = CALC_OK;
    double v = calc_evaluate(expr_buf, &err);
    if (err != CALC_OK) {
        show_error((calc_err_t)err);
        just_evaluated = 0;
        return CALC_EVT_ERROR;
    }
    S.ans = v;
    show_value(v);
    just_evaluated = 1;
    hist_add(expr_buf, v);
    touch_state();
    return CALC_EVT_RESULT;
}

static calc_event_t memory_add(int sign)
{
    calc_event_t ev = CALC_EVT_MEMORY;
    if (expr_buf[0] && !just_evaluated) {          /* M+ calculeaza intai expresia */
        ev = do_equals();
        if (ev == CALC_EVT_ERROR) return ev;
    }
    if (has_error) return CALC_EVT_NONE;

    double m = S.mem + sign * res_val;
    if (is_prg()) {
        int64_t iv;
        if (!to_int(m, &iv)) { show_error(CALC_ERR_OVERFLOW); return CALC_EVT_ERROR; }
        m = wrap_word(iv);
    } else if (!isfinite(m)) {
        show_error(CALC_ERR_OVERFLOW);
        return CALC_EVT_ERROR;
    }
    S.mem = m;
    touch_state();

    char tmp[40];
    if (is_prg()) snprintf(tmp, sizeof(tmp), "%ld", (long)(int64_t)S.mem);   /* binarul nu ar incapea */
    else          calc_format_result(S.mem, tmp, sizeof(tmp));
    snprintf(info_buf, sizeof(info_buf), "M%c  ->  M = %s", sign > 0 ? '+' : '-', tmp);
    return ev == CALC_EVT_RESULT ? CALC_EVT_RESULT : CALC_EVT_MEMORY;
}

/* tastele din timpul afisarii istoricului; intoarce 1 daca tasta a fost consumata */
static int hist_key(char key, calc_event_t *ev)
{
    switch (key) {
        case '8': case K_HPREV:
            if (hist_pos + 1 < S.hist_count) hist_pos++;
            hist_render();
            *ev = CALC_EVT_HIST;
            return 1;
        case '2': case K_HNEXT:
            if (hist_pos > 0) hist_pos--;
            hist_render();
            *ev = CALC_EVT_HIST;
            return 1;
        case K_EQ:
            hist_load();
            hist_view = 0;
            *ev = CALC_EVT_MODE;          /* modul se poate schimba -> UI redeseneaza tot */
            return 1;
        case K_DEL:
            hist_delete(hist_pos);
            touch_state();
            if (S.hist_count == 0) {
                hist_view = 0;
                snprintf(info_buf, sizeof(info_buf), "ISTORIC GOL");
            } else {
                if (hist_pos >= S.hist_count) hist_pos = (uint8_t)(S.hist_count - 1);
                hist_render();
            }
            *ev = CALC_EVT_HIST;
            return 1;
        case K_HIST: case K_CLR:
            hist_view = 0;
            *ev = CALC_EVT_HIST;
            return 1;
        default:
            hist_view = 0;                 /* orice alta tasta inchide istoricul si lucreaza normal */
            return 0;
    }
}

calc_event_t calc_press_key(char key)
{
    if (hist_view) {
        calc_event_t ev = CALC_EVT_NONE;
        if (hist_key(key, &ev)) return ev;
    }

    switch (key) {
        case K_CLR:
            clear_entry();
            return CALC_EVT_NONE;

        case K_DEL: {
            size_t len = strlen(expr_buf);
            if (len > 0) {
                expr_buf[--len] = '\0';
                if (len > 0 && is_func(expr_buf[len - 1])) expr_buf[--len] = '\0';  /* "sin(" dintr-o data */
            }
            just_evaluated = 0;
            if (has_error) show_value(0.0);
            return CALC_EVT_NONE;
        }

        case K_EQ:
            return do_equals();

        case K_MODE:
            S.mode = (uint8_t)((S.mode + 1) % CALC_MODE_COUNT);
            clear_entry();
            snprintf(info_buf, sizeof(info_buf), "MOD: %s", calc_mode_name((calc_mode_t)S.mode));
            touch_state();
            return CALC_EVT_MODE;

        case K_DRG:
            if (!calc_key_allowed(key)) return CALC_EVT_NONE;
            S.angle_rad = !S.angle_rad;
            snprintf(info_buf, sizeof(info_buf), "UNGHIURI IN %s", S.angle_rad ? "RADIANI" : "GRADE");
            touch_state();
            return CALC_EVT_MODE;

        case K_BASE:
            if (!calc_key_allowed(key)) return CALC_EVT_NONE;
            S.base = (uint8_t)((S.base + 1) % CALC_BASE_COUNT);
            if (!just_evaluated) expr_buf[0] = '\0';   /* cifrele scrise pot sa nu existe in noua baza */
            if (has_error) show_value(0.0); else show_value(res_val);
            touch_state();
            return CALC_EVT_MODE;

        case K_WORD:
            if (!calc_key_allowed(key)) return CALC_EVT_NONE;
            S.word_bits = (S.word_bits == 8) ? 16 : (S.word_bits == 16 ? 32 : 8);
            {
                int64_t iv;
                if (to_int(S.ans, &iv)) S.ans = wrap_word(iv);
                if (!has_error && to_int(res_val, &iv)) show_value(wrap_word(iv));
                else show_value(0.0);
            }
            snprintf(info_buf, sizeof(info_buf), "CUVANT DE %d BITI", S.word_bits);
            touch_state();
            return CALC_EVT_MODE;

        case K_MPLUS:  return memory_add(+1);
        case K_MMINUS: return memory_add(-1);

        case K_MC:
            S.mem = 0.0;
            snprintf(info_buf, sizeof(info_buf), "MEMORIE STEARSA");
            touch_state();
            return CALC_EVT_MEMORY;

        case K_HIST:
            if (S.hist_count == 0) {
                snprintf(info_buf, sizeof(info_buf), "ISTORIC GOL");
                return CALC_EVT_HIST;
            }
            hist_view = 1;
            hist_pos = 0;
            hist_render();
            return CALC_EVT_HIST;

        case K_HPREV: case K_HNEXT: case K_SHIFT:
            return CALC_EVT_NONE;

        default:
            break;
    }

    /* ---- simboluri care se insereaza in expresie ---- */
    if (!calc_key_allowed(key)) return CALC_EVT_NONE;

    int prg = is_prg();
    if (has_error) show_value(0.0);          /* o tasta noua sterge mesajul de eroare */

    if (just_evaluated) {
        just_evaluated = 0;
        if (key == ')') return CALC_EVT_NONE;
        if (starts_operand(key, prg)) expr_buf[0] = '\0';                 /* expresie noua */
        else snprintf(expr_buf, sizeof(expr_buf), "a");                   /* continua cu Ans */
    }

    int has_dot, has_exp;
    current_number(&has_dot, &has_exp);
    size_t len = strlen(expr_buf);
    char last = len ? expr_buf[len - 1] : 0;

    if (key == '.' && (has_dot || has_exp)) return CALC_EVT_NONE;
    if (key == 'E' && !prg) {                 /* EXP: doar dupa o mantisa, o singura data */
        if (has_exp || !(isdigit((unsigned char)last) || last == '.')) return CALC_EVT_NONE;
    }

    if (key == K_SQR)      append("^2");
    else if (is_func(key)) { char t[3] = {key, '(', 0}; append(t); }
    else                   { char t[2] = {key, 0};      append(t); }
    return CALC_EVT_NONE;
}

void calc_append_answer(void) { (void)calc_press_key(K_ANS); }

/* ====================================================================== */
/*  Initializare, getteri, salvare                                        */
/* ====================================================================== */

void calc_init(void)
{
    memset(&S, 0, sizeof(S));
    S.mode      = CALC_MODE_STD;
    S.angle_rad = 0;
    S.base      = CALC_BASE_DEC;
    S.word_bits = 16;
    hist_view   = 0;
    hist_pos    = 0;
    clear_entry();
    touch_state();
}

const char *calc_get_expr(void)
{
    if (hist_view) return hist_disp;
    build_display(expr_buf, disp_buf, sizeof(disp_buf));
    return disp_buf;
}

const char *calc_get_expr_raw(void) { return expr_buf; }
const char *calc_get_result(void)   { return hist_view ? hist_res : res_buf; }
const char *calc_get_info(void)     { return hist_view ? hist_info : info_buf; }
const char *calc_get_hexbin(void)   { return calc_get_info(); }
int         calc_has_error(void)    { return has_error && !hist_view; }
calc_err_t  calc_get_error(void)    { return has_error ? last_err : CALC_OK; }

calc_mode_t calc_get_mode(void)       { return (calc_mode_t)S.mode; }
int         calc_angle_is_rad(void)   { return S.angle_rad; }
calc_base_t calc_get_base(void)       { return (calc_base_t)S.base; }
int         calc_get_word_bits(void)  { return S.word_bits; }
int         calc_mem_in_use(void)     { return S.mem != 0.0; }
double      calc_get_mem(void)        { return S.mem; }
double      calc_get_ans(void)        { return S.ans; }
int         calc_hist_active(void)    { return hist_view; }
int         calc_hist_count(void)     { return S.hist_count; }
int         calc_hist_pos(void)       { return hist_pos; }
uint32_t    calc_change_count(void)   { return change_cnt; }
const calc_saved_t *calc_get_saved(void) { return &S; }

const char *calc_mode_name(calc_mode_t m)
{
    switch (m) {
        case CALC_MODE_SCI: return "STIINTIFIC";
        case CALC_MODE_PRG: return "PROGRAMATOR";
        default:            return "STANDARD";
    }
}

int calc_restore(const calc_saved_t *s)
{
    if (s->mode >= CALC_MODE_COUNT || s->base >= CALC_BASE_COUNT || s->angle_rad > 1) return 0;
    if (s->word_bits != 8 && s->word_bits != 16 && s->word_bits != 32) return 0;
    if (s->hist_count > CALC_HIST_LEN) return 0;
    if (!isfinite(s->ans) || !isfinite(s->mem)) return 0;
    for (int i = 0; i < s->hist_count; i++) {
        if (memchr(s->hist[i].expr, '\0', sizeof(s->hist[i].expr)) == NULL) return 0;
        if (s->hist[i].mode >= CALC_MODE_COUNT || !isfinite(s->hist[i].value)) return 0;
    }

    S = *s;
    hist_view = 0;
    hist_pos  = 0;
    clear_entry();
    return 1;
}
