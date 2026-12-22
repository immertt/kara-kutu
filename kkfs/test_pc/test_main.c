/*
 * test_main.c - KKFS'nin bilgisayarda çalışan testleri
 *
 * Her KONTROL satırı bir iddiadır. Doğruysa sessizce sayılır, yanlışsa dosya ve satır
 * numarasıyla birlikte ekrana yazılır. Program sonunda kaç iddianın tuttuğunu özetler.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kk_flash.h"
#include "kk_crc32.h"
#include "kk_kayit.h"
#include "kkfs.h"
#include "ringbuf.h"
#include "olay.h"
#include "flash_sim.h"
#include "kk_sdflash.h"
#include "sd_sim.h"

static unsigned gecen = 0, kalan = 0;

#define KONTROL(kosul)                                                        \
    do {                                                                      \
        if (kosul) { gecen++; }                                               \
        else { kalan++; printf("  HATA  %s:%d  ->  %s\n", __FILE__, __LINE__, #kosul); } \
    } while (0)

static uint8_t oku1(const kk_flash_t *f, uint32_t addr)
{
    uint8_t b = 0;
    f->read(f, addr, &b, 1);
    return b;
}

/* ------------------------------------------------------------------ */
static void test_crc(void)
{
    const uint8_t kelime[4]  = { 0x78, 0x56, 0x34, 0x12 };   /* 0x12345678, küçük-uçlu */
    const uint8_t sifir[4]   = { 0, 0, 0, 0 };

    printf("[CRC32]\n");
    /* STM32F4 donanım CRC biriminin bu girdiler için verdiği bilinen sonuçlar */
    KONTROL(kk_crc32(kelime, 4) == 0xDF8A8A2Bu);
    KONTROL(kk_crc32(sifir, 4)  == 0xC704DD7Bu);
}

/* ------------------------------------------------------------------ */
/* Karttaki dahili flash deneyinin (h3-flash-deney) bilgisayardaki tekrarı */
static void test_flash_kurallari(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    uint8_t b;
    uint8_t veri[10];

    printf("[Flash kurallari]\n");
    KONTROL(flash_sim_olustur(&sim, 16, 1) == KK_OK);

    KONTROL(oku1(f, 0) == 0xFF);                         /* yeni çip: 0xFF */

    b = 0xF0; KONTROL(f->prog(f, 0, &b, 1) == KK_OK);
    KONTROL(oku1(f, 0) == 0xF0);                         /* Kural 1: 1 -> 0 olur */

    b = 0x0F; KONTROL(f->prog(f, 0, &b, 1) == KK_OK);
    KONTROL(oku1(f, 0) == 0x00);                         /* Kural 1: 0 -> 1 OLMAZ (AND) */

    KONTROL(f->erase(f, 0) == KK_OK);
    KONTROL(oku1(f, 0) == 0xFF);                         /* Kural 2: silme geri getirir */
    KONTROL(sim.silme_sayisi[0] == 1);                   /* Kural 3: silme sayılır */

    /* Sayfa sınırı: 250. byte'tan 10 byte yazmak 256'yı geçer -> reddedilmeli, hiçbir şey yazılmamalı */
    memset(veri, 0x00, sizeof(veri));
    KONTROL(f->prog(f, 250, veri, 10) == KK_ERR_ARG);
    KONTROL(oku1(f, 250) == 0xFF);

    /* Flash'ın dışına erişim reddedilmeli */
    KONTROL(f->erase(f, 16) == KK_ERR_ARG);
    KONTROL(f->read(f, 16 * 4096, &b, 1) == KK_ERR_ARG);

    flash_sim_yok_et(&sim);
}

/* ------------------------------------------------------------------ */
static kk_kayit_t ornek_kayit(uint32_t sira)
{
    kk_kayit_t k;
    memset(&k, 0, sizeof(k));
    k.tip       = KK_TIP_ORNEK;
    k.sira_no   = sira;
    k.zaman_s   = 1792000000u + sira;
    k.ax = 53; k.ay = 8; k.az = 1015;
    k.mesafe_cm = 17;
    k.sicaklik  = 24 * 4;     /* 24,00 °C */
    kk_kayit_muhurle(&k);
    return k;
}

static void test_kayit(void)
{
    kk_kayit_t k = ornek_kayit(7);
    kk_kayit_t bozuk;
    uint8_t bos_yuva[KK_KAYIT_BOYUT];

    printf("[Kayit formati]\n");
    KONTROL(k.uzunluk == 32);
    KONTROL(kk_kayit_gecerli(&k) == 1);

    bozuk = k; bozuk.az ^= 0x0001;                       /* tek bir bit değişti */
    KONTROL(kk_kayit_gecerli(&bozuk) == 0);

    bozuk = k; bozuk.tip = 0xFF;                         /* bilinmeyen tip */
    KONTROL(kk_kayit_gecerli(&bozuk) == 0);

    memset(bos_yuva, 0xFF, sizeof(bos_yuva));            /* silinmiş, boş yuva */
    KONTROL(kk_kayit_bos(bos_yuva) == 1);
    KONTROL(kk_kayit_gecerli((const kk_kayit_t *)bos_yuva) == 0);
    KONTROL(kk_kayit_bos(&k) == 0);
}

/* ------------------------------------------------------------------ */
/* Bir kayıt yazılırken elektrik kesilirse: kayıt yarım kalır ve CRC bunu yakalar */
static void test_kesinti_yazma(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kk_kayit_t k = ornek_kayit(1), okunan;

    printf("[Kesinti: yazma sirasinda]\n");
    flash_sim_olustur(&sim, 16, 12345);

    flash_sim_kes(&sim, 20);                             /* 32 byte'ın 20'si yazılınca elektrik gidecek */
    KONTROL(f->prog(f, 0, &k, sizeof(k)) == KK_ERR_POWER);
    KONTROL(f->read(f, 0, &okunan, sizeof(okunan)) == KK_ERR_POWER);   /* elektrik yokken okunamaz */

    flash_sim_elektrik_ver(&sim);                        /* yeniden açılış */
    KONTROL(f->read(f, 0, &okunan, sizeof(okunan)) == KK_OK);
    KONTROL(kk_kayit_bos(&okunan) == 0);                 /* yuva artık boş değil...      */
    KONTROL(kk_kayit_gecerli(&okunan) == 0);             /* ...ama geçerli de değil: CRC tutmuyor */

    flash_sim_yok_et(&sim);
}

/* Bir sektör silinirken elektrik kesilirse: sektör ne eski ne yeni halinde kalır */
static void test_kesinti_silme(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kk_kayit_t k = ornek_kayit(2), okunan;
    uint32_t ff_olmayan = 0;

    printf("[Kesinti: silme sirasinda]\n");
    flash_sim_olustur(&sim, 16, 999);
    f->prog(f, 0, &k, sizeof(k));

    flash_sim_kes(&sim, 10);                             /* silme maliyeti 256 > 10 -> silme yarım kalır */
    KONTROL(f->erase(f, 0) == KK_ERR_POWER);
    flash_sim_elektrik_ver(&sim);

    f->read(f, 0, &okunan, sizeof(okunan));
    KONTROL(kk_kayit_gecerli(&okunan) == 0);             /* eski kayıt artık geçerli sayılmamalı */
    for (uint32_t a = 0; a < 4096; a++) {
        if (oku1(f, a) != 0xFF) ff_olmayan++;
    }
    KONTROL(ff_olmayan > 0);                             /* sektör tam silinmiş de değil */

    flash_sim_yok_et(&sim);
}

/* ------------------------------------------------------------------ */
static void test_format(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_superblok_t sb;
    uint8_t cop[8] = { 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0 };

    printf("[kkfs_format]\n");
    flash_sim_olustur(&sim, 64, 7);

    /* Sektör 0'da eski bir "çöp" olsun: format onu silip temiz bir süper blok yazmalı */
    f->prog(f, 0, cop, sizeof(cop));

    KONTROL(kkfs_format(f, 0xCAFE0001u) == KK_OK);

    KONTROL(f->read(f, 0, &sb, sizeof(sb)) == KK_OK);
    KONTROL(sb.sihir          == KKFS_SIHIR);
    KONTROL(sb.surum          == KKFS_SURUM);
    KONTROL(sb.sektor_boyutu  == 4096);
    KONTROL(sb.sektor_sayisi  == 64);
    KONTROL(sb.format_kimligi == 0xCAFE0001u);
    KONTROL(sb.ayrilmis       == 0);
    KONTROL(sb.ayrilmis2      == 0xFFFFFFFFu);
    KONTROL(sb.crc32 == kk_crc32(&sb, offsetof(kkfs_superblok_t, crc32)));

    KONTROL(sim.silme_sayisi[0] == 1);       /* sektör 0 bir kez silindi       */
    KONTROL(sim.silme_sayisi[1] == 0);       /* segmentlere DOKUNULMADI        */
    KONTROL(sim.silme_sayisi[63] == 0);
    flash_sim_yok_et(&sim);

    /* Geçersiz parametreler */
    KONTROL(kkfs_format(NULL, 1) == KK_ERR_ARG);
    flash_sim_olustur(&sim, 2, 7);           /* süper blok + tek segment: dairesel log için yetersiz */
    KONTROL(kkfs_format(f, 1) == KK_ERR_ARG);
    flash_sim_yok_et(&sim);

    /* Flash hatası geri bildirilmeli: elektrik format sırasında giderse KK_ERR_POWER dönmeli */
    flash_sim_olustur(&sim, 64, 7);
    flash_sim_kes(&sim, 266);                /* silme (256 birim) biter, süper bloğun 10. byte'ında elektrik gider */
    KONTROL(kkfs_format(f, 1) == KK_ERR_POWER);
    flash_sim_yok_et(&sim);
}

/* ------------------------------------------------------------------ */
/* Mount testleri için yardımcılar: flash'a elle segment başlığı ve kayıt yazar
 * (kkfs_ekle henüz yokken, mount'un farklı durumlara verdiği tepkiyi sınamak için) */
#define T_FMT  0xCAFE0001u

static void t_segment_yaz(const kk_flash_t *f, uint32_t sektor, uint32_t segment_sira,
                          uint32_t format_kimligi, uint32_t ilk_sira_no, uint8_t durum)
{
    kkfs_segment_baslik_t b;
    memset(&b, 0, sizeof(b));
    b.sihir          = KKFS_SIHIR;
    b.segment_sira   = segment_sira;
    b.silme_sayisi   = 1;
    b.ilk_sira_no    = ilk_sira_no;
    b.format_kimligi = format_kimligi;
    b.crc32          = kk_crc32(&b, offsetof(kkfs_segment_baslik_t, crc32));
    b.durum          = durum;
    memset(b.ayrilmis, 0xFF, sizeof(b.ayrilmis));
    f->erase(f, sektor);
    f->prog(f, sektor * 4096, &b, sizeof(b));
}

static int t_kayit_yaz(const kk_flash_t *f, uint32_t sektor, uint32_t yuva, uint32_t sira_no)
{
    kk_kayit_t k = ornek_kayit(sira_no);
    return f->prog(f, sektor * 4096 + KKFS_BASLIK_BOYUT + yuva * KK_KAYIT_BOYUT, &k, sizeof(k));
}

static void t_dolu_segment(const kk_flash_t *f, uint32_t sektor, uint32_t segment_sira, uint32_t ilk_sira_no)
{
    t_segment_yaz(f, sektor, segment_sira, T_FMT, ilk_sira_no, KKFS_DURUM_ACIK);
    for (uint32_t y = 0; y < 127; y++) {
        t_kayit_yaz(f, sektor, y, ilk_sira_no + y);
    }
}

#define YUVA_OFSETI(n)  (KKFS_BASLIK_BOYUT + (n) * KK_KAYIT_BOYUT)

static void test_mount(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs;
    kkfs_superblok_t sb;

    printf("[kkfs_mount]\n");

    /* 1) Hiç formatlanmamış flash -> KK_ERR_CORRUPT */
    flash_sim_olustur(&sim, 16, 11);
    KONTROL(kkfs_mount(&fs, f) == KK_ERR_CORRUPT);

    /* 2) Yeni formatlanmış, hiç segment yok */
    kkfs_format(f, T_FMT);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.takili == 1);
    KONTROL(fs.format_kimligi == T_FMT);
    KONTROL(fs.aktif_sektor == 0);
    KONTROL(fs.yazma_ofseti == 4096);
    KONTROL(fs.segment_sira == 0);
    KONTROL(fs.sonraki_sira_no == 1);

    /* 3) Dolu bir segment + yarı dolu ikinci segment: yazma konumu ikincinin 10. yuvası */
    t_dolu_segment(f, 1, 1, 1);                           /* kayıt 1..127 */
    t_segment_yaz(f, 2, 2, T_FMT, 128, KKFS_DURUM_ACIK);
    for (uint32_t y = 0; y < 10; y++) t_kayit_yaz(f, 2, y, 128 + y);   /* kayıt 128..137 */
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 2);
    KONTROL(fs.segment_sira == 2);
    KONTROL(fs.yazma_ofseti == YUVA_OFSETI(10));
    KONTROL(fs.sonraki_sira_no == 138);
    KONTROL(fs.atlanan_yuva == 0);

    /* 4) Eski bir formatlamadan kalan, sırası daha büyük segment yok sayılmalı */
    t_segment_yaz(f, 9, 99, 0xDEAD0000u, 5000, KKFS_DURUM_ACIK);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 2);

    /* 5) Yuva 10 yazılırken elektrik kesildi: yarım kayıt atlanmalı, yazma yuva 11'den devam etmeli */
    flash_sim_kes(&sim, 12);
    KONTROL(t_kayit_yaz(f, 2, 10, 138) == KK_ERR_POWER);
    flash_sim_elektrik_ver(&sim);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.yazma_ofseti == YUVA_OFSETI(11));
    KONTROL(fs.sonraki_sira_no == 138);                   /* yarım kayıt sayılmaz */
    KONTROL(fs.atlanan_yuva == 1);

    /* 6) Bozuk yuvadan sonra yazılmış geçerli kayıtlar da okunmalı */
    t_kayit_yaz(f, 2, 11, 138);
    t_kayit_yaz(f, 2, 12, 139);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.yazma_ofseti == YUVA_OFSETI(13));
    KONTROL(fs.sonraki_sira_no == 140);
    KONTROL(fs.atlanan_yuva == 1);

    /* 7) Yeni segmentin başlığı yazılırken elektrik kesildi: o segment yok sayılmalı */
    f->erase(f, 3);
    flash_sim_kes(&sim, 20);
    {
        kkfs_segment_baslik_t b;
        memset(&b, 0, sizeof(b));
        b.sihir = KKFS_SIHIR; b.segment_sira = 3; b.format_kimligi = T_FMT; b.ilk_sira_no = 140;
        b.crc32 = kk_crc32(&b, offsetof(kkfs_segment_baslik_t, crc32));
        b.durum = KKFS_DURUM_ACIK; memset(b.ayrilmis, 0xFF, 3);
        KONTROL(f->prog(f, 3 * 4096, &b, sizeof(b)) == KK_ERR_POWER);
    }
    flash_sim_elektrik_ver(&sim);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 2);
    KONTROL(fs.sonraki_sira_no == 140);
    flash_sim_yok_et(&sim);

    /* 8) En yeni segmentin hiç kaydı yok: sıra numarası başlıktaki ilk_sira_no'dan devam etmeli */
    flash_sim_olustur(&sim, 16, 12);
    kkfs_format(f, T_FMT);
    t_dolu_segment(f, 1, 1, 1);
    t_segment_yaz(f, 2, 2, T_FMT, 128, KKFS_DURUM_ACIK);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 2);
    KONTROL(fs.yazma_ofseti == YUVA_OFSETI(0));
    KONTROL(fs.sonraki_sira_no == 128);

    /* 9) Segment tamamen dolu ama başlığı hâlâ "açık" (dolu işareti yazılamadan elektrik gitti) */
    for (uint32_t y = 0; y < 127; y++) t_kayit_yaz(f, 2, y, 128 + y);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 2);
    KONTROL(fs.yazma_ofseti == 4096);                     /* boş yuva yok = dolu */
    KONTROL(fs.sonraki_sira_no == 255);
    flash_sim_yok_et(&sim);

    /* 10) Dairesel log başa sarmış: en yeni segment en küçük sektör numarasında olabilir */
    flash_sim_olustur(&sim, 16, 13);
    kkfs_format(f, T_FMT);
    t_dolu_segment(f, 14, 9, 1000);
    t_dolu_segment(f, 15, 10, 1127);
    t_segment_yaz(f, 1, 11, T_FMT, 1254, KKFS_DURUM_ACIK);
    for (uint32_t y = 0; y < 3; y++) t_kayit_yaz(f, 1, y, 1254 + y);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 1);
    KONTROL(fs.segment_sira == 11);
    KONTROL(fs.sonraki_sira_no == 1257);

    /* 11) Süper blok bozuk ya da farklı boyutlu bir flash'a ait -> KK_ERR_CORRUPT */
    f->read(f, 0, &sb, sizeof(sb));
    sb.sektor_sayisi = 32;
    sb.crc32 = kk_crc32(&sb, offsetof(kkfs_superblok_t, crc32));
    f->erase(f, 0);
    f->prog(f, 0, &sb, sizeof(sb));
    KONTROL(kkfs_mount(&fs, f) == KK_ERR_CORRUPT);         /* CRC doğru ama boyut uyuşmuyor */
    flash_sim_yok_et(&sim);

    KONTROL(kkfs_mount(NULL, f) == KK_ERR_ARG);
}

/* ------------------------------------------------------------------ */
static kkfs_segment_baslik_t t_baslik_oku(const kk_flash_t *f, uint32_t sektor)
{
    kkfs_segment_baslik_t b;
    f->read(f, sektor * 4096, &b, sizeof(b));
    return b;
}

static kk_kayit_t t_kayit_oku(const kk_flash_t *f, uint32_t sektor, uint32_t yuva)
{
    kk_kayit_t k;
    f->read(f, sektor * 4096 + YUVA_OFSETI(yuva), &k, sizeof(k));
    return k;
}

static void test_ekle(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs, fs2;
    kk_kayit_t k;
    kkfs_segment_baslik_t b;
    int hepsi_ok;

    printf("[kkfs_ekle]\n");
    flash_sim_olustur(&sim, 16, 21);
    kkfs_format(f, T_FMT);

    /* Mount edilmeden ekleme yapılamaz */
    memset(&fs, 0, sizeof(fs));
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_ERR_ARG);
    KONTROL(kkfs_ekle(NULL, &k) == KK_ERR_ARG);

    /* 1) İlk kayıt: segment 1 açılmalı, kayıt yuva 0'a sıra no 1 ile yazılmalı */
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    k = ornek_kayit(0);
    k.sira_no = 999;                                    /* KKFS bunu kendi değeriyle ezmeli */
    KONTROL(kkfs_ekle(&fs, &k) == KK_OK);
    KONTROL(k.sira_no == 1);
    KONTROL(kk_kayit_gecerli(&k) == 1);                 /* mühürlenmiş olmalı */
    KONTROL(fs.aktif_sektor == 1);
    KONTROL(fs.segment_sira == 1);
    KONTROL(fs.yazma_ofseti == YUVA_OFSETI(1));
    KONTROL(fs.sonraki_sira_no == 2);

    b = t_baslik_oku(f, 1);
    KONTROL(b.sihir == KKFS_SIHIR);
    KONTROL(b.segment_sira == 1);
    KONTROL(b.ilk_sira_no == 1);
    KONTROL(b.ilk_zaman_s == k.zaman_s);
    KONTROL(b.silme_sayisi == 1);
    KONTROL(b.format_kimligi == T_FMT);
    KONTROL(b.durum == KKFS_DURUM_ACIK);
    KONTROL(b.crc32 == kk_crc32(&b, offsetof(kkfs_segment_baslik_t, crc32)));
    k = t_kayit_oku(f, 1, 0);
    KONTROL(kk_kayit_gecerli(&k) && k.sira_no == 1);

    /* 2) Yeniden açılış: mount, RAM'deki durumun aynısını flash'tan bulmalı */
    KONTROL(kkfs_mount(&fs2, f) == KK_OK);
    KONTROL(fs2.aktif_sektor == fs.aktif_sektor);
    KONTROL(fs2.yazma_ofseti == fs.yazma_ofseti);
    KONTROL(fs2.sonraki_sira_no == fs.sonraki_sira_no);
    KONTROL(fs2.segment_sira == fs.segment_sira);

    /* 3) Segmenti doldur (127 kayıt): durum "dolu" olmalı; 128. kayıt segment 2'yi açmalı */
    hepsi_ok = 1;
    for (int i = 0; i < 126; i++) {
        k = ornek_kayit(0);
        if (kkfs_ekle(&fs, &k) != KK_OK) hepsi_ok = 0;
    }
    KONTROL(hepsi_ok);
    KONTROL(fs.yazma_ofseti == 4096);
    KONTROL(t_baslik_oku(f, 1).durum == KKFS_DURUM_DOLU);
    KONTROL(t_kayit_oku(f, 1, 126).sira_no == 127);

    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_OK);
    KONTROL(k.sira_no == 128);
    KONTROL(fs.aktif_sektor == 2);
    KONTROL(fs.segment_sira == 2);
    b = t_baslik_oku(f, 2);
    KONTROL(b.segment_sira == 2 && b.ilk_sira_no == 128 && b.durum == KKFS_DURUM_ACIK);
    flash_sim_yok_et(&sim);

    /* 4) Dairesel kullanım: 4 sektörlük flash = 3 segment = 381 kayıt.
     *    382. kayıt sektör 1'i silip yeniden kullanmalı (en eski 127 kayıt gider). */
    flash_sim_olustur(&sim, 4, 22);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    hepsi_ok = 1;
    for (int i = 0; i < 382; i++) {
        k = ornek_kayit(0);
        if (kkfs_ekle(&fs, &k) != KK_OK) hepsi_ok = 0;
    }
    KONTROL(hepsi_ok);
    KONTROL(fs.aktif_sektor == 1);                      /* başa sardı */
    KONTROL(fs.segment_sira == 4);
    KONTROL(fs.sonraki_sira_no == 383);
    b = t_baslik_oku(f, 1);
    KONTROL(b.segment_sira == 4 && b.ilk_sira_no == 382);
    KONTROL(b.silme_sayisi == 2);                       /* sektör 1 ikinci kez silindi */
    KONTROL(sim.silme_sayisi[1] == 2 && sim.silme_sayisi[2] == 1 && sim.silme_sayisi[3] == 1);
    KONTROL(t_kayit_oku(f, 1, 0).sira_no == 382);

    KONTROL(kkfs_mount(&fs2, f) == KK_OK);              /* başa sarmış log da doğru bulunmalı */
    KONTROL(fs2.aktif_sektor == 1);
    KONTROL(fs2.sonraki_sira_no == 383);
    flash_sim_yok_et(&sim);

    /* 5) Kayıt yazılırken kesinti: yeniden açılışta sıra numarası atlamadan ve tekrar etmeden devam etmeli */
    flash_sim_olustur(&sim, 16, 23);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    for (int i = 0; i < 10; i++) { k = ornek_kayit(0); kkfs_ekle(&fs, &k); }
    flash_sim_kes(&sim, 5);
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_ERR_POWER);
    KONTROL(fs.takili == 0);                            /* hata sonrası yeniden mount zorunlu */
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_ERR_ARG);
    flash_sim_elektrik_ver(&sim);

    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.atlanan_yuva == 1);
    KONTROL(fs.sonraki_sira_no == 11);
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_OK);
    KONTROL(k.sira_no == 11);
    KONTROL(t_kayit_oku(f, 1, 11).sira_no == 11);       /* yuva 10 bozuk kaldı, 11'e yazıldı */
    flash_sim_yok_et(&sim);

    /* 6) Yeni segment açılırken (silme sırasında) kesinti */
    flash_sim_olustur(&sim, 16, 24);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    for (int i = 0; i < 127; i++) { k = ornek_kayit(0); kkfs_ekle(&fs, &k); }
    flash_sim_kes(&sim, 100);                           /* sıradaki sektörün silinmesi yarım kalacak */
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_ERR_POWER);
    flash_sim_elektrik_ver(&sim);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    KONTROL(fs.aktif_sektor == 1);                      /* yarım silinen sektör 2 yok sayıldı */
    KONTROL(fs.sonraki_sira_no == 128);
    k = ornek_kayit(0);
    KONTROL(kkfs_ekle(&fs, &k) == KK_OK);               /* sektör 2 yeniden silinip kullanılmalı */
    KONTROL(fs.aktif_sektor == 2 && k.sira_no == 128);
    flash_sim_yok_et(&sim);
}

/* ------------------------------------------------------------------ */
static int t_ekle_zaman(kkfs_t *fs, uint32_t zaman_s)
{
    kk_kayit_t k;
    memset(&k, 0, sizeof(k));
    k.tip = KK_TIP_ORNEK;
    k.zaman_s = zaman_s;
    return kkfs_ekle(fs, &k);
}

/* İki mount aynı durumu buldu mu? (istatistik alanları hariç) */
static int t_mount_ayni(const kkfs_t *a, const kkfs_t *b)
{
    return a->takili == b->takili && a->format_kimligi == b->format_kimligi &&
           a->aktif_sektor == b->aktif_sektor && a->yazma_ofseti == b->yazma_ofseti &&
           a->segment_sira == b->segment_sira && a->sonraki_sira_no == b->sonraki_sira_no &&
           a->en_eski_sektor == b->en_eski_sektor && a->segment_adedi == b->segment_adedi &&
           a->atlanan_yuva == b->atlanan_yuva;
}

/* Hızlı mount'u fs'e yapar, ayrıca tam taramalı mount yapıp karşılaştırır. 1: ikisi aynı */
static int t_iki_mount(kkfs_t *fs, const kk_flash_t *f)
{
    kkfs_t ref;
    int rc1 = kkfs_mount(fs, f);
    int rc2 = kkfs_mount_dogrusal(&ref, f);
    return rc1 == rc2 && (rc1 != KK_OK || t_mount_ayni(fs, &ref));
}

/* Okuyucuyla aralıktaki kayıtları sayar; ilk/son sıra no ve sıranın kesintisiz olup olmadığını döndürür */
static uint32_t t_oku_say(const kkfs_t *fs, uint32_t bas, uint32_t bit,
                          uint32_t *ilk, uint32_t *son, int *kesintisiz, kkfs_okuyucu_t *o_cikti)
{
    kkfs_okuyucu_t o;
    kk_kayit_t k;
    uint32_t adet = 0;
    *kesintisiz = 1; *ilk = 0; *son = 0;
    if (kkfs_okuyucu_ac(fs, &o, bas, bit) != KK_OK) return 0xFFFFFFFFu;
    while (kkfs_sonraki(&o, &k) == KK_OK) {
        if (adet == 0) *ilk = k.sira_no;
        else if (k.sira_no != *son + 1) *kesintisiz = 0;
        *son = k.sira_no;
        adet++;
    }
    if (o_cikti) *o_cikti = o;
    return adet;
}

static void test_okuma(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs, fs2;
    kkfs_okuyucu_t o;
    kk_kayit_t k;
    uint32_t ilk, son, adet;
    int kesintisiz, hepsi_ok;

    printf("[Okuma ve zaman sorgusu]\n");

    /* 1) Boş dosya sistemi: okunacak kayıt yok */
    flash_sim_olustur(&sim, 16, 31);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    KONTROL(fs.segment_adedi == 0 && fs.en_eski_sektor == 0);
    KONTROL(kkfs_okuyucu_ac(&fs, &o, 0, 0xFFFFFFFFu) == KK_OK);
    KONTROL(kkfs_sonraki(&o, &k) == KKFS_BITTI);

    /* 2) 300 kayıt: hepsi sırayla, eksiksiz okunmalı */
    hepsi_ok = 1;
    for (uint32_t i = 0; i < 300; i++) if (t_ekle_zaman(&fs, 1000 + i) != KK_OK) hepsi_ok = 0;
    KONTROL(hepsi_ok);
    KONTROL(fs.segment_adedi == 3 && fs.en_eski_sektor == 1);
    adet = t_oku_say(&fs, 0, 0xFFFFFFFFu, &ilk, &son, &kesintisiz, NULL);
    KONTROL(adet == 300 && ilk == 1 && son == 300 && kesintisiz);

    /* Mount, en eski segmenti ve segment sayısını aynı şekilde bulmalı */
    KONTROL(kkfs_mount(&fs2, f) == KK_OK);
    KONTROL(fs2.segment_adedi == 3 && fs2.en_eski_sektor == 1);
    flash_sim_yok_et(&sim);

    /* 3) Dairesel log başa sarmış: yalnızca hayatta kalan kayıtlar, en eskiden en yeniye */
    flash_sim_olustur(&sim, 4, 32);                    /* 3 segment */
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    for (uint32_t i = 0; i < 1000; i++) t_ekle_zaman(&fs, 1000 + i);
    /* 1000 kayıt = 8 segment açıldı; son 3'ü hayatta: segment 6, 7, 8 -> kayıt 636..1000 */
    KONTROL(fs.segment_adedi == 3);
    KONTROL(fs.segment_sira == 8);
    adet = t_oku_say(&fs, 0, 0xFFFFFFFFu, &ilk, &son, &kesintisiz, NULL);
    KONTROL(adet == 365 && ilk == 636 && son == 1000 && kesintisiz);
    KONTROL(kkfs_mount(&fs2, f) == KK_OK);
    KONTROL(fs2.en_eski_sektor == fs.en_eski_sektor && fs2.segment_adedi == 3);
    flash_sim_yok_et(&sim);

    /* 4) Zaman aralığı sorgusu */
    flash_sim_olustur(&sim, 16, 33);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    for (uint32_t i = 0; i < 1500; i++) t_ekle_zaman(&fs, 5000 + i);   /* kayıt n'nin zamanı: 4999 + n */

    adet = t_oku_say(&fs, 5600, 5609, &ilk, &son, &kesintisiz, NULL);
    KONTROL(adet == 10 && ilk == 601 && son == 610 && kesintisiz);

    adet = t_oku_say(&fs, 0, 5004, &ilk, &son, &kesintisiz, NULL);      /* baştan: ilk 5 kayıt */
    KONTROL(adet == 5 && ilk == 1 && son == 5);

    adet = t_oku_say(&fs, 6496, 0xFFFFFFFFu, &ilk, &son, &kesintisiz, NULL);   /* son 4 kayıt */
    KONTROL(adet == 4 && ilk == 1497 && son == 1500);

    adet = t_oku_say(&fs, 9000, 9999, &ilk, &son, &kesintisiz, NULL);   /* hiç kayıt yok */
    KONTROL(adet == 0);

    adet = t_oku_say(&fs, 5126, 5127, &ilk, &son, &kesintisiz, NULL);   /* segment sınırı: kayıt 127 ve 128 */
    KONTROL(adet == 2 && ilk == 127 && son == 128);

    /* Bozuk (yarım) kayıt okumada atlanmalı */
    flash_sim_kes(&sim, 7);
    KONTROL(t_ekle_zaman(&fs, 6500) == KK_ERR_POWER);
    flash_sim_elektrik_ver(&sim);
    kkfs_mount(&fs, f);
    KONTROL(t_ekle_zaman(&fs, 6500) == KK_OK);
    adet = t_oku_say(&fs, 6498, 0xFFFFFFFFu, &ilk, &son, &kesintisiz, NULL);
    KONTROL(adet == 3 && ilk == 1499 && son == 1501 && kesintisiz);   /* yarım yuva atlandı, numara boşluğu yok */
    flash_sim_yok_et(&sim);

    /* 5) İkili arama gerçekten O(log N) mi? W25Q64 boyutunda (2048 sektör) dolu bir flash */
    flash_sim_olustur(&sim, 2048, 34);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    hepsi_ok = 1;
    for (uint32_t i = 0; i < 2047u * 127u; i++) if (t_ekle_zaman(&fs, 100000 + i) != KK_OK) hepsi_ok = 0;
    KONTROL(hepsi_ok);
    KONTROL(fs.segment_adedi == 2047);
    adet = t_oku_say(&fs, 100000 + 123456, 100000 + 123465, &ilk, &son, &kesintisiz, &o);
    KONTROL(adet == 10 && ilk == 123457 && son == 123466 && kesintisiz);
    printf("  2047 segmentte zaman sorgusu: %lu baslik okundu (dogrusal arama: 2047)\n",
           (unsigned long)o.baslik_okuma);
    KONTROL(o.baslik_okuma <= 11);
    flash_sim_yok_et(&sim);

    KONTROL(kkfs_okuyucu_ac(NULL, &o, 0, 1) == KK_ERR_ARG);
}

/* ------------------------------------------------------------------ */
/* HIZLI MOUNT (ikili arama) - T12 */
static void test_mount_ikili(void)
{
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs;

    printf("[Hizli mount (ikili arama)]\n");

    /* 1) 2048 sektör (SD karttaki KKFS alanıyla aynı boyut). Farklı doluluklarda (başa sarma öncesi,
     *    tam sınırda, sonrası) hızlı mount tam taramayla AYNI sonucu bulmalı ve az başlık okumalı. */
    {
        static const uint32_t hedef_segment[] = { 1, 2, 3, 1000, 2046, 2047, 2048, 2049, 3000, 4094, 4095 };
        uint32_t yazilan = 0, en_cok_okuma = 0;
        int hepsi_ok = 1, ayni = 1, hepsi_ikili = 1;

        flash_sim_olustur(&sim, 2048, 41);
        kkfs_format(f, T_FMT);
        KONTROL(t_iki_mount(&fs, f));
        KONTROL(fs.mount_ikili == 0);                 /* hiç segment yok: tam taramaya dönülür */
        for (unsigned i = 0; i < sizeof(hedef_segment) / sizeof(hedef_segment[0]); i++) {
            uint32_t hedef_kayit = (hedef_segment[i] - 1u) * 127u + 5u;   /* o segmentin 5. kaydına kadar */
            while (yazilan < hedef_kayit) {
                if (t_ekle_zaman(&fs, 1000 + yazilan) != KK_OK) hepsi_ok = 0;
                yazilan++;
            }
            if (!t_iki_mount(&fs, f)) ayni = 0;
            if (fs.segment_sira != hedef_segment[i]) ayni = 0;
            if (!fs.mount_ikili) hepsi_ikili = 0;
            if (fs.mount_baslik_okuma > en_cok_okuma) en_cok_okuma = fs.mount_baslik_okuma;
        }
        KONTROL(hepsi_ok);
        KONTROL(ayni);
        KONTROL(hepsi_ikili);
        printf("  2047 segment, 11 doluluk seviyesi: en cok %lu baslik okundu (tam tarama: 2047)\n",
               (unsigned long)en_cok_okuma);
        KONTROL(en_cok_okuma <= 16);
        flash_sim_yok_et(&sim);
    }

    /* 2) Bozuk başlık: 39 segment sektörünün her biri TEK TEK bozulur (başlığın sıra alanına 0 yazılır,
     *    CRC tutmaz). Hızlı mount ya bunu fark edip tam taramaya dönmeli ya da yine aynı sonucu bulmalı.
     *    İki durumda da en yeni segment sektör 25'te: ikili arama bozuk sektörlerin üzerinden geçsin.
     *    Başa sarmamış: 25 segment. Başa sarmış: 2 tam tur + 25 = 103 segment. */
    for (int sarmis = 0; sarmis <= 1; sarmis++) {
        uint32_t kayit = (sarmis ? 102u : 24u) * 127u + 10u;
        unsigned ayni_adet = 0, donus = 0;
        for (uint32_t bozuk = 1; bozuk < 40; bozuk++) {
            uint32_t sifir = 0;
            flash_sim_olustur(&sim, 40, 50 + bozuk);
            kkfs_format(f, T_FMT);
            kkfs_mount(&fs, f);
            for (uint32_t i = 0; i < kayit; i++) t_ekle_zaman(&fs, 1000 + i);
            f->prog(f, bozuk * f->sector_size + offsetof(kkfs_segment_baslik_t, segment_sira), &sifir, 4);
            if (t_iki_mount(&fs, f) && fs.segment_sira >= 24u) ayni_adet++;
            if (!fs.mount_ikili) donus++;
            flash_sim_yok_et(&sim);
        }
        KONTROL(ayni_adet == 39);
        KONTROL(donus >= 1);                          /* en azından sektör 1 bozukken dönülmüş olmalı */
        printf("  %s: 39 sektor tek tek bozuldu, sonuc %u/39 tam taramayla ayni (%u kez tam taramaya donuldu)\n",
               sarmis ? "basa sarmis log" : "basa sarmamis log", ayni_adet, donus);
    }
}

/* ------------------------------------------------------------------ */
/* RING BUFFER */

static kk_kayit_t t_isaretli(uint32_t isaret)
{
    kk_kayit_t k;
    memset(&k, 0, sizeof(k));
    k.tip = KK_TIP_ORNEK;
    k.sira_no = isaret;          /* tampon testlerinde sıra no'yu "işaret" olarak kullanıyoruz */
    return k;
}

static void test_ringbuf(void)
{
    static ringbuf_t rb;
    kk_kayit_t k;
    int hepsi_ok;
    uint32_t i;

    printf("[Ring buffer]\n");

    /* 1) Boş tampon */
    rb_baslat(&rb);
    KONTROL(rb_doluluk(&rb) == 0);
    KONTROL(rb_al(&rb, &k) == 0);

    /* 2) İlk giren ilk çıkar (FIFO) */
    hepsi_ok = 1;
    for (i = 1; i <= 10; i++) { k = t_isaretli(i); if (!rb_koy(&rb, &k)) hepsi_ok = 0; }
    KONTROL(hepsi_ok && rb_doluluk(&rb) == 10);
    for (i = 1; i <= 10; i++) { if (!rb_al(&rb, &k) || k.sira_no != i) hepsi_ok = 0; }
    KONTROL(hepsi_ok && rb_doluluk(&rb) == 0);

    /* 3) Dolu tampon: 65. kayıt reddedilmeli ve sayılmalı, eldekiler bozulmamalı */
    rb_baslat(&rb);
    hepsi_ok = 1;
    for (i = 1; i <= RB_KAPASITE; i++) { k = t_isaretli(i); if (!rb_koy(&rb, &k)) hepsi_ok = 0; }
    KONTROL(hepsi_ok);
    k = t_isaretli(999);
    KONTROL(rb_koy(&rb, &k) == 0);
    KONTROL(rb.kayip == 1);
    KONTROL(rb.en_yuksek == RB_KAPASITE);
    for (i = 1; i <= RB_KAPASITE; i++) { if (!rb_al(&rb, &k) || k.sira_no != i) hepsi_ok = 0; }
    KONTROL(hepsi_ok);
    KONTROL(rb_al(&rb, &k) == 0);                       /* 999 tampona hiç girmedi */

    /* 4) Sayaçlar uint32_t sınırını aşıp 0'a dönerken de doğru çalışmalı */
    rb_baslat(&rb);
    rb.bas = rb.son = 0xFFFFFFF0u;                      /* taşmaya 16 adım kala */
    hepsi_ok = 1;
    for (i = 1; i <= 50; i++) {                         /* koy-koy-al: sayaçlar 0'ı geçecek */
        kk_kayit_t a = t_isaretli(2 * i - 1), b = t_isaretli(2 * i);
        rb_koy(&rb, &a); rb_koy(&rb, &b);
        if (!rb_al(&rb, &k) || k.sira_no != i) hepsi_ok = 0;
    }
    KONTROL(hepsi_ok);
    KONTROL(rb.bas < 0x100u);                           /* gerçekten taştı mı */
    KONTROL(rb_doluluk(&rb) == 50);                     /* bas - son taşmadan sonra da doğru */
    for (i = 51; i <= 100; i++) { if (!rb_al(&rb, &k) || k.sira_no != i) hepsi_ok = 0; }
    KONTROL(hepsi_ok && rb_doluluk(&rb) == 0);

    /* 5) Rastgele sırayla üretici/tüketici adımları (kesmenin her an gelebilmesini taklit eder):
     *    hiçbir kayıt sessizce kaybolmamalı, sıra hiç bozulmamalı */
    {
        uint32_t rng = 77, uretilen = 0, alinan = 0, son_alinan = 0;
        int sira_dogru = 1;
        rb_baslat(&rb);
        for (uint32_t adim = 0; adim < 1000000u; adim++) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            if ((rng & 0xFF) < 130) {                    /* üretici biraz daha sık: tampon zaman zaman dolsun */
                k = t_isaretli(++uretilen);
                rb_koy(&rb, &k);
            } else if (rb_al(&rb, &k)) {
                if (k.sira_no <= son_alinan) sira_dogru = 0;
                son_alinan = k.sira_no;
                alinan++;
            }
        }
        KONTROL(sira_dogru);
        KONTROL(uretilen == alinan + rb_doluluk(&rb) + rb.kayip);   /* her kayıt hesapta */
        KONTROL(rb.kayip > 0);                                       /* senaryo gerçekten dolmayı denedi */
    }
}

/* T5: Tampon boyutu yeterli mi? Zamana dayalı simülasyon (1 adım = 10 ms).
 *   Üretici: her adımda 1 kayıt (olay modu, 100 Hz).
 *   Tüketici: boştayken tampondaki her şeyi KKFS'ye yazar; ancak bir kayıt yeni segment açtırırsa
 *   (sektör silme) EN KÖTÜ durum varsayılır: 400 ms = 40 adım boyunca meşgul kalır. */
static void test_tampon_boyutu(void)
{
    static ringbuf_t rb;
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs;
    kk_kayit_t k;
    uint32_t mesgul_bitis = 0, silme_adedi = 0;
    const uint32_t ADIM = 200000u;                     /* 2000 s = ~33 dakika */
    const uint32_t SILME_ADIM = 40u;                   /* 400 ms / 10 ms */

    printf("[Tampon boyutu (T5): 100 Hz, her silme 400 ms]\n");
    flash_sim_olustur(&sim, 64, 41);
    kkfs_format(f, T_FMT);
    kkfs_mount(&fs, f);
    rb_baslat(&rb);

    for (uint32_t t = 0; t < ADIM; t++) {
        /* Kesme: her 10 ms'de bir kayıt üret */
        memset(&k, 0, sizeof(k));
        k.tip = KK_TIP_ORNEK;
        k.zaman_s = 1792000000u + t / 100u;
        rb_koy(&rb, &k);

        /* Ana döngü: meşgul değilse tamponu boşalt */
        while (t >= mesgul_bitis && rb_al(&rb, &k)) {
            uint32_t onceki_segment = fs.segment_sira;
            kkfs_ekle(&fs, &k);
            if (fs.segment_sira != onceki_segment) {   /* bu kayıt sektör sildirdi */
                silme_adedi++;
                mesgul_bitis = t + SILME_ADIM;
            }
        }
    }

    printf("  %lu kayit uretildi, %lu sektor silme (her biri 400 ms varsayildi)\n",
           (unsigned long)ADIM, (unsigned long)silme_adedi);
    printf("  en yuksek doluluk: %lu / %lu yuva, kayip: %lu\n",
           (unsigned long)rb.en_yuksek, (unsigned long)RB_KAPASITE, (unsigned long)rb.kayip);
    KONTROL(rb.kayip == 0);
    KONTROL(rb.en_yuksek <= RB_KAPASITE);
    KONTROL(rb.en_yuksek >= SILME_ADIM);               /* simülasyon gerçekten en kötü durumu yaşadı */
    flash_sim_yok_et(&sim);
}

/* ------------------------------------------------------------------ */
/* SD ADAPTÖRÜ: flash kuralları SD bloklarının üzerinde doğru taklit ediliyor mu? */
static void test_sdflash(void)
{
    static sd_sim_t sd;
    static kk_sdflash_t a;
    const kk_flash_t *f = &a.flash;
    uint8_t b, veri[40], ham[SD_SIM_BLOK];
    kkfs_t fs;
    int hepsi_ok;
    uint32_t yazma_once;

    printf("[SD adaptoru]\n");
    sd_sim_olustur(&sd, 1000, SD_YIRTIK_ATOMIK, 51);

    /* Parametre kontrolleri */
    KONTROL(kk_sdflash_baslat(NULL, &sd.blok, 0, 16) == KK_ERR_ARG);
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, 0, 2) == KK_ERR_ARG);          /* < 3 sektör */
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, 900, 16) == KK_ERR_ARG);       /* karta sığmıyor (900+128 > 1000) */
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, 100, 16) == KK_OK);
    KONTROL(f->page_size == 512 && f->sector_size == 4096 && f->sector_count == 16);

    /* Kural 2: silme -> 0xFF (kart başlangıçta çöp doluydu) */
    KONTROL(f->erase(f, 0) == KK_OK);
    KONTROL(f->read(f, 0, &b, 1) == KK_OK && b == 0xFF);
    KONTROL(f->read(f, 4095, &b, 1) == KK_OK && b == 0xFF);

    /* Kural 1: yazma = AND */
    b = 0xF0; KONTROL(f->prog(f, 10, &b, 1) == KK_OK);
    b = 0x0F; KONTROL(f->prog(f, 10, &b, 1) == KK_OK);
    KONTROL(f->read(f, 10, &b, 1) == KK_OK && b == 0x00);

    /* Adres eşlemesi: KKFS adresi 0 = karttaki 100. blok */
    sd.blok.oku(&sd.blok, 100, ham);
    KONTROL(ham[10] == 0x00 && ham[11] == 0xFF);

    /* Sayfa (blok) sınırını aşan yazma reddedilmeli, hiçbir şey yazılmamalı */
    memset(veri, 0x00, sizeof(veri));
    KONTROL(f->prog(f, 500, veri, 20) == KK_ERR_ARG);
    KONTROL(f->read(f, 500, &b, 1) == KK_OK && b == 0xFF);

    /* Blok sınırını aşan OKUMA serbest: 2 bloktan parça parça okunmalı */
    for (uint32_t i = 0; i < 40; i++) veri[i] = (uint8_t)i;
    f->prog(f, 492, veri, 20);
    f->prog(f, 512, veri + 20, 20);
    memset(veri, 0xAA, sizeof(veri));
    KONTROL(f->read(f, 492, veri, 40) == KK_OK);
    hepsi_ok = 1;
    for (uint32_t i = 0; i < 40; i++) if (veri[i] != (uint8_t)i) hepsi_ok = 0;
    KONTROL(hepsi_ok);

    /* İçeriği değiştirmeyen yazma (0xFF yazmak) karta gitmemeli: SD'yi boşuna yıpratmamak için */
    yazma_once = sd.yazilan_blok;
    b = 0xFF; KONTROL(f->prog(f, 1000, &b, 1) == KK_OK);
    KONTROL(sd.yazilan_blok == yazma_once && a.atlanan_yazma == 1);

    /* Sınır dışı */
    KONTROL(f->erase(f, 16) == KK_ERR_ARG);
    KONTROL(f->read(f, 16 * 4096, &b, 1) == KK_ERR_ARG);

    /* Uçtan uca: çöp dolu kart -> format -> 1.000 kayıt -> yeniden açılış -> hepsi okunmalı */
    KONTROL(kkfs_format(f, T_FMT) == KK_OK);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    hepsi_ok = 1;
    for (uint32_t i = 0; i < 1000; i++) if (t_ekle_zaman(&fs, 5000 + i) != KK_OK) hepsi_ok = 0;
    KONTROL(hepsi_ok);
    KONTROL(kkfs_mount(&fs, f) == KK_OK);
    {
        uint32_t ilk, son; int kesintisiz;
        uint32_t adet = t_oku_say(&fs, 0, 0xFFFFFFFFu, &ilk, &son, &kesintisiz, NULL);
        KONTROL(adet == 1000 && ilk == 1 && son == 1000 && kesintisiz);
        adet = t_oku_say(&fs, 5600, 5609, &ilk, &son, &kesintisiz, NULL);
        KONTROL(adet == 10 && ilk == 601 && son == 610);
    }
    printf("  1000 kayit: %lu blok okundu (+%lu onbellekten), %lu blok yazildi (kayit basina ~%lu yazma)\n",
           (unsigned long)a.okunan_blok, (unsigned long)a.onbellek_isabet, (unsigned long)a.yazilan_blok,
           (unsigned long)((a.yazilan_blok + 500u) / 1000u));
    sd_sim_yok_et(&sd);
}

/* SD ADAPTÖRÜNÜN ÖNBELLEĞİ: aynı blok yeniden okunurken karta gidilmemeli, ama önbellek hiçbir durumda
 * kartta olmayan (bayat ya da yazılamamış) veri VERMEMELİ. Çöp modeli kullanılır: yarıda kalan yazma
 * bloğu tamamen bozar, böylece önbellekteki veri ile kart kesinlikle farklı olur. */
static void test_sdflash_onbellek(void)
{
    static sd_sim_t sd;
    static kk_sdflash_t a;
    const kk_flash_t *f = &a.flash;
    uint8_t b, ham[SD_SIM_BLOK], v[SD_SIM_BLOK];
    uint32_t okuma_once;
    int hepsi_ok;

    printf("[SD adaptoru: onbellek]\n");
    sd_sim_olustur(&sd, 200, SD_YIRTIK_COP, 61);
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, 8, 16) == KK_OK);     /* KKFS adresi 0 = karttaki blok 8 */
    KONTROL(a.onbellek_blok == KK_SDFLASH_ONBELLEK_YOK);

    /* 1) Aynı bloktan iki okuma: karta yalnızca bir kez gidilir */
    okuma_once = sd.okunan_blok;
    KONTROL(f->read(f, 100, &b, 1) == KK_OK);
    KONTROL(f->read(f, 200, &b, 1) == KK_OK);
    KONTROL(sd.okunan_blok == okuma_once + 1 && a.onbellek_isabet == 1);

    /* 2) Silme + yazmadan sonra adaptörün verdiği içerik kartla aynı */
    KONTROL(f->erase(f, 1) == KK_OK);
    b = 0x5A; KONTROL(f->prog(f, 4096 + 7, &b, 1) == KK_OK);
    KONTROL(f->read(f, 4096, v, SD_SIM_BLOK) == KK_OK);
    sd.blok.oku(&sd.blok, 8 + 8, ham);
    KONTROL(memcmp(v, ham, SD_SIM_BLOK) == 0 && v[7] == 0x5A);

    /* 3) Yazma sırasında elektrik gider: tampon yazılamayan veriyi tutuyor, kartta çöp var.
     *    Elektrik yokken okuma başarısız olmalı; elektrik gelince okuma kartın GERÇEK içeriğini vermeli. */
    sd_sim_kes(&sd, 0);
    b = 0x00; KONTROL(f->prog(f, 4096 + 7, &b, 1) == KK_ERR_POWER);
    KONTROL(a.onbellek_blok == KK_SDFLASH_ONBELLEK_YOK);
    KONTROL(f->read(f, 4096, v, 1) == KK_ERR_POWER);
    sd_sim_elektrik_ver(&sd);
    KONTROL(f->read(f, 4096, v, SD_SIM_BLOK) == KK_OK);
    sd.blok.oku(&sd.blok, 8 + 8, ham);
    KONTROL(memcmp(v, ham, SD_SIM_BLOK) == 0);

    /* 4) Silme 3. blokta yarıda kalır: sektörün 8 bloğunun hepsi kartla aynı okunmalı */
    sd_sim_kes(&sd, 2);
    KONTROL(f->erase(f, 2) == KK_ERR_POWER);
    KONTROL(a.onbellek_blok == KK_SDFLASH_ONBELLEK_YOK);
    sd_sim_elektrik_ver(&sd);
    hepsi_ok = 1;
    for (uint32_t i = 0; i < 8; i++) {
        if (f->read(f, 2 * 4096 + i * SD_SIM_BLOK, v, SD_SIM_BLOK) != KK_OK) hepsi_ok = 0;
        sd.blok.oku(&sd.blok, 8 + 16 + i, ham);
        if (memcmp(v, ham, SD_SIM_BLOK) != 0) hepsi_ok = 0;
    }
    KONTROL(hepsi_ok);

    /* 5) Kart adaptörün dışından değiştirilirse önbellek bunu bilemez (beklenen); boşaltınca görülür */
    KONTROL(f->erase(f, 0) == KK_OK);
    KONTROL(f->read(f, 0, &b, 1) == KK_OK && b == 0xFF);          /* blok 0 önbellekte değil: karttan okundu */
    memset(ham, 0x33, sizeof(ham));
    sd.blok.yaz(&sd.blok, 8, ham);                                  /* adaptörün haberi olmadan */
    KONTROL(f->read(f, 0, &b, 1) == KK_OK && b == 0xFF);          /* önbellekten: eski içerik */
    kk_sdflash_onbellek_bosalt(&a);
    KONTROL(f->read(f, 0, &b, 1) == KK_OK && b == 0x33);          /* boşaltınca kartın yeni içeriği */

    sd_sim_yok_et(&sd);
}

/* ------------------------------------------------------------------ */
/* RASTGELE KESİNTİ TESTİ
 *
 * "Denetçi" (t_denetle) flash'ı KKFS'nin kodunu KULLANMADAN tarar: geçerli segmentleri
 * segment_sira'ya göre sıralar ve içlerindeki geçerli kayıtların sıra numaralarını toplar.
 * Her kaydın verisi sıra numarasından türetildiği için (t_veri_*) verinin doğruluğu da kontrol edilir. */

#define RK_SEKTOR      6u                         /* süper blok + 5 segment: sık sık başa sarsın */
#define RK_SEGMENT     (RK_SEKTOR - 1u)
#define RK_MAKS_KAYIT  (RK_SEGMENT * 127u)

static int16_t  t_veri_ax(uint32_t sira) { return (int16_t)(sira & 0x7FFF); }
static uint32_t t_veri_zaman(uint32_t sira) { return 1792000000u + sira * 7u; }

typedef struct {
    uint32_t sira[RK_MAKS_KAYIT];
    uint32_t adet;
    uint32_t segment_adedi; /* bu formatlamaya ait geçerli segment sayısı */
    int      sirali;      /* sıra numaraları kesin artan mı */
    int      veri_dogru;  /* her kaydın verisi sıra numarasıyla tutarlı mı */
} t_denetim_t;

static void t_denetle(const kk_flash_t *f, uint32_t format_kimligi, t_denetim_t *d)
{
    uint32_t sektorler[RK_SEKTOR], siralar[RK_SEKTOR], n = 0;

    d->adet = 0; d->sirali = 1; d->veri_dogru = 1;

    for (uint32_t s = 1; s < f->sector_count; s++) {
        kkfs_segment_baslik_t b = t_baslik_oku(f, s);
        if (b.sihir == KKFS_SIHIR && b.format_kimligi == format_kimligi &&
            b.crc32 == kk_crc32(&b, offsetof(kkfs_segment_baslik_t, crc32))) {
            /* segment_sira'ya göre sıralı yerleştir (eklemeli sıralama, en fazla 5 eleman) */
            uint32_t i = n++;
            while (i > 0 && siralar[i - 1] > b.segment_sira) {
                siralar[i] = siralar[i - 1]; sektorler[i] = sektorler[i - 1]; i--;
            }
            siralar[i] = b.segment_sira; sektorler[i] = s;
        }
    }
    d->segment_adedi = n;

    for (uint32_t i = 0; i < n; i++) {
        for (uint32_t y = 0; y < 127; y++) {
            kk_kayit_t k = t_kayit_oku(f, sektorler[i], y);
            if (!kk_kayit_gecerli(&k)) continue;
            if (d->adet > 0 && k.sira_no <= d->sira[d->adet - 1]) d->sirali = 0;
            if (k.ax != t_veri_ax(k.sira_no) || k.zaman_s != t_veri_zaman(k.sira_no)) d->veri_dogru = 0;
            if (d->adet < RK_MAKS_KAYIT) d->sira[d->adet++] = k.sira_no;
        }
    }
}

/* Kesinti testinin "ortam"ı: hangi bellek, elektrik nasıl kesilip verilir */
typedef struct {
    const kk_flash_t *f;
    void (*kes)(void *ctx, int32_t birim);
    void (*ver)(void *ctx);
    void *ctx;
    uint32_t butce_mod;                /* kesinti, 0..butce_mod-1 birim sonra */
} t_ortam_t;

typedef struct {
    unsigned k1, k2, k3, k4, k5, k6;
} t_ihlal_t;

static t_ihlal_t t_kesinti_dongusu(const t_ortam_t *o, uint32_t tur_sayisi, uint32_t tohum)
{
    static t_denetim_t d;              /* büyük yapı: yığın (stack) yerine statik bellekte */
    const kk_flash_t *f = o->f;
    kkfs_t fs;
    uint32_t rng = tohum;
    uint32_t onaylanan = 0;            /* KK_OK dönen en son kaydın sıra numarası */
    uint32_t toplam_yazilan = 0, atlanan_toplam = 0;
    unsigned ihlal_k1 = 0, ihlal_k2 = 0, ihlal_k3 = 0, ihlal_k4 = 0, ihlal_k5 = 0, ihlal_k6 = 0;
    uint32_t ikili_mount = 0, en_cok_baslik = 0;
    uint64_t toplam_baslik = 0;
    t_ihlal_t sonuc;

    kkfs_format(f, T_FMT);

    for (uint32_t tur = 0; tur < tur_sayisi; tur++) {
        /* Açılış */
        if (kkfs_mount(&fs, f) != KK_OK) { ihlal_k1++; break; }
        atlanan_toplam += fs.atlanan_yuva;

        /* K6: hızlı mount (ikili arama), tam taramalı mount ile birebir aynı durumu bulmalı */
        {
            kkfs_t ref;
            if (kkfs_mount_dogrusal(&ref, f) != KK_OK || !t_mount_ayni(&fs, &ref)) ihlal_k6++;
            if (fs.mount_ikili) ikili_mount++;
            toplam_baslik += fs.mount_baslik_okuma;
            if (fs.mount_baslik_okuma > en_cok_baslik) en_cok_baslik = fs.mount_baslik_okuma;
        }

        /* Denetim: K2, K3, K4 */
        t_denetle(f, T_FMT, &d);
        if (!d.sirali || !d.veri_dogru) ihlal_k3++;
        {
            uint32_t en_buyuk = d.adet ? d.sira[d.adet - 1] : 0;
            uint32_t beklenen_segment = fs.segment_sira < RK_SEGMENT - 1 ? fs.segment_sira : RK_SEGMENT - 1;
            int k2 = 1;

            if (fs.sonraki_sira_no != en_buyuk + 1) ihlal_k4++;

            if (en_buyuk < onaylanan) k2 = 0;                       /* (a) son onaylanan kayıt yerinde */
            for (uint32_t i = 1; i < d.adet; i++) {                  /* (b) numaralarda boşluk yok      */
                if (d.sira[i] != d.sira[i - 1] + 1) k2 = 0;
            }
            if (d.segment_adedi < beklenen_segment) k2 = 0;          /* (c) erken silinen segment yok   */
            if (!k2) ihlal_k2++;
        }
        {
            /* K5: okuyucu (kkfs_okuyucu_ac + kkfs_sonraki), denetçinin bulduğu kayıtların aynısını vermeli */
            uint32_t o_ilk, o_son;
            int o_kesintisiz;
            uint32_t o_adet = t_oku_say(&fs, 0, 0xFFFFFFFFu, &o_ilk, &o_son, &o_kesintisiz, NULL);
            if (o_adet != d.adet || !o_kesintisiz ||
                (o_adet > 0 && (o_ilk != d.sira[0] || o_son != d.sira[d.adet - 1]))) {
                ihlal_k5++;
            }
        }
        if (fs.sonraki_sira_no > onaylanan + 1) {
            onaylanan = fs.sonraki_sira_no - 1;    /* kesintide yazılıp KK_OK'u dönemeyen kayıt da kalıcı olmuş olabilir */
        }

        /* Rastgele bir süre sonra elektriği kes (flash: 0..9999 iş birimi, ~0..300 kayıt) */
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        o->kes(o->ctx, (int32_t)(rng % o->butce_mod));

        /* Elektrik gidene kadar kayıt yaz */
        for (;;) {
            kk_kayit_t k;
            uint32_t beklenen = fs.sonraki_sira_no;
            memset(&k, 0, sizeof(k));
            k.tip     = KK_TIP_ORNEK;
            k.ax      = t_veri_ax(beklenen);
            k.zaman_s = t_veri_zaman(beklenen);
            k.isik    = (uint16_t)tur;   /* her turda farklı: kesintiden sonra aynı sıra no'lu kayıt
                                            tekrar yazılırken içeriği yarım kalandan FARKLI olsun
                                            (gerçekte sensör değerleri de farklı olurdu) */
            if (kkfs_ekle(&fs, &k) != KK_OK) break;
            onaylanan = k.sira_no;
            toplam_yazilan++;
        }
        o->ver(o->ctx);
    }

    printf("  %lu kesinti, %lu kayit onaylandi, %lu segment acildi, %lu yarim kayit atlandi\n",
           (unsigned long)tur_sayisi, (unsigned long)toplam_yazilan,
           (unsigned long)fs.segment_sira, (unsigned long)atlanan_toplam);
    printf("  ihlaller: K1=%u K2=%u K3=%u K4=%u K5=%u K6=%u\n",
           ihlal_k1, ihlal_k2, ihlal_k3, ihlal_k4, ihlal_k5, ihlal_k6);
    printf("  hizli mount: %lu / %lu acilista ikili arama yetti, ortalama %.1f, en cok %lu baslik okundu\n",
           (unsigned long)ikili_mount, (unsigned long)tur_sayisi,
           (double)toplam_baslik / tur_sayisi, (unsigned long)en_cok_baslik);
    sonuc.k1 = ihlal_k1; sonuc.k2 = ihlal_k2; sonuc.k3 = ihlal_k3; sonuc.k4 = ihlal_k4; sonuc.k5 = ihlal_k5;
    sonuc.k6 = ihlal_k6;
    return sonuc;
}

static void t_flash_kes(void *ctx, int32_t birim) { flash_sim_kes((flash_sim_t *)ctx, birim); }
static void t_flash_ver(void *ctx)                { flash_sim_elektrik_ver((flash_sim_t *)ctx); }
static void t_sd_kes(void *ctx, int32_t birim)    { sd_sim_kes((sd_sim_t *)ctx, birim); }
static void t_sd_ver(void *ctx)                   { sd_sim_elektrik_ver((sd_sim_t *)ctx); }

static void t_ihlalsiz_olmali(t_ihlal_t i)
{
    KONTROL(i.k1 == 0);
    KONTROL(i.k2 == 0);
    KONTROL(i.k3 == 0);
    KONTROL(i.k4 == 0);
    KONTROL(i.k5 == 0);
    KONTROL(i.k6 == 0);
}

/* T2: KKFS doğrudan (simüle) flash üzerinde */
static void test_rastgele_kesinti(uint32_t tur_sayisi, uint32_t tohum)
{
    flash_sim_t sim;
    t_ortam_t o;

    printf("[Rastgele kesinti: %lu tur, tohum %lu]\n", (unsigned long)tur_sayisi, (unsigned long)tohum);
    flash_sim_olustur(&sim, RK_SEKTOR, tohum);
    o.f = &sim.flash; o.kes = t_flash_kes; o.ver = t_flash_ver; o.ctx = &sim; o.butce_mod = 10000u;
    t_ihlalsiz_olmali(t_kesinti_dongusu(&o, tur_sayisi, tohum));
    flash_sim_yok_et(&sim);
}

/* T11: KKFS, SD adaptörü üzerinden (simüle) SD kartta. Kesinti birimi = blok yazma.
 * Döndürdüğü ihlal sayıları, yırtılma modeline göre değerlendirilir. */
#define RK_SD_BAS_BLOK  16u                    /* KKFS alanı kartın 16. bloğundan başlasın */

static t_ihlal_t t_sd_kesinti(sd_yirtik_t model, const char *ad, uint32_t tur_sayisi, uint32_t tohum,
                              uint32_t *yirtik)
{
    static sd_sim_t sd;
    static kk_sdflash_t a;
    t_ortam_t o;
    t_ihlal_t sonuc;

    printf("[SD kesinti (%s): %lu tur, tohum %lu]\n", ad, (unsigned long)tur_sayisi, (unsigned long)tohum);
    sd_sim_olustur(&sd, RK_SD_BAS_BLOK + RK_SEKTOR * 8u + 8u, model, tohum);
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, RK_SD_BAS_BLOK, RK_SEKTOR) == KK_OK);
    o.f = &a.flash; o.kes = t_sd_kes; o.ver = t_sd_ver; o.ctx = &sd; o.butce_mod = 400u;
    sonuc = t_kesinti_dongusu(&o, tur_sayisi, tohum);
    printf("  %lu blok yazildi, %lu blok kesinti aninda yarim kaldi\n",
           (unsigned long)sd.yazilan_blok, (unsigned long)sd.yirtik_blok);
    *yirtik = sd.yirtik_blok;
    sd_sim_yok_et(&sd);
    return sonuc;
}

/* ------------------------------------------------------------------ */
/* OLAY ALGILAMA ve ÖN-TETİK TAMPONU (T14)
 * Örneğin numarası zaman alanlarında taşınır: hangi örneğin geldiği böyle denetlenir. */
static int t_olay_koy(olay_t *o, uint32_t n, int16_t ax, int16_t ay, int16_t az)
{
    olay_ornek_t s;
    s.ax = ax; s.ay = ay; s.az = az;
    s.zaman_s = n; s.zaman_ms = (uint16_t)(n % 1000u);
    return olay_ornek_koy(o, &s);
}

static void test_olay(void)
{
    static olay_t o;
    olay_ornek_t s;
    int tetik_mi, tetik, hepsi_ok;
    uint32_t n, adet, ilk, son, rng = 5;

    printf("[Olay algilama (T14)]\n");

    /* 1) Durgun kart + gürültü (+-100 mg), 100 s: hiç tetik yok */
    olay_baslat(&o);
    tetik = 0;
    for (n = 0; n < 10000u; n++) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        tetik += t_olay_koy(&o, n, (int16_t)(rng % 3333u) - 1666, 1000, -17450);
    }
    KONTROL(tetik == 0 && !olay_al(&o, &s, &tetik_mi));

    /* 2) Elle eğme: 1 s içinde 0 -> 1 g (yavaş değişim) tetiklememeli */
    olay_baslat(&o);
    tetik = 0;
    for (n = 0; n < 300u; n++) {
        int32_t x = n < 100u ? 0 : n < 200u ? (int32_t)(n - 100u) * 167 : 16700;
        tetik += t_olay_koy(&o, n, (int16_t)x, 0, (int16_t)(-16700 + x));
    }
    KONTROL(tetik == 0);

    /* 3) Isınma: ilk 0,5 s'de darbe tetiklemez */
    olay_baslat(&o);
    for (n = 0; n < 20u; n++) t_olay_koy(&o, n, 0, 0, -16700);
    KONTROL(t_olay_koy(&o, 20, 20000, 0, -16700) == 0);

    /* 4) Darbe (1000. örnek, tek örneklik): pencere tam 800..1199, tetik 1000, sıra bozulmaz.
     *    Her eksende ve her iki yönde. */
    for (int eksen = 0; eksen < 6; eksen++) {
        int16_t v[3] = { 0, 0, 0 };
        int tetik_dogru = 0;
        v[eksen / 2] = (eksen & 1) ? -10000 : 10000;               /* 600 mg */
        olay_baslat(&o);
        adet = 0; ilk = 0; son = 0; hepsi_ok = 1; tetik = 0;
        for (n = 0; n < 2000u; n++) {
            tetik += n == 1000u ? t_olay_koy(&o, n, v[0], v[1], v[2]) : t_olay_koy(&o, n, 0, 0, 0);
            while (olay_al(&o, &s, &tetik_mi)) {
                if (adet == 0) ilk = s.zaman_s;
                else if (s.zaman_s != son + 1u) hepsi_ok = 0;
                son = s.zaman_s;
                adet++;
                if (tetik_mi) tetik_dogru = (s.zaman_s == 1000u);
            }
        }
        KONTROL(tetik == 1 && adet == 400 && ilk == 800 && son == 1199 && hepsi_ok && tetik_dogru);
        KONTROL(!o.aktif && o.ezilen == 0);
    }

    /* 5) Eşiğin hemen altı (480 mg) tetiklemez, hemen üstü (520 mg) tetikler */
    olay_baslat(&o);
    for (n = 0; n < 100u; n++) t_olay_koy(&o, n, 0, 0, 0);
    KONTROL(t_olay_koy(&o, 100, 8000, 0, 0) == 0);
    for (n = 101; n < 200u; n++) t_olay_koy(&o, n, 0, 0, 0);
    KONTROL(t_olay_koy(&o, 200, 8667, 0, 0) == 1);

    /* 6) Erken darbe: tetikten önce 200 örnek yoksa olan kadarı alınır */
    olay_baslat(&o);
    adet = 0;
    for (n = 0; n < 500u; n++) {
        t_olay_koy(&o, n, n == 60u ? 15000 : 0, 0, 0);
        while (olay_al(&o, &s, &tetik_mi)) adet++;
    }
    KONTROL(adet == 60 + 200);

    /* 7) 10 s süren sarsıntı: art arda olaylar; hiçbir örnek iki kez yazılmaz, arada boşluk kalmaz */
    olay_baslat(&o);
    adet = 0; son = 0; ilk = 0; hepsi_ok = 1;
    for (n = 0; n < 3000u; n++) {
        int sars = n >= 1000u && n < 2000u;
        t_olay_koy(&o, n, sars ? ((n & 1u) ? 15000 : -15000) : 0, 0, 0);
        while (olay_al(&o, &s, &tetik_mi)) {
            if (adet == 0) ilk = s.zaman_s;
            else if (s.zaman_s != son + 1u) hepsi_ok = 0;
            son = s.zaman_s;
            adet++;
        }
    }
    KONTROL(hepsi_ok && ilk == 800 && son >= 1999 && o.olay_adedi >= 5 && o.ezilen == 0);
    printf("  10 s surekli sarsinti: %lu olay, %lu ornek, tekrar/bosluk yok\n",
           (unsigned long)o.olay_adedi, (unsigned long)adet);

    /* 8) Ana döngü tetikten sonra 2 s takılırsa hiçbir örnek kaybolmamalı; 4 s takılırsa kayıp
     *    SAYILMALI ve bozuk / eski-yeni karışık örnek verilmemeli */
    for (int uzun = 0; uzun <= 1; uzun++) {
        uint32_t takil = uzun ? 400u : 200u;
        olay_baslat(&o);
        adet = 0; son = 0; hepsi_ok = 1;
        for (n = 0; n < 3000u; n++) {
            t_olay_koy(&o, n, n == 1000u ? 15000 : 0, 0, 0);
            if (n >= 1000u && n < 1000u + takil) continue;
            while (olay_al(&o, &s, &tetik_mi)) {
                if (s.zaman_s < 800u || s.zaman_s > 1199u || (adet > 0 && s.zaman_s != son + 1u)) hepsi_ok = 0;
                son = s.zaman_s;
                adet++;
            }
        }
        KONTROL(hepsi_ok && adet + o.ezilen == 400u);
        KONTROL(uzun ? o.ezilen > 0 : o.ezilen == 0);
    }

    /* 9) İptal (güç kesintisi): kalan sayılır, sonra yeni olay başlayabilir */
    olay_baslat(&o);
    for (n = 0; n <= 1000u; n++) t_olay_koy(&o, n, n == 1000u ? 15000 : 0, 0, 0);
    for (int i = 0; i < 50; i++) olay_al(&o, &s, &tetik_mi);
    KONTROL(olay_iptal(&o) == 151u && !o.aktif && olay_iptal(&o) == 0);
    for (n = 1001; n < 1500u; n++) t_olay_koy(&o, n, 0, 0, 0);
    KONTROL(t_olay_koy(&o, 1500, 15000, 0, 0) == 1);
}

/* Atomik ve önek modelleri: hiçbir ihlal olmamalı */
static void test_sd_atomik(uint32_t tur_sayisi, uint32_t tohum)
{
    uint32_t yirtik;
    t_ihlalsiz_olmali(t_sd_kesinti(SD_YIRTIK_ATOMIK, "atomik", tur_sayisi, tohum, &yirtik));
    KONTROL(yirtik == tur_sayisi);
}

static void test_sd_onek(uint32_t tur_sayisi, uint32_t tohum)
{
    uint32_t yirtik;
    t_ihlalsiz_olmali(t_sd_kesinti(SD_YIRTIK_ONEK, "onek", tur_sayisi, tohum, &yirtik));
}

/* Çöp modeli: SD kartın yarım bloğu tamamen bozduğu en kötü durum.
 * Bu bir gereksinim testi değil, ÖLÇÜMDÜR: sistemin bu varsayıma ne kadar bağımlı olduğunu gösterir. */
static void test_sd_cop(uint32_t tur_sayisi, uint32_t tohum)
{
    uint32_t yirtik;
    t_ihlal_t cop = t_sd_kesinti(SD_YIRTIK_COP, "cop - olcum", tur_sayisi, tohum, &yirtik);
    printf("  (cop modeli bir gereksinim degil, olcumdur: K2=%u kesintide onaylanmis veri kaybi)\n", cop.k2);
    KONTROL(cop.k3 == 0);                             /* çöp modelinde bile bozuk kayıt kabul edilmez */
    KONTROL(cop.k6 == 0);                             /* hızlı mount en kötü durumda bile tam taramayla aynı */
}

/* ------------------------------------------------------------------ */
/* ------------------------------------------------------------------ */
/* SD HATASINDAN KURTARMA (T15): yazma sırasında kart düşer (elektriği / teması gider), yeniden başlatılır,
 * KKFS yeniden bağlanır. Hata anındaki kayıt ne kaybolmalı ne de iki kez yazılmalı.
 * Karar kuralı uygulama.c'dekiyle aynıdır (sd_kurtar): mount sonrası sıra no ilerlediyse kayıt karttadır. */
static void test_sd_kurtarma(sd_yirtik_t model, const char *ad)
{
    static sd_sim_t sd;
    static kk_sdflash_t a;
    kkfs_t fs;
    kkfs_okuyucu_t o;
    kk_kayit_t k;
    uint32_t rng = 77, kartta = 0, yeniden = 0, adet = 0;
    int hepsi_ok = 1;
    const uint32_t ADET = 60000u;

    sd_sim_olustur(&sd, 8u * 600u + 32u, model, 71);
    KONTROL(kk_sdflash_baslat(&a, &sd.blok, 16, 600) == KK_OK);
    KONTROL(kkfs_format(&a.flash, T_FMT) == KK_OK && kkfs_mount(&fs, &a.flash) == KK_OK);

    for (uint32_t i = 1; i <= ADET; i++) {
        uint32_t sira = fs.sonraki_sira_no;
        memset(&k, 0, sizeof(k));
        k.tip = KK_TIP_ORNEK;
        k.zaman_s = i;                                 /* yük: her kayıt kendi numarasını taşır */
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        if (rng % 12u == 0) sd_sim_kes(&sd, (int32_t)(rng % 11u == 0 ? 3 : 0));
        while (kkfs_ekle(&fs, &k) != KK_OK) {
            sd_sim_elektrik_ver(&sd);
            if (kk_sdflash_baslat(&a, &sd.blok, 16, 600) != KK_OK || kkfs_mount(&fs, &a.flash) != KK_OK) { hepsi_ok = 0; break; }
            if (fs.sonraki_sira_no > sira) { kartta++; break; }     /* karta ulaşmış: yeniden yazma */
            yeniden++;
        }
    }
    sd_sim_elektrik_ver(&sd);
    KONTROL(hepsi_ok);
    KONTROL(kkfs_okuyucu_ac(&fs, &o, 0, 0xFFFFFFFFu) == KK_OK);
    while (kkfs_sonraki(&o, &k) == KK_OK) {
        adet++;
        if (k.zaman_s != adet || k.sira_no != adet) hepsi_ok = 0;   /* kayıp, tekrar ya da sıra hatası */
    }
    KONTROL(hepsi_ok && adet == ADET);
    KONTROL(yeniden > 1000u && (model == SD_YIRTIK_ONEK || kartta > 1000u));
    printf("  %s: %lu SD hatasi; %lu kez kayit kartta bulundu, %lu kez yeniden yazildi; %lu / %lu kayit tam ve tek\n",
           ad, (unsigned long)sd.yirtik_blok, (unsigned long)kartta, (unsigned long)yeniden,
           (unsigned long)adet, (unsigned long)ADET);
    sd_sim_yok_et(&sd);
}

/* ------------------------------------------------------------------ */
/* YIPRANMA DAĞILIMI (T8, gereksinim G7): sektörler eşit mi siliniyor?
 * İki sayı karşılaştırılır: simülatörün saydığı GERÇEK silme ve KKFS'nin segment başlığında tuttuğu sayı. */
static void test_yipranma(uint32_t kesinti_sayisi)
{
    enum { SEKTOR = 64, TUR = 50 };
    flash_sim_t sim;
    const kk_flash_t *f = &sim.flash;
    kkfs_t fs;
    kk_kayit_t k;
    uint32_t rng = 4242, en_az = 0xFFFFFFFFu, en_cok = 0, toplam = 0, fark_dag[5] = { 0 }, eksik = 0, basliksiz = 0;
    uint32_t kesilen = 0, yazilan = 0;

    flash_sim_olustur(&sim, SEKTOR, 91);
    KONTROL(kkfs_format(f, T_FMT) == KK_OK && kkfs_mount(&fs, f) == KK_OK);
    while (fs.segment_sira < (SEKTOR - 1u) * TUR) {
        if (kesilen < kesinti_sayisi && sim.butce < 0) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            flash_sim_kes(&sim, (int32_t)(rng % 10000u));
        }
        memset(&k, 0, sizeof(k));
        k.tip = KK_TIP_ORNEK;
        k.zaman_s = ++yazilan;
        if (kkfs_ekle(&fs, &k) != KK_OK) {
            kesilen++;
            flash_sim_elektrik_ver(&sim);
            if (kkfs_mount(&fs, f) != KK_OK) { KONTROL(0); break; }
        }
    }
    for (uint32_t s = 1; s < SEKTOR; s++) {
        uint32_t g = sim.silme_sayisi[s];
        toplam += g;
        if (g < en_az)  en_az = g;
        if (g > en_cok) en_cok = g;
    }
    for (uint32_t s = 1; s < SEKTOR; s++) {
        uint32_t g = sim.silme_sayisi[s];
        kkfs_segment_baslik_t b = t_baslik_oku(f, s);
        fark_dag[g - en_az > 4u ? 4u : g - en_az]++;
        if (b.sihir != KKFS_SIHIR) basliksiz++;
        else if (b.silme_sayisi != g) eksik++;
    }
    printf("  %lu kesinti, 63 sektor, %d tur: silme en az %lu, ortalama %.2f, en cok %lu (fark %lu)\n",
           (unsigned long)kesilen, TUR, (unsigned long)en_az, toplam / (double)(SEKTOR - 1), (unsigned long)en_cok,
           (unsigned long)(en_cok - en_az));
    printf("    en azdan fark -> sektor sayisi: 0:%lu 1:%lu 2:%lu 3:%lu 4+:%lu | basliktaki sayi gercekten farkli: %lu, basliksiz: %lu\n",
           (unsigned long)fark_dag[0], (unsigned long)fark_dag[1], (unsigned long)fark_dag[2], (unsigned long)fark_dag[3],
           (unsigned long)fark_dag[4], (unsigned long)eksik, (unsigned long)basliksiz);
    KONTROL(sim.silme_sayisi[0] == 1);                /* süper blok yalnızca formatta silinir */
    if (kesinti_sayisi == 0) {
        KONTROL(en_cok - en_az <= 1u);                /* G7 ölçütü */
        KONTROL(eksik == 0 && basliksiz == 0);
    }
    flash_sim_yok_et(&sim);
}

/* Bölümler birbirinden bağımsızdır. Argümansız: hepsi sırayla (resmi koşu).
 * "kkfs_test.exe 3" gibi: yalnızca o bölüm; 1..5 ayrı süreçlerde aynı anda çalıştırılabilir.
 * İkinci argüman kesinti testlerinin rastgelelik başlangıcıdır (tohum), verilmezse 2026 (T9: farklı tohumlar). */
int main(int argc, char **argv)
{
    int bolum = argc > 1 ? atoi(argv[1]) : 0;
    uint32_t tohum = argc > 2 ? (uint32_t)atoi(argv[2]) : 2026u;
    printf("=== KKFS PC testleri ===\n");
    if (bolum == 0 || bolum == 1) {
        test_crc();
        test_flash_kurallari();
        test_kayit();
        test_kesinti_yazma();
        test_kesinti_silme();
        test_format();
        test_mount();
        test_ekle();
        test_okuma();
        test_mount_ikili();
        test_ringbuf();
        test_tampon_boyutu();
        test_olay();
        test_sdflash();
        test_sdflash_onbellek();
        printf("[SD hatasindan kurtarma (T15)]\n");
        test_sd_kurtarma(SD_YIRTIK_ATOMIK, "atomik");
        test_sd_kurtarma(SD_YIRTIK_ONEK, "onek");
        printf("[Yipranma dagilimi (T8)]\n");
        test_yipranma(0);
        test_yipranma(2000);
    }
    if (bolum == 0 || bolum == 2) test_rastgele_kesinti(10000u, tohum);
    if (bolum == 0 || bolum == 3) test_sd_atomik(10000u, tohum);
    if (bolum == 0 || bolum == 4) test_sd_onek(10000u, tohum);
    if (bolum == 0 || bolum == 5) test_sd_cop(10000u, tohum);

    printf("\nSONUC: %u kontrol gecti, %u kontrol kaldi\n", gecen, kalan);
    return kalan == 0 ? 0 : 1;
}
