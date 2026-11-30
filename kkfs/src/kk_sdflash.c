/*
 * kk_sdflash.c - SD kartı KKFS'nin gördüğü flash arayüzüne çeviren adaptör
 */
#include <string.h>
#include "kk_sdflash.h"

/* KKFS'nin verdiği arayüz işaretçisinden adaptörün kendisine ulaş */
static kk_sdflash_t *adaptor(const kk_flash_t *f)
{
    return (kk_sdflash_t *)f->ctx;
}

/* Adres aralığı KKFS alanının içinde mi? (taşmayı önleyen yazım: addr + len hesaplanmaz) */
static int aralik_gecerli(const kk_flash_t *f, uint32_t addr, uint32_t len)
{
    uint32_t toplam = f->sector_size * f->sector_count;
    return addr <= toplam && len <= toplam - addr;
}

/* ---------------- read: blok blok oku, istenen kısmı kopyala ---------------- */
static int sd_read(const kk_flash_t *f, uint32_t addr, void *buf, uint32_t len)
{
    kk_sdflash_t *a = adaptor(f);
    uint8_t *hedef = (uint8_t *)buf;

    if (!aralik_gecerli(f, addr, len)) {
        return KK_ERR_ARG;
    }
    while (len > 0) {
        uint32_t blok  = addr / KK_SDFLASH_BLOK;
        uint32_t ofs   = addr % KK_SDFLASH_BLOK;
        uint32_t parca = KK_SDFLASH_BLOK - ofs;       /* bu bloktan alınabilecek en fazla byte */
        int rc;

        if (parca > len) {
            parca = len;
        }
        rc = a->blok->oku(a->blok, a->bas_blok + blok, a->tampon);
        if (rc != KK_OK) {
            return rc;
        }
        a->okunan_blok++;
        memcpy(hedef, a->tampon + ofs, parca);

        addr  += parca;
        hedef += parca;
        len   -= parca;
    }
    return KK_OK;
}

/* ---------------- prog: oku -> AND'le -> geri yaz ---------------- */
static int sd_prog(const kk_flash_t *f, uint32_t addr, const void *buf, uint32_t len)
{
    kk_sdflash_t *a = adaptor(f);
    const uint8_t *kaynak = (const uint8_t *)buf;
    uint32_t blok, ofs;
    int degisti = 0;
    int rc;

    if (!aralik_gecerli(f, addr, len)) {
        return KK_ERR_ARG;
    }
    if ((addr % KK_SDFLASH_BLOK) + len > KK_SDFLASH_BLOK) {
        return KK_ERR_ARG;                            /* flash kuralı: sayfa (blok) sınırı aşılamaz */
    }
    blok = addr / KK_SDFLASH_BLOK;
    ofs  = addr % KK_SDFLASH_BLOK;

    rc = a->blok->oku(a->blok, a->bas_blok + blok, a->tampon);
    if (rc != KK_OK) {
        return rc;
    }
    a->okunan_blok++;

    for (uint32_t i = 0; i < len; i++) {
        uint8_t yeni = a->tampon[ofs + i] & kaynak[i];  /* flash kuralı: yalnızca 1 -> 0 */
        if (yeni != a->tampon[ofs + i]) {
            a->tampon[ofs + i] = yeni;
            degisti = 1;
        }
    }
    if (!degisti) {
        a->atlanan_yazma++;                           /* hiçbir bit değişmedi: kartı boşuna yıpratma */
        return KK_OK;
    }

    rc = a->blok->yaz(a->blok, a->bas_blok + blok, a->tampon);
    if (rc != KK_OK) {
        return rc;
    }
    a->yazilan_blok++;
    return KK_OK;
}

/* ---------------- erase: sektörün 8 bloğuna 0xFF yaz ---------------- */
static int sd_erase(const kk_flash_t *f, uint32_t sector)
{
    kk_sdflash_t *a = adaptor(f);
    uint32_t blok_sayisi = KK_SDFLASH_SEKTOR / KK_SDFLASH_BLOK;
    uint32_t ilk;

    if (sector >= f->sector_count) {
        return KK_ERR_ARG;
    }
    ilk = a->bas_blok + sector * blok_sayisi;
    memset(a->tampon, 0xFF, KK_SDFLASH_BLOK);

    for (uint32_t i = 0; i < blok_sayisi; i++) {
        int rc = a->blok->yaz(a->blok, ilk + i, a->tampon);
        if (rc != KK_OK) {
            return rc;
        }
        a->yazilan_blok++;
    }
    return KK_OK;
}

/* ---------------- kurulum ---------------- */
int kk_sdflash_baslat(kk_sdflash_t *a, const kk_blok_t *blok, uint32_t bas_blok, uint32_t sektor_sayisi)
{
    uint32_t gereken;

    if (a == NULL || blok == NULL || blok->blok_boyutu != KK_SDFLASH_BLOK || sektor_sayisi < 3) {
        return KK_ERR_ARG;
    }
    if (sektor_sayisi > 0xFFFFFFFFu / KK_SDFLASH_SEKTOR) {
        return KK_ERR_ARG;                            /* adresler 32 bite sığmalı */
    }
    gereken = sektor_sayisi * (KK_SDFLASH_SEKTOR / KK_SDFLASH_BLOK);
    if (bas_blok > blok->blok_sayisi || gereken > blok->blok_sayisi - bas_blok) {
        return KK_ERR_ARG;                            /* KKFS alanı karta sığmıyor */
    }

    memset(a, 0, sizeof(*a));
    a->blok     = blok;
    a->bas_blok = bas_blok;

    a->flash.page_size    = KK_SDFLASH_BLOK;
    a->flash.sector_size  = KK_SDFLASH_SEKTOR;
    a->flash.sector_count = sektor_sayisi;
    a->flash.read  = sd_read;
    a->flash.prog  = sd_prog;
    a->flash.erase = sd_erase;
    a->flash.ctx   = a;
    return KK_OK;
}