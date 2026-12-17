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

/*
 * Detectie "inclinare" (pentru rasfoirea istoricului).
 *
 * Giroscopul da viteza unghiulara; unghiul de inclinare se obtine prin
 * integrare: unghi += viteza * dt. Pentru ca deriva senzorului (cateva grade
 * pe secunda) sa nu se adune, se integreaza doar vitezele peste o zona moarta
 * (TILT_DEADBAND_DPS). Cand placa sta nemiscata langa pozitia de repaus,
 * unghiul se readuce la 0 (eroarea nu se aduna de la un gest la altul), iar
 * daca sta nemiscata TILT_REST_MS intr-o pozitie inclinata, aceea devine
 * noua pozitie de repaus.
 *
 * Un pas in istoric se face cand unghiul pe axa X sau Y depaseste
 * TILT_ANGLE_DEG. Urmatorul pas e posibil abia dupa ce placa revine sub
 * TILT_REARM_DEG, deci miscarea de intoarcere nu produce un pas in sens invers.
 * Gestul: inclini placa ~30 de grade si o readuci.
 */
#define TILT_DEADBAND_DPS   30.0f   /* sub aceasta viteza nu integram (zgomot, deriva) */
#define TILT_ANGLE_DEG      25.0f   /* unghiul care produce un pas */
#define TILT_REARM_DEG      10.0f   /* revenirea sub acest unghi permite pasul urmator */
#define TILT_RECENTER_MS    100u    /* nemiscat langa repaus -> unghiul revine la 0 */
#define TILT_REST_MS        1500u   /* nemiscat (si inclinat) atat timp -> pozitie noua de repaus */
#define TILT_MAX_DT_MS      100u    /* limita pentru dt (daca bucla a intarziat) */
/* sensul pasilor pe fiecare axa; se inverseaza cu -1 daca pe placa merge invers */
#define TILT_SIGN_X         (+1)
#define TILT_SIGN_Y         (+1)

typedef struct {
    float    angle[2];        /* unghi integrat pe X si Y [grade] */
    uint8_t  armed;           /* 1 = poate produce un pas */
    uint8_t  quiet;           /* 1 = placa nemiscata */
    uint32_t quiet_since;
    uint32_t last_ms;
    uint8_t  started;
} tilt_det_t;

void tilt_det_reset(tilt_det_t *d);
int  tilt_det_update(tilt_det_t *d, float gx_dps, float gy_dps, uint32_t now_ms); /* -1, 0, +1 */

typedef enum {
    MOTION_NONE = 0,
    MOTION_SHAKE,           /* scuturare */
    MOTION_TILT_PREV,       /* inclinare: calculul anterior din istoric */
    MOTION_TILT_NEXT        /* inclinare in sens opus: calculul urmator */
} motion_evt_t;

/* Interfata pentru placa */
int  shake_init(void);              /* 1 = giroscop gasit si initializat */
int  shake_poll(uint32_t now_ms);   /* apelata periodic; 1 = s-a detectat o scuturare */
uint8_t shake_sensor_id(void);     /* WHO_AM_I citit la init (0xD4 L3GD20, 0xD3 I3G4250D) */

/* O singura citire a giroscopului pentru ambele gesturi.
   tilt_mode = 0: se cauta scuturarea; tilt_mode = 1 (istoric deschis): se
   cauta doar inclinarea, ca rotirile de rasfoire sa nu fie luate drept scuturare. */
motion_evt_t motion_poll(uint32_t now_ms, int tilt_mode);

#endif
