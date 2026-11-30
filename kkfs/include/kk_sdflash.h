/*
 * kk_sdflash.h - SD kartı (blok aygıtı) KKFS'nin gördüğü flash arayüzüne çeviren adaptör
 *
 * Flash'ın kuralları yazılımla taklit edilir:
 *   read  : ilgili blok(lar) okunur, istenen kısım kopyalanır
 *   prog  : blok okunur, yeni veri eski veriyle AND'lenir, blok geri yazılır (yalnızca 1 -> 0)
 *   erase : sektörü oluşturan 8 bloğa 0xFF yazılır
 * Böylece KKFS hiç değiştirilmeden SD kart üzerinde çalışır.
 *
 * KKFS'nin "sayfası" = bir SD bloğu (512 B), "sektörü" = 8 blok (4096 B).
 * bas_blok: KKFS alanının karttaki ilk bloğu (kartın başı başka amaçla kullanılabilsin diye).
 */
#ifndef KK_SDFLASH_H
#define KK_SDFLASH_H

#include <stdint.h>
#include "kk_flash.h"
#include "kk_blok.h"

#define KK_SDFLASH_BLOK     512u     /* desteklenen blok boyutu */
#define KK_SDFLASH_SEKTOR   4096u    /* KKFS'ye gösterilen sektör (silme birimi) boyutu */
#define KK_SDFLASH_ONBELLEK_YOK  0xFFFFFFFFu   /* onbellek_blok: tampon geçerli bir blok tutmuyor */

typedef struct {
    kk_flash_t       flash;                    /* KKFS'ye verilecek arayüz */
    const kk_blok_t *blok;                     /* alttaki SD kart */
    uint32_t         bas_blok;                 /* KKFS alanının karttaki ilk bloğu */
    uint8_t          tampon[KK_SDFLASH_BLOK];  /* oku-değiştir-yaz tamponu, aynı zamanda tek bloklu önbellek */
    uint32_t         onbellek_blok;            /* tampon'un kartla AYNI olduğu blok (KKFS alanında) ya da _YOK */

    uint32_t okunan_blok;                      /* istatistikler */
    uint32_t yazilan_blok;
    uint32_t atlanan_yazma;                    /* içerik değişmediği için yapılmayan yazmalar */
    uint32_t onbellek_isabet;                  /* karta gitmeden tampondan karşılanan blok istekleri */
} kk_sdflash_t;

/* Adaptörü hazırlar. sektor_sayisi: KKFS'ye gösterilecek sektör sayısı (en az 3).
 * Dönüş: KK_OK ya da KK_ERR_ARG (blok boyutu 512 değil, alan karta sığmıyor vb.) */
int kk_sdflash_baslat(kk_sdflash_t *a, const kk_blok_t *blok, uint32_t bas_blok, uint32_t sektor_sayisi);


/* Önbelleği geçersiz yapar: bir sonraki okuma mutlaka karttan yapılır.
 * Kartın KKFS alanı adaptör dışından değiştirilirse çağrılmalıdır. */
void kk_sdflash_onbellek_bosalt(kk_sdflash_t *a);

#endif /* KK_SDFLASH_H */
