#include "shake.h"
#include <math.h>

/* ---------- nucleul de detectie (fara HAL) ---------- */

void shake_det_reset(shake_det_t *d)
{
    d->peaks          = 0;
    d->last_sign      = 0;
    d->axis           = -1;
    d->last_peak_ms   = 0;
    d->cooldown_until = 0;
    d->in_cooldown    = 0;
}

static void shake_det_restart(shake_det_t *d)
{
    d->peaks     = 0;
    d->last_sign = 0;
    d->axis      = -1;
}

int shake_det_update(shake_det_t *d, float gx, float gy, float gz, uint32_t now_ms)
{
    const float g[3] = {gx, gy, gz};

    if (d->in_cooldown) {
        if ((int32_t)(now_ms - d->cooldown_until) < 0) return 0;
        d->in_cooldown = 0;
        shake_det_restart(d);
    }

    /* prea mult timp fara miscare -> o luam de la capat */
    if (d->peaks > 0 && (uint32_t)(now_ms - d->last_peak_ms) > SHAKE_MAX_GAP_MS)
        shake_det_restart(d);

    /* prima miscare alege axa dominanta; apoi urmarim doar acea axa */
    int axis = d->axis;
    if (axis < 0) {
        axis = 0;
        if (fabsf(g[1]) > fabsf(g[axis])) axis = 1;
        if (fabsf(g[2]) > fabsf(g[axis])) axis = 2;
    }

    float v = g[axis];
    if (fabsf(v) < SHAKE_THRESH_DPS) return 0;

    int8_t sign = (v > 0.0f) ? 1 : -1;
    d->last_peak_ms = now_ms;

    if (d->peaks == 0 || sign != d->last_sign) {
        d->peaks++;
        d->last_sign = sign;
        d->axis = (int8_t)axis;
    }

    if (d->peaks >= SHAKE_MIN_PEAKS) {
        shake_det_restart(d);
        d->in_cooldown    = 1;
        d->cooldown_until = now_ms + SHAKE_COOLDOWN_MS;
        return 1;
    }
    return 0;
}

/* ---------- detectia inclinarii (fara HAL) ---------- */

void tilt_det_reset(tilt_det_t *d)
{
    d->angle[0] = d->angle[1] = 0.0f;
    d->armed       = 1;
    d->quiet       = 0;
    d->quiet_since = 0;
    d->last_ms     = 0;
    d->started     = 0;
}

int tilt_det_update(tilt_det_t *d, float gx, float gy, uint32_t now_ms)
{
    const float g[2] = {gx, gy};

    if (!d->started) {               /* prima esantionare: doar memoram timpul */
        d->started = 1;
        d->last_ms = now_ms;
        return 0;
    }
    uint32_t dt = now_ms - d->last_ms;
    d->last_ms = now_ms;
    if (dt > TILT_MAX_DT_MS) dt = TILT_MAX_DT_MS;

    /* integrare cu zona moarta */
    int moving = 0;
    for (int k = 0; k < 2; k++) {
        if (fabsf(g[k]) > TILT_DEADBAND_DPS) {
            d->angle[k] += g[k] * (float)dt / 1000.0f;
            moving = 1;
        }
    }

    /* placa nemiscata: daca e aproape de repaus, eroarea ramasa din integrare se
       sterge imediat (altfel s-ar aduna de la un gest la altul); daca sta
       inclinata mult timp, pozitia curenta devine noua pozitie de repaus */
    if (!moving) {
        if (!d->quiet) { d->quiet = 1; d->quiet_since = now_ms; }
        uint32_t still = now_ms - d->quiet_since;
        int near_rest = fabsf(d->angle[0]) < TILT_REARM_DEG && fabsf(d->angle[1]) < TILT_REARM_DEG;
        if ((near_rest && still >= TILT_RECENTER_MS) || still >= TILT_REST_MS) {
            d->angle[0] = d->angle[1] = 0.0f;
            d->armed = 1;
        }
    } else {
        d->quiet = 0;
    }

    float ax = fabsf(d->angle[0]), ay = fabsf(d->angle[1]);
    int   k  = (ax >= ay) ? 0 : 1;
    float a  = d->angle[k];

    if (d->armed && fabsf(a) >= TILT_ANGLE_DEG) {
        d->armed = 0;
        int sign = (a > 0.0f) ? 1 : -1;
        return sign * (k == 0 ? TILT_SIGN_X : TILT_SIGN_Y);
    }
    if (!d->armed && ax < TILT_REARM_DEG && ay < TILT_REARM_DEG)
        d->armed = 1;
    return 0;
}

/* ---------- legatura cu placa ---------- */
#ifndef SHAKE_PC_TEST

/*
 * Senzorul se citeste direct prin functiile GYRO_IO_* din stm32f429i_discovery.c
 * (fisierul de baza al BSP-ului, folosit deja de LCD si touch). Astfel nu e nevoie
 * de stm32f429i_discovery_gyroscope.c si nici de Components/l3gd20.
 * Merge cu ambele variante de senzor: L3GD20 (placi vechi) si I3G4250D (rev. E).
 */
#include "stm32f4xx_hal.h"

void GYRO_IO_Init(void);
void GYRO_IO_Write(uint8_t *pBuffer, uint8_t WriteAddr, uint16_t NumByteToWrite);
void GYRO_IO_Read(uint8_t *pBuffer, uint8_t ReadAddr, uint16_t NumByteToRead);

#define GYRO_REG_WHO_AM_I   0x0F
#define GYRO_REG_CTRL1      0x20
#define GYRO_REG_CTRL4      0x23
#define GYRO_REG_OUT_X_L    0x28

#define GYRO_ID_L3GD20      0xD4
#define GYRO_ID_L3GD20H     0xD7
#define GYRO_ID_I3G4250D    0xD3

#define GYRO_CTRL1_VAL      0x0F   /* ODR 95 Hz, power on, axele X Y Z active */
#define GYRO_CTRL4_VAL      0x90   /* BDU = 1, domeniu +/-500 dps */
#define GYRO_DPS_PER_LSB    0.0175f /* 17,5 mdps/digit la +/-500 dps */

static shake_det_t det;
static tilt_det_t  tilt;
static int         last_tilt_mode = -1;
static uint8_t     gyro_ok = 0;
static uint8_t     gyro_id = 0;

int shake_init(void)
{
    shake_det_reset(&det);
    tilt_det_reset(&tilt);
    GYRO_IO_Init();

    GYRO_IO_Read(&gyro_id, GYRO_REG_WHO_AM_I, 1);
    if (gyro_id != GYRO_ID_L3GD20 && gyro_id != GYRO_ID_L3GD20H && gyro_id != GYRO_ID_I3G4250D) {
        gyro_ok = 0;
        return 0;
    }

    uint8_t v = GYRO_CTRL4_VAL;
    GYRO_IO_Write(&v, GYRO_REG_CTRL4, 1);
    v = GYRO_CTRL1_VAL;
    GYRO_IO_Write(&v, GYRO_REG_CTRL1, 1);

    gyro_ok = 1;
    return 1;
}

uint8_t shake_sensor_id(void) { return gyro_id; }

motion_evt_t motion_poll(uint32_t now_ms, int tilt_mode)
{
    if (!gyro_ok) return MOTION_NONE;

    uint8_t raw[6];
    GYRO_IO_Read(raw, GYRO_REG_OUT_X_L, 6);   /* X_L X_H Y_L Y_H Z_L Z_H */
    int16_t x = (int16_t)((raw[1] << 8) | raw[0]);
    int16_t y = (int16_t)((raw[3] << 8) | raw[2]);
    int16_t z = (int16_t)((raw[5] << 8) | raw[4]);
    float gx = x * GYRO_DPS_PER_LSB, gy = y * GYRO_DPS_PER_LSB, gz = z * GYRO_DPS_PER_LSB;

    /* la schimbarea modului pornim ambii detectori de la zero */
    if (tilt_mode != last_tilt_mode) {
        uint8_t in_cd = det.in_cooldown;
        uint32_t cd_until = det.cooldown_until;
        shake_det_reset(&det);
        det.in_cooldown = in_cd;              /* pastram pauza de dupa o scuturare */
        det.cooldown_until = cd_until;
        tilt_det_reset(&tilt);
        last_tilt_mode = tilt_mode;
    }

    if (tilt_mode) {
        int t = tilt_det_update(&tilt, gx, gy, now_ms);
        if (t > 0) return MOTION_TILT_PREV;
        if (t < 0) return MOTION_TILT_NEXT;
        return MOTION_NONE;
    }
    return shake_det_update(&det, gx, gy, gz, now_ms) ? MOTION_SHAKE : MOTION_NONE;
}

int shake_poll(uint32_t now_ms)
{
    return motion_poll(now_ms, 0) == MOTION_SHAKE;
}

#endif
