/*
 * test_main.c - KKFS'nin bilgisayarda çalışan testleri
 *
 * Her KONTROL satırı bir iddiadır. Doğruysa sessizce sayılır, yanlışsa dosya ve satır
 * numarasıyla birlikte ekrana yazılır. Program sonunda kaç iddianın tuttuğunu özetler.
 */
#include <stdio.h>
#include <string.h>
#include "kk_flash.h"
#include "kk_crc32.h"
#include "kk_kayit.h"
#include "flash_sim.h"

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
int main(void)
{
    printf("=== KKFS PC testleri ===\n");
    test_crc();
    test_flash_kurallari();
    test_kayit();
    test_kesinti_yazma();
    test_kesinti_silme();

    printf("\nSONUC: %u kontrol gecti, %u kontrol kaldi\n", gecen, kalan);
    return kalan == 0 ? 0 : 1;
}
