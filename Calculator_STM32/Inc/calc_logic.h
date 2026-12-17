#ifndef CALC_LOGIC_H
#define CALC_LOGIC_H

#include <stddef.h>
#include <stdint.h>

/*
 * Logica calculatorului: NU depinde de HAL/BSP, poate fi compilata si testata pe PC.
 *
 * Trei moduri de lucru:
 *   STD - calculator obisnuit (+ - * / paranteze, %, radical, x^2, memorie)
 *   SCI - stiintific (sin cos tan si inversele, ln log, ^, !, pi, e, EXP, DEG/RAD)
 *   PRG - programator (numere intregi in DEC/HEX/BIN, AND OR XOR NOT MOD << >>,
 *         cuvant de 8/16/32 biti cu semn, in complement fata de 2)
 */

#define CALC_MAX_EXPR_LEN   30   /* simboluri; o functie (ex. "sin(") ocupa 2 */
#define CALC_HIST_LEN       10   /* ultimele calcule pastrate in istoric */

typedef enum {
    CALC_MODE_STD = 0,
    CALC_MODE_SCI,
    CALC_MODE_PRG,
    CALC_MODE_COUNT
} calc_mode_t;

typedef enum {
    CALC_BASE_DEC = 0,
    CALC_BASE_HEX,
    CALC_BASE_BIN,
    CALC_BASE_COUNT
} calc_base_t;

typedef enum {
    CALC_EVT_NONE = 0,   /* nimic special */
    CALC_EVT_RESULT,     /* s-a calculat un rezultat valid */
    CALC_EVT_ERROR,      /* eroare (vezi calc_get_error) */
    CALC_EVT_MODE,       /* s-a schimbat modul / baza / unghiul / cuvantul */
    CALC_EVT_MEMORY,     /* operatie cu memoria M */
    CALC_EVT_HIST        /* navigare in istoric */
} calc_event_t;

typedef enum {
    CALC_OK = 0,
    CALC_ERR_SYNTAX,     /* expresie gresita */
    CALC_ERR_DIV0,       /* impartire la zero */
    CALC_ERR_DOMAIN,     /* ex. sqrt(-1), ln(0), tan(90 grade) */
    CALC_ERR_OVERFLOW    /* rezultat prea mare */
} calc_err_t;

/*
 * Coduri de tasta.
 * Tastele care se insereaza in expresie sunt chiar simbolul stocat:
 *   '0'-'9', 'A'-'F' (cifre hex in PRG), '.', '+', '-', '*', '/', '(', ')'
 *   '^' putere, '!' factorial, '%' procent (STD/SCI) sau MOD (PRG), 'E' exponent (EXP)
 *   functii (se insereaza impreuna cu '('):
 *     's' sin, 'c' cos, 't' tan, 'i' asin, 'j' acos, 'k' atan, 'l' ln, 'g' log, 'q' sqrt
 *   constante: 'p' pi, 'e' e, 'a' Ans, 'm' memoria M (tasta MR)
 *   PRG: '&' AND, '|' OR, 'x' XOR, '~' NOT, '{' <<, '}' >>
 * Tastele de comanda folosesc coduri de control (< 0x20), ca sa nu se
 * confunde cu cifrele hexazecimale.
 */
#define K_CLR       ((char)0x01)  /* AC: sterge expresia si rezultatul */
#define K_MODE      ((char)0x02)  /* STD -> SCI -> PRG -> STD */
#define K_SHIFT     ((char)0x03)  /* tratata de main/UI, nu de calc_logic */
#define K_DRG       ((char)0x04)  /* SCI: grade <-> radiani */
#define K_BASE      ((char)0x05)  /* PRG: DEC -> HEX -> BIN */
#define K_WORD      ((char)0x06)  /* PRG: 8 -> 16 -> 32 biti */
#define K_MPLUS     ((char)0x07)  /* M+ */
#define K_MMINUS    ((char)0x08)  /* M- */
#define K_MC        ((char)0x0B)  /* sterge memoria */
#define K_HIST      ((char)0x0C)  /* deschide / inchide istoricul */
#define K_HPREV     ((char)0x0E)  /* istoric: calculul anterior (mai vechi) */
#define K_HNEXT     ((char)0x0F)  /* istoric: calculul urmator (mai nou) */
#define K_SQR       ((char)0x10)  /* x^2: insereaza "^2" */
#define K_DEL       '<'           /* sterge ultimul simbol */
#define K_EQ        '='
#define K_ANS       'a'
#define K_MR        'm'

/* Starea care se pastreaza dupa reset (salvata de persist.c in SRAM-ul de backup) */
typedef struct {
    char     expr[CALC_MAX_EXPR_LEN + 1];
    uint8_t  mode;          /* calc_mode_t in care s-a facut calculul */
    uint8_t  base;          /* baza (pentru PRG) */
    uint8_t  reserved[7];   /* aliniere: value incepe la octetul 40 */
    double   value;
} calc_hist_entry_t;

typedef struct {
    uint8_t  mode;          /* calc_mode_t */
    uint8_t  angle_rad;     /* 0 = grade, 1 = radiani */
    uint8_t  base;          /* calc_base_t */
    uint8_t  word_bits;     /* 8, 16 sau 32 */
    uint8_t  hist_count;
    uint8_t  reserved[3];
    double   ans;           /* ultimul rezultat */
    double   mem;           /* memoria M */
    calc_hist_entry_t hist[CALC_HIST_LEN];   /* hist[0] = cel mai recent */
} calc_saved_t;

/* ---- utilizare ---- */
void         calc_init(void);                 /* reset complet (inclusiv memorie si istoric) */
calc_event_t calc_press_key(char key);
void         calc_append_answer(void);        /* = calc_press_key(K_ANS) */
int          calc_key_allowed(char key);      /* 1 daca tasta are sens in modul curent */

/* ---- afisare ---- */
const char  *calc_get_expr(void);             /* expresia in forma afisabila (sin(, pi, Ans...) */
const char  *calc_get_expr_raw(void);         /* expresia interna (cate un caracter pe simbol) */
const char  *calc_get_result(void);
const char  *calc_get_info(void);             /* linia a 3-a: HEX/BIN, mesaje, istoric */
const char  *calc_get_hexbin(void);           /* nume vechi pentru calc_get_info */
int          calc_has_error(void);
calc_err_t   calc_get_error(void);

calc_mode_t  calc_get_mode(void);
const char  *calc_mode_name(calc_mode_t m);
int          calc_angle_is_rad(void);
calc_base_t  calc_get_base(void);
int          calc_get_word_bits(void);
int          calc_mem_in_use(void);
double       calc_get_mem(void);
double       calc_get_ans(void);
int          calc_hist_active(void);          /* 1 = se afiseaza istoricul */
int          calc_hist_count(void);
int          calc_hist_pos(void);             /* 0 = cel mai recent */

/* ---- pastrare dupa reset ---- */
const calc_saved_t *calc_get_saved(void);
int          calc_restore(const calc_saved_t *s);   /* 1 = date valide, incarcate */
uint32_t     calc_change_count(void);         /* creste la fiecare modificare a starii salvate */

/* ---- expuse pentru teste ---- */
double       calc_evaluate(const char *expr, int *err);   /* err = calc_err_t */
int          calc_format_result(double val, char *out, size_t n); /* 0 = ok, 1 = nu e numar finit */

#endif
