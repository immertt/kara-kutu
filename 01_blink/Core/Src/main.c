/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "sd_kart.h"
#include "kk_sdflash.h"
#include "kkfs.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define LCD_ADDR  (0x27 << 1)   /* PCF8574T varsayılan adresi; taramada 0x3F çıkarsa onu yaz */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc2;

I2C_HandleTypeDef hi2c3;

SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi2;

TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim6;

/* USER CODE BEGIN PV */

/* Kart üzerindeki fiziksel sıra, saat yönünde: turuncu -> kırmızı -> mavi -> yeşil */
static const uint16_t leds[4] = { LD3_Pin, LD5_Pin, LD6_Pin, LD4_Pin };

/* Hem kesme (ISR) hem ana döngü tarafından kullanılanlar -> volatile */
static volatile int dir = 1;               /* +1: saat yönü, -1: ters yön */
static volatile uint8_t buttonEvent = 0;   /* ISR bayrağı kaldırır, main indirir */
static volatile uint32_t msTicks = 0;      /* kaç kesme geldi = kaç ms geçti */
static volatile uint16_t beepMs = 0;       /* bip sesinin bitmesine kalan ms */

static volatile uint32_t vibEdges = 0;     /* titreşim pininde sayılan kenar sayısı */

static volatile uint32_t echoStart = 0;    /* Echo'nun yükseldiği an (µs sayacı) */
static volatile uint32_t echoUs = 0;       /* ölçülen darbe süresi (µs) */
static volatile uint8_t  echoReady = 0;    /* yeni ölçüm hazır bayrağı */

/* 5V güç izleme durum makinesi */
#define GUC_NORMAL   0u
#define GUC_SUPHE    1u      /* watchdog alarm verdi, doğrulanıyor */
#define GUC_KESIK    2u      /* 3 ms boyunca düşük kaldı: gerçek kesinti */

/* Geliştirme düzeneği (bilgisayar USB'si + breadboard, hat 4,1-4,4 V) için eşikler.
 * Final düzenekte (dış 5V + 1N5819, hat ~4,7 V): 4,4 V (3003) / 4,5 V (3071). Ölçüm: D6, D7 */
#define ESIK_DUSUK   2457u   /* 3,6 V (bölücü 1/2, VREF 3,0 V) */
#define ESIK_GERI    2526u   /* 3,7 V: histerezis */

static volatile uint8_t  gucDurum = GUC_NORMAL;
static volatile uint32_t gucKesintiMs = 0;    /* kesintinin doğrulandığı an      */
static volatile uint32_t geciciDusus = 0;     /* filtrelenen geçici düşüş sayısı */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM6_Init(void);
static void MX_TIM3_Init(void);
static void MX_SPI1_Init(void);
static void MX_I2C3_Init(void);
static void MX_TIM2_Init(void);
static void MX_ADC1_Init(void);
static void MX_ADC2_Init(void);
static void MX_SPI2_Init(void);
/* USER CODE BEGIN PFP */
static void guc_izle_1ms(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* printf'in çıktısını ITM üzerinden bilgisayara yönlendirir */
int _write(int file, char *ptr, int len)
{
  for (int i = 0; i < len; i++)
  {
    ITM_SendChar(ptr[i]);
  }
  return len;
}

/* Buzzer'ı freqHz frekansında, durationMs boyunca çalar (beklemeden döner) */
static void buzzer_tone(uint32_t freqHz, uint16_t durationMs)
{
  uint32_t period = 1000000 / freqHz;                         /* 1 MHz tik cinsinden periyot */
  __HAL_TIM_SET_AUTORELOAD(&htim3, period - 1);               /* frekans */
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, period / 2);   /* %50 doluluk */
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  beepMs = durationMs;
}

static void buzzer_off(void)
{
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);            /* %0 doluluk = sessiz */
}

/* İvmeölçerden tek bir register okur (SPI) */
static uint8_t accel_read(uint8_t reg)
{
  uint8_t tx[2] = { 0x80 | reg, 0x00 };   /* 1. byte: okuma biti + adres, 2. byte: boş (cevap gelirken) */
  uint8_t rx[2] = { 0 };

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);  /* çipi seç */
  HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2, 10);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);    /* bırak */

  return rx[1];                             /* cevap 2. byte'ta gelir */
}

/* İvmeölçerin bir register'ına değer yazar */
static void accel_write(uint8_t reg, uint8_t value)
{
  uint8_t tx[2] = { reg & 0x7F, value };    /* en üst bit 0 = yazma */

  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_RESET);
  HAL_SPI_Transmit(&hspi1, tx, 2, 10);
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);
}

/* X, Y, Z ham değerlerini tek seferde okur (0x28..0x2D, 6 byte) */
static void accel_read_xyz(int16_t *x, int16_t *y, int16_t *z)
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

/* DS3231 sayıları BCD olarak saklar: 0x45 -> 45 (onlar basamağı üst 4 bit, birler alt 4 bit) */
static uint8_t bcd2bin(uint8_t v)
{
  return (v >> 4) * 10 + (v & 0x0F);
}

/* 45 -> 0x45 (bcd2bin'in tersi) */
static uint8_t bin2bcd(uint8_t v)
{
  return ((v / 10) << 4) | (v % 10);
}

/* RTC'yi bu kodun derlendiği tarih/saate ayarlar */
static void rtc_set_from_build_time(void)
{
  static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *d = __DATE__;                 /* örnek: "Oct 18 2026" */
  const char *t = __TIME__;                 /* örnek: "14:05:33"    */
  char m[4] = { d[0], d[1], d[2], 0 };

  uint8_t month = (uint8_t)((strstr(months, m) - months) / 3 + 1);
  uint8_t day   = (d[4] == ' ' ? 0 : d[4] - '0') * 10 + (d[5] - '0');
  uint8_t year  = (d[9] - '0') * 10 + (d[10] - '0');
  uint8_t hh    = (t[0] - '0') * 10 + (t[1] - '0');
  uint8_t mm    = (t[3] - '0') * 10 + (t[4] - '0');
  uint8_t ss    = (t[6] - '0') * 10 + (t[7] - '0');

  /* 0x00..0x06: sn, dk, saat, gün adı, gün, ay, yıl */
  uint8_t buf[7] = { bin2bcd(ss), bin2bcd(mm), bin2bcd(hh), 1,
                     bin2bcd(day), bin2bcd(month), bin2bcd(year) };
  HAL_I2C_Mem_Write(&hi2c3, 0x68 << 1, 0x00, I2C_MEMADD_SIZE_8BIT, buf, 7, 10);
}

/* ---------- LCD (HD44780 + PCF8574, 4-bit mod) ----------
 * PCF8574 çıkışları: P0=RS  P1=RW  P2=EN  P3=Arka ışık  P4..P7=D4..D7 */
#define LCD_RS   0x01
#define LCD_EN   0x04
#define LCD_BL   0x08

/* 4 bitlik veriyi LCD'ye gönderir: EN'i 1 yapıp 0 yapmak = "bunu oku" */
static void lcd_write4(uint8_t bits)
{
  uint8_t d = bits | LCD_BL;
  uint8_t seq[2] = { d | LCD_EN, d & ~LCD_EN };
  HAL_I2C_Master_Transmit(&hi2c3, LCD_ADDR, seq, 2, 10);
}

/* 8 bitlik bir byte'ı iki parça (önce üst 4 bit, sonra alt 4 bit) halinde gönderir */
static void lcd_send(uint8_t value, uint8_t rs)
{
  lcd_write4((value & 0xF0) | rs);
  lcd_write4(((value << 4) & 0xF0) | rs);
}

static void lcd_cmd(uint8_t cmd)
{
  lcd_send(cmd, 0);
  if (cmd == 0x01 || cmd == 0x02) HAL_Delay(2);   /* temizle/başa dön yavaş komutlar */
}

static void lcd_init(void)
{
  HAL_Delay(50);                    /* LCD'nin açılmasını bekle */
  lcd_write4(0x30); HAL_Delay(5);   /* "8-bit moddasın" x3: hangi durumda olursa olsun */
  lcd_write4(0x30); HAL_Delay(1);   /* LCD'yi bilinen bir başlangıca getirir */
  lcd_write4(0x30); HAL_Delay(1);
  lcd_write4(0x20); HAL_Delay(1);   /* şimdi 4-bit moda geç */
  lcd_cmd(0x28);                    /* 4-bit, 2 satır, 5x8 karakter */
  lcd_cmd(0x0C);                    /* ekran açık, imleç kapalı */
  lcd_cmd(0x06);                    /* her karakterden sonra imleç sağa */
  lcd_cmd(0x01);                    /* temizle */
}

static void lcd_set_cursor(uint8_t col, uint8_t row)
{
  lcd_cmd(0x80 | (col + (row ? 0x40 : 0x00)));   /* 2. satır 0x40'tan başlar */
}

static void lcd_print(const char *s)
{
  while (*s) lcd_send((uint8_t)*s++, LCD_RS);
}

/* TIM6 her 1 ms'de bir taştığında HAL bu fonksiyonu çağırır (kesme içinde çalışır) */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance != TIM6) return;

  static int idx = 0;
  static uint16_t stepCounter = 0;
  static GPIO_PinState stable = GPIO_PIN_RESET;
  static GPIO_PinState lastRaw = GPIO_PIN_RESET;
  static uint8_t sameCount = 0;            /* ham değer kaç ms'dir aynı */

  msTicks++;

  guc_izle_1ms();

  if (beepMs > 0 && --beepMs == 0)   /* süre dolduysa sustur */
  {
    buzzer_off();
  }

  /* Buton: 20 ms boyunca sabit kalırsa kabul et */
  GPIO_PinState raw = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0);
  if (raw != lastRaw)
  {
    lastRaw = raw;
    sameCount = 0;
  }
  else if (sameCount < 20)
  {
    sameCount++;
  }
  if (sameCount == 20 && raw != stable)
  {
    stable = raw;
    if (stable == GPIO_PIN_SET)
    {
      dir = -dir;
      buttonEvent = 1;
      buzzer_tone(dir > 0 ? 2000 : 1000, 80);   /* saat yönü: ince, ters yön: kalın bip */
    }
  }

  /* LED: her 150 kesmede (150 ms) bir adım */
  if (++stepCounter >= 150)
  {
    stepCounter = 0;
    HAL_GPIO_WritePin(GPIOD, leds[idx], GPIO_PIN_RESET);
    idx = (idx + dir + 4) % 4;
    HAL_GPIO_WritePin(GPIOD, leds[idx], GPIO_PIN_SET);
  }
}

/* Herhangi bir EXTI pini değiştiğinde HAL bu fonksiyonu çağırır (kesme içinde) */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_12)
  {
    vibEdges++;                            /* sadece say: ISR kısa olmalı */
  }
}

/* TIM2 kanal 1'de kenar yakalandığında çağrılır (kesme içinde) */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
  {
    uint32_t captured = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_SET)
    {
      echoStart = captured;              /* yükselen kenar: ses yola çıktı */
    }
    else
    {
      echoUs = captured - echoStart;     /* düşen kenar: ses geri döndü */
      echoReady = 1;
    }
  }
}

/* TIM2 sayacını kullanarak mikrosaniye bekler */
static void delay_us(uint32_t us)
{
  uint32_t t0 = __HAL_TIM_GET_COUNTER(&htim2);
  while (__HAL_TIM_GET_COUNTER(&htim2) - t0 < us) { }
}

/* HC-SR04'e 10 µs'lik tetik darbesi gönderir */
static void sonar_trigger(void)
{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);
  delay_us(10);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);
}


/* LDR gerilim bölücüsünü okur: 0 (karanlık) .. 4095 (çok aydınlık) */
static uint16_t isik_oku(void)
{
  uint16_t deger = 0;

  HAL_ADC_Start(&hadc1);                              /* tek bir dönüşüm başlat */
  if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) /* bitmesini bekle (en fazla 10 ms) */
  {
    deger = (uint16_t)HAL_ADC_GetValue(&hadc1);
  }
  HAL_ADC_Stop(&hadc1);
  return deger;
}


/* ADC2 analog watchdog: 5V eşiğin altına düştü. Henüz karar verme, sadece şüphelen. */
void HAL_ADC_LevelOutOfWindowCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC2)
  {
    __HAL_ADC_DISABLE_IT(hadc, ADC_IT_AWD);   /* doğrulama bitene kadar tekrar tetiklenmesin */
    if (gucDurum == GUC_NORMAL)
    {
      gucDurum = GUC_SUPHE;
    }
  }
}

/* Watchdog'u yeniden kur (bayrağı temizleyip kesmeyi aç) */
static void guc_watchdog_kur(void)
{
  __HAL_ADC_CLEAR_FLAG(&hadc2, ADC_FLAG_AWD);
  __HAL_ADC_ENABLE_IT(&hadc2, ADC_IT_AWD);
}

/* TIM6 kesmesinden her 1 ms'de çağrılır: şüpheyi doğrular ya da reddeder */
static void guc_izle_1ms(void)
{
  static uint8_t  dusukSayac = 0;
  static uint16_t yuksekSayac = 0;
  uint32_t ham = HAL_ADC_GetValue(&hadc2);    /* sürekli ölçümün son değeri */

  if (gucDurum == GUC_SUPHE)
  {
    if (ham < ESIK_DUSUK)
    {
      if (++dusukSayac >= 3)                  /* 3 ms boyunca hep düşük: gerçek kesinti */
      {
        gucDurum = GUC_KESIK;
        gucKesintiMs = msTicks;
        dusukSayac = 0;
      }
    }
    else                                      /* normale döndü: geçici bir düşüştü */
    {
      geciciDusus++;
      dusukSayac = 0;
      gucDurum = GUC_NORMAL;
      guc_watchdog_kur();
    }
  }
  else if (gucDurum == GUC_KESIK)
  {
    if (ham > ESIK_GERI)
    {
      if (++yuksekSayac >= 100)               /* 100 ms boyunca hep 4,0 V üstü: güç geri geldi */
      {
        yuksekSayac = 0;
        gucDurum = GUC_NORMAL;
        guc_watchdog_kur();
      }
    }
    else
    {
      yuksekSayac = 0;
    }
  }
}
/* 5V hattının son ölçülen değeri, milivolt (bölücü 1/2 olduğu için x2) */
static uint32_t hat5v_mv(void)
{
  uint32_t ham = HAL_ADC_GetValue(&hadc2);        /* sürekli ölçümün en son sonucu */
  return ham * 3000u / 4095u * 2u;
}


/* ===================== KKFS'nin karttaki yeri ve saat ===================== */
#define KKFS_SD_SEKTOR        2048ul     /* KKFS alanı: 2048 sektör x 4 KB = 8 MB (= 16384 blok) */
#define KKFS_SD_ALAN_SONDAN   32768ul    /* alan, kartın sonundan 32768 blok (16 MB) geride başlar */

static kk_sdflash_t kkfs_sd;   /* SD kartı KKFS'ye "flash" gibi gösteren adaptör */
static kkfs_t       fs;        /* KKFS'nin çalışma durumu */

/* DS3231'i okuyup Unix zamanına (1970'ten beri geçen saniye) çevirir. 0: okunamadı.
 * 2000-2099 yılları için doğrudur (bu aralıkta her 4 yılda bir artık yıl var). */
static uint32_t rtc_unix(void)
{
  static const uint16_t ay_basi[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
  uint8_t t[7];
  if (HAL_I2C_Mem_Read(&hi2c3, 0x68 << 1, 0x00, I2C_MEMADD_SIZE_8BIT, t, 7, 10) != HAL_OK) return 0;

  uint32_t ss = bcd2bin(t[0] & 0x7F), dk = bcd2bin(t[1]), sa = bcd2bin(t[2] & 0x3F);
  uint32_t gun = bcd2bin(t[4]), ay = bcd2bin(t[5] & 0x1F), yil = 2000u + bcd2bin(t[6]);
  if (ay < 1 || ay > 12 || gun < 1 || gun > 31) return 0;

  uint32_t gunler = (yil - 1970u) * 365u + (yil - 1969u) / 4u;  /* önceki yıllar + artık günler */
  gunler += ay_basi[ay - 1] + (gun - 1u);                        /* bu yıl içinde geçen günler   */
  if (ay > 2 && (yil % 4u) == 0) gunler++;                       /* bu yıl artıksa 29 Şubat       */
  return gunler * 86400u + sa * 3600u + dk * 60u + ss;
}


/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM6_Init();
  MX_TIM3_Init();
  MX_SPI1_Init();
  MX_I2C3_Init();
  MX_TIM2_Init();
  MX_ADC1_Init();
  MX_ADC2_Init();
  MX_SPI2_Init();
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(GPIOD, leds[0], GPIO_PIN_SET);
  HAL_Delay(10);
  printf("Kart basladi. Islemci hizi: %lu Hz\n", SystemCoreClock);

  HAL_TIM_Base_Start_IT(&htim6);   /* sayacı başlat ve kesmeleri aç */

  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);   /* PWM donanımını başlat */

  /* Açılış melodisi: Do - Mi - Sol */
  buzzer_tone(523, 150);  HAL_Delay(170);
  buzzer_tone(659, 150);  HAL_Delay(170);
  buzzer_tone(784, 250);

  __HAL_SPI_ENABLE(&hspi1);   /* SPI'ı önceden aç: SCK boşta HIGH dursun (CPOL=High) */

  printf("Ivmeolcer WHO_AM_I = 0x%02X\n", accel_read(0x0F));
  accel_write(0x20, 0x6F);                  /* CTRL_REG4: 100 Hz, BDU, X/Y/Z açık */
  uint32_t lastAccel = 0;

  /* I2C taraması: hatta kimler var? (adres 1..127) */
  printf("I2C3 taramasi:\n");
  for (uint8_t addr = 1; addr < 128; addr++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c3, addr << 1, 2, 5) == HAL_OK)
    {
      printf("  0x%02X adresinde cihaz var\n", addr);
    }
  }
  uint32_t lastRtc = 0;

  uint32_t lastVib = 0;

  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);   /* input capture'ı ve kesmesini başlat */
  uint32_t lastSonar = 0;

  /* Saat geçerli mi? Durum register'ı 0x0F, bit 7 = OSF */
  uint8_t status = 0;
  HAL_I2C_Mem_Read(&hi2c3, 0x68 << 1, 0x0F, I2C_MEMADD_SIZE_8BIT, &status, 1, 10);
  if (status & 0x80)
  {
    rtc_set_from_build_time();
    status &= ~0x80;                        /* OSF bitini temizle */
    HAL_I2C_Mem_Write(&hi2c3, 0x68 << 1, 0x0F, I2C_MEMADD_SIZE_8BIT, &status, 1, 10);
    printf("RTC zamani gecersizdi -> derleme zamanina ayarlandi\n");
  }
  else
  {
    printf("RTC zamani gecerli, dokunulmadi\n");
  }

  lcd_init();
  lcd_set_cursor(0, 0);
  lcd_print("Kara Kutu v0.1");
  lcd_set_cursor(0, 1);
  lcd_print("Basliyor...");
  HAL_Delay(1000);


  ADC2->LTR = ESIK_DUSUK;    /* watchdog alt eşiğini CubeMX'teki değer yerine koddaki tanımdan al */
  HAL_ADC_Start(&hadc2);     /* 5V izlemeyi başlat (kesintisiz; watchdog kesmesi CubeMX ayarında açık) */

  uint8_t oncekiKesik = 0;



  /* ---- SD kart: başlatma, okuma ve yazma testi ---- */
  {
    static uint8_t blok[512];
    int rc = sd_baslat();
    if (rc != 0)
    {
      printf("SD BASLATILAMADI (adim %d)\n", -rc);
    }
    else
    {
      uint32_t n = sd_blok_sayisi();
      printf("SD kapasite: %lu blok = %lu MB\n", n, n / 2048u);
      if (sd_blok_oku(0, blok) == 0)
      {
        printf("Blok 0 imza (510-511): %02X %02X %s\n", blok[510], blok[511],
               (blok[510] == 0x55 && blok[511] == 0xAA) ? "-> MBR bulundu, okuma DOGRU" : "");
      }

      /* Yazma testi: kartın SONUNA yakın bir blokta (MBR ve dosya bölümü bozulmasın) */
      if (n > 1000u)
      {
        uint32_t test_blok = n - 8u;
        uint32_t en_az = 0xFFFFFFFFu, en_cok = 0, toplam = 0, basarili = 0;
        int hata = 0;

        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;     /* DWT döngü sayacı: µs ölçümü için */
        DWT->CYCCNT = 0;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

        for (uint32_t tur = 0; tur < 20; tur++)
        {
          for (int i = 0; i < 512; i++) blok[i] = (uint8_t)(i * 7u + tur);   /* her turda farklı desen */

          uint32_t c0 = DWT->CYCCNT;
          if (sd_blok_yaz(test_blok, blok) != 0) { hata++; continue; }
          uint32_t us = (DWT->CYCCNT - c0) / 168u;                           /* 168 döngü = 1 µs */
          if (us < en_az) en_az = us;
          if (us > en_cok) en_cok = us;
          toplam += us;

          memset(blok, 0, sizeof(blok));                                      /* geri oku ve karşılaştır */
          if (sd_blok_oku(test_blok, blok) != 0) { hata++; continue; }
          for (int i = 0; i < 512; i++)
          {
            if (blok[i] != (uint8_t)(i * 7u + tur)) { hata++; break; }
          }
          basarili++;
        }
        printf("SD yazma testi (blok %lu, 20 tur): %lu basarili, %d hata\n", test_blok, basarili, hata);
        if (basarili > 0)
        {
          printf("Blok yazma suresi: en az %lu us, ortalama %lu us, en cok %lu us\n",
                 en_az, toplam / basarili, en_cok);
        }
      }
    }
  }



  /* ---- SD kart: KKFS blok arayüzü üzerinden deneme ---- */
  if (sd_kart_hazirla() == 0)
  {
    static uint8_t yaz_buf[512], oku_buf[512];
    uint32_t deneme_blok = sd_kart.blok_sayisi - 16u;      /* yazma testinden ayrı, yine kartın sonunda */
    int hata = 0;

    for (int i = 0; i < 512; i++) yaz_buf[i] = (uint8_t)(255 - i);

    /* 1) Arayüzle yaz, arayüzle geri oku, karşılaştır */
    if (sd_kart.yaz(&sd_kart, deneme_blok, yaz_buf) != KK_OK) hata |= 1;
    if (sd_kart.oku(&sd_kart, deneme_blok, oku_buf) != KK_OK) hata |= 2;
    if (memcmp(yaz_buf, oku_buf, 512) != 0)                   hata |= 4;

    /* 2) Kartın dışına erişim reddedilmeli (karta komut bile gitmemeli) */
    if (sd_kart.oku(&sd_kart, sd_kart.blok_sayisi, oku_buf) != KK_ERR_ARG) hata |= 8;
    if (sd_kart.yaz(&sd_kart, 0xFFFFFFFFu, yaz_buf)        != KK_ERR_ARG) hata |= 16;

    printf("Blok arayuzu: %lu blok x %lu B, deneme blok %lu -> %s (hata kodu %d)\n",
           sd_kart.blok_sayisi, sd_kart.blok_boyutu, deneme_blok,
           hata == 0 ? "DOGRU" : "HATALI", hata);
  }
  else
  {
    printf("Blok arayuzu hazirlanamadi (kart yok ya da baslatilamadi)\n");
  }





  /* ---- KKFS gerçek SD kartta: mount (gerekirse format), kayıt ekle, hepsini geri oku ---- */
  if (sd_kart.blok_sayisi > KKFS_SD_ALAN_SONDAN)
  {
    uint32_t bas_blok = sd_kart.blok_sayisi - KKFS_SD_ALAN_SONDAN;
    int rc = kk_sdflash_baslat(&kkfs_sd, &sd_kart, bas_blok, KKFS_SD_SEKTOR);
    printf("KKFS alani: blok %lu..%lu (%lu sektor), adaptor rc=%d\n",
           bas_blok, bas_blok + KKFS_SD_SEKTOR * 8u - 1u, KKFS_SD_SEKTOR, rc);

    /* 1) Mount: kartı tara, kaldığımız yeri bul */
    uint32_t t0 = HAL_GetTick();
    rc = kkfs_mount(&fs, &kkfs_sd.flash);
    uint32_t mount_ms = HAL_GetTick() - t0;
    if (rc == KK_ERR_CORRUPT)                       /* süper blok yok: kart ilk kez kullanılıyor */
    {
      printf("KKFS bulunamadi -> formatlaniyor\n");
      rc = kkfs_format(&kkfs_sd.flash, rtc_unix());
      if (rc == KK_OK) rc = kkfs_mount(&fs, &kkfs_sd.flash);
    }
    printf("KKFS mount: rc=%d, %lu ms, %s, %lu baslik okundu, segment %lu, sonraki sira no %lu, atlanan yuva %lu\n",
           rc, mount_ms, fs.mount_ikili ? "ikili arama" : "tam tarama", fs.mount_baslik_okuma,
           fs.segment_adedi, fs.sonraki_sira_no, fs.atlanan_yuva);

    /* Karşılaştırma: aynı kartı eski yöntemle (tam tarama) bir daha mount et; süre ve sonuç aynı mı */
    if (rc == KK_OK)
    {
      static kkfs_t fs_ref;
      t0 = HAL_GetTick();
      int rc2 = kkfs_mount_dogrusal(&fs_ref, &kkfs_sd.flash);
      uint32_t ref_ms = HAL_GetTick() - t0;
      int ayni = (rc2 == KK_OK &&
                  fs_ref.aktif_sektor    == fs.aktif_sektor    && fs_ref.yazma_ofseti   == fs.yazma_ofseti &&
                  fs_ref.segment_sira    == fs.segment_sira    && fs_ref.sonraki_sira_no == fs.sonraki_sira_no &&
                  fs_ref.en_eski_sektor  == fs.en_eski_sektor  && fs_ref.segment_adedi  == fs.segment_adedi);
      printf("Karsilastirma, tam tarama: %lu ms, %lu baslik okundu -> sonuc %s\n",
             ref_ms, fs_ref.mount_baslik_okuma, ayni ? "AYNI" : "FARKLI!");
    }

    if (rc == KK_OK)
    {
      /* 2) Bu açılışta 10 kayıt ekle */
      uint32_t ilk_sira = fs.sonraki_sira_no, en_uzun_us = 0, eklenen = 0;
      for (int i = 0; i < 10; i++)
      {
        kk_kayit_t k;
        memset(&k, 0, sizeof(k));
        k.tip     = KK_TIP_ORNEK;
        k.zaman_s = rtc_unix();
        accel_read_xyz(&k.ax, &k.ay, &k.az);
        k.mesafe_cm = 0xFFFF;
        k.bayraklar = KK_BAYRAK_MESAFE_GECERSIZ;
        k.isik    = isik_oku();

        uint32_t c0 = DWT->CYCCNT;
        rc = kkfs_ekle(&fs, &k);
        uint32_t us = (DWT->CYCCNT - c0) / 168u;
        if (rc != KK_OK) { printf("kkfs_ekle HATA rc=%d\n", rc); break; }
        if (us > en_uzun_us) en_uzun_us = us;
        eklenen++;
      }
      printf("Eklenen: %lu kayit (sira no %lu..%lu), en uzun ekleme %lu us\n",
             eklenen, ilk_sira, fs.sonraki_sira_no - 1u, en_uzun_us);

      /* 3) Karttaki TÜM kayıtları baştan sona oku; sıra numaraları boşluksuz artmalı */
      kkfs_okuyucu_t o;
      kk_kayit_t k;
      uint32_t adet = 0, ilk = 0, son = 0, bosluk = 0;
      t0 = HAL_GetTick();
      rc = kkfs_okuyucu_ac(&fs, &o, 0, 0xFFFFFFFFu);
      while (rc == KK_OK && (rc = kkfs_sonraki(&o, &k)) == KK_OK)
      {
        if (adet == 0) ilk = k.sira_no;
        else if (k.sira_no != son + 1u) bosluk++;
        son = k.sira_no;
        adet++;
      }
      printf("Okunan: %lu kayit (sira no %lu..%lu), bosluk %lu, %lu ms, sonuc %s\n",
             adet, ilk, son, bosluk, HAL_GetTick() - t0,
             (rc == KKFS_BITTI && bosluk == 0 && adet == fs.sonraki_sira_no - ilk) ? "DOGRU" : "HATALI");
      printf("Adaptor: %lu blok karttan okundu, %lu istek onbellekten, %lu blok yazildi, %lu yazma atlandi\n",
             kkfs_sd.okunan_blok, kkfs_sd.onbellek_isabet, kkfs_sd.yazilan_blok, kkfs_sd.atlanan_yazma);
    }
  }




  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	    if (buttonEvent)
	    {
	      buttonEvent = 0;
	      printf("Butona basildi -> yon: %d, zaman: %lu ms\n", dir, msTicks);
	    }

	    if (0 && msTicks - lastAccel >= 200)    /* ivmeölçer çıktısı geçici olarak kapalı */
	    {
	      lastAccel = msTicks;
	      int16_t x, y, z;
	      accel_read_xyz(&x, &y, &z);
	      printf("X:%6ld  Y:%6ld  Z:%6ld mg\n",
	             (int32_t)x * 6 / 100, (int32_t)y * 6 / 100, (int32_t)z * 6 / 100);
	    }

	    if (msTicks - lastRtc >= 1000)          /* saniyede bir: saat + ivmeölçer -> konsol ve LCD */
	    {
	      lastRtc = msTicks;
	      uint8_t t[7];
	      if (HAL_I2C_Mem_Read(&hi2c3, 0x68 << 1, 0x00, I2C_MEMADD_SIZE_8BIT, t, 7, 10) == HAL_OK)
	      {
	        uint8_t ss = bcd2bin(t[0] & 0x7F), mi = bcd2bin(t[1]), hh = bcd2bin(t[2] & 0x3F);
	        uint8_t dd = bcd2bin(t[4]), mo = bcd2bin(t[5] & 0x1F), yy = bcd2bin(t[6]);
	        printf("RTC: 20%02d-%02d-%02d %02d:%02d:%02d\n", yy, mo, dd, hh, mi, ss);

	        uint16_t isik = isik_oku();
	        printf("Isik: %4u / 4095  (%4lu mV)\n", isik, (uint32_t)isik * 3000u / 4095u);

	        printf("5V hatti: %lu mV  (filtrelenen gecici dusus: %lu)\n", hat5v_mv(), geciciDusus);

	        int16_t x, y, z;
	        accel_read_xyz(&x, &y, &z);

	        char line[24];   /* LCD 16 karakter; ... */   /* 16 karakter + bitiş işareti */
	        snprintf(line, sizeof line, "%02d/%02d   %02d:%02d:%02d", dd, mo, hh, mi, ss);
	        lcd_set_cursor(0, 0);
	        lcd_print(line);
	        snprintf(line, sizeof line, "%5ld%5ld%5ld ",
	                 (int32_t)x * 6 / 100, (int32_t)y * 6 / 100, (int32_t)z * 6 / 100);
	        lcd_set_cursor(0, 1);
	        lcd_print(line);
	      }
	      else
	      {
	        printf("RTC okunamadi\n");
	      }
	    }

	    if (msTicks - lastVib >= 200)           /* her 200 ms'de titreşimi değerlendir */
	    {
	      lastVib = msTicks;

	      __disable_irq();                      /* kritik bölge: kesmeler bir anlık kapalı */
	      uint32_t n = vibEdges;
	      vibEdges = 0;
	      __enable_irq();

	      if (n > 0)
	      {
	        printf("Titresim! %lu kenar / 200 ms\n", n);
	        if (n >= 4)
	        {
	          buzzer_tone(3000, 30);            /* güçlü sarsıntıda kısa uyarı */
	        }
	      }
	    }

	    if (msTicks - lastSonar >= 200)         /* saniyede 5 ölçüm */
	    {
	      lastSonar = msTicks;
	      sonar_trigger();
	    }

	    if (echoReady)
	    {
	      echoReady = 0;
	      if (echoUs > 25000)                   /* ~430 cm üstü: sensörün menzili dışında, yankı yok */
	      {
	        printf("Mesafe: menzil disi\n");
	      }
	      else
	      {
	        printf("Mesafe: %lu cm  (%lu us)\n", echoUs / 58, echoUs);
	      }
	    }


	    /* Güç durumu değiştiyse bildir (karar kesmede verildi, burada sadece yazıyoruz) */
	    {
	      uint8_t simdiKesik = (gucDurum == GUC_KESIK);
	      if (simdiKesik && !oncekiKesik)
	      {
	        printf("!!! GUC KESINTISI (t = %lu ms)\n", gucKesintiMs);
	      }
	      else if (!simdiKesik && oncekiKesik)
	      {
	        printf("Guc geri geldi (%lu mV)\n", hat5v_mv());
	      }
	      oncekiKesik = simdiKesik;
	    }
	  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_12;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief ADC2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC2_Init(void)
{

  /* USER CODE BEGIN ADC2_Init 0 */

  /* USER CODE END ADC2_Init 0 */

  ADC_AnalogWDGConfTypeDef AnalogWDGConfig = {0};
  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC2_Init 1 */

  /* USER CODE END ADC2_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc2.Instance = ADC2;
  hadc2.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc2.Init.Resolution = ADC_RESOLUTION_12B;
  hadc2.Init.ScanConvMode = DISABLE;
  hadc2.Init.ContinuousConvMode = ENABLE;
  hadc2.Init.DiscontinuousConvMode = DISABLE;
  hadc2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc2.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc2.Init.NbrOfConversion = 1;
  hadc2.Init.DMAContinuousRequests = DISABLE;
  hadc2.Init.EOCSelection = ADC_EOC_SEQ_CONV;
  if (HAL_ADC_Init(&hadc2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure the analog watchdog
  */
  AnalogWDGConfig.WatchdogMode = ADC_ANALOGWATCHDOG_SINGLE_REG;
  AnalogWDGConfig.HighThreshold = 4095;
  AnalogWDGConfig.LowThreshold = 2662;
  AnalogWDGConfig.Channel = ADC_CHANNEL_11;
  AnalogWDGConfig.ITMode = ENABLE;
  if (HAL_ADC_AnalogWDGConfig(&hadc2, &AnalogWDGConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_11;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC2_Init 2 */

  /* USER CODE END ADC2_Init 2 */

}

/**
  * @brief I2C3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C3_Init(void)
{

  /* USER CODE BEGIN I2C3_Init 0 */

  /* USER CODE END I2C3_Init 0 */

  /* USER CODE BEGIN I2C3_Init 1 */

  /* USER CODE END I2C3_Init 1 */
  hi2c3.Instance = I2C3;
  hi2c3.Init.ClockSpeed = 100000;
  hi2c3.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c3) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C3_Init 2 */

  /* USER CODE END I2C3_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi1.Init.CLKPhase = SPI_PHASE_2EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_128;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 83;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 4294967295;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_BOTHEDGE;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 83;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 999;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */
  HAL_TIM_MspPostInit(&htim3);

}

/**
  * @brief TIM6 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM6_Init(void)
{

  /* USER CODE BEGIN TIM6_Init 0 */

  /* USER CODE END TIM6_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM6_Init 1 */

  /* USER CODE END TIM6_Init 1 */
  htim6.Instance = TIM6;
  htim6.Init.Prescaler = 83;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 999;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM6_Init 2 */

  /* USER CODE END TIM6_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CS_I2C_SPI_GPIO_Port, CS_I2C_SPI_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(OTG_FS_PowerSwitchOn_GPIO_Port, OTG_FS_PowerSwitchOn_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOD, LD4_Pin|LD3_Pin|LD5_Pin|LD6_Pin
                          |Audio_RST_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : CS_I2C_SPI_Pin */
  GPIO_InitStruct.Pin = CS_I2C_SPI_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CS_I2C_SPI_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : OTG_FS_PowerSwitchOn_Pin */
  GPIO_InitStruct.Pin = OTG_FS_PowerSwitchOn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(OTG_FS_PowerSwitchOn_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PDM_OUT_Pin */
  GPIO_InitStruct.Pin = PDM_OUT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
  HAL_GPIO_Init(PDM_OUT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : I2S3_WS_Pin */
  GPIO_InitStruct.Pin = I2S3_WS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF6_SPI3;
  HAL_GPIO_Init(I2S3_WS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : BOOT1_Pin */
  GPIO_InitStruct.Pin = BOOT1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BOOT1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : CLK_IN_Pin */
  GPIO_InitStruct.Pin = CLK_IN_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF5_SPI2;
  HAL_GPIO_Init(CLK_IN_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PB11 */
  GPIO_InitStruct.Pin = GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PB12 */
  GPIO_InitStruct.Pin = GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : SD_CS_Pin LD4_Pin LD3_Pin LD5_Pin
                           LD6_Pin Audio_RST_Pin */
  GPIO_InitStruct.Pin = SD_CS_Pin|LD4_Pin|LD3_Pin|LD5_Pin
                          |LD6_Pin|Audio_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*Configure GPIO pins : I2S3_MCK_Pin I2S3_SCK_Pin I2S3_SD_Pin */
  GPIO_InitStruct.Pin = I2S3_MCK_Pin|I2S3_SCK_Pin|I2S3_SD_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF6_SPI3;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : VBUS_FS_Pin */
  GPIO_InitStruct.Pin = VBUS_FS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(VBUS_FS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : OTG_FS_ID_Pin OTG_FS_DM_Pin OTG_FS_DP_Pin */
  GPIO_InitStruct.Pin = OTG_FS_ID_Pin|OTG_FS_DM_Pin|OTG_FS_DP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF10_OTG_FS;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : OTG_FS_OverCurrent_Pin */
  GPIO_InitStruct.Pin = OTG_FS_OverCurrent_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(OTG_FS_OverCurrent_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : Audio_SCL_Pin Audio_SDA_Pin */
  GPIO_InitStruct.Pin = Audio_SCL_Pin|Audio_SDA_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : MEMS_INT2_Pin */
  GPIO_InitStruct.Pin = MEMS_INT2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_EVT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(MEMS_INT2_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
