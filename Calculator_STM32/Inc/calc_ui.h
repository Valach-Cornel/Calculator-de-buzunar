#ifndef CALC_UI_H
#define CALC_UI_H

/*
 * Desen + touch pentru calculator (STM32F429I-DISCO, BSP)
 *
 * Ecran 240x320:
 *   y = 0..79    zona de afisare: bara de stare (mod, DEG/RAD, baza, M, SHIFT),
 *                expresia, rezultatul, linia de informatii
 *   y = 80..319  grila de 5 x 6 butoane de 48 x 40 pixeli
 *
 * Fiecare mod (STD, SCI, PRG) are propriul set de butoane si un strat SHIFT.
 */

void ui_init(void);          /* deseneaza tot ecranul; apeleaza dupa BSP_LCD_Init/BSP_TS_Init */
void ui_update_display(void);/* redeseneaza zona de afisaj; redeseneaza si grila daca s-a schimbat modul */
char ui_poll_touch(void);    /* returneaza tasta nou apasata (cod K_... sau simbol), sau 0 */

void ui_flash_key(char key);          /* "apasa" scurt butonul de pe ecran (feedback pt. tastatura fizica) */
void ui_set_shift(int on);            /* comuta stratul SHIFT al grilei si indicatorul din bara de stare */
void ui_show_message(const char *msg);/* mesaj temporar pe linia de informatii (pana la urmatoarea actualizare) */

#endif
