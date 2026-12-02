#ifndef SHAKE_H
#define SHAKE_H

#include <stdint.h>

/*
 * Detectie "shake" cu giroscopul de pe placa (L3GD20 / I3G4250D, pe SPI5).
 *
 * Giroscopul masoara viteza de ROTATIE, deci gestul recunoscut este o
 * scuturare din incheietura (rotiri rapide stanga-dreapta / inainte-inapoi).
 * O scuturare se considera valida cand viteza unghiulara depaseste
 * SHAKE_THRESH_DPS de cel putin SHAKE_MIN_PEAKS ori, cu sens alternant,
 * fara pauze mai mari de SHAKE_MAX_GAP_MS intre ele.
 */

#define SHAKE_THRESH_DPS    200.0f  /* prag viteza unghiulara [grade/s] */
#define SHAKE_MIN_PEAKS     4       /* schimbari de sens necesare (stanga-dreapta-stanga-dreapta) */
#define SHAKE_MAX_GAP_MS    400u    /* pauza maxima intre doua miscari */
#define SHAKE_COOLDOWN_MS   1500u   /* dupa o detectie, ignoram miscarea un timp */

typedef struct {
    uint8_t  peaks;
    int8_t   last_sign;
    int8_t   axis;            /* axa urmarita (0=X, 1=Y, 2=Z), -1 = inca nealeasa */
    uint32_t last_peak_ms;
    uint32_t cooldown_until;
    uint8_t  in_cooldown;
} shake_det_t;

/* Nucleul de detectie: nu depinde de HAL, se poate testa pe PC */
void shake_det_reset(shake_det_t *d);
int  shake_det_update(shake_det_t *d, float gx_dps, float gy_dps, float gz_dps, uint32_t now_ms);

/* Interfata pentru placa */
int  shake_init(void);              /* 1 = giroscop gasit si initializat */
int  shake_poll(uint32_t now_ms);   /* apelata periodic; 1 = s-a detectat o scuturare */
uint8_t shake_sensor_id(void);     /* WHO_AM_I citit la init (0xD4 L3GD20, 0xD3 I3G4250D) */

#endif
