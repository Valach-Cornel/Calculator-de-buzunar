#ifndef KEYPAD_H
#define KEYPAD_H

/*
 * Tastatura matriciala 4x4 (tip membrana)
 *
 * Layout fizic:            Functie normala:          Cu SHIFT ('*' apasat inainte):
 *   1  2  3  A               1  2  3  +                (  )  <  Ans
 *   4  5  6  B               4  5  6  -                4  5  6  -
 *   7  8  9  C               7  8  9  *                7  8  9  *
 *   *  0  #  D             SHIFT 0  =  /             SHIFT .  C  /
 *
 *  - SHIFT e "one-shot": se aplica doar urmatoarei taste, apoi se stinge.
 *    A doua apasare pe '*' anuleaza SHIFT-ul.
 *  - '<' = sterge ultimul caracter, 'C' = sterge tot, Ans = ultimul rezultat.
 *
 * Conexiuni (randuri = iesiri open-drain, coloane = intrari cu pull-up).
 * Pinii de mai jos sunt liberi pe STM32F429I-DISCO (nu sunt folositi de
 * LCD, SDRAM, touch, giroscop sau USB). Se pot schimba aici fara alte modificari.
 */

#include "stm32f4xx_hal.h"

#define KP_ROW1_PORT  GPIOE
#define KP_ROW1_PIN   GPIO_PIN_2
#define KP_ROW2_PORT  GPIOE
#define KP_ROW2_PIN   GPIO_PIN_3
#define KP_ROW3_PORT  GPIOE
#define KP_ROW3_PIN   GPIO_PIN_4
#define KP_ROW4_PORT  GPIOE
#define KP_ROW4_PIN   GPIO_PIN_5

#define KP_COL1_PORT  GPIOG
#define KP_COL1_PIN   GPIO_PIN_2
#define KP_COL2_PORT  GPIOG
#define KP_COL2_PIN   GPIO_PIN_3
#define KP_COL3_PORT  GPIOD
#define KP_COL3_PIN   GPIO_PIN_4
#define KP_COL4_PORT  GPIOD
#define KP_COL4_PIN   GPIO_PIN_5

/* Cate scanari consecutive identice sunt necesare (scanare la ~25 ms) */
#define KP_DEBOUNCE_SCANS  2

/* Cod special intors pentru "Ans" (nu e o tasta a calc_logic) */
#define KEY_ANS  'a'

void keypad_init(void);
char keypad_poll(void);          /* apelata periodic; intoarce tasta nou apasata, sau 0 */
int  keypad_shift_active(void);  /* 1 daca SHIFT e armat (pentru indicatorul de pe ecran) */
void keypad_clear_shift(void);

#endif
