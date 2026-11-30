/*
 * kk_blok.h - Blok aygıtı arayüzü (SD kart gibi: sabit boyutlu bloklar halinde oku / yaz)
 *
 * Bilgisayarda bu fonksiyonların arkasında SD kart simülatörü (test_pc/sd_sim.c),
 * kartta ise SPI üzerinden çalışan SD kart sürücüsü durur.
 */
#ifndef KK_BLOK_H
#define KK_BLOK_H

#include <stdint.h>
#include "kk_flash.h"     /* ortak dönüş kodları: KK_OK, KK_ERR_* */

typedef struct kk_blok kk_blok_t;

struct kk_blok {
    uint32_t blok_boyutu;    /* SD kart: 512 */
    uint32_t blok_sayisi;    /* kartın toplam blok sayısı */

    /* blok numaralı bloğun tamamını buf'a okur (blok_boyutu byte) */
    int (*oku)(const kk_blok_t *b, uint32_t blok, void *buf);

    /* buf'taki blok_boyutu byte'ı blok numaralı bloğa yazar (silme gerekmez) */
    int (*yaz)(const kk_blok_t *b, uint32_t blok, const void *buf);

    void *ctx;               /* uygulamaya özel veri (simülatör ya da sürücü durumu) */
};

#endif /* KK_BLOK_H */
