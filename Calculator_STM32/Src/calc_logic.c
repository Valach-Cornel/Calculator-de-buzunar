#include "calc_logic.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <stdint.h>

#define STACK_SZ 32

static char    expr_buf[CALC_MAX_EXPR_LEN + 1];
static char    res_buf[32];
static char    hex_bin_buf[32];
static uint8_t has_error;
static uint8_t just_evaluated;

/* ---------- evaluator (Shunting-Yard) ---------- */

static int precedence(char op)
{
    if (op == '+' || op == '-') return 1;
    if (op == '*' || op == '/') return 2;
    return 0;
}

static double apply_op(double a, double b, char op, int *err)
{
    switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/':
            if (fabs(b) < 1e-12) { *err = 1; return 0.0; }
            return a / b;
        default:  *err = 1; return 0.0;
    }
}

/* Aplica operatorul din varful stivei; returneaza 0 la succes */
static int reduce(double *values, int *v_top, char *ops, int *o_top, int *err)
{
    if (*v_top < 1) return 1;
    double b = values[(*v_top)--];
    double a = values[(*v_top)--];
    char op = ops[(*o_top)--];
    values[++(*v_top)] = apply_op(a, b, op, err);
    return *err;
}

double calc_evaluate(const char *expr, int *err)
{
    double values[STACK_SZ];
    char   ops[STACK_SZ];
    int v_top = -1, o_top = -1;
    int i = 0, len = (int)strlen(expr);
    *err = 0;

    if (len == 0) return 0.0;

    while (i < len) {
        char c = expr[i];

        int is_unary_minus = (c == '-' && (i == 0 || expr[i - 1] == '(' || precedence(expr[i - 1]) > 0));
        if (isdigit((unsigned char)c) || c == '.' ||
			(is_unary_minus && (isdigit((unsigned char)expr[i + 1]) || expr[i + 1] == '.'))) {
            char *endptr;
            double val = strtod(&expr[i], &endptr);
            if (endptr == &expr[i] || v_top >= STACK_SZ - 1) { *err = 1; return 0.0; }
            values[++v_top] = val;
            i = (int)(endptr - expr);
        }
        else if (is_unary_minus && expr[i + 1] == '(') {
        	if (v_top >= STACK_SZ - 1 || o_top >= STACK_SZ - 1) { *err = 1; return 0.0; }
			values[++v_top] = 0.0;
			ops[++o_top] = '-';
			i++;
        }
        else if (c == '(') {
            if (o_top >= STACK_SZ - 1) { *err = 1; return 0.0; }
            ops[++o_top] = '(';
            i++;
        }
        else if (c == ')') {
            while (o_top >= 0 && ops[o_top] != '(') {
                if (reduce(values, &v_top, ops, &o_top, err)) { *err = 1; return 0.0; }
            }
            if (o_top < 0) { *err = 1; return 0.0; }
            o_top--;            /* scoate '(' */
            i++;
        }
        else if (precedence(c) > 0) {
            while (o_top >= 0 && precedence(ops[o_top]) >= precedence(c)) {
                if (reduce(values, &v_top, ops, &o_top, err)) { *err = 1; return 0.0; }
            }
            if (o_top >= STACK_SZ - 1) { *err = 1; return 0.0; }
            ops[++o_top] = c;
            i++;
        }
        else { *err = 1; return 0.0; }
    }

    while (o_top >= 0) {
        if (ops[o_top] == '(') { *err = 1; return 0.0; }
        if (reduce(values, &v_top, ops, &o_top, err)) { *err = 1; return 0.0; }
    }

    if (v_top != 0) { *err = 1; return 0.0; }
    return values[0];
}

/* ---------- formatare ---------- */

int calc_format_result(double val, char *out, size_t n)
{
    if (!isfinite(val) || fabs(val) > 999999.0) {
        snprintf(out, n, "OVERFLOW");
        return 1;
    }
    long s  = lround(val * 1000.0);
    long ip = s / 1000;
    long fp = labs(s % 1000);
    const char *sg = (s < 0 && ip == 0) ? "-" : "";

    if (fp == 0)             snprintf(out, n, "%ld", ip);
    else if (fp % 100 == 0)  snprintf(out, n, "%s%ld.%ld",   sg, ip, fp / 100);
    else if (fp % 10 == 0)   snprintf(out, n, "%s%ld.%02ld", sg, ip, fp / 10);
    else                     snprintf(out, n, "%s%ld.%03ld", sg, ip, fp);
    return 0;
}

static void format_hexbin(long val, char *out, size_t n)
{
    uint8_t u = (uint8_t)(val & 0xFF);
    char bin[9];
    for (int b = 7; b >= 0; b--) bin[7 - b] = (u & (1 << b)) ? '1' : '0';
    bin[8] = '\0';
    snprintf(out, n, "HEX:0x%04X  B8:%s", (unsigned int)(val & 0xFFFF), bin);
}

static void reset_result(void)
{
    strcpy(res_buf, "0");
    format_hexbin(0, hex_bin_buf, sizeof(hex_bin_buf));
    has_error = 0;
}

/* ---------- API ---------- */

void calc_init(void)
{
    expr_buf[0] = '\0';
    just_evaluated = 0;
    reset_result();
}

calc_event_t calc_press_key(char key)
{
    size_t len = strlen(expr_buf);

    if (key == 'C') {
        calc_init();
        return CALC_EVT_NONE;
    }

    if (key == '<') {
        if (len > 0) expr_buf[len - 1] = '\0';
        just_evaluated = 0;
        if (has_error) reset_result();
        return CALC_EVT_NONE;
    }

    if (key == '(' && len > 0 && (isdigit((unsigned char)expr_buf[len - 1]) || expr_buf[len - 1] == ')')) {
        if (len + 2 <= CALC_MAX_EXPR_LEN) {
            expr_buf[len++] = '*';
            expr_buf[len] = '\0';
        }
    }

    if (key == '=') {
        if (expr_buf[0] == '\0') return CALC_EVT_NONE;
        int err = 0;
        double val = calc_evaluate(expr_buf, &err);
        if (!err && calc_format_result(val, res_buf, sizeof(res_buf)) != 0) err = 1;

        if (err) {
            if (strcmp(res_buf, "OVERFLOW") != 0) {
                strcpy(res_buf, "ERR");
                strcpy(hex_bin_buf, "EROARE SINTAXA / DIV 0");
            } else {
                strcpy(hex_bin_buf, "DEPASIRE: |x| > 999999");
            }
            has_error = 1;
            just_evaluated = 0;
            return CALC_EVT_ERROR;
        }
        format_hexbin(lround(val), hex_bin_buf, sizeof(hex_bin_buf));
        has_error = 0;
        just_evaluated = 1;
        return CALC_EVT_RESULT;
    }

    /* cifre, '.', operatori, paranteze */
    if (has_error) reset_result();      /* o noua tasta sterge mesajul de eroare */

    if (just_evaluated) {
        just_evaluated = 0;
        if (isdigit((unsigned char)key) || key == '(' || key == '.') {
            expr_buf[0] = '\0';                          /* expresie noua */
        } else if (key == ')') {
            return CALC_EVT_NONE;                        /* nu are sens */
        } else {
            snprintf(expr_buf, sizeof(expr_buf), "%s", res_buf);  /* continua cu rezultatul */
        }
        len = strlen(expr_buf);
    }

    if (len < CALC_MAX_EXPR_LEN) {
        expr_buf[len]     = key;
        expr_buf[len + 1] = '\0';
    }
    return CALC_EVT_NONE;
}

void calc_append_answer(void)
{
    if (has_error) return;
    just_evaluated = 0;
    size_t len = strlen(expr_buf);
    if (len + strlen(res_buf) <= CALC_MAX_EXPR_LEN) strcat(expr_buf, res_buf);
}

const char *calc_get_expr(void)   { return expr_buf; }
const char *calc_get_result(void) { return res_buf; }
const char *calc_get_hexbin(void) { return hex_bin_buf; }
int         calc_has_error(void)  { return has_error; }
