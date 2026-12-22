/*
 * sensorler.c - Kara kutunun sensörleri (main.c'den taşındı; doğrulama: H2 deneyleri, D5)
 */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "sensorler.h"

extern SPI_HandleTypeDef hspi1;
extern ADC_HandleTypeDef hadc1;
extern I2C_HandleTypeDef hi2c3;
extern TIM_HandleTypeDef htim2;

#define DS3231_ADRES  (0x68 << 1)

/* ======================= İvmeölçer (LIS3DSH, SPI1) ======================= */

/* Tek bir register okur */
static uint8_t ivme_reg_oku(uint8_t reg)
{
  uint8_t tx[2] = { 0x80 | reg, 0x00 };   /* 1. byte: okuma biti + adres, 2. byte: boş (cevap gelirken) */
  uint8_t rx[2] = { 0 };

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);  /* çipi seç */
  HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2, 10);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);    /* bırak */
  return rx[1];                             /* cevap 2. byte'ta gelir */
}

/* Bir register'a değer yazar */
static void ivme_reg_yaz(uint8_t reg, uint8_t deger)
{
  uint8_t tx[2] = { reg & 0x7F, deger };    /* en üst bit 0 = yazma */

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, tx, 2, 10);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);
}

uint8_t ivme_baslat(void)
{
  __HAL_SPI_ENABLE(&hspi1);                 /* SPI'ı önceden aç: SCK boşta HIGH dursun (CPOL=High) */
  ivme_reg_yaz(0x20, 0x6F);                 /* CTRL_REG4: 100 Hz, BDU, X/Y/Z açık */
  return ivme_reg_oku(0x0F);                /* WHO_AM_I */
}

/* X, Y, Z ham değerlerini tek seferde okur (0x28..0x2D, 6 byte) */
void ivme_oku(int16_t *x, int16_t *y, int16_t *z)
{
  uint8_t tx[7] = { 0x80 | 0x28 };          /* okuma + başlangıç adresi, kalan 6 byte boş */
  uint8_t rx[7] = { 0 };

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);
  HAL_SPI_TransmitReceive(&hspi1, tx, rx, 7, 10);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  *x = (int16_t)((rx[2] << 8) | rx[1]);     /* yüksek byte << 8 | düşük byte */
  *y = (int16_t)((rx[4] << 8) | rx[3]);
  *z = (int16_t)((rx[6] << 8) | rx[5]);
}

/* ======================= Işık (LDR, ADC1) ======================= */

uint16_t isik_oku(void)
{
  uint16_t deger = 0;

  HAL_ADC_Start(&hadc1);                               /* tek bir dönüşüm başlat */
  if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) /* bitmesini bekle (birkaç µs) */
  {
    deger = (uint16_t)HAL_ADC_GetValue(&hadc1);
  }
  HAL_ADC_Stop(&hadc1);
  return deger;
}

/* ======================= Mesafe (HC-SR04, TIM2) ======================= */

static volatile uint32_t yanki_bas = 0;     /* yankının yükseldiği an (µs sayacı) */
static volatile uint16_t son_cm = SONAR_GECERSIZ;
static volatile uint32_t son_olcum_ms = 0;

/* TIM2 sayacını kullanarak mikrosaniye bekler */
static void bekle_us(uint32_t us)
{
  uint32_t t0 = __HAL_TIM_GET_COUNTER(&htim2);
  while (__HAL_TIM_GET_COUNTER(&htim2) - t0 < us) { }
}

void sonar_tetikle(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);   /* 10 µs'lik tetik darbesi */
  bekle_us(10);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);
}

void sonar_yakala_isr(uint32_t sayac_us, int yukselen)
{
  if (yukselen)
  {
    yanki_bas = sayac_us;                   /* ses yola çıktı */
  }
  else
  {
    uint32_t sure = sayac_us - yanki_bas;   /* ses geri döndü */
    son_cm = (sure > 25000u) ? SONAR_GECERSIZ : (uint16_t)(sure / 58u);  /* ~430 cm üstü: yankı yok */
    son_olcum_ms = HAL_GetTick();
  }
}

uint16_t sonar_mesafe_cm(uint32_t simdi_ms)
{
  if (simdi_ms - son_olcum_ms > 300u) return SONAR_GECERSIZ;   /* son 300 ms'de ölçüm yok */
  return son_cm;
}

/* ======================= Titreşim (SW-520D, EXTI12) ======================= */

static volatile uint32_t titresim_kenar = 0;

void titresim_kenar_isr(void)
{
  titresim_kenar++;                         /* sadece say: kesme kısa olmalı */
}

uint32_t titresim_al_sifirla(void)
{
  uint32_t onceki = __get_PRIMASK();        /* çağıran kesmeleri zaten kapatmışsa öyle bırak */
  __disable_irq();                          /* oku + sıfırla arasında EXTI gelirse kenar kaybolmasın */
  uint32_t n = titresim_kenar;
  titresim_kenar = 0;
  __set_PRIMASK(onceki);
  return n;
}

/* ======================= Gerçek zaman saati (DS3231, I2C3) ======================= */

/* I2C hattını kurtarır. İşlemci bir okumanın ortasında resetlenirse modül SDA'yı 0'da tutmaya devam eder ve
 * hat kilitlenir. Çözüm (I2C standardı): SCL'ye elle en çok 9 darbe ver, modül kalan bitlerini bitirsin. */
int i2c_hazirla(void)
{
  GPIO_InitTypeDef g = {0};
  int scl0, sda0, scl, sda;

  HAL_I2C_DeInit(&hi2c3);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_9, GPIO_PIN_SET);
  g.Mode  = GPIO_MODE_OUTPUT_OD;                       /* 0: hattı çek, 1: bırak (modülün direnci yukarı çeker) */
  g.Pull  = GPIO_NOPULL;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  g.Pin   = GPIO_PIN_8;  HAL_GPIO_Init(GPIOA, &g);     /* SCL */
  g.Pin   = GPIO_PIN_9;  HAL_GPIO_Init(GPIOC, &g);     /* SDA */
  bekle_us(50);
  scl0 = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8);
  sda0 = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_9);

  for (int i = 0; i < 9 && HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_9) == GPIO_PIN_RESET; i++)
  {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET); bekle_us(10);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);   bekle_us(10);
  }
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET); bekle_us(10);   /* STOP: SCL 1 iken SDA 0 -> 1 */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_9, GPIO_PIN_RESET); bekle_us(10);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);   bekle_us(10);
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_9, GPIO_PIN_SET);   bekle_us(50);
  scl = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_8);
  sda = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_9);

  __HAL_RCC_I2C3_FORCE_RESET();                        /* donanımın "meşgul" bayrağı takılı kalmış olabilir */
  __HAL_RCC_I2C3_RELEASE_RESET();
  HAL_I2C_Init(&hi2c3);

  if (!(scl0 && sda0 && scl && sda))
    printf("I2C hatti (LCD+RTC): once SCL=%d SDA=%d, kurtarmadan sonra SCL=%d SDA=%d -> %s\n", scl0, sda0, scl, sda,
           (scl && sda) ? "KURTARILDI" : "HALA KILITLI, kablolara bak (PA8, PC9, 5V, GND)");
  return (scl && sda) ? 0 : -1;
}

/* DS3231 sayıları BCD olarak saklar: 0x45 -> 45 */
static uint8_t bcd2bin(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t bin2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

/* Bu kodun derlendiği tarih/saat */
static void derleme_zamani(rtc_zaman_t *z)
{
  static const char aylar[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *d = __DATE__;                 /* örnek: "Oct 18 2026" */
  const char *t = __TIME__;                 /* örnek: "14:05:33"    */
  char m[4] = { d[0], d[1], d[2], 0 };

  z->ay     = (uint8_t)((strstr(aylar, m) - aylar) / 3 + 1);
  z->gun    = (uint8_t)((d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0'));
  z->yil    = (uint8_t)((d[9] - '0') * 10 + (d[10] - '0'));
  z->saat   = (uint8_t)((t[0] - '0') * 10 + (t[1] - '0'));
  z->dakika = (uint8_t)((t[3] - '0') * 10 + (t[4] - '0'));
  z->saniye = (uint8_t)((t[6] - '0') * 10 + (t[7] - '0'));
}

static int rtc_kur(const rtc_zaman_t *z)
{
  /* 0x00..0x06: sn, dk, saat, gün adı, gün, ay, yıl */
  uint8_t buf[7] = { bin2bcd(z->saniye), bin2bcd(z->dakika), bin2bcd(z->saat), 1,
                     bin2bcd(z->gun), bin2bcd(z->ay), bin2bcd(z->yil) };
  return HAL_I2C_Mem_Write(&hi2c3, DS3231_ADRES, 0x00, I2C_MEMADD_SIZE_8BIT, buf, 7, 10) == HAL_OK ? 0 : -1;
}

static uint32_t unix_yap(const rtc_zaman_t *z);

int rtc_hazirla(void)
{
  rtc_zaman_t derleme;
  uint8_t durum = 0;                        /* durum register'ı 0x0F, bit 7 = OSF (saat durmuştu) */
  if (HAL_I2C_Mem_Read(&hi2c3, DS3231_ADRES, 0x0F, I2C_MEMADD_SIZE_8BIT, &durum, 1, 10) != HAL_OK) return 2;
  derleme_zamani(&derleme);
  if (durum & 0x80)
  {
    if (rtc_kur(&derleme) != 0) return 2;
    durum &= ~0x80;                         /* OSF bitini temizle */
    HAL_I2C_Mem_Write(&hi2c3, DS3231_ADRES, 0x0F, I2C_MEMADD_SIZE_8BIT, &durum, 1, 10);
    return 1;
  }

  /* Saat, kodun derlendiği andan geride olamaz: gerideyse İLERİ alınır (asla geri alınmaz: kayıt zamanları artmalı) */
  uint32_t simdi = rtc_unix();
  if (simdi == 0) return 2;
  uint32_t sinir = unix_yap(&derleme) - 30u;
  if (simdi < sinir && (simdi = rtc_unix()) != 0 && simdi < sinir)       /* tek bir hatalı okumaya güvenme */
    return rtc_kur(&derleme) == 0 ? 3 : 2;
  return 0;
}

int rtc_oku(rtc_zaman_t *z)
{
  uint8_t t[7];
  if (HAL_I2C_Mem_Read(&hi2c3, DS3231_ADRES, 0x00, I2C_MEMADD_SIZE_8BIT, t, 7, 10) != HAL_OK) return -1;
  z->saniye = bcd2bin(t[0] & 0x7F);
  z->dakika = bcd2bin(t[1]);
  z->saat   = bcd2bin(t[2] & 0x3F);
  z->gun    = bcd2bin(t[4]);
  z->ay     = bcd2bin(t[5] & 0x1F);
  z->yil    = bcd2bin(t[6]);
  return 0;
}

/* 2000-2099 yılları için doğrudur (bu aralıkta her 4 yılda bir artık yıl var) */
static uint32_t unix_yap(const rtc_zaman_t *z)
{
  static const uint16_t ay_basi[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
  if (z->ay < 1 || z->ay > 12 || z->gun < 1 || z->gun > 31) return 0;

  uint32_t yil = 2000u + z->yil;
  uint32_t gunler = (yil - 1970u) * 365u + (yil - 1969u) / 4u;  /* önceki yıllar + artık günler */
  gunler += ay_basi[z->ay - 1] + (z->gun - 1u);                    /* bu yıl içinde geçen günler   */
  if (z->ay > 2 && (yil % 4u) == 0) gunler++;                     /* bu yıl artıksa 29 Şubat       */
  return gunler * 86400u + z->saat * 3600u + z->dakika * 60u + z->saniye;
}

uint32_t rtc_unix(void)
{
  rtc_zaman_t z;
  return rtc_oku(&z) == 0 ? unix_yap(&z) : 0;
}

int rtc_sicaklik(int16_t *ceyrek_derece)
{
  uint8_t t[2];                             /* 0x11: tam kısım (işaretli), 0x12 bit 7-6: çeyrekler */
  if (HAL_I2C_Mem_Read(&hi2c3, DS3231_ADRES, 0x11, I2C_MEMADD_SIZE_8BIT, t, 2, 10) != HAL_OK) return -1;
  *ceyrek_derece = (int16_t)((int8_t)t[0] * 4 + (t[1] >> 6));
  return 0;
}
