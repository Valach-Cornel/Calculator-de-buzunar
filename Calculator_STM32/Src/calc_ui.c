#include "calc_ui.h"
#include "calc_logic.h"
#include "stm32f429i_discovery_lcd.h"
#include "stm32f429i_discovery_ts.h"

#define SCREEN_W          240
#define SCREEN_H          320
#define GRID_START_Y      80
#define BTN_ROWS          5
#define BTN_COLS          4
#define BTN_W             60
#define BTN_H             48

/* Pune 1 daca randul de sus se apasa cand atingi jos */
#define INVERT_TOUCH_Y    0
/* Cate citiri consecutive "neatins" sunt necesare ca sa consideri tasta eliberata */
#define RELEASE_DEBOUNCE  3
/* Cat timp ramane "apasat" butonul de pe ecran cand tasta vine de la tastatura fizica */
#define FLASH_MS          120

static uint8_t  shift_on = 0;
static int      flash_r = -1, flash_c = -1;
static uint32_t flash_until = 0;
static int      touch_r = -1, touch_c = -1;   /* butonul tinut apasat prin touch */

static const char btn_keys[BTN_ROWS][BTN_COLS] = {
    {'C', '(', ')', '<'},
    {'7', '8', '9', '/'},
    {'4', '5', '6', '*'},
    {'1', '2', '3', '-'},
    {'0', '.', '=', '+'}
};

static void draw_button(int r, int c, int pressed)
{
    uint16_t x = (uint16_t)(c * BTN_W);
    uint16_t y = (uint16_t)(GRID_START_Y + r * BTN_H);
    char ch = btn_keys[r][c];

    uint32_t bg = LCD_COLOR_DARKGRAY;
    if (ch == 'C' || ch == '<')                       bg = LCD_COLOR_RED;
    else if (ch == '=')                               bg = LCD_COLOR_DARKGREEN;
    else if (ch == '+' || ch == '-' || ch == '*' ||
             ch == '/' || ch == '(' || ch == ')')     bg = LCD_COLOR_DARKBLUE;
    if (pressed) bg = LCD_COLOR_WHITE;

    BSP_LCD_SetTextColor(bg);
    BSP_LCD_FillRect(x + 2, y + 2, BTN_W - 4, BTN_H - 4);
    BSP_LCD_SetTextColor(LCD_COLOR_LIGHTGRAY);
    BSP_LCD_DrawRect(x + 2, y + 2, BTN_W - 4, BTN_H - 4);

    BSP_LCD_SetBackColor(bg);
    BSP_LCD_SetTextColor(pressed ? LCD_COLOR_BLACK : LCD_COLOR_WHITE);
    BSP_LCD_SetFont(&Font20);
    BSP_LCD_DisplayChar(x + (BTN_W - 14) / 2, y + (BTN_H - 20) / 2, (uint8_t)ch);
}

void ui_update_display(void)
{
    const char *expr = calc_get_expr();

    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_FillRect(0, 0, SCREEN_W, GRID_START_Y - 2);

    BSP_LCD_SetTextColor(LCD_COLOR_GRAY);
    BSP_LCD_DrawRect(2, 2, SCREEN_W - 4, GRID_START_Y - 6);

    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);

    BSP_LCD_SetTextColor(LCD_COLOR_CYAN);
    BSP_LCD_SetFont(&Font16);
    BSP_LCD_DisplayStringAt(8, 8, (uint8_t *)(expr[0] ? expr : "0"), LEFT_MODE);

    BSP_LCD_SetTextColor(calc_has_error() ? LCD_COLOR_RED : LCD_COLOR_WHITE);
    BSP_LCD_SetFont(&Font20);
    BSP_LCD_DisplayStringAt(8, 30, (uint8_t *)calc_get_result(), RIGHT_MODE);

    BSP_LCD_SetTextColor(LCD_COLOR_YELLOW);
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_DisplayStringAt(8, 58, (uint8_t *)calc_get_hexbin(), LEFT_MODE);

    ui_set_shift(shift_on);
}

void ui_set_shift(int on)
{
    shift_on = on ? 1 : 0;
    BSP_LCD_SetFont(&Font12);
    /* aprins: text negru pe portocaliu; stins: negru pe negru (invizibil) */
    BSP_LCD_SetBackColor(shift_on ? LCD_COLOR_ORANGE : LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_DisplayStringAt(SCREEN_W - 8 - 5 * 7, 58, (uint8_t *)"SHIFT", LEFT_MODE);
}

void ui_show_message(const char *msg)
{
    BSP_LCD_SetTextColor(LCD_COLOR_BLACK);
    BSP_LCD_FillRect(4, 57, SCREEN_W - 8 - 5 * 7 - 6, 14);
    BSP_LCD_SetBackColor(LCD_COLOR_BLACK);
    BSP_LCD_SetTextColor(LCD_COLOR_GREEN);
    BSP_LCD_SetFont(&Font12);
    BSP_LCD_DisplayStringAt(8, 58, (uint8_t *)msg, LEFT_MODE);
}

static int find_button(char key, int *r, int *c)
{
    for (int i = 0; i < BTN_ROWS; i++)
        for (int j = 0; j < BTN_COLS; j++)
            if (btn_keys[i][j] == key) { *r = i; *c = j; return 1; }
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
    ui_update_display();
    for (int r = 0; r < BTN_ROWS; r++)
        for (int c = 0; c < BTN_COLS; c++)
            draw_button(r, c, 0);
}

char ui_poll_touch(void)
{
    static uint8_t active = 0;
    static uint8_t release_cnt = 0;
    static int last_r = -1, last_c = -1;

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
                    active = 1;
                    last_r = r;
                    last_c = c;
                    touch_r = r;
                    touch_c = c;
                    draw_button(r, c, 1);
                    return btn_keys[r][c];
                }
            }
        }
    } else if (active) {
        if (++release_cnt >= RELEASE_DEBOUNCE) {
            draw_button(last_r, last_c, 0);
            touch_r = touch_c = -1;
            active = 0;
            release_cnt = 0;
        }
    }
    return 0;
}
