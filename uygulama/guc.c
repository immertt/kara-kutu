/*
 * guc.c - 5V hattı izleme ve güç kesintisi algılama (main.c'den taşındı; doğrulama: T10)
 */
#include "main.h"
#include "guc.h"

extern ADC_HandleTypeDef hadc2;

/* Geliştirme düzeneği (bilgisayar USB'si + breadboard, hat 4,1-4,4 V) için eşikler.
 * Final düzenekte (dış 5V + 1N5819, hat ~4,7 V): 4,4 V (3003) / 4,5 V (3071). Ölçüm: D6 */
#define ESIK_DUSUK   2457u   /* 3,6 V (bölücü 1/2, VREF 3,0 V) */
#define ESIK_GERI    2526u   /* 3,7 V: histerezis */

static volatile uint8_t  durum = GUC_NORMAL;
static volatile uint32_t kesinti_ms = 0;
static volatile uint32_t gecici_dusus = 0;

/* Watchdog'u yeniden kur (bayrağı temizleyip kesmeyi aç) */
static void watchdog_kur(void)
{
  __HAL_ADC_CLEAR_FLAG(&hadc2, ADC_FLAG_AWD);
  __HAL_ADC_ENABLE_IT(&hadc2, ADC_IT_AWD);
}

void guc_baslat(void)
{
  ADC2->LTR = ESIK_DUSUK;    /* watchdog alt eşiğini CubeMX'teki değer yerine buradaki tanımdan al */
  HAL_ADC_Start(&hadc2);     /* kesintisiz ölçüm; watchdog kesmesi CubeMX ayarında açık */
}

/* Watchdog alarm verdi. Henüz karar verme, sadece şüphelen. */
void guc_awd_isr(void)
{
  __HAL_ADC_DISABLE_IT(&hadc2, ADC_IT_AWD);   /* doğrulama bitene kadar tekrar tetiklenmesin */
  if (durum == GUC_NORMAL)
  {
    durum = GUC_SUPHE;
  }
}

/* Her 1 ms: şüpheyi doğrular ya da reddeder */
void guc_izle_1ms(void)
{
  static uint8_t  dusuk_sayac = 0;
  static uint16_t yuksek_sayac = 0;
  uint32_t ham = HAL_ADC_GetValue(&hadc2);    /* sürekli ölçümün son değeri */

  if (durum == GUC_SUPHE)
  {
    if (ham < ESIK_DUSUK)
    {
      if (++dusuk_sayac >= 3)                 /* 3 ms boyunca hep düşük: gerçek kesinti */
      {
        durum = GUC_KESIK;
        kesinti_ms = HAL_GetTick();
        dusuk_sayac = 0;
      }
    }
    else                                      /* normale döndü: geçici bir düşüştü */
    {
      gecici_dusus++;
      dusuk_sayac = 0;
      durum = GUC_NORMAL;
      watchdog_kur();
    }
  }
  else if (durum == GUC_KESIK)
  {
    if (ham > ESIK_GERI)
    {
      if (++yuksek_sayac >= 100)              /* 100 ms boyunca hep eşik üstü: güç geri geldi */
      {
        yuksek_sayac = 0;
        durum = GUC_NORMAL;
        watchdog_kur();
      }
    }
    else
    {
      yuksek_sayac = 0;
    }
  }
}

uint8_t  guc_durum(void)        { return durum; }
uint32_t guc_kesinti_ms(void)   { return kesinti_ms; }
uint32_t guc_gecici_dusus(void) { return gecici_dusus; }

uint32_t hat5v_mv(void)
{
  uint32_t ham = HAL_ADC_GetValue(&hadc2);    /* sürekli ölçümün en son sonucu */
  return ham * 3000u / 4095u * 2u;            /* bölücü 1/2 olduğu için x2 */
}
