/*
 * ringbuf.h - Kesmeler (üretici) ile ana döngü (tüketici) arasındaki kayıt tamponu
 *             (tasarim.md, Bölüm 5.1)
 *
 * Tek üretici - tek tüketici (SPSC) dairesel tampon:
 *   - bas'ı YALNIZCA üretici (kesme), son'u YALNIZCA tüketici (ana döngü) değiştirir.
 *     İki taraf asla aynı değişkene yazmadığı için kilit / kritik bölge gerekmez.
 *   - bas ve son hiç sıfırlanmayan sayaçlardır; doluluk = bas - son.
 *     uint32_t taşıp 0'a dönse bile işaretsiz aritmetik sayesinde fark doğru kalır.
 *   - Kapasite 2'nin kuvvetidir: yuva indeksi = sayaç & (KAPASITE - 1).
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdint.h>
#include "kk_kayit.h"

/* 64 yuva x 32 B = 2 KB. Gerekçe: W25Q en kötü silme süresi 400 ms; olay modunda
 * 100 Hz x 0,4 s = 40 kayıt birikebilir -> 64 yeterli pay bırakır (tasarim.md 5.1). */
#define RB_KAPASITE  64u

_Static_assert((RB_KAPASITE & (RB_KAPASITE - 1u)) == 0, "RB_KAPASITE 2'nin kuvveti olmali");

typedef struct {
    kk_kayit_t        yuva[RB_KAPASITE];
    volatile uint32_t bas;         /* bir sonraki yazılacak konum   — yalnızca üretici değiştirir */
    volatile uint32_t son;         /* bir sonraki okunacak konum    — yalnızca tüketici değiştirir */
    volatile uint32_t kayip;       /* tampon doluyken atılan kayıt sayısı          (üretici) */
    volatile uint32_t en_yuksek;   /* görülen en yüksek doluluk (ölçüm için)       (üretici) */
} ringbuf_t;

/* Tamponu boşaltır ve sayaçları sıfırlar (kesmeler başlamadan önce çağrılmalı) */
void rb_baslat(ringbuf_t *rb);

/* ÜRETİCİ (kesme içinden): kaydı tampona koyar.
 * Dönüş: 1 kondu; 0 tampon dolu, kayıt atıldı (kayip artırıldı). */
int rb_koy(ringbuf_t *rb, const kk_kayit_t *k);

/* TÜKETİCİ (ana döngüden): en eski kaydı k'ya alır.
 * Dönüş: 1 alındı; 0 tampon boş. */
int rb_al(ringbuf_t *rb, kk_kayit_t *k);

/* Tamponda bekleyen kayıt sayısı */
uint32_t rb_doluluk(const ringbuf_t *rb);

#endif /* RINGBUF_H */
