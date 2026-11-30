/*
 * sd_kart.c - microSD kart sürücüsü (SPI modu) ve KKFS blok arayüzü
 *
 * Donanım: SPI2 (PB13 SCK, PB14 MISO pull-up, PB15 MOSI), CS = PD8 (SD_CS), HW-125 modülü.
 * Doğrulama: D8 (başlatma + okuma), D9 (yazma), D10-D13 (KKFS bu sürücünün üzerinde).
 */
#include <stdio.h>
#include "main.h"
#include "sd_kart.h"

extern SPI_HandleTypeDef hspi2;          /* main.c'de CubeMX tarafından tanımlanır */

static uint8_t sd_blok_adresli = 0;     /* 1: SDHC/SDXC (adres = blok no), 0: eski SD (adres = byte) */

/* SPI2 üzerinden 1 byte gönderir, aynı anda gelen 1 byte'ı döndürür */
static uint8_t sd_xfer(uint8_t gonder)
{
  uint8_t gelen = 0xFF;
  HAL_SPI_TransmitReceive(&hspi2, &gonder, &gelen, 1, 10);
  return gelen;
}

static void sd_sec(void)
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
  sd_xfer(0xFF);
}

static void sd_birak(void)
{
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
  sd_xfer(0xFF);                          /* fazladan 8 saat: kart MISO hattını bıraksın */
}

/* 6 byte'lık komut gönderir, R1 cevabını döndürür (cevap yoksa 0xFF) */
static uint8_t sd_komut(uint8_t cmd, uint32_t arg, uint8_t crc)
{
  sd_xfer(0xFF);
  sd_xfer(0x40 | cmd);                    /* başlangıç bitleri 01 + komut no */
  sd_xfer((uint8_t)(arg >> 24));
  sd_xfer((uint8_t)(arg >> 16));
  sd_xfer((uint8_t)(arg >> 8));
  sd_xfer((uint8_t)arg);
  sd_xfer(crc);                           /* SPI modunda yalnızca CMD0 ve CMD8 için CRC önemli */
  for (int i = 0; i < 10; i++)            /* cevap en fazla 8 byte içinde gelir */
  {
    uint8_t r1 = sd_xfer(0xFF);
    if ((r1 & 0x80) == 0) return r1;      /* en üst bit 0 ise geçerli cevap */
  }
  return 0xFF;
}

/* Kartın veri başlangıç işaretini (0xFE) bekler. 1: geldi, 0: zaman aşımı */
static int sd_veri_bekle(uint32_t ms)
{
  uint32_t t0 = HAL_GetTick();
  while (HAL_GetTick() - t0 < ms)
  {
    uint8_t b = sd_xfer(0xFF);
    if (b == 0xFE) return 1;
    if (b != 0xFF) return 0;              /* hata işareti */
  }
  return 0;
}

/* SD kartı SPI modunda başlatır. 0: başarılı, eksi: hangi adımda kaldığı */
int sd_baslat(void)
{
  uint8_t r1, r7[4], ocr[4];

  __HAL_SPI_ENABLE(&hspi2);
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
  for (int i = 0; i < 10; i++) sd_xfer(0xFF);       /* 1) CS yüksekken 80 saat: uyan */

  /* 2) CMD0: sıfırlan, SPI moduna geç.
   *    Kart, işlemci reset yediğinde yarım kalmış bir işlemin ortasında olabilir.
   *    Bu yüzden 10 kez dene; başarısız her denemeden sonra kartı bol saatle "boşalt"
   *    (yarım kalmış 512 byte + CRC'lik bir veri aktarımı varsa bitsin). */
  int deneme = 0;
  do
  {
    deneme++;
    sd_sec();
    r1 = sd_komut(0, 0, 0x95);
    if (r1 != 0x01)
    {
      for (int i = 0; i < 520; i++) sd_xfer(0xFF);
    }
    sd_birak();
    if (r1 != 0x01) HAL_Delay(2);
  } while (r1 != 0x01 && deneme < 10);
  printf("SD CMD0  -> R1=0x%02X, deneme %d (beklenen 0x01)\n", r1, deneme);
  if (r1 != 0x01) return -1;

  sd_sec();                                          /* 3) CMD8: sürüm 2 mi, 3,3 V uygun mu */
  r1 = sd_komut(8, 0x000001AA, 0x87);
  for (int i = 0; i < 4; i++) r7[i] = sd_xfer(0xFF);
  sd_birak();
  printf("SD CMD8  -> R1=0x%02X, yanki=%02X %02X (beklenen 01 AA)\n", r1, r7[2], r7[3]);
  if (r1 != 0x01 || r7[2] != 0x01 || r7[3] != 0xAA) return -2;

  uint32_t t0 = HAL_GetTick();                       /* 4) ACMD41: hazır olana kadar tekrarla */
  do
  {
    sd_sec();
    sd_komut(55, 0, 0x01);                           /* sonraki komut "uygulama komutu" */
    r1 = sd_komut(41, 0x40000000, 0x01);             /* HCS biti: büyük kartları destekliyoruz */
    sd_birak();
  } while (r1 != 0x00 && HAL_GetTick() - t0 < 1000);
  printf("SD ACMD41-> R1=0x%02X, %lu ms (beklenen 0x00)\n", r1, HAL_GetTick() - t0);
  if (r1 != 0x00) return -3;

  sd_sec();                                          /* 5) CMD58: OCR -> adresleme türü */
  r1 = sd_komut(58, 0, 0x01);
  for (int i = 0; i < 4; i++) ocr[i] = sd_xfer(0xFF);
  sd_birak();
  sd_blok_adresli = (ocr[0] & 0x40) ? 1 : 0;         /* CCS biti */
  printf("SD CMD58 -> OCR=%02X%02X%02X%02X, %s\n", ocr[0], ocr[1], ocr[2], ocr[3],
         sd_blok_adresli ? "SDHC/SDXC (blok adresli)" : "eski SD (byte adresli)");
  if (r1 != 0x00) return -4;

  __HAL_SPI_DISABLE(&hspi2);                         /* 6) hızı artır: 42 MHz / 4 = 10,5 MHz */
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_4;
  HAL_SPI_Init(&hspi2);
  __HAL_SPI_ENABLE(&hspi2);
  return 0;
}

/* Okurken karta gönderilecek 512 adet 0xFF (flash'ta durur, RAM harcamaz) */
static const uint8_t sd_ff[512] = { [0 ... 511] = 0xFF };

/* 512 byte'lık bir bloğu okur. 0: başarılı */
int sd_blok_oku(uint32_t blok, uint8_t *buf)
{
  uint32_t adres = sd_blok_adresli ? blok : blok * 512u;
  uint8_t r1;
  int sonuc = -1;

  sd_sec();
  r1 = sd_komut(17, adres, 0x01);
  if (r1 == 0x00 && sd_veri_bekle(200))
  {
    HAL_SPI_TransmitReceive(&hspi2, (uint8_t *)sd_ff, buf, 512, 50);  /* 512 byte tek seferde */
    sd_xfer(0xFF); sd_xfer(0xFF);                    /* 2 byte CRC (kullanmıyoruz) */
    sonuc = 0;
  }
  sd_birak();
  return sonuc;
}

/* CSD'den kapasiteyi (blok sayısı) okur. 0: okunamadı */
uint32_t sd_blok_sayisi(void)
{
  uint8_t csd[16];
  uint32_t sayi = 0;

  sd_sec();
  if (sd_komut(9, 0, 0x01) == 0x00 && sd_veri_bekle(200))
  {
    for (int i = 0; i < 16; i++) csd[i] = sd_xfer(0xFF);
    sd_xfer(0xFF); sd_xfer(0xFF);
    if ((csd[0] >> 6) == 1)                          /* CSD sürüm 2 (SDHC/SDXC) */
    {
      uint32_t c_size = ((uint32_t)(csd[7] & 0x3F) << 16) | ((uint32_t)csd[8] << 8) | csd[9];
      sayi = (c_size + 1u) * 1024u;                  /* her birim 512 KB = 1024 blok */
    }
  }
  sd_birak();
  return sayi;
}

/* Kart yazmayı bitirene kadar bekler (meşgulken MISO 0x00 döner). 1: hazır, 0: zaman aşımı */
static int sd_hazir_bekle(uint32_t ms)
{
  uint32_t t0 = HAL_GetTick();
  while (HAL_GetTick() - t0 < ms)
  {
    if (sd_xfer(0xFF) == 0xFF) return 1;
  }
  return 0;
}

/* 512 byte'lık bir bloğu yazar. 0: başarılı */
int sd_blok_yaz(uint32_t blok, const uint8_t *buf)
{
  uint32_t adres = sd_blok_adresli ? blok : blok * 512u;
  int sonuc = -1;

  sd_sec();
  if (sd_komut(24, adres, 0x01) == 0x00)
  {
    sd_xfer(0xFF);                                   /* 1 byte boşluk */
    sd_xfer(0xFE);                                   /* veri başlangıç işareti */
    HAL_SPI_Transmit(&hspi2, (uint8_t *)buf, 512, 50); /* 512 byte tek seferde (HAL taşma bayrağını kendisi temizler) */
    sd_xfer(0xFF); sd_xfer(0xFF);                    /* 2 byte CRC (SPI modunda kontrol edilmiyor) */
    uint8_t cevap = sd_xfer(0xFF) & 0x1F;            /* veri cevabı: 0x05 = kabul edildi */
    if (cevap == 0x05 && sd_hazir_bekle(500))        /* kart iç flash'ına yazarken meşgul kalır */
    {
      sonuc = 0;
    }
  }
  sd_birak();
  return sonuc;
}

/* ===================== SD kart -> KKFS blok arayüzü ===================== */
/* KKFS SD kartı doğrudan tanımaz; yalnızca kk_blok_t arayüzündeki oku/yaz fonksiyonlarını çağırır.
 * Bu iki küçük fonksiyon, arayüzün çağrısını bizim SD sürücümüze aktarır.
 * Bilgisayardaki testlerde aynı arayüzün arkasında SD simülatörü (sd_sim.c) duruyordu. */

static int sd_arayuz_oku(const kk_blok_t *b, uint32_t blok, void *buf)
{
  if (blok >= b->blok_sayisi) return KK_ERR_ARG;            /* kartın dışı: hiç deneme */
  return (sd_blok_oku(blok, (uint8_t *)buf) == 0) ? KK_OK : KK_ERR_IO;
}

static int sd_arayuz_yaz(const kk_blok_t *b, uint32_t blok, const void *buf)
{
  if (blok >= b->blok_sayisi) return KK_ERR_ARG;
  return (sd_blok_yaz(blok, (const uint8_t *)buf) == 0) ? KK_OK : KK_ERR_IO;
}

kk_blok_t sd_kart;            /* KKFS'ye verilecek "SD kart" nesnesi */

/* sd_baslat() başarılı olduktan sonra çağrılır. 0: hazır, -1: kapasite okunamadı */
int sd_kart_hazirla(void)
{
  uint32_t n = sd_blok_sayisi();
  if (n == 0) return -1;
  sd_kart.blok_boyutu = 512;
  sd_kart.blok_sayisi = n;
  sd_kart.oku = sd_arayuz_oku;
  sd_kart.yaz = sd_arayuz_yaz;
  sd_kart.ctx = NULL;          /* tek kart var, ek duruma gerek yok */
  return 0;
}
