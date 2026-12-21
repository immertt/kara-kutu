/*
 * arayuz.c - LCD ve buzzer (main.c'den taşındı)
 */
#include "main.h"
#include "arayuz.h"
#include "guc.h"

extern I2C_HandleTypeDef hi2c3;
extern TIM_HandleTypeDef htim3;

/* ======================= LCD ======================= */
/* PCF8574 çıkışları: P0=RS  P1=RW  P2=EN  P3=Arka ışık  P4..P7=D4..D7 */
#define LCD_ADRES  (0x27 << 1)   /* PCF8574T varsayılan adresi */
#define LCD_RS     0x01
#define LCD_EN     0x04
#define LCD_BL     0x08

static uint8_t arka_isik = LCD_BL;       /* her gönderimde arka ışık bitinin değeri */

/* 4 bitlik veriyi LCD'ye gönderir: EN'i 1 yapıp 0 yapmak = "bunu oku" */
static void lcd_yaz4(uint8_t bitler)
{
  uint8_t d = bitler | arka_isik;
  uint8_t sira[2] = { d | LCD_EN, d & ~LCD_EN };
  HAL_I2C_Master_Transmit(&hi2c3, LCD_ADRES, sira, 2, 10);
}

/* 8 bitlik bir byte'ı iki parça (önce üst 4 bit, sonra alt 4 bit) halinde gönderir */
static void lcd_gonder(uint8_t deger, uint8_t rs)
{
  lcd_yaz4((deger & 0xF0) | rs);
  lcd_yaz4(((deger << 4) & 0xF0) | rs);
}

static void lcd_komut(uint8_t komut)
{
  lcd_gonder(komut, 0);
  if (komut == 0x01 || komut == 0x02) HAL_Delay(2);   /* temizle/başa dön yavaş komutlar */
}

void lcd_baslat(void)
{
  HAL_Delay(50);                    /* LCD'nin açılmasını bekle */
  lcd_yaz4(0x30); HAL_Delay(5);     /* "8-bit moddasın" x3: hangi durumda olursa olsun */
  lcd_yaz4(0x30); HAL_Delay(1);     /* LCD'yi bilinen bir başlangıca getirir */
  lcd_yaz4(0x30); HAL_Delay(1);
  lcd_yaz4(0x20); HAL_Delay(1);     /* şimdi 4-bit moda geç */
  lcd_komut(0x28);                  /* 4-bit, 2 satır, 5x8 karakter */
  lcd_komut(0x0C);                  /* ekran açık, imleç kapalı */
  lcd_komut(0x06);                  /* her karakterden sonra imleç sağa */
  lcd_komut(0x01);                  /* temizle */
}

void lcd_imlec(uint8_t sutun, uint8_t satir)
{
  lcd_komut(0x80 | (sutun + (satir ? 0x40 : 0x00)));   /* 2. satır 0x40'tan başlar */
}

void lcd_yaz(const char *s)
{
  /* Tam bir ekran yenilemesi ~20 ms sürer; kesintide kartın yazabildiği toplam süre ~30 ms (D4).
   * Elektrik gittiyse yarıda bırak: ana döngü hemen güç kaybı kaydına dönsün. */
  while (*s && guc_durum() != GUC_KESIK) lcd_gonder((uint8_t)*s++, LCD_RS);
}


void lcd_arka_isik(uint8_t acik)
{
  uint8_t d;
  arka_isik = acik ? LCD_BL : 0;
  d = arka_isik;                         /* EN = 0: LCD'ye veri gitmez, yalnızca arka ışık pini değişir */
  HAL_I2C_Master_Transmit(&hi2c3, LCD_ADRES, &d, 1, 10);
}

/* ======================= Buzzer ======================= */

static volatile uint16_t bip_kalan_ms = 0;

void buzzer_baslat(void)
{
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);            /* sessiz başla */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
}

void buzzer_cal(uint32_t frekans_hz, uint16_t sure_ms)
{
  uint32_t periyot = 1000000u / frekans_hz;                   /* 1 MHz tik cinsinden periyot */
  __HAL_TIM_SET_AUTORELOAD(&htim3, periyot - 1);              /* frekans */
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, periyot / 2);  /* %50 doluluk */
  __HAL_TIM_SET_COUNTER(&htim3, 0);
  bip_kalan_ms = sure_ms;
}

void buzzer_tik_1ms(void)
{
  if (bip_kalan_ms > 0 && --bip_kalan_ms == 0)
  {
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);          /* süre doldu: sustur */
  }
}
