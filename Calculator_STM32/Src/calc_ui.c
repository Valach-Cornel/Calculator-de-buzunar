#include "calc_ui.h"
#include "calc_logic.h"
#include "stm32f429i_discovery_lcd.h"
#include "stm32f429i_discovery_ts.h"
#include <string.h>
#include <stdio.h>

#define SCREEN_W          240
#define SCREEN_H          320
#define GRID_START_Y      80
#define BTN_ROWS          6
#define BTN_COLS          5
#define BTN_W             48
#define BTN_H             40

/* Pune 1 daca randul de sus se apasa cand atingi jos */
#define INVERT_TOUCH_Y 0
/* Cate citiri consecutive "neatins" sunt necesare ca sa consideri tasta eliberata */
#define RELEASE_DEBOUNCE  3
/* Cat timp ramane "apasat" butonul de pe ecran cand tasta vine de la tastatura fizica */
#define FLASH_MS          120

/* pozitiile textului in zona de afisare */
#define Y_STATUS          5
#define Y_EXPR            19
#define Y_RESULT          37
#define Y_INFO            61
#define EXPR_MAX_CHARS    20      /* Font16: 11 px/caracter */
#define INFO_MAX_CHARS    32      /* Font12: 7 px/caracter */

/* culori suplimentare (ARGB8888) */
#define COLOR_FUNC        0xFF6A1B9A   /* functii: violet */
#define COLOR_MEM         0xFF7A5C00   /* memorie si istoric: maro-auriu */
#define COLOR_SYS         0xFF00606A   /* MODE, SHIFT, DRG, BASE, WORD */
#define COLOR_DISABLED    0xFF1C1C1C
#define COLOR_DISABLED_TX 0xFF505050

typedef enum { ST_DIGIT = 0, ST_OP, ST_FUNC, ST_MEM, ST_CLR, ST_EQ, ST_SYS } btn_style_t;

typedef struct {
    char        key;
    const char *label;
    uint8_t     style;
} btn_t;

/* scurtaturi pentru tabele */
#define DG(k, l)  {k, l, ST_DIGIT}
#define OP(k, l)  {k, l, ST_OP}
#define FN(k, l)  {k, l, ST_FUNC}
#define MM(k, l)  {k, l, ST_MEM}
#define SY(k, l)  {k, l, ST_SYS}
#define AC        {K_CLR, "AC", ST_CLR}
#define DEL       {K_DEL, "DEL", ST_CLR}
#define EQ        {K_EQ, "=", ST_EQ}
#define SHIFTK    SY(K_SHIFT, "SHIFT")
#define DIGITS_789 DG('7', "7"), DG('8', "8"), DG('9', "9")
#define DIGITS_456 DG('4', "4"), DG('5', "5"), DG('6', "6")
#define DIGITS_123 DG('1', "1"), DG('2', "2"), DG('3', "3")

/* layout[mod][shift][rand][coloana] */
static const btn_t layout[CALC_MODE_COUNT][2][BTN_ROWS][BTN_COLS] = {
    [CALC_MODE_STD] = {
        {   /* STD: nu are nevoie de SHIFT pe ecran */
            { SY(K_MODE, "MODE"), FN(K_SQR, "x^2"), MM(K_HIST, "HIST"), FN(K_ANS, "Ans"), FN('q', "sqrt") },
            { AC,                 OP('(', "("),     OP(')', ")"),       DEL,              FN('%', "%")    },
            { DIGITS_789,                                               OP('/', "/"),     MM(K_MR, "MR")  },
            { DIGITS_456,                                               OP('*', "*"),     MM(K_MPLUS, "M+") },
            { DIGITS_123,                                               OP('-', "-"),     MM(K_MMINUS, "M-") },
            { DG('0', "0"),       DG('.', "."),     EQ,                 OP('+', "+"),     MM(K_MC, "MC")  },
        },
        {   /* SHIFT de la tastatura fizica in STD: aceleasi butoane */
            { SY(K_MODE, "MODE"), FN(K_SQR, "x^2"), MM(K_HIST, "HIST"), FN(K_ANS, "Ans"), FN('q', "sqrt") },
            { AC,                 OP('(', "("),     OP(')', ")"),       DEL,              FN('%', "%")    },
            { DIGITS_789,                                               OP('/', "/"),     MM(K_MR, "MR")  },
            { DIGITS_456,                                               OP('*', "*"),     MM(K_MPLUS, "M+") },
            { DIGITS_123,                                               OP('-', "-"),     MM(K_MMINUS, "M-") },
            { DG('0', "0"),       DG('.', "."),     EQ,                 OP('+', "+"),     MM(K_MC, "MC")  },
        },
    },
    [CALC_MODE_SCI] = {
        {
            { SY(K_MODE, "MODE"), SHIFTK,           FN('s', "sin"),     FN('c', "cos"),   FN('t', "tan")  },
            { AC,                 OP('(', "("),     OP(')', ")"),       DEL,              FN('^', "^")    },
            { DIGITS_789,                                               OP('/', "/"),     FN('q', "sqrt") },
            { DIGITS_456,                                               OP('*', "*"),     FN('l', "ln")   },
            { DIGITS_123,                                               OP('-', "-"),     FN('p', "pi")   },
            { DG('0', "0"),       DG('.', "."),     EQ,                 OP('+', "+"),     FN(K_ANS, "Ans") },
        },
        {   /* SCI + SHIFT */
            { SY(K_DRG, "DRG"),   SHIFTK,           FN('i', "asin"),    FN('j', "acos"),  FN('k', "atan") },
            { MM(K_MC, "MC"),     MM(K_MR, "MR"),   MM(K_MMINUS, "M-"), MM(K_MPLUS, "M+"), FN(K_SQR, "x^2") },
            { DIGITS_789,                                               FN('%', "%"),     FN('!', "x!")   },
            { DIGITS_456,                                               OP('*', "*"),     FN('g', "log")  },
            { DIGITS_123,                                               OP('-', "-"),     FN('e', "e")    },
            { DG('0', "0"),       FN('E', "EXP"),   EQ,                 OP('+', "+"),     MM(K_HIST, "HIST") },
        },
    },
    [CALC_MODE_PRG] = {
        {
            { SY(K_MODE, "MODE"), SHIFTK,           DG('A', "A"),       DG('B', "B"),     DG('C', "C")    },
            { AC,                 OP('(', "("),     OP(')', ")"),       DEL,              DG('D', "D")    },
            { DIGITS_789,                                               OP('/', "/"),     DG('E', "E")    },
            { DIGITS_456,                                               OP('*', "*"),     DG('F', "F")    },
            { DIGITS_123,                                               OP('-', "-"),     FN('&', "AND")  },
            { DG('0', "0"),       SY(K_BASE, "BASE"), EQ,               OP('+', "+"),     FN('|', "OR")   },
        },
        {   /* PRG + SHIFT */
            { SY(K_WORD, "WORD"), SHIFTK,           FN('x', "XOR"),     FN('~', "NOT"),   FN('%', "MOD")  },
            { MM(K_MC, "MC"),     MM(K_MR, "MR"),   MM(K_MMINUS, "M-"), MM(K_MPLUS, "M+"), FN('{', "<<")  },
            { DIGITS_789,                                               OP('/', "/"),     FN('}', ">>")   },
            { DIGITS_456,                                               OP('*', "*"),     FN(K_ANS, "Ans") },
            { DIGITS_123,                                               OP('-', "-"),     MM(K_HIST, "HIST") },
            { DG('0', "0"),       SY(K_BASE, "BASE"), EQ,               OP('+', "+"),     FN('|', "OR")   },
        },
    },
};

static uint8_t  shift_on = 0;
static int      flash_r = -1, flash_c = -1;
static uint32_t flash_until = 0;
static int      touch_r = -1, touch_c = -1;   /* butonul tinut apasat prin touch */
static int      drawn_sig = -1;                /* ce grila este desenata acum (mod/shift/baza) */

static const btn_t *btn_at(int r, int c)
{
    calc_mode_t m = calc_get_mode();
    if (m >= CALC_MODE_COUNT) m = CALC_MODE_STD;
    return &layout[m][shift_on ? 1 : 0][r][c];
}

static int btn_enabled(const btn_t *b)
{
    return b->key == K_SHIFT || calc_key_allowed(b->key);
}

static uint32_t style_color(uint8_t st)
{
    switch (st) {
        case ST_OP:   return LCD_COLOR_DARKBLUE;
        case ST_FUNC: return COLOR_FUNC;
        case ST_MEM:  return COLOR_MEM;
        case ST_CLR:  return LCD_COLOR_RED;
        case ST_EQ:   return LCD_COLOR_DARKGREEN;
        case ST_SYS:  return COLOR_SYS;
        default:      return LCD_COLOR_DARKGRAY;
    }
}

static void draw_button(int r, int c, int pressed)
{
    const btn_t *b = btn_at(r, c);
    uint16_t x = (uint16_t)(c * BTN_W);
    uint16_t y = (uint16_t)(GRID_START_Y + r * BTN_H);
    int enabled = btn_enabled(b);

    uint32_t bg = style_color(b->style);
    uint32_t fg = LCD_COLOR_WHITE;
    if (b->key == K_SHIFT && shift_on) { bg = LCD_COLOR_ORANGE; fg = LCD_COLOR_BLACK; }
    if (!enabled)                      { bg = COLOR_DISABLED;   fg = COLOR_DISABLED_TX; }
    if (pressed && enabled)            { bg = LCD_COLOR_WHITE;  fg = LCD_COLOR_BLACK; }

    BSP_LCD_SetTextColor(bg);
    BSP_LCD_FillRect(x + 2, y + 2, BTN_W - 4, BTN_H - 4);
    BSP_LCD_SetTextColor(enabled ? LCD_COLOR_LIGHTGRAY : LCD_COLOR_DARKGRAY);
    BSP_LCD_DrawRect(x + 2, y + 2, BTN_W - 4, BTN_H - 4);

    /* fontul cel mai mare in care incape eticheta */
    size_t len = strlen(b->label);
    sFONT *f = (len <= 1) ? &Font20 : (len <= 3 ? &Font16 : &Font12);

    BSP_LCD_SetFont(f);
    BSP_LCD_SetBackColor(bg);
    BSP_LCD_SetTextColor(fg);
    BSP_LCD_DisplayStringAt((uint16_t)(x + (BTN_W - (int)len * f->Width) / 2),
                            (uint16_t)(y + (BTN_H - f->Height) / 2),
                            (uint8_t *)b->label, LEFT_MODE);
}

static int grid_signature(void)
{
    return (int)calc_get_mode() | (shift_on << 2) | ((int)calc_get_base() << 3) | (calc_hist_active() << 5);
}

static void draw_grid(void)
{
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_FillRect(0, GRID_START_Y, SCREEN_W, SCREEN_H - GRID_START_Y);
    for (int r = 0; r < BTN_ROWS; r++)
        for (int c = 0; c < BTN_COLS; c++)
            draw_button(r, c, r == touch_r && c == touch_c);
    drawn_sig = grid_signature();
}

static void draw_status(void)
{
    char st[40];
    int n;
    calc_mode_t m = calc_get_mode();

    if (m == CALC_MODE_SCI)
        n = snprintf(st, sizeof(st), "SCI %s", calc_angle_is_rad() ? "RAD" : "DEG");
    else if (m == CALC_MODE_PRG) {
        static const char *const bn[] = {"DEC", "HEX", "BIN"};
        n = snprintf(st, sizeof(st), "PRG %s %db", bn[calc_get_base()], calc_get_word_bits());
    } else
        n = snprintf(st, sizeof(st), "STD");
    if (calc_mem_in_use() && n > 0 && n < (int)sizeof(st))
        snprintf(st + n, sizeof(st) - (size_t)n, "  M");

    BSP_LCD_SetFont(&Font12);
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_LIGHTGRAY);
    BSP_LCD_DisplayStringAt(8, Y_STATUS, (uint8_t *)st, LEFT_MODE);

    if (calc_hist_active()) {
        BSP_LCD_SetBackColor(COLOR_MEM);
        BSP_LCD_SetTextColor(LCD_COLOR_WHITE);
        BSP_LCD_DisplayStringAt(SCREEN_W - 8 - 5 * 7 - 8 - 4 * 7, Y_STATUS, (uint8_t *)"HIST", LEFT_MODE);
    }

    /* SHIFT: aprins = text negru pe portocaliu; stins = invizibil */
    BSP_LCD_SetBackColor(shift_on ? LCD_COLOR_ORANGE : LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_DisplayStringAt(SCREEN_W - 8 - 5 * 7, Y_STATUS, (uint8_t *)"SHIFT", LEFT_MODE);
}

void ui_update_display(void)
{
    if (grid_signature() != drawn_sig) draw_grid();

    /* resetare panou de afisare */
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_FillRect(0, 0, SCREEN_W, GRID_START_Y - 2);
    BSP_LCD_SetTextColor(calc_hist_active() ? COLOR_MEM : LCD_COLOR_GRAY);
    BSP_LCD_DrawRect(2, 2, SCREEN_W - 4, GRID_START_Y - 6);

    draw_status();

    /* expresia: daca e prea lunga, se vede sfarsitul ei */
    const char *expr = calc_get_expr();
    char shown[EXPR_MAX_CHARS + 1];
    size_t elen = strlen(expr);
    if (elen == 0) {
        snprintf(shown, sizeof(shown), "0");
    } else if (elen > EXPR_MAX_CHARS) {
        shown[0] = '<';
        memcpy(shown + 1, expr + elen - (EXPR_MAX_CHARS - 1), EXPR_MAX_CHARS - 1);
        shown[EXPR_MAX_CHARS] = '\0';
    } else {
        snprintf(shown, sizeof(shown), "%s", expr);
    }
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_CYAN);
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_DisplayStringAt(8, Y_EXPR, (uint8_t *)shown, LEFT_MODE);

    /* rezultatul, aliniat la dreapta; fontul se micsoreaza pentru numere lungi (ex. BIN pe 32 de biti) */
    const char *res = calc_get_result();
    int rlen = (int)strlen(res);
    sFONT *rf = (rlen <= 15) ? &Font20 : (rlen <= 20 ? &Font16 : &Font12);
    int res_x = SCREEN_W - 8 - rlen * rf->Width;
    if (res_x < 8) res_x = 8;
    BSP_LCD_SetTextColor(calc_has_error() ? LCD_COLOR_RED : LCD_COLOR_WHITE);
    BSP_LCD_SetFont(rf);
    BSP_LCD_DisplayStringAt((uint16_t)res_x, (uint16_t)(Y_RESULT + (20 - rf->Height) / 2), (uint8_t *)res, LEFT_MODE);

    /* linia de informatii */
    char info[INFO_MAX_CHARS + 1];
    snprintf(info, sizeof(info), "%s", calc_get_info());
    BSP_LCD_SetTextColor(calc_hist_active() ? LCD_COLOR_ORANGE : LCD_COLOR_YELLOW);
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_DisplayStringAt(8, Y_INFO, (uint8_t *)info, LEFT_MODE);
}

void ui_set_shift(int on)
{
    shift_on = on ? 1 : 0;
    ui_update_display();          /* redeseneaza grila (alt strat) si bara de stare */
}

void ui_show_message(const char *msg)
{
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_FillRect(4, Y_INFO - 1, SCREEN_W - 8, 14);
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_GREEN);
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_DisplayStringAt(8, Y_INFO, (uint8_t *)msg, LEFT_MODE);
}

static int find_button(char key, int *r, int *c)
{
    for (int i = 0; i < BTN_ROWS; i++)
        for (int j = 0; j < BTN_COLS; j++)
            if (btn_at(i, j)->key == key) { *r = i; *c = j; return 1; }
    return 0;
}

void ui_flash_key(char key)
{
    int r, c;
    if (!find_button(key, &r, &c)) return;

    /* daca alt buton era inca "aprins", il stingem inainte */
    if (flash_r >= 0 && (flash_r != r || flash_c != c) &&
        !(flash_r == touch_r && flash_c == touch_c))
        draw_button(flash_r, flash_c, 0);

    draw_button(r, c, 1);
    flash_r = r;
    flash_c = c;
    flash_until = HAL_GetTick() + FLASH_MS;
}

static void flash_tick(void)
{
    if (flash_r < 0) return;
    if ((int32_t)(HAL_GetTick() - flash_until) < 0) return;
    if (!(flash_r == touch_r && flash_c == touch_c))   /* nu stingem un buton tinut prin touch */
        draw_button(flash_r, flash_c, 0);
    flash_r = flash_c = -1;
}

void ui_init(void)
{
    BSP_LCD_Clear(LCD_COLOR_BLACK);
    drawn_sig = -1;
    ui_update_display();
}

char ui_poll_touch(void)
{
    static uint8_t active = 0;
    static uint8_t release_cnt = 0;

    flash_tick();

    TS_StateTypeDef ts;
    BSP_TS_GetState(&ts);

    if (ts.TouchDetected) {
        release_cnt = 0;
        if (!active) {
            uint16_t tx = ts.X;
            uint16_t ty = INVERT_TOUCH_Y ? (uint16_t)(SCREEN_H - ts.Y) : ts.Y;
            if (ty >= GRID_START_Y && ty < SCREEN_H && tx < SCREEN_W) {
                int c = tx / BTN_W;
                int r = (ty - GRID_START_Y) / BTN_H;
                if (r < BTN_ROWS && c < BTN_COLS) {
                    const btn_t *b = btn_at(r, c);
                    active = 1;                       /* asteptam eliberarea si pt. butoane inactive */
                    if (!btn_enabled(b)) return 0;
                    touch_r = r;
                    touch_c = c;
                    draw_button(r, c, 1);
                    return b->key;
                }
            }
        }
    } else if (active) {
        if (++release_cnt >= RELEASE_DEBOUNCE) {
            if (touch_r >= 0) {
                int r = touch_r, c = touch_c;
                touch_r = touch_c = -1;
                draw_button(r, c, 0);
            }
            active = 0;
            release_cnt = 0;
        }
    }
    return 0;
}
