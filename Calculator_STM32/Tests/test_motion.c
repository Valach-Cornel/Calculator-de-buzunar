/*
 * Teste pe PC pentru detectia gesturilor (shake.c, partea fara HAL).
 * Semnalele giroscopului sunt simulate la 40 Hz (o citire la 25 ms, ca in bucla principala).
 *
 *   gcc -std=gnu11 -DSHAKE_PC_TEST -I../Inc test_motion.c ../Src/shake.c -lm -o test_motion && ./test_motion
 */
#include <stdio.h>
#include <math.h>
#include "shake.h"

#define DT 25u

static int n_ok = 0, n_fail = 0;
#define CHECK(cond, ...) do { if (cond) n_ok++; else { n_fail++; printf("  ESEC: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t t_ms;
static int ev_prev, ev_next;

/* zgomot determinist de +/- amp grade/s plus o deriva constanta */
static float noise(float amp)
{
    static uint32_t s = 12345;
    s = s * 1103515245u + 12345u;
    return ((float)((s >> 16) & 0x7FFF) / 32767.0f * 2.0f - 1.0f) * amp;
}

static void feed_tilt(tilt_det_t *d, float gx, float gy, uint32_t dur_ms)
{
    for (uint32_t k = 0; k < dur_ms; k += DT) {
        int e = tilt_det_update(d, gx + noise(4.0f) + 6.0f, gy + noise(4.0f) - 5.0f, t_ms);
        if (e > 0) ev_prev++;
        if (e < 0) ev_next++;
        t_ms += DT;
    }
}

/* o rotatie de 'deg' grade in 'ms' milisecunde (profil sinusoidal, ca o miscare reala de mana) */
static void rotate(tilt_det_t *d, int axis, float deg, uint32_t ms)
{
    for (uint32_t k = 0; k < ms; k += DT) {
        float w = deg * (float)M_PI / 2.0f / (ms / 1000.0f) * sinf((float)M_PI * (k + DT / 2.0f) / ms);
        feed_tilt(d, axis == 0 ? w : 0.0f, axis == 1 ? w : 0.0f, DT);
    }
}

static void reset_counts(void) { ev_prev = ev_next = 0; }

static void test_tilt(void)
{
    tilt_det_t d;
    printf("[TILT] inclinare\n");
    t_ms = 1000;
    tilt_det_reset(&d);

    reset_counts();
    feed_tilt(&d, 0, 0, 10000);                 /* 10 s nemiscat, cu deriva de ~6 grade/s */
    CHECK(ev_prev == 0 && ev_next == 0, "repaus: %d/%d pasi", ev_prev, ev_next);

    reset_counts();
    rotate(&d, 0, 35, 400);                     /* inclinare inainte 35 grade */
    feed_tilt(&d, 0, 0, 200);
    rotate(&d, 0, -35, 400);                    /* si inapoi */
    feed_tilt(&d, 0, 0, 500);
    CHECK(ev_prev == 1 && ev_next == 0, "inclinare + revenire pe X: %d inainte, %d inapoi (asteptat 1/0)", ev_prev, ev_next);

    reset_counts();
    rotate(&d, 0, -35, 400);
    feed_tilt(&d, 0, 0, 200);
    rotate(&d, 0, 35, 400);
    feed_tilt(&d, 0, 0, 500);
    CHECK(ev_prev == 0 && ev_next == 1, "inclinare in sens opus: %d/%d (asteptat 0/1)", ev_prev, ev_next);

    reset_counts();
    for (int i = 0; i < 3; i++) {               /* trei pasi la rand */
        rotate(&d, 1, 30, 350);
        feed_tilt(&d, 0, 0, 150);
        rotate(&d, 1, -30, 350);
        feed_tilt(&d, 0, 0, 300);
    }
    CHECK(ev_prev == 3 && ev_next == 0, "trei inclinari pe Y: %d/%d (asteptat 3/0)", ev_prev, ev_next);

    reset_counts();
    for (int i = 0; i < 10; i++) {              /* zece pasi, alternand axele si vitezele */
        int ax = i % 2;
        uint32_t ms = 250 + 50 * (i % 4);
        rotate(&d, ax, 32, ms);
        feed_tilt(&d, 0, 0, 120);
        rotate(&d, ax, -32, ms);
        feed_tilt(&d, 0, 0, 200);
    }
    CHECK(ev_prev == 10 && ev_next == 0, "zece inclinari la rand: %d/%d (asteptat 10/0)", ev_prev, ev_next);

    reset_counts();
    rotate(&d, 0, 15, 400);                     /* miscare mica: sub prag */
    feed_tilt(&d, 0, 0, 300);
    rotate(&d, 0, -15, 400);
    feed_tilt(&d, 0, 0, 2000);
    CHECK(ev_prev == 0 && ev_next == 0, "miscare mica (15 grade): %d/%d pasi", ev_prev, ev_next);

    reset_counts();
    feed_tilt(&d, 20.0f, 0, 5000);             /* rotire foarte lenta, sub zona moarta */
    CHECK(ev_prev == 0 && ev_next == 0, "rotire lenta (20 grade/s): %d/%d pasi", ev_prev, ev_next);

    reset_counts();
    rotate(&d, 0, 35, 400);                     /* inclinare tinuta, apoi revenire dupa 3 s */
    feed_tilt(&d, 0, 0, 3000);
    rotate(&d, 0, -35, 400);
    feed_tilt(&d, 0, 0, 500);
    CHECK(ev_prev == 1, "inclinare tinuta: %d inainte (asteptat 1)", ev_prev);
    printf("  (inclinare tinuta 3 s, apoi revenire: %d pas(i) inapoi - placa se considera\n"
           "   in noua pozitie de repaus dupa %u ms, de aceea revenirea conteaza ca pas)\n", ev_next, TILT_REST_MS);
}

static void test_shake_unchanged(void)
{
    shake_det_t d;
    printf("[SHAKE] scuturare (detectorul initial)\n");
    shake_det_reset(&d);
    t_ms = 100000;
    int det = 0;
    for (int k = 0; k < 60; k++) {             /* 1,5 s de scuturare la 4 Hz, 350 grade/s */
        float w = 350.0f * sinf(2.0f * (float)M_PI * 4.0f * (k * DT) / 1000.0f);
        det += shake_det_update(&d, 0, 0, w, t_ms);
        t_ms += DT;
    }
    CHECK(det == 1, "scuturare -> %d detectii (asteptat 1)", det);

    shake_det_reset(&d);
    det = 0;
    tilt_det_t tilt;
    tilt_det_reset(&tilt);
    for (int i = 0; i < 3; i++) {               /* inclinarile pentru istoric nu sunt scuturari */
        for (uint32_t k = 0; k < 400; k += DT) {
            float w = 35.0f * (float)M_PI / 2.0f / 0.4f * sinf((float)M_PI * (k + DT / 2.0f) / 400.0f);
            det += shake_det_update(&d, w, 0, 0, t_ms); t_ms += DT;
        }
        for (uint32_t k = 0; k < 400; k += DT) {
            float w = -35.0f * (float)M_PI / 2.0f / 0.4f * sinf((float)M_PI * (k + DT / 2.0f) / 400.0f);
            det += shake_det_update(&d, w, 0, 0, t_ms); t_ms += DT;
        }
    }
    CHECK(det == 0, "trei inclinari obisnuite -> %d scuturari (asteptat 0)", det);
}

int main(void)
{
    test_tilt();
    test_shake_unchanged();
    printf("\nRezultat: %d teste trecute, %d esuate\n", n_ok, n_fail);
    return n_fail ? 1 : 0;
}
