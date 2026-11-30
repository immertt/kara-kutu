#include "sd_sim.h"
#include <stdlib.h>
#include <string.h>

static uint32_t rastgele(sd_sim_t *s)
{
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static int sim_oku(const kk_blok_t *b, uint32_t blok, void *buf)
{
    sd_sim_t *s = (sd_sim_t *)b->ctx;
    if (s->kesik) {
        return KK_ERR_POWER;
    }
    if (blok >= b->blok_sayisi) {
        return KK_ERR_ARG;
    }
    memcpy(buf, s->mem + (size_t)blok * SD_SIM_BLOK, SD_SIM_BLOK);
    s->okunan_blok++;
    return KK_OK;
}

static int sim_yaz(const kk_blok_t *b, uint32_t blok, const void *buf)
{
    sd_sim_t *s = (sd_sim_t *)b->ctx;
    uint8_t *hedef;

    if (s->kesik) {
        return KK_ERR_POWER;
    }
    if (blok >= b->blok_sayisi) {
        return KK_ERR_ARG;
    }
    hedef = s->mem + (size_t)blok * SD_SIM_BLOK;

    if (s->butce == 0) {
        /* Elektrik bu blok yazılırken gitti: sonuç modele bağlı */
        switch (s->model) {
        case SD_YIRTIK_ATOMIK:
            if (rastgele(s) & 1u) {
                memcpy(hedef, buf, SD_SIM_BLOK);           /* yazma yetişti */
            }                                              /* yoksa eski içerik kaldı */
            break;
        case SD_YIRTIK_ONEK: {
            uint32_t n = rastgele(s) % (SD_SIM_BLOK + 1u);  /* 0..512 byte yeni */
            memcpy(hedef, buf, n);
            break;
        }
        case SD_YIRTIK_COP:
        default:
            for (uint32_t i = 0; i < SD_SIM_BLOK; i++) {
                hedef[i] = (uint8_t)rastgele(s);
            }
            break;
        }
        s->yirtik_blok++;
        s->kesik = 1;
        return KK_ERR_POWER;
    }

    memcpy(hedef, buf, SD_SIM_BLOK);
    s->yazilan_blok++;
    if (s->butce > 0) {
        s->butce--;
    }
    return KK_OK;
}

int sd_sim_olustur(sd_sim_t *s, uint32_t blok_sayisi, sd_yirtik_t model, uint32_t tohum)
{
    memset(s, 0, sizeof(*s));
    s->blok.blok_boyutu = SD_SIM_BLOK;
    s->blok.blok_sayisi = blok_sayisi;
    s->blok.oku = sim_oku;
    s->blok.yaz = sim_yaz;
    s->blok.ctx = s;
    s->model = model;
    s->butce = -1;
    s->rng = tohum ? tohum : 1u;

    s->mem = (uint8_t *)malloc((size_t)blok_sayisi * SD_SIM_BLOK);
    if (s->mem == NULL) {
        return KK_ERR_IO;
    }
    /* Kullanılmış bir kart: içinde rastgele eski veri var */
    for (size_t i = 0; i < (size_t)blok_sayisi * SD_SIM_BLOK; i++) {
        s->mem[i] = (uint8_t)rastgele(s);
    }
    return KK_OK;
}

void sd_sim_yok_et(sd_sim_t *s)
{
    free(s->mem);
    s->mem = NULL;
}

void sd_sim_kes(sd_sim_t *s, int32_t blok_yazma)
{
    s->butce = blok_yazma;
}

void sd_sim_elektrik_ver(sd_sim_t *s)
{
    s->kesik = 0;
    s->butce = -1;
}
