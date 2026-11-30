/*
 * kkfs.h - Kara Kutu Dosya Sistemi (tasarim.md, Bölüm 7)
 *
 * Flash yerleşimi:
 *   sektör 0          : süper blok (yalnızca formatlamada yazılır)
 *   sektör 1 .. N-1   : segmentler (32 B başlık + 127 kayıt), dairesel log
 */
#ifndef KKFS_H
#define KKFS_H

#include <stdint.h>
#include <stddef.h>
#include "kk_flash.h"
#include "kk_kayit.h"

#define KKFS_SIHIR          0x53464B4Bu   /* bellekte 'K' 'K' 'F' 'S' (küçük-uçlu) */
#define KKFS_SURUM          1u
#define KKFS_BASLIK_BOYUT   32u           /* süper blok ve segment başlığı boyutu */

#define KKFS_BITTI          1             /* kkfs_sonraki: okunacak kayıt kalmadı (hata değil) */

/* Segment durumları: yalnızca bit düşürülerek ilerler (0xFF -> 0x7F -> 0x3F) */
#define KKFS_DURUM_BOS      0xFFu
#define KKFS_DURUM_ACIK     0x7Fu
#define KKFS_DURUM_DOLU     0x3Fu

/* ---- Süper blok: sektör 0, adres 0 ---- */
typedef struct {
    uint32_t sihir;            /*  0  KKFS_SIHIR                          */
    uint32_t surum;            /*  4  KKFS_SURUM                          */
    uint32_t sektor_boyutu;    /*  8                                      */
    uint32_t sektor_sayisi;    /* 12                                      */
    uint32_t format_kimligi;   /* 16  her formatlamada farklı             */
    uint32_t ayrilmis;         /* 20  0                                   */
    uint32_t crc32;            /* 24  ofset 0..23'ün CRC'si               */
    uint32_t ayrilmis2;        /* 28  0xFFFFFFFF                          */
} kkfs_superblok_t;

_Static_assert(sizeof(kkfs_superblok_t) == KKFS_BASLIK_BOYUT, "superblok 32 byte olmali");
_Static_assert(offsetof(kkfs_superblok_t, crc32) == 24, "superblok crc ofseti 24 olmali");

/* ---- Segment başlığı: her segment sektörünün ilk 32 byte'ı ---- */
typedef struct {
    uint32_t sihir;            /*  0  KKFS_SIHIR                          */
    uint32_t segment_sira;     /*  4  her yeni segmentte 1 artar          */
    uint32_t silme_sayisi;     /*  8  bu sektör kaç kez silindi           */
    uint32_t ilk_zaman_s;      /* 12  segmentin ilk kaydının zamanı       */
    uint32_t ilk_sira_no;      /* 16  segmentin ilk kaydının sıra no'su   */
    uint32_t format_kimligi;   /* 20  süper bloktakiyle aynı olmalı       */
    uint32_t crc32;            /* 24  ofset 0..23'ün CRC'si               */
    uint8_t  durum;            /* 28  KKFS_DURUM_*  (CRC dışında)         */
    uint8_t  ayrilmis[3];      /* 29  0xFF                                */
} kkfs_segment_baslik_t;

_Static_assert(sizeof(kkfs_segment_baslik_t) == KKFS_BASLIK_BOYUT, "segment basligi 32 byte olmali");
_Static_assert(offsetof(kkfs_segment_baslik_t, crc32) == 24, "segment crc ofseti 24 olmali");
_Static_assert(offsetof(kkfs_segment_baslik_t, durum) == 28, "durum ofseti 28 olmali");

/* ---- Çalışma anındaki durum (RAM'de) ---- */
typedef struct {
    const kk_flash_t *flash;
    uint32_t format_kimligi;
    uint32_t aktif_sektor;       /* şu an yazılan segmentin sektör numarası        */
    uint32_t yazma_ofseti;       /* aktif segmentte bir sonraki boş yuvanın ofseti */
    uint32_t segment_sira;       /* aktif segmentin sıra numarası                  */
    uint32_t sonraki_sira_no;    /* yazılacak bir sonraki kaydın sıra numarası     */
    uint32_t en_eski_sektor;     /* en eski (geçerli) segmentin sektörü; 0 = hiç segment yok */
    uint32_t segment_adedi;      /* geçerli segment sayısı (en eskiden aktife kadar) */
    uint32_t atlanan_yuva;       /* mount sırasında atlanan bozuk (yarım) kayıt sayısı */
    uint32_t mount_baslik_okuma; /* istatistik: mount'ta okunan segment başlığı sayısı */
    int      mount_ikili;        /* 1: mount ikili aramayla bitti, 0: tam tarama yapıldı */
    int      takili;             /* 1: mount edildi                                */
} kkfs_t;

/* ---- Okuyucu: kayıtları en eskiden en yeniye, bir zaman aralığında gezer ---- */
typedef struct {
    const kkfs_t *fs;
    uint32_t sektor;             /* şu an okunan segment                        */
    uint32_t ofs;                /* segmentte okunacak bir sonraki yuvanın ofseti */
    uint32_t bas_s;              /* aralık başı (dahil), Unix zamanı            */
    uint32_t bit_s;              /* aralık sonu (dahil)                         */
    int      bitti;
    uint32_t baslik_okuma;       /* istatistik: ikili aramada okunan başlık sayısı */
} kkfs_okuyucu_t;

/* Flash'ı KKFS için hazırlar: sektör 0'ı siler ve süper bloğu yazar.
 * Diğer sektörlere dokunmaz (eski segmentler format_kimligi sayesinde yok sayılır).
 * Dönüş: KK_OK, KK_ERR_ARG (flash NULL ya da 3'ten az sektör) ya da flash'ın hata kodu. */
int kkfs_format(const kk_flash_t *flash, uint32_t format_kimligi);

/* Açılışta çağrılır: flash'ı tarayıp bir sonraki kaydın nereye yazılacağını bulur ve fs'i doldurur.
 * Dönüş: KK_OK, KK_ERR_CORRUPT (geçerli süper blok yok -> önce kkfs_format gerekir),
 *        KK_ERR_ARG ya da flash'ın hata kodu.
 * Mount sonrası, hiç segment yoksa aktif_sektor = 0 ve yazma_ofseti = sector_size olur
 * (ilk kayıt eklenirken yeni bir segment açılır). */
int kkfs_mount(kkfs_t *fs, const kk_flash_t *flash);

/* kkfs_mount ile aynı sonucu verir ama ikili aramayı hiç denemez, bütün başlıkları okur.
 * Testlerde karşılaştırma (referans) için ve teşhis amaçlı kullanılır. */
int kkfs_mount_dogrusal(kkfs_t *fs, const kk_flash_t *flash);

/* Kaydı log'un sonuna ekler. Uygulama tip ve sensör alanlarını doldurur;
 * sira_no'yu KKFS verir ve kaydı CRC ile mühürler (k bu yüzden const değildir).
 * Aktif segment doluysa sıradaki sektör silinip yeni segment açılır (en eski veri gider).
 * Herhangi bir flash hatasında fs->takili = 0 olur: devam etmeden önce kkfs_mount gerekir.
 * Dönüş: KK_OK, KK_ERR_ARG (fs/k NULL ya da mount edilmemiş) ya da flash'ın hata kodu. */
int kkfs_ekle(kkfs_t *fs, kk_kayit_t *k);

/* Okuyucuyu [bas_s, bit_s] zaman aralığı için hazırlar. Başlangıç segmenti segment
 * başlıklarındaki ilk_zaman_s üzerinde İKİLİ ARAMA ile bulunur (O(log N) başlık okuma).
 * Tüm kayıtları okumak için: bas_s = 0, bit_s = 0xFFFFFFFF.
 * Varsayım: kayıtların zamanı yazılış sırasıyla artar (RTC geri alınmaz).
 * Dönüş: KK_OK, KK_ERR_ARG (mount edilmemiş) ya da flash'ın hata kodu. */
int kkfs_okuyucu_ac(const kkfs_t *fs, kkfs_okuyucu_t *o, uint32_t bas_s, uint32_t bit_s);

/* Aralıktaki bir sonraki geçerli kaydı k'ya okur.
 * Dönüş: KK_OK (k dolduruldu), KKFS_BITTI (kayıt kalmadı) ya da flash'ın hata kodu.
 * Not: okuma sırasında araya yeni kayıt eklenebilir; okuyucu yeni kayıtları da görür. */
int kkfs_sonraki(kkfs_okuyucu_t *o, kk_kayit_t *k);

#endif /* KKFS_H */
