#include "splash.h"
#include "usv_logo.h"
#include "stm32f429i_discovery_lcd.h"
#include <string.h>

/* ---- textele afisate (fonturile BSP nu au diacritice) ---- */
#define TXT_UNIV     "Universitatea Stefan cel Mare"
#define TXT_FAC      "Suceava  -  FIESC"
#define TXT_LABEL    "ECHIPA"
#define TXT_TEAM     "MASTER SLAVE"
#define TXT_MEMBER1  "Valach Dumitru Cornel"
#define TXT_MEMBER2  "Calancea Daniel"
#define TXT_GROUP    "Grupa 3133A"

/* ---- culori (ARGB8888), dupa antetul oficial USV ---- */
#define COL_BG       0xFF183883u   /* albastru USV */
#define COL_ACCENT   0xFF6FB3E8u   /* albastru deschis (banda din antet) */
#define COL_TEXT     0xFFFFFFFFu
#define COL_SOFT     0xFFC9D6EEu   /* alb-albastrui pentru textele secundare */

#define SCREEN_W     240
#define SCREEN_H     320

/* Emblema: masca alfa amestecata intre fundal si alb */
static void draw_logo(uint16_t x0, uint16_t y0)
{
    const uint32_t br = (COL_BG >> 16) & 0xFF, bgc = (COL_BG >> 8) & 0xFF, bb = COL_BG & 0xFF;

    for (uint16_t y = 0; y < USV_LOGO_H; y++) {
        for (uint16_t x = 0; x < USV_LOGO_W; x++) {
            uint32_t a = usv_logo_alpha[y * USV_LOGO_W + x];
            if (a == 0) continue;                       /* fundalul e deja desenat */
            uint32_t r = br  + ((255 - br)  * a) / 255;
            uint32_t g = bgc + ((255 - bgc) * a) / 255;
            uint32_t b = bb  + ((255 - bb)  * a) / 255;
            BSP_LCD_DrawPixel(x0 + x, y0 + y, 0xFF000000u | (r << 16) | (g << 8) | b);
        }
    }
}

static void text_center(uint16_t y, const char *s, sFONT *font, uint32_t color)
{
    BSP_LCD_SetFont(font);
    BSP_LCD_SetBackColor(COL_BG);
    BSP_LCD_SetTextColor(color);
    /* centrare exacta dupa latimea fontului (CENTER_MODE din BSP rotunjeste la caractere) */
    int w = (int)strlen(s) * font->Width;
    uint16_t x = (w < SCREEN_W) ? (uint16_t)((SCREEN_W - w) / 2) : 0;
    BSP_LCD_DisplayStringAt(x, y, (uint8_t *)s, LEFT_MODE);
}

void splash_show(void)
{
    BSP_LCD_Clear(COL_BG);

    /* benzile de sus si de jos, ca in antetul USV */
    BSP_LCD_SetTextColor(COL_ACCENT);
    BSP_LCD_FillRect(0, 0, SCREEN_W, 5);
    BSP_LCD_FillRect(0, SCREEN_H - 5, SCREEN_W, 5);

    draw_logo((SCREEN_W - USV_LOGO_W) / 2, 14);

    text_center(120, TXT_UNIV, &Font12, COL_SOFT);
    text_center(134, TXT_FAC,  &Font12, COL_SOFT);

    BSP_LCD_SetTextColor(COL_ACCENT);
    BSP_LCD_DrawHLine(30, 155, SCREEN_W - 60);

    text_center(165, TXT_LABEL,   &Font12, COL_ACCENT);
    text_center(180, TXT_TEAM,    &Font24, COL_TEXT);
    text_center(215, TXT_MEMBER1, &Font16, COL_TEXT);
    text_center(235, TXT_MEMBER2, &Font16, COL_TEXT);
    text_center(260, TXT_GROUP,   &Font16, COL_ACCENT);

    /* bara de progres pentru cele SPLASH_MS milisecunde */
    const uint16_t bx = 40, by = 292, bw = SCREEN_W - 80, bh = 6;
    BSP_LCD_SetTextColor(COL_SOFT);
    BSP_LCD_DrawRect(bx - 2, by - 2, bw + 3, bh + 3);

    uint32_t t0 = HAL_GetTick();
    uint16_t drawn = 0;
    for (;;) {
        uint32_t el = HAL_GetTick() - t0;
        if (el > SPLASH_MS) el = SPLASH_MS;
        uint16_t w = (uint16_t)((uint32_t)bw * el / SPLASH_MS);
        if (w > drawn) {
            BSP_LCD_SetTextColor(COL_ACCENT);
            BSP_LCD_FillRect(bx + drawn, by, w - drawn, bh);
            drawn = w;
        }
        if (el >= SPLASH_MS) break;
        HAL_Delay(20);
    }

    /* revenim la setarile folosite de restul aplicatiei */
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
}
