#ifndef CALC_UI_H
#define CALC_UI_H

/* Desen + touch pentru calculator (STM32F429I-DISCO, BSP) */

void ui_init(void);          /* deseneaza tot ecranul; apeleaza dupa BSP_LCD_Init/BSP_TS_Init */
void ui_update_display(void);/* redeseneaza zona de afisaj (expresie, rezultat, hex/bin) */
char ui_poll_touch(void);    /* returneaza tasta nou apasata, sau 0 */

void ui_flash_key(char key);          /* "apasa" scurt butonul de pe ecran (feedback pt. tastatura fizica) */
void ui_set_shift(int on);            /* indicator SHIFT in coltul afisajului */
void ui_show_message(const char *msg);/* mesaj temporar pe linia HEX/BIN (pana la urmatoarea actualizare) */

#endif
