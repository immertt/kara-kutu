/*
 * kk_kayit.h - 32 byte'lık kayıt formatı (tasarim.md, Bölüm 6)
 */
#ifndef KK_KAYIT_H
#define KK_KAYIT_H

#include <stdint.h>
#include <stddef.h>

#define KK_KAYIT_BOYUT      32u

/* Kayıt tipleri. Hiçbiri 0xFF (silinmiş flash) ya da 0x00 olamaz. */
#define KK_TIP_ORNEK        0xA1u   /* periyodik sensör örneği          */
#define KK_TIP_OLAY         0xA2u   /* olay başlangıcı                  */
#define KK_TIP_SISTEM       0xA3u   /* açılış, güç kaybı vb.            */

/* bayraklar alanı */
#define KK_BAYRAK_OLAY_ICINDE      (1u << 0)
#define KK_BAYRAK_MESAFE_GECERSIZ  (1u << 1)
#define KK_BAYRAK_RTC_GECERSIZ     (1u << 2)
#define KK_BAYRAK_KESINTIDE        (1u << 3)

typedef struct {
    uint8_t  tip;          /*  0 */
    uint8_t  uzunluk;      /*  1  her zaman 32 */
    uint16_t bayraklar;    /*  2 */
    uint32_t sira_no;      /*  4 */
    uint32_t zaman_s;      /*  8  Unix zamanı */
    uint16_t zaman_ms;     /* 12 */
    int16_t  ax;           /* 14 */
    int16_t  ay;           /* 16 */
    int16_t  az;           /* 18 */
    uint16_t mesafe_cm;    /* 20  0xFFFF = geçersiz */
    int16_t  sicaklik;     /* 22  0,25 °C birimi */
    uint16_t isik;         /* 24 */
    uint8_t  titresim;     /* 26 */
    uint8_t  ayrilmis;     /* 27 */
    uint32_t crc32;        /* 28  ofset 0..27'nin CRC'si */
} kk_kayit_t;

/* Derleme anında kontrol: yapı tasarımdaki byte yerleşimiyle birebir aynı olmalı.
 * Biri bir alan ekler ya da sırayı bozarsa kod DERLENMEZ. */
_Static_assert(sizeof(kk_kayit_t) == KK_KAYIT_BOYUT, "kayit 32 byte olmali");
_Static_assert(offsetof(kk_kayit_t, sira_no)  == 4,  "sira_no ofseti 4 olmali");
_Static_assert(offsetof(kk_kayit_t, zaman_ms) == 12, "zaman_ms ofseti 12 olmali");
_Static_assert(offsetof(kk_kayit_t, titresim) == 26, "titresim ofseti 26 olmali");
_Static_assert(offsetof(kk_kayit_t, crc32)    == 28, "crc32 ofseti 28 olmali");

/* uzunluk alanını doldurur ve CRC'yi hesaplayıp yazar (kayıt flash'a yazılmaya hazır olur) */
void kk_kayit_muhurle(kk_kayit_t *k);

/* Kayıt geçerli mi? tip bilinen bir değer, uzunluk 32 ve CRC tutuyor olmalı. 1: geçerli, 0: değil */
int kk_kayit_gecerli(const kk_kayit_t *k);

/* 32 byte'ın tamamı 0xFF mi? (silinmiş, hiç yazılmamış yuva) 1: evet */
int kk_kayit_bos(const void *yuva);

#endif /* KK_KAYIT_H */
