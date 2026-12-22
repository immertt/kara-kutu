/*
 * t7_hiz.c - T7: kayıt ekleme süresi, KKFS ve FatFs (R0.12c)
 *
 * Her sistemle T7_KAYIT kayıt tek tek eklenir, her eklemenin süresi ölçülür:
 *   KKFS                 : kkfs_ekle döndüğünde kayıt SD kartta
 *   FatFs, her kayıtta   : f_write + f_sync, döndüğünde kayıt SD kartta (KKFS'nin dengi)
 *   FatFs, 10 kayıtta bir: elektrik giderse son 1 saniyeye kadar kayıt kaybolur
 *   FatFs, f_sync'siz    : dosya kapanana kadar yazılanlar kesintide kaybolur
 */
#include <stdio.h>
#include <string.h>
#include "t7_hiz.h"
#include "kkfs.h"
#include "kk_sdflash.h"
#include "fatfs/ff.h"
#include "fatfs/diskio.h"

#define T7_KAYIT  3000u
#define YUL(x)    ((unsigned long)(x))

static const kk_blok_t *t7_kart;
static uint32_t t7_bas, t7_blok, yazilan_blok;

/* ---- FatFs'in altındaki disk: test alanı ---- */
DSTATUS disk_initialize(BYTE d) { (void)d; return 0; }
DSTATUS disk_status(BYTE d)     { (void)d; return 0; }

DRESULT disk_read(BYTE d, BYTE *b, DWORD s, UINT n)
{
  (void)d;
  if (s + n > t7_blok) return RES_PARERR;
  for (; n > 0; n--, s++, b += 512)
    if (t7_kart->oku(t7_kart, t7_bas + s, b) != KK_OK) return RES_ERROR;
  return RES_OK;
}

DRESULT disk_write(BYTE d, const BYTE *b, DWORD s, UINT n)
{
  (void)d;
  if (s + n > t7_blok) return RES_PARERR;            /* alan dışına asla yazma */
  for (; n > 0; n--, s++, b += 512)
  {
    if (t7_kart->yaz(t7_kart, t7_bas + s, b) != KK_OK) return RES_ERROR;
    yazilan_blok++;
  }
  return RES_OK;
}

DRESULT disk_ioctl(BYTE d, BYTE komut, void *b)
{
  (void)d;
  if (komut == GET_SECTOR_COUNT) *(DWORD *)b = t7_blok;
  if (komut == GET_BLOCK_SIZE)   *(DWORD *)b = 1;
  return RES_OK;
}

static void kayit_yap(kk_kayit_t *k, uint32_t no)
{
  memset(k, 0, sizeof(*k));
  k->tip = KK_TIP_ORNEK;
  k->zaman_s = no;
}

/* f_sync araligi: 0 = KKFS, 1 = her kayıt, 10 = 10 kayıtta bir, > T7_KAYIT = hiç */
static int olc(const char *ad, uint32_t sync, uint32_t (*saat)(void), uint32_t us_tik)
{
  static kk_sdflash_t sd;
  static FATFS hacim;
  static FIL dosya;
  static BYTE is[512];
  kkfs_t fs;
  kk_kayit_t k, d;
  UINT n;
  uint32_t dag[6] = { 0 }, en_az = 0xFFFFFFFFu, en_cok = 0, i;
  uint64_t toplam = 0;
  int rc;

  if (sync == 0)
  {
    rc = kk_sdflash_baslat(&sd, t7_kart, t7_bas, t7_blok / 8u);
    if (rc == KK_OK) rc = kkfs_format(&sd.flash, 7u);
    if (rc == KK_OK) rc = kkfs_mount(&fs, &sd.flash);
    yazilan_blok = sd.yazilan_blok;
  }
  else
  {
    rc = f_mkfs("", FM_FAT | FM_SFD, 1024, is, sizeof(is));
    if (rc == 0) rc = f_mount(&hacim, "", 1);
    if (rc == 0) rc = f_open(&dosya, "LOG.BIN", FA_CREATE_ALWAYS | FA_WRITE | FA_READ);
    if (rc == 0) rc = f_sync(&dosya);
    yazilan_blok = 0;
  }
  if (rc != 0) { printf("%s: hazirlanamadi (%d)\n", ad, rc); return -1; }

  for (i = 0; i < T7_KAYIT; i++)
  {
    kayit_yap(&k, i);
    uint32_t t0 = saat();
    if (sync == 0) rc = kkfs_ekle(&fs, &k);
    else
    {
      rc = f_write(&dosya, &k, sizeof(k), &n);
      if (rc == 0 && (i + 1u) % sync == 0) rc = f_sync(&dosya);
    }
    uint32_t us = (saat() - t0) / us_tik;
    if (rc != 0) { printf("%s: kayit %lu yazilamadi (%d)\n", ad, YUL(i), rc); return -1; }
    toplam += us;
    if (us < en_az)  en_az = us;
    if (us > en_cok) en_cok = us;
    dag[us < 1000u ? 0 : us < 2000u ? 1 : us < 5000u ? 2 : us < 20000u ? 3 : us < 100000u ? 4 : 5]++;
  }
  uint32_t blok = sync == 0 ? sd.yazilan_blok - yazilan_blok : yazilan_blok;

  /* Yazılanlar geri okunur: hız, veri doğru yazıldıysa anlamlıdır */
  uint32_t dogru = 0;
  if (sync == 0)
  {
    kkfs_okuyucu_t o;
    if (kkfs_okuyucu_ac(&fs, &o, 0, 0xFFFFFFFFu) == KK_OK)
      while (kkfs_sonraki(&o, &d) == KK_OK) if (d.zaman_s == dogru) dogru++;
  }
  else if (f_lseek(&dosya, 0) == FR_OK)
  {
    while (f_read(&dosya, &d, sizeof(d), &n) == FR_OK && n == sizeof(d)) if (d.zaman_s == dogru) dogru++;
    f_close(&dosya);
  }

  uint32_t ort = (uint32_t)(toplam / T7_KAYIT);
  printf("%s: sure us en az/ort/en cok %lu/%lu/%lu | %lu kayit/s | %lu.%02lu blok/kayit | geri okunan %lu/%u\n", ad,
         YUL(en_az), YUL(ort), YUL(en_cok), YUL(ort ? 1000000u / ort : 0), YUL(blok / T7_KAYIT),
         YUL(blok % T7_KAYIT * 100u / T7_KAYIT), YUL(dogru), T7_KAYIT);
  printf("   dagilim: <1ms %lu | 1-2 %lu | 2-5 %lu | 5-20 %lu | 20-100 %lu | >=100ms %lu\n",
         YUL(dag[0]), YUL(dag[1]), YUL(dag[2]), YUL(dag[3]), YUL(dag[4]), YUL(dag[5]));
  return 0;
}

void t7_hiz(const kk_blok_t *kart, uint32_t bas_blok, uint32_t blok_sayisi, uint32_t (*saat)(void), uint32_t us_tik)
{
  t7_kart = kart;
  t7_bas  = bas_blok;
  t7_blok = blok_sayisi;
  printf("=== T7 HIZ TESTI === %u kayit, alan: blok %lu + %lu\n", T7_KAYIT, YUL(bas_blok), YUL(blok_sayisi));
  if (bas_blok + blok_sayisi > kart->blok_sayisi) { printf("alan karta sigmiyor\n"); return; }
  for (int tur = 1; tur <= 2; tur++)                 /* iki tur: sıranın / kartın o anki halinin etkisi görülsün */
  {
    printf("-- tur %d\n", tur);
    olc("KKFS            ", 0,  saat, us_tik);
    olc("FatFs f_sync/1  ", 1,  saat, us_tik);
    olc("FatFs f_sync/10 ", 10, saat, us_tik);
    olc("FatFs f_sync yok", T7_KAYIT + 1u, saat, us_tik);
  }
  printf("Bellek (RAM): KKFS %u byte, FatFs %u byte\n", (unsigned)(sizeof(kkfs_t) + sizeof(kk_sdflash_t)),
         (unsigned)(sizeof(FATFS) + sizeof(FIL)));
  printf("=== T7 HIZ TESTI BITTI ===\n");
}
