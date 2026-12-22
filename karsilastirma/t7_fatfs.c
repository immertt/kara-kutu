/*
 * t7_fatfs.c - T7 (PC): KKFS ile FatFs aynı sahte SD kartta, aynı 32 byte'lık kayıtlarla
 *
 *   1) Maliyet  : bir kaydı kalıcı yapmak için karta kaç blok yazılıyor / okunuyor?
 *   2) Kesinti  : rastgele anda elektrik giderse "yazıldı" denmiş kayıtlardan kaçı kayboluyor?
 *
 * FatFs üç biçimde denenir: her kayıtta f_sync, 10 kayıtta bir f_sync (1 s), hiç f_sync yok.
 * Kullanım: t7 <sistem> <model> <kesinti> <tohum>
 *   sistem: 0 KKFS, 1 FatFs her kayıt, 10 FatFs 10 kayıtta bir, 9999 FatFs f_sync'siz
 *   model : 0 atomik, 1 önek, 2 çöp (sd_sim.h)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kkfs.h"
#include "kk_sdflash.h"
#include "sd_sim.h"
#include "../uygulama/fatfs/ff.h"
#include "../uygulama/fatfs/diskio.h"

#define FAT_BLOK     540000u      /* ~264 MB: 4 KB kümeyle FAT32 olacak en küçük boy */
#define KKFS_SEKTOR  2048u        /* karttaki gerçek alan ile aynı */
#define DOSYA_EN_COK 260000u      /* kayıt: KKFS alanının kapasitesi (~8 MB) */
#define TUR_EN_COK   400u         /* kesinti en çok bu kadar blok yazma sonra */

static sd_sim_t sd;
static uint32_t rng;

static uint32_t rastgele(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

/* ---- FatFs'in altındaki disk ---- */
DSTATUS disk_initialize(BYTE d) { (void)d; return 0; }
DSTATUS disk_status(BYTE d)     { (void)d; return 0; }
DRESULT disk_read(BYTE d, BYTE *b, DWORD s, UINT n)
{
    (void)d;
    for (; n > 0; n--, s++, b += 512) if (sd.blok.oku(&sd.blok, s, b) != KK_OK) return RES_ERROR;
    return RES_OK;
}
DRESULT disk_write(BYTE d, const BYTE *b, DWORD s, UINT n)
{
    (void)d;
    for (; n > 0; n--, s++, b += 512) if (sd.blok.yaz(&sd.blok, s, b) != KK_OK) return RES_ERROR;
    return RES_OK;
}
DRESULT disk_ioctl(BYTE d, BYTE k, void *b)
{
    (void)d;
    if (k == GET_SECTOR_COUNT) *(DWORD *)b = FAT_BLOK;
    if (k == GET_BLOCK_SIZE)   *(DWORD *)b = 1;
    return RES_OK;
}

static void kayit_yap(kk_kayit_t *k, uint32_t no)
{
    memset(k, 0, sizeof(*k));
    k->tip = KK_TIP_ORNEK;
    k->zaman_s = no;                 /* içerik denetimi: kaçıncı kayıt olduğu */
    k->ax = (int16_t)(no * 7u);
}

/* ---- Ortak sayaçlar ---- */
static uint32_t kesinti, onayli_kayip_tur, onayli_kayip, acilamadi, bozuk, takildi, yazilan_kayit;
static uint64_t log_kaybi;           /* hacim/dosya kullanılamaz olunca giden, daha önce onaylanmış kayıtlar */
static uint64_t acilis_okuma;
static uint32_t acilis_okuma_en_cok, acilis_sayisi;

static void acilis_say(uint32_t once)
{
    uint32_t n = sd.okunan_blok - once;
    acilis_okuma += n;
    acilis_sayisi++;
    if (n > acilis_okuma_en_cok) acilis_okuma_en_cok = n;
}

/* ================= KKFS ================= */
static void kkfs_kos(uint32_t tur)
{
    static kk_sdflash_t a;
    kkfs_t fs;
    kk_kayit_t k;
    uint32_t onay = 0;               /* sıradaki kayıt numarası = onaylı kayıt sayısı */

    kk_sdflash_baslat(&a, &sd.blok, 0, KKFS_SEKTOR);
    if (kkfs_format(&a.flash, 1) != KK_OK || kkfs_mount(&fs, &a.flash) != KK_OK) exit(2);
    while (kesinti < tur) {
        sd_sim_kes(&sd, (int32_t)(rastgele() % TUR_EN_COK));
        for (;;) {
            kayit_yap(&k, onay);
            if (kkfs_ekle(&fs, &k) != KK_OK) break;
            onay++;
            yazilan_kayit++;
        }
        kesinti++;
        sd_sim_elektrik_ver(&sd);
        kk_sdflash_onbellek_bosalt(&a);
        uint32_t once = sd.okunan_blok;
        if (kkfs_mount(&fs, &a.flash) != KK_OK) {
            acilamadi++;
            log_kaybi += onay;
            kkfs_format(&a.flash, 1);
            kkfs_mount(&fs, &a.flash);
            onay = 0;
            continue;
        }
        acilis_say(once);
        /* Son iki segment okunur: numaralar ardışık mı, son onaylı kayıt yerinde mi? */
        kkfs_okuyucu_t o;
        uint32_t bas = onay > 200 ? onay - 200 : 0, var = 0, beklenen = bas;
        if (kkfs_okuyucu_ac(&fs, &o, bas, 0xFFFFFFFFu) == KK_OK) {
            while (kkfs_sonraki(&o, &k) == KK_OK) {
                if (k.ax != (int16_t)(k.zaman_s * 7u) || k.zaman_s < beklenen) bozuk++;
                beklenen = k.zaman_s + 1;
                if (k.zaman_s < onay) var++;
            }
        }
        if (var < onay - bas) { onayli_kayip_tur++; onayli_kayip += onay - bas - var; }
        onay = beklenen > onay ? beklenen : onay;      /* yetişmiş yarım kayıt */
    }
}

/* ================= FatFs ================= */
static FATFS hacim;
static FIL   dosya;

static void fat_kur(void)
{
    static BYTE is[4096];
    FRESULT r = f_mkfs("", FM_FAT32 | FM_SFD, 4096, is, sizeof(is));
    if (r != FR_OK || f_mount(&hacim, "", 1) != FR_OK || f_open(&dosya, "LOG.BIN", FA_CREATE_ALWAYS | FA_WRITE | FA_READ) != FR_OK
        || f_sync(&dosya) != FR_OK) {
        printf("FatFs kurulamadi (%d)\n", r);
        exit(2);
    }
}

static void fat_kos(uint32_t tur, uint32_t sync)
{
    kk_kayit_t k, d;
    UINT n;
    uint32_t onay = 0;

    fat_kur();
    while (kesinti < tur) {
        uint32_t sayac = 0;
        sd_sim_kes(&sd, (int32_t)(rastgele() % TUR_EN_COK));
        for (;;) {
            kayit_yap(&k, onay);
            if (f_write(&dosya, &k, sizeof(k), &n) != FR_OK || n != sizeof(k)) break;
            if (++sayac % sync == 0 && f_sync(&dosya) != FR_OK) break;
            onay++;                                    /* çağrı "başarılı" döndü */
            yazilan_kayit++;
        }
        if (!sd.kesik) {                               /* elektrik var ama FatFs artık yazamıyor (FAT zinciri bozuk) */
            takildi++;
            log_kaybi += onay;
            sd_sim_elektrik_ver(&sd);                  /* bekleyen kesinti planını iptal et */
            fat_kur();
            onay = 0;
            continue;
        }
        kesinti++;
        sd_sim_elektrik_ver(&sd);
        uint32_t once = sd.okunan_blok;
        memset(&hacim, 0, sizeof(hacim));
        if (f_mount(&hacim, "", 1) != FR_OK || f_open(&dosya, "LOG.BIN", FA_OPEN_EXISTING | FA_WRITE | FA_READ) != FR_OK
            || f_lseek(&dosya, f_size(&dosya)) != FR_OK) {
            acilamadi++;
            log_kaybi += onay;
            fat_kur();
            onay = 0;
            continue;
        }
        acilis_say(once);
        uint32_t var = (uint32_t)(f_size(&dosya) / sizeof(k));
        if (var < onay) { onayli_kayip_tur++; onayli_kayip += onay - var; }
        /* Sondaki 200 kaydın içeriği (ve her 10 kesintide bir bütün dosya) */
        uint32_t i = (kesinti % 10u == 0 || var < 200u) ? 0 : var - 200u, hata = 0;
        if (f_lseek(&dosya, (FSIZE_t)i * sizeof(k)) != FR_OK) hata = 1;
        for (; !hata && i < var; i++) {
            kayit_yap(&k, i);
            if (f_read(&dosya, &d, sizeof(d), &n) != FR_OK || n != sizeof(d) || memcmp(&k, &d, sizeof(k)) != 0) hata = 1;
        }
        if (hata) { bozuk++; log_kaybi += onay; fat_kur(); onay = 0; continue; }
        if (var >= DOSYA_EN_COK) { fat_kur(); onay = 0; continue; }      /* yeni dosya: KKFS alanı ile aynı boy */
        f_lseek(&dosya, (FSIZE_t)var * sizeof(k));
        onay = var;
    }
}

/* ================= Maliyet (kesintisiz) ================= */
static void maliyet(uint32_t sistem)
{
    enum { N = 100000 };
    static kk_sdflash_t a;
    static uint32_t dag[12];
    kkfs_t fs;
    kk_kayit_t k;
    UINT n;
    uint32_t en_cok = 0;

    if (sistem == 0) {
        kk_sdflash_baslat(&a, &sd.blok, 0, KKFS_SEKTOR);
        kkfs_format(&a.flash, 1);
        kkfs_mount(&fs, &a.flash);
    } else {
        fat_kur();
    }
    uint32_t y0 = sd.yazilan_blok, o0 = sd.okunan_blok;
    for (uint32_t i = 0; i < N; i++) {
        uint32_t y = sd.yazilan_blok;
        kayit_yap(&k, i);
        if (sistem == 0) {
            if (kkfs_ekle(&fs, &k) != KK_OK) exit(2);
        } else {
            if (f_write(&dosya, &k, sizeof(k), &n) != FR_OK) exit(2);
            if ((i + 1) % sistem == 0 && f_sync(&dosya) != FR_OK) exit(2);
        }
        y = sd.yazilan_blok - y;
        if (y > en_cok) en_cok = y;
        dag[y > 11 ? 11 : y]++;
    }
    printf("maliyet: %.3f blok yazma, %.3f blok okuma / kayit; tek kayitta en cok %lu yazma | dagilim",
           (sd.yazilan_blok - y0) / (double)N, (sd.okunan_blok - o0) / (double)N, (unsigned long)en_cok);
    for (int i = 0; i < 12; i++) if (dag[i]) printf(" %d:%lu", i, (unsigned long)dag[i]);
    printf("\n");
}

int main(int argc, char **argv)
{
    if (argc < 5) return 2;
    uint32_t sistem = (uint32_t)atoi(argv[1]), model = (uint32_t)atoi(argv[2]), tur = (uint32_t)atoi(argv[3]);
    static const char *ad[] = { "atomik", "onek", "cop" };
    rng = (uint32_t)atoi(argv[4]);
    if (sd_sim_olustur(&sd, FAT_BLOK, (sd_yirtik_t)model, rng) != KK_OK) return 2;
    if (sistem == 0) printf("KKFS"); else printf("FatFs f_sync/%lu", (unsigned long)sistem);
    printf(" | %s | ", ad[model]);
    if (tur == 0) { maliyet(sistem); return 0; }
    if (sistem == 0) kkfs_kos(tur); else fat_kos(tur, sistem);
    printf("%lu kesinti, %lu kayit | son kayitlarini kaybeden kesinti %lu (toplam %lu kayit) | hacim/dosya acilamadi %lu | "
           "kayit durdu %lu | icerik bozuk %lu | bu yuzden giden log %llu kayit | acilista okunan blok ort %.1f, en cok %lu\n",
           (unsigned long)kesinti, (unsigned long)yazilan_kayit, (unsigned long)onayli_kayip_tur, (unsigned long)onayli_kayip,
           (unsigned long)acilamadi, (unsigned long)takildi, (unsigned long)bozuk, (unsigned long long)log_kaybi,
           (double)acilis_okuma / (acilis_sayisi ? acilis_sayisi : 1), (unsigned long)acilis_okuma_en_cok);
    return 0;
}
