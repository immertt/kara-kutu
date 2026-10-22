#include "flash_sim.h"
#include <stdlib.h>
#include <string.h>

/* xorshift32: küçük, hızlı ve aynı tohumla her seferinde aynı diziyi üreten rastgele sayı üreteci.
 * Bir test hata verirse aynı tohumla aynı kesinti senaryosu birebir tekrarlanabilir. */
static uint32_t rastgele(flash_sim_t *s)
{
    uint32_t x = s->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->rng = x;
    return x;
}

static uint32_t toplam_boyut(const flash_sim_t *s)
{
    return s->flash.sector_size * s->flash.sector_count;
}

static int sim_read(const kk_flash_t *f, uint32_t addr, void *buf, uint32_t len)
{
    flash_sim_t *s = (flash_sim_t *)f->ctx;
    if (s->kesik) {
        return KK_ERR_POWER;
    }
    if (addr > toplam_boyut(s) || len > toplam_boyut(s) - addr) {
        return KK_ERR_ARG;
    }
    memcpy(buf, s->mem + addr, len);
    s->okunan_byte += len;
    return KK_OK;
}

static int sim_prog(const kk_flash_t *f, uint32_t addr, const void *buf, uint32_t len)
{
    flash_sim_t *s = (flash_sim_t *)f->ctx;
    const uint8_t *src = (const uint8_t *)buf;

    if (s->kesik) {
        return KK_ERR_POWER;
    }
    if (addr > toplam_boyut(s) || len > toplam_boyut(s) - addr) {
        return KK_ERR_ARG;
    }
    if ((addr % f->page_size) + len > f->page_size) {
        return KK_ERR_ARG;                       /* sayfa sınırını aşan yazma yasak */
    }

    for (uint32_t i = 0; i < len; i++) {
        if (s->butce == 0) {
            /* Elektrik bu byte yazılırken gitti: hedeflenen 0 bitlerinin yalnızca bir kısmı oluştu */
            uint8_t yarim = (uint8_t)(src[i] | (rastgele(s) & 0xFF));
            s->mem[addr + i] &= yarim;
            s->kesik = 1;
            return KK_ERR_POWER;
        }
        s->mem[addr + i] &= src[i];              /* Kural 1: sonuç = eski AND yeni */
        s->yazilan_byte++;
        if (s->butce > 0) {
            s->butce--;
        }
    }
    return KK_OK;
}

static int sim_erase(const kk_flash_t *f, uint32_t sector)
{
    flash_sim_t *s = (flash_sim_t *)f->ctx;
    uint8_t *p;

    if (s->kesik) {
        return KK_ERR_POWER;
    }
    if (sector >= f->sector_count) {
        return KK_ERR_ARG;
    }
    p = s->mem + sector * f->sector_size;

    if (s->butce >= 0 && s->butce < FLASH_SIM_SILME_MALIYETI) {
        /* Elektrik silme sırasında gitti: bitler rastgele bir kısmı 1'e dönmüş halde kalır */
        for (uint32_t i = 0; i < f->sector_size; i++) {
            p[i] |= (uint8_t)rastgele(s);
        }
        s->silme_sayisi[sector]++;
        s->kesik = 1;
        return KK_ERR_POWER;
    }

    memset(p, 0xFF, f->sector_size);             /* Kural 2: sektörün tamamı 0xFF */
    s->silme_sayisi[sector]++;
    s->silme_adedi++;
    if (s->butce > 0) {
        s->butce -= FLASH_SIM_SILME_MALIYETI;
    }
    return KK_OK;
}

int flash_sim_olustur(flash_sim_t *s, uint32_t sector_count, uint32_t tohum)
{
    memset(s, 0, sizeof(*s));
    s->flash.page_size    = FLASH_SIM_SAYFA;
    s->flash.sector_size  = FLASH_SIM_SEKTOR;
    s->flash.sector_count = sector_count;
    s->flash.read  = sim_read;
    s->flash.prog  = sim_prog;
    s->flash.erase = sim_erase;
    s->flash.ctx   = s;

    s->mem = (uint8_t *)malloc((size_t)sector_count * FLASH_SIM_SEKTOR);
    s->silme_sayisi = (uint32_t *)calloc(sector_count, sizeof(uint32_t));
    if (s->mem == NULL || s->silme_sayisi == NULL) {
        flash_sim_yok_et(s);
        return KK_ERR_IO;
    }
    memset(s->mem, 0xFF, (size_t)sector_count * FLASH_SIM_SEKTOR);   /* fabrikadan çıkmış çip */

    s->butce = -1;
    s->rng = tohum ? tohum : 1u;                 /* xorshift 0 ile çalışmaz */
    return KK_OK;
}

void flash_sim_yok_et(flash_sim_t *s)
{
    free(s->mem);
    free(s->silme_sayisi);
    s->mem = NULL;
    s->silme_sayisi = NULL;
}

void flash_sim_kes(flash_sim_t *s, int32_t birim)
{
    s->butce = birim;
}

void flash_sim_elektrik_ver(flash_sim_t *s)
{
    s->kesik = 0;
    s->butce = -1;
}
