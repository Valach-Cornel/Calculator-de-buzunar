#ifndef CALC_LOGIC_H
#define CALC_LOGIC_H

#include <stddef.h>

/* Logica calculatorului: NU depinde de HAL/BSP, poate fi testata pe PC. */

#define CALC_MAX_EXPR_LEN   20

typedef enum {
    CALC_EVT_NONE = 0,   /* nimic special */
    CALC_EVT_RESULT,     /* s-a calculat un rezultat valid */
    CALC_EVT_ERROR       /* eroare de sintaxa / div 0 / overflow */
} calc_event_t;

void         calc_init(void);
calc_event_t calc_press_key(char key);   /* '0'-'9' . + - * / ( ) = C < */
void         calc_append_answer(void);   /* lipeste ultimul rezultat in expresie */

const char  *calc_get_expr(void);
const char  *calc_get_result(void);
const char  *calc_get_hexbin(void);
int          calc_has_error(void);

/* Expuse pentru teste */
double       calc_evaluate(const char *expr, int *err);
int          calc_format_result(double val, char *out, size_t n); /* 0 = ok, 1 = overflow */

#endif
