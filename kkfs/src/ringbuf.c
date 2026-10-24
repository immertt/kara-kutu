/*
 * ringbuf.c - Tek üretici / tek tüketici kayıt tamponu
 */
#include <stdatomic.h>
#include "ringbuf.h"

void rb_baslat(ringbuf_t *rb)
{
    rb->bas       = 0;
    rb->son       = 0;
    rb->kayip     = 0;
    rb->en_yuksek = 0;
}

uint32_t rb_doluluk(const ringbuf_t *rb)
{
    return rb->bas - rb->son;      /* sayaçlar taşsa bile işaretsiz fark doğrudur */
}

int rb_koy(ringbuf_t *rb, const kk_kayit_t *k)
{
    uint32_t bas = rb->bas;
    uint32_t doluluk = bas - rb->son;

    if (doluluk >= RB_KAPASITE) {
        rb->kayip++;               /* dolu: kaydı sessizce kaybetme, say */
        return 0;
    }

    rb->yuva[bas & (RB_KAPASITE - 1u)] = *k;

    /* Derleyici bariyeri: kaydın yuvaya yazılması, bas'ın artırılmasından ÖNCE bitmiş olmalı.
     * Yoksa derleyici sırayı değiştirebilir ve ana döngü henüz yazılmamış bir yuvayı okuyabilir. */
    atomic_signal_fence(memory_order_release);
    rb->bas = bas + 1u;

    if (doluluk + 1u > rb->en_yuksek) {
        rb->en_yuksek = doluluk + 1u;
    }
    return 1;
}

int rb_al(ringbuf_t *rb, kk_kayit_t *k)
{
    uint32_t son = rb->son;

    if (rb->bas == son) {
        return 0;                  /* boş */
    }

    /* bas'ı gördükten SONRA yuvayı oku (yuvanın içeriği bas'tan önce yazıldı) */
    atomic_signal_fence(memory_order_acquire);
    *k = rb->yuva[son & (RB_KAPASITE - 1u)];

    /* Yuvayı okumayı bitirmeden onu üreticiye geri verme */
    atomic_signal_fence(memory_order_release);
    rb->son = son + 1u;
    return 1;
}