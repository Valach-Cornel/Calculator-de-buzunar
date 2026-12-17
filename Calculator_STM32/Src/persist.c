#include "persist.h"
#include "calc_logic.h"
#include "stm32f4xx_hal.h"
#include <string.h>

#define PERSIST_MAGIC   0x43414C43u      /* "CALC" */
#define PERSIST_VERSION 2u

typedef struct {
    uint32_t     magic;
    uint32_t     version;
    uint32_t     size;                   /* sizeof(calc_saved_t), detecteaza o structura schimbata */
    uint32_t     crc;
    calc_saved_t data;
} persist_block_t;

/* dimensiunea trebuie sa fie multiplu de 4: CRC-ul se calculeaza pe cuvinte */
typedef char persist_size_check[(sizeof(calc_saved_t) % 4 == 0) ? 1 : -1];
typedef char persist_fits_check[(sizeof(persist_block_t) <= 4096) ? 1 : -1];

#define BLK ((volatile persist_block_t *)BKPSRAM_BASE)

static uint8_t persist_ok = 0;

/* CRC-32 calculat de unitatea hardware CRC */
static uint32_t crc_hw(const volatile uint32_t *p, uint32_t words)
{
    CRC->CR = CRC_CR_RESET;
    for (uint32_t i = 0; i < words; i++) CRC->DR = p[i];
    return CRC->DR;
}

int persist_init(void)
{
    /* accesul la domeniul de backup: ceasul PWR, bitul DBP, ceasul BKPSRAM */
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    __HAL_RCC_BKPSRAM_CLK_ENABLE();
    __HAL_RCC_CRC_CLK_ENABLE();
    /* regulatorul de backup tine BKPSRAM alimentat si in Standby / pe VBAT */
    (void)HAL_PWREx_EnableBkUpReg();
    persist_ok = 1;

    if (BLK->magic != PERSIST_MAGIC || BLK->version != PERSIST_VERSION ||
        BLK->size != sizeof(calc_saved_t))
        return 0;

    const volatile uint32_t *src = (const volatile uint32_t *)&BLK->data;
    if (crc_hw(src, sizeof(calc_saved_t) / 4) != BLK->crc)
        return 0;

    /* copiem intr-un tampon local (BKPSRAM e volatile) si validam campurile */
    calc_saved_t tmp;
    uint32_t *dst = (uint32_t *)&tmp;
    for (uint32_t i = 0; i < sizeof(calc_saved_t) / 4; i++) dst[i] = src[i];
    return calc_restore(&tmp);
}

void persist_save(void)
{
    if (!persist_ok) return;

    const uint32_t *src = (const uint32_t *)calc_get_saved();
    volatile uint32_t *dst = (volatile uint32_t *)&BLK->data;
    const uint32_t words = sizeof(calc_saved_t) / 4;

    /* intai invalidam blocul: daca un reset vine in timpul scrierii,
       la pornire datele vor fi ignorate in loc sa fie citite pe jumatate */
    BLK->magic = 0;
    __DSB();
    for (uint32_t i = 0; i < words; i++) dst[i] = src[i];
    BLK->version = PERSIST_VERSION;
    BLK->size    = sizeof(calc_saved_t);
    BLK->crc     = crc_hw(dst, words);
    __DSB();
    BLK->magic   = PERSIST_MAGIC;
}

void persist_erase(void)
{
    if (!persist_ok) return;
    BLK->magic = 0;
}
