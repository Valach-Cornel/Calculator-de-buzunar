/*
 * Teste pe PC pentru logica calculatorului (calc_logic.c) - nu depind de placa.
 *
 *   gcc -std=gnu11 -I../Inc test_calc.c ../Src/calc_logic.c -lm -o test_calc && ./test_calc
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "calc_logic.h"

static int n_ok = 0, n_fail = 0;

#define CHECK(cond, ...) do { if (cond) n_ok++; else { n_fail++; printf("  ESEC: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* apasa pe rand tastele dintr-un sir (1 caracter = 1 tasta) */
static calc_event_t keys(const char *s)
{
    calc_event_t ev = CALC_EVT_NONE;
    for (; *s; s++) ev = calc_press_key(*s);
    return ev;
}

static void set_mode(calc_mode_t m)
{
    for (int i = 0; i < 3 && calc_get_mode() != m; i++) calc_press_key(K_MODE);
}

static void ev_ok(const char *expr, double expected)
{
    int err;
    double v = calc_evaluate(expr, &err);
    CHECK(err == CALC_OK && fabs(v - expected) <= 1e-9 * (1.0 + fabs(expected)),
          "%-14s -> %.12g (err %d), asteptat %.12g", expr, v, err, expected);
}

static void ev_err(const char *expr, calc_err_t expected)
{
    int err;
    double v = calc_evaluate(expr, &err);
    CHECK(err == (int)expected, "%-14s -> %.12g err %d, asteptat err %d", expr, v, err, expected);
}

static void fmt(double v, const char *expected)
{
    char out[40];
    calc_format_result(v, out, sizeof(out));
    CHECK(strcmp(out, expected) == 0 && strlen(out) <= 15, "format %.12g -> \"%s\", asteptat \"%s\"", v, out, expected);
}

static void test_standard(void)
{
    printf("[STD] operatii de baza\n");
    calc_init();
    ev_ok("2+3*4", 14);
    ev_ok("(2+3)*4", 20);
    ev_ok("8-3-2", 3);
    ev_ok("-5+2", -3);
    ev_ok("-(2+3)", -5);
    ev_ok("2*-3", -6);
    ev_ok("2*-(3)", -6);          /* in versiunea veche dadea -3 */
    ev_ok("12/4/3", 1);
    ev_ok("2(3+4)", 14);          /* inmultire implicita */
    ev_ok("(1+2)(3+4)", 21);
    ev_ok("(2+3", 5);             /* paranteza inchisa automat */
    ev_ok("q(16)", 4);
    ev_ok("2q(9)", 6);
    ev_ok("50%", 0.5);
    ev_ok("200*10%", 20);
    ev_ok("1.5E3", 1500);
    ev_ok("0.1+0.2", 0.3);
    ev_err("7/0", CALC_ERR_DIV0);
    ev_err("2+3)", CALC_ERR_SYNTAX);
    ev_err("2*/3", CALC_ERR_SYNTAX);
    ev_err("2+", CALC_ERR_SYNTAX);
    ev_err("1..2", CALC_ERR_SYNTAX);
    ev_err("q(-4)", CALC_ERR_DOMAIN);
    ev_err("()", CALC_ERR_SYNTAX);
}

static void test_scientific(void)
{
    printf("[SCI] functii stiintifice\n");
    calc_init();
    set_mode(CALC_MODE_SCI);
    CHECK(calc_get_mode() == CALC_MODE_SCI, "nu s-a trecut in SCI");

    ev_ok("s(30)", 0.5);
    ev_ok("c(60)", 0.5);
    ev_ok("t(45)", 1);
    ev_ok("s(180)", 0);
    ev_ok("c(90)", 0);
    ev_ok("i(1)", 90);
    ev_ok("j(0)", 90);
    ev_ok("k(1)", 45);
    ev_err("t(90)", CALC_ERR_DOMAIN);
    ev_err("i(2)", CALC_ERR_DOMAIN);
    ev_ok("2^10", 1024);
    ev_ok("2^3^2", 512);          /* asociativ la dreapta */
    ev_ok("-2^2", -4);
    ev_ok("2^-1", 0.5);
    ev_ok("5!", 120);
    ev_ok("3!^2", 36);
    ev_ok("0!", 1);
    ev_err("2.5!", CALC_ERR_DOMAIN);
    ev_err("171!", CALC_ERR_OVERFLOW);
    ev_ok("l(e)", 1);
    ev_ok("g(1000)", 3);
    ev_err("l(0)", CALC_ERR_DOMAIN);
    ev_ok("2p", 2 * M_PI);
    ev_ok("2e5", 2 * M_E * 5);    /* e este constanta, nu exponent */
    ev_ok("2E5", 200000);
    ev_ok("2E-3", 0.002);
    ev_ok("s(30)+c(60)", 1);
    ev_ok("2s(30)", 1);
    ev_ok("s(30", 0.5);           /* paranteza inchisa automat */
    ev_err("10^400", CALC_ERR_OVERFLOW);
    ev_err("0^-1", CALC_ERR_DIV0);

    calc_press_key(K_DRG);
    CHECK(calc_angle_is_rad(), "DRG nu a trecut in radiani");
    ev_ok("s(p/2)", 1);
    ev_ok("c(p)", -1);
    ev_ok("s(p)", 0);
    ev_ok("i(1)", M_PI / 2);
    ev_err("t(p/2)", CALC_ERR_DOMAIN);
    calc_press_key(K_DRG);
}

static void test_format(void)
{
    printf("[FMT] formatarea rezultatului\n");
    fmt(0, "0");
    fmt(-0.0, "0");
    fmt(14, "14");
    fmt(-0.5, "-0.5");
    fmt(1234.5, "1234.5");
    fmt(1.0 / 3.0, "0.3333333333");
    fmt(2.0 / 3.0, "0.6666666667");
    fmt(0.1 + 0.2, "0.3");
    fmt(999999, "999999");
    fmt(1234567, "1234567");      /* in versiunea veche: OVERFLOW */
    fmt(9999999999.0, "9999999999");
    fmt(1e12, "1E+12");
    fmt(123456789012.0, "1.234568E+11");
    fmt(-1.5e-7, "-1.5E-07");
    fmt(0.00001, "1E-05");
    fmt(0.0001234, "0.0001234");
    fmt(-1.23456789e-100, "-1.234568E-100");
}

static void test_programmer(void)
{
    printf("[PRG] modul programator\n");
    calc_init();
    set_mode(CALC_MODE_PRG);
    CHECK(calc_get_word_bits() == 16 && calc_get_base() == CALC_BASE_DEC, "PRG: implicit DEC, 16 biti");

    ev_ok("255&15", 15);
    ev_ok("12|3", 15);
    ev_ok("12x10", 6);           /* XOR */
    ev_ok("1{4", 16);            /* << */
    ev_ok("256}4", 16);          /* >> */
    ev_ok("7/2", 3);             /* impartire intreaga */
    ev_ok("-7/2", -3);
    ev_ok("7%3", 1);             /* MOD */
    ev_ok("~0", -1);
    ev_ok("32767+1", -32768);    /* depasire pe 16 biti, complement fata de 2 */
    ev_ok("65535", -1);
    ev_ok("2+3*4", 14);
    ev_err("5/0", CALC_ERR_DIV0);
    ev_err("5%0", CALC_ERR_DIV0);
    CHECK(!calc_key_allowed('A') && !calc_key_allowed('.') && !calc_key_allowed('s'), "DEC: A, '.' si sin ar trebui blocate");

    calc_press_key(K_BASE);                    /* HEX */
    CHECK(calc_get_base() == CALC_BASE_HEX && calc_key_allowed('F'), "BASE -> HEX");
    ev_ok("FF", 255);
    ev_ok("8000", -32768);
    ev_ok("2A+1", 43);
    keys("FF*2=");
    CHECK(strcmp(calc_get_result(), "0x01FE") == 0, "HEX FF*2 -> %s", calc_get_result());
    CHECK(strcmp(calc_get_info(), "D:510 B:0000000111111110") == 0, "info HEX: %s", calc_get_info());

    calc_press_key(K_BASE);                    /* BIN */
    CHECK(calc_get_base() == CALC_BASE_BIN && !calc_key_allowed('2'), "BASE -> BIN");
    CHECK(strcmp(calc_get_result(), "0000000111111110") == 0, "rezultatul afisat in BIN: %s", calc_get_result());
    ev_ok("1010|0101", 15);
    ev_err("102", CALC_ERR_SYNTAX);

    calc_press_key(K_BASE);                    /* inapoi DEC */
    calc_press_key(K_WORD);                    /* 32 biti */
    CHECK(calc_get_word_bits() == 32, "WORD -> 32");
    ev_ok("65535+1", 65536);
    ev_ok("2147483647+1", -2147483648.0);
    keys("\x01" "1{31=");
    CHECK(strlen(calc_get_info()) <= 32, "info pe 32 de biti prea lunga: \"%s\"", calc_get_info());
    calc_press_key(K_WORD);                    /* 8 biti */
    ev_ok("127+1", -128);
    ev_ok("-8}1", 124);                         /* deplasare logica: 0xF8 >> 1 = 0x7C */
    calc_press_key(K_WORD);                    /* inapoi 16 */
}

static void test_keys(void)
{
    printf("[TASTE] editare, Ans, memorie\n");
    calc_init();

    calc_event_t ev = keys("2+3=");
    CHECK(ev == CALC_EVT_RESULT && strcmp(calc_get_result(), "5") == 0, "2+3= -> %s", calc_get_result());
    keys("*2");
    CHECK(strcmp(calc_get_expr(), "Ans*2") == 0, "dupa = un operator continua cu Ans: %s", calc_get_expr());
    keys("=");
    CHECK(strcmp(calc_get_result(), "10") == 0, "Ans*2 = %s", calc_get_result());
    keys("7");
    CHECK(strcmp(calc_get_expr(), "7") == 0, "dupa = o cifra incepe o expresie noua: %s", calc_get_expr());

    calc_press_key(K_CLR);
    keys("1..5");
    CHECK(strcmp(calc_get_expr_raw(), "1.5") == 0, "al doilea punct e ignorat: %s", calc_get_expr_raw());

    /* memorie */
    calc_press_key(K_CLR);
    keys("4*5"); calc_press_key(K_MPLUS);      /* M+ calculeaza si aduna */
    CHECK(calc_get_mem() == 20 && strcmp(calc_get_result(), "20") == 0, "M+ -> M=%g", calc_get_mem());
    keys("3="); calc_press_key(K_MMINUS);
    CHECK(calc_get_mem() == 17, "M- -> M=%g", calc_get_mem());
    calc_press_key(K_CLR);
    keys("m*2=");
    CHECK(strcmp(calc_get_result(), "34") == 0 && strcmp(calc_get_expr(), "M*2") == 0, "MR*2 -> %s", calc_get_result());
    calc_press_key(K_MC);
    CHECK(!calc_mem_in_use(), "MC");

    /* SCI: functii si stergere */
    set_mode(CALC_MODE_SCI);
    keys("s");
    CHECK(strcmp(calc_get_expr(), "sin(") == 0, "tasta sin insereaza \"sin(\": %s", calc_get_expr());
    calc_press_key(K_DEL);
    CHECK(calc_get_expr_raw()[0] == '\0', "DEL sterge \"sin(\" dintr-o data");
    keys("1.5E");
    keys("E");
    keys("-3=");
    CHECK(strcmp(calc_get_result(), "0.0015") == 0, "1.5E-3 = %s", calc_get_result());
    calc_press_key(K_CLR);
    keys("E");
    CHECK(calc_get_expr_raw()[0] == '\0', "EXP fara mantisa e ignorat");
    keys("3"); calc_press_key(K_SQR); keys("=");
    CHECK(strcmp(calc_get_result(), "9") == 0, "3 x^2 = %s", calc_get_result());
    keys("1/3=");
    CHECK(strcmp(calc_get_result(), "0.3333333333") == 0, "1/3 = %s", calc_get_result());
    keys("2^200=");
    CHECK(strcmp(calc_get_result(), "1.606938E+60") == 0, "2^200 = %s", calc_get_result());
    CHECK(strncmp(calc_get_info(), "HEX: --", 7) == 0, "info pt numar mare: %s", calc_get_info());

    /* eroare, apoi tasta noua */
    ev = keys("1/0=");
    CHECK(ev == CALC_EVT_ERROR && calc_has_error() && calc_get_error() == CALC_ERR_DIV0, "1/0 -> eroare");
    CHECK(strcmp(calc_get_info(), "IMPARTIRE LA ZERO") == 0, "mesaj: %s", calc_get_info());
    calc_press_key(K_DEL);
    CHECK(!calc_has_error(), "DEL sterge eroarea");
}

static void test_history(void)
{
    printf("[IST] istoric\n");
    calc_init();
    keys("1+1=");
    keys("2+2=");
    set_mode(CALC_MODE_SCI);
    keys("s30)=");                            /* tasta sin pune singura "(" */
    CHECK(calc_hist_count() == 3, "3 intrari, gasit %d", calc_hist_count());

    calc_press_key(K_HIST);
    CHECK(calc_hist_active() && calc_hist_pos() == 0, "HIST deschide istoricul");
    CHECK(strcmp(calc_get_expr(), "sin(30)") == 0 && strcmp(calc_get_result(), "0.5") == 0,
          "cel mai recent: %s = %s", calc_get_expr(), calc_get_result());
    calc_press_key(K_HPREV);
    calc_press_key(K_HPREV);
    CHECK(strcmp(calc_get_expr(), "1+1") == 0, "doua pasi inapoi: %s", calc_get_expr());
    calc_press_key(K_HPREV);
    CHECK(calc_hist_pos() == 2, "nu trece de cel mai vechi");
    calc_press_key('2');                       /* tasta 2 = mai nou */
    CHECK(strcmp(calc_get_expr(), "2+2") == 0, "tasta 2: %s", calc_get_expr());
    calc_press_key(K_EQ);                      /* incarca in editor */
    CHECK(!calc_hist_active() && calc_get_mode() == CALC_MODE_STD && strcmp(calc_get_expr_raw(), "2+2") == 0,
          "= incarca intrarea si revine in modul ei");
    keys("*3=");
    CHECK(strcmp(calc_get_result(), "8") == 0, "2+2*3 dupa incarcare = %s", calc_get_result());

    calc_press_key(K_HIST);
    calc_press_key(K_DEL);                     /* sterge intrarea afisata */
    CHECK(calc_hist_count() == 3, "dupa stergere: %d", calc_hist_count());
    calc_press_key('5');                       /* alta tasta inchide istoricul si lucreaza normal */
    CHECK(!calc_hist_active() && strcmp(calc_get_expr_raw(), "5") == 0, "tasta 5 inchide istoricul");

    /* in PRG/BIN tastele 8 si 2 sunt inactive, dar in istoric trebuie sa mearga */
    set_mode(CALC_MODE_PRG);
    calc_press_key(K_BASE); calc_press_key(K_BASE);
    CHECK(calc_get_base() == CALC_BASE_BIN && !calc_key_allowed('8'), "BIN: 8 inactiv");
    calc_press_key(K_HIST);
    CHECK(calc_key_allowed('8') && calc_key_allowed('2'), "in istoric 8/2 sunt active si in BIN");
    calc_press_key('8');
    CHECK(calc_hist_pos() == 1, "8 navigheaza in BIN");
    calc_press_key(K_HIST);
    calc_press_key(K_BASE);
    set_mode(CALC_MODE_STD);

    for (int i = 0; i < 15; i++) keys("1+1=");
    CHECK(calc_hist_count() == CALC_HIST_LEN, "istoricul se limiteaza la %d", CALC_HIST_LEN);
}

static void test_persist(void)
{
    printf("[SAV] salvare / restaurare\n");
    calc_init();
    set_mode(CALC_MODE_PRG);
    keys("12*3="); calc_press_key(K_MPLUS);
    calc_press_key(K_BASE);
    uint32_t cnt = calc_change_count();

    calc_saved_t copy = *calc_get_saved();
    calc_init();
    CHECK(calc_get_mode() == CALC_MODE_STD && calc_hist_count() == 0, "calc_init sterge tot");
    CHECK(calc_restore(&copy) == 1, "restaurare");
    CHECK(calc_get_mode() == CALC_MODE_PRG && calc_get_base() == CALC_BASE_HEX && calc_get_mem() == 36 &&
          calc_get_ans() == 36 && calc_hist_count() == 1, "starea restaurata");
    CHECK(cnt > 0, "contorul de modificari creste");

    copy.word_bits = 12;
    CHECK(calc_restore(&copy) == 0, "date invalide respinse");
    copy.word_bits = 16;
    copy.hist[0].expr[CALC_MAX_EXPR_LEN] = 'X';   /* sir neterminat */
    memset(copy.hist[0].expr, 'X', sizeof(copy.hist[0].expr));
    CHECK(calc_restore(&copy) == 0, "istoric corupt respins");
    CHECK(sizeof(calc_saved_t) % 4 == 0, "dimensiunea structurii multiplu de 4 (pentru CRC)");
    printf("  sizeof(calc_saved_t) = %u octeti\n", (unsigned)sizeof(calc_saved_t));
}

int main(void)
{
    test_standard();
    test_scientific();
    test_format();
    test_programmer();
    test_keys();
    test_history();
    test_persist();
    printf("\nRezultat: %d teste trecute, %d esuate\n", n_ok, n_fail);
    return n_fail ? 1 : 0;
}
