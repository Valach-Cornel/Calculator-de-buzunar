#include "keypad.h"

#define KP_ROWS   4
#define KP_COLS   4
#define KP_MULTI  ((char)0xFF)   /* mai multe taste apasate simultan */

typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} kp_pin_t;

static const kp_pin_t kp_rows[KP_ROWS] = {
    {KP_ROW1_PORT, KP_ROW1_PIN}, {KP_ROW2_PORT, KP_ROW2_PIN},
    {KP_ROW3_PORT, KP_ROW3_PIN}, {KP_ROW4_PORT, KP_ROW4_PIN}
};

static const kp_pin_t kp_cols[KP_COLS] = {
    {KP_COL1_PORT, KP_COL1_PIN}, {KP_COL2_PORT, KP_COL2_PIN},
    {KP_COL3_PORT, KP_COL3_PIN}, {KP_COL4_PORT, KP_COL4_PIN}
};

static const char kp_layout[KP_ROWS][KP_COLS] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

static char    kp_stable    = 0;  /* tasta (fizica) considerata apasata acum */
static char    kp_candidate = 0;
static uint8_t kp_count     = 0;
static uint8_t kp_shift     = 0;

static void kp_settle_delay(void)
{
    /* cateva microsecunde ca linia de coloana sa urce/coboare prin pull-up */
    for (volatile int i = 0; i < 200; i++) { __NOP(); }
}

static void kp_enable_clock(GPIO_TypeDef *port)
{
    if      (port == GPIOA) __HAL_RCC_GPIOA_CLK_ENABLE();
    else if (port == GPIOB) __HAL_RCC_GPIOB_CLK_ENABLE();
    else if (port == GPIOC) __HAL_RCC_GPIOC_CLK_ENABLE();
    else if (port == GPIOD) __HAL_RCC_GPIOD_CLK_ENABLE();
    else if (port == GPIOE) __HAL_RCC_GPIOE_CLK_ENABLE();
    else if (port == GPIOF) __HAL_RCC_GPIOF_CLK_ENABLE();
    else if (port == GPIOG) __HAL_RCC_GPIOG_CLK_ENABLE();
}

void keypad_init(void)
{
    GPIO_InitTypeDef g = {0};

    /* Randuri: open-drain, inactive = 1 (flotant). Open-drain evita
       scurtcircuitul intre doua randuri daca se apasa 2 taste pe aceeasi coloana. */
    for (int r = 0; r < KP_ROWS; r++) {
        kp_enable_clock(kp_rows[r].port);
        HAL_GPIO_WritePin(kp_rows[r].port, kp_rows[r].pin, GPIO_PIN_SET);
        g.Pin   = kp_rows[r].pin;
        g.Mode  = GPIO_MODE_OUTPUT_OD;
        g.Pull  = GPIO_NOPULL;
        g.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(kp_rows[r].port, &g);
    }

    /* Coloane: intrari cu pull-up intern; 0 logic = tasta apasata */
    for (int c = 0; c < KP_COLS; c++) {
        kp_enable_clock(kp_cols[c].port);
        g.Pin   = kp_cols[c].pin;
        g.Mode  = GPIO_MODE_INPUT;
        g.Pull  = GPIO_PULLUP;
        g.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(kp_cols[c].port, &g);
    }

    kp_stable = kp_candidate = 0;
    kp_count = 0;
    kp_shift = 0;
}

/* Intoarce tasta fizica apasata, 0 daca nimic, KP_MULTI daca sunt mai multe */
static char kp_scan(void)
{
    char found = 0;
    int  n = 0;

    for (int r = 0; r < KP_ROWS; r++) {
        HAL_GPIO_WritePin(kp_rows[r].port, kp_rows[r].pin, GPIO_PIN_RESET);
        kp_settle_delay();
        for (int c = 0; c < KP_COLS; c++) {
            if (HAL_GPIO_ReadPin(kp_cols[c].port, kp_cols[c].pin) == GPIO_PIN_RESET) {
                found = kp_layout[r][c];
                n++;
            }
        }
        HAL_GPIO_WritePin(kp_rows[r].port, kp_rows[r].pin, GPIO_PIN_SET);
    }
    if (n > 1) return KP_MULTI;
    return found;
}

/* Tasta fizica -> tasta calculatorului (0 = nimic de trimis) */
static char kp_translate(char raw)
{
    if (raw == '*') {                 /* SHIFT: comuta */
        kp_shift = !kp_shift;
        return 0;
    }

    if (kp_shift) {
        int prg = (calc_get_mode() == CALC_MODE_PRG);
        kp_shift = 0;
        switch (raw) {
            case '1': return '(';
            case '2': return ')';
            case '3': return K_DEL;
            case 'A': return K_ANS;
            case '4': return K_MODE;
            case '5': return K_MR;
            case '6': return K_MPLUS;
            case 'B': return K_MMINUS;
            case '7': return K_HIST;
            case '8': return prg ? K_WORD : '^';
            case '9': return prg ? '%'    : 'q';     /* MOD / radical */
            case 'C': return K_MC;
            case '0': return '.';
            case '#': return K_CLR;
            case 'D': return prg ? K_BASE : K_DRG;
            default:  break;
        }
    }

    switch (raw) {
        case 'A': return '+';
        case 'B': return '-';
        case 'C': return '*';
        case 'D': return '/';
        case '#': return K_EQ;
        default:  return raw;         /* cifrele */
    }
}

char keypad_poll(void)
{
    char raw = kp_scan();
    if (raw == KP_MULTI) return 0;    /* ignoram combinatiile, pastram starea */

    if (raw == kp_candidate) {
        if (kp_count < 255) kp_count++;
    } else {
        kp_candidate = raw;
        kp_count = 1;
    }

    if (kp_count >= KP_DEBOUNCE_SCANS && kp_candidate != kp_stable) {
        kp_stable = kp_candidate;
        if (kp_stable) return kp_translate(kp_stable);   /* front de apasare */
    }
    return 0;
}

int  keypad_shift_active(void) { return kp_shift; }
void keypad_clear_shift(void)  { kp_shift = 0; }
void keypad_set_shift(int on)  { kp_shift = on ? 1 : 0; }
