/*
 * uygulama.c - Kara kutu uygulaması (tasarim.md §5)
 *
 *   KESME (TIM6, her 1 ms)                      ANA DÖNGÜ
 *   ─ her 100 ms: sensörleri oku, kayıt oluştur   ─ ring buffer'da kayıt varsa al -> kkfs_ekle (SD)
 *     -> ring buffer'a koy  (SD'ye DOKUNMAZ)      ─ her 100 ms: mesafe ölçümünü tetikle
 *   ─ zamanı ilerlet, güç izle, buzzer            ─ her 1 s: sıcaklık, LCD, durum satırı
 *
 * SD kart bir yazmada onlarca ms meşgul kalabilir; bu sırada örnekleme kesmede sürer, kayıtlar
 * ring buffer'da bekler (G6: belleğe yazma örneklemeyi durdurmaz).
 *
 * GÜÇ KESİNTİSİ (tasarim.md §8): kesme kesintiyi doğruladığı anda örneklemeyi durdurur; ana döngü
 * tamponda bekleyenleri SD'ye yazar, bir "güç kaybı" sistem kaydı ekler ve SD'ye dokunmayı bırakır.
 *
 * SD HATASI: darbe SD kartın temasını bir an koparabilir (D17). Örnekleme sürer, kayıtlar RAM'de bekler;
 * ana döngü saniyede bir kartı yeniden başlatıp KKFS'yi bağlar ve yarım kalan kayıttan devam eder.
 *
 * VERİ DÖKÜMÜ: mavi butona basınca son DOKUM_SURE_S saniyenin kayıtları konsola "D," ile başlayan CSV
 * satırları olarak yazılır. Kayıt sürerken yavaşça yapılır (DOKUM_ARALIK_MS'de bir satır): SWV hattı hızlı
 * dökümde veri kaybediyor (D16). Her satır kaydın kendi CRC32'sini taşır; bilgisayar bozuk satırı ayırt eder.
 */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "uygulama.h"
#include "sensorler.h"
#include "guc.h"
#include "arayuz.h"
#include "sd_kart.h"
#include "kk_sdflash.h"
#include "kkfs.h"
#include "ringbuf.h"
#include "olay.h"
#include "t6_rapor.h"
#include "t7_hiz.h"

extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim6;

#define ORNEK_PERIYOT_MS      100u       /* G1: sürekli kayıt 10 Hz */
#define IVME_PERIYOT_MS       10u        /* G2: olay algılama ve olay kaydı için ivme 100 Hz */
#define OLAY_PARCA            10u        /* ana döngünün her turunda yazılacak en çok olay örneği */
#define KKFS_SD_SEKTOR        2048ul     /* KKFS alanı: 2048 sektör x 4 KB = 8 MB */
#define KKFS_SD_ALAN_SONDAN   32768ul    /* alan, kartın sonundan 16 MB geride başlar (D10) */

/* KK_TIP_SISTEM kayıtlarında olayın türü, kaydın "ayrilmis" byte'ında (ofset 27) tutulur */
#define SISTEM_ACILIS         1u         /* cihaz açıldı */
#define SISTEM_GUC_KAYBI      2u         /* elektrik kesildi (bu kayıttan sonra SD'ye yazılmaz) */
#define SISTEM_GUC_GELDI      3u         /* kart kapanmadan elektrik geri geldi, kayıt devam ediyor */
#define SISTEM_SD_GELDI       4u         /* SD kart hata verdi, yeniden başlatıldı; bekleyen kayıtlar yazılıyor */

#define SISTEM_TUTMA          5u         /* D4 ölçümü: kesintiden sonra yazılabilen deneme kaydı (zaman_ms = geçen süre) */

/* D4: 1 iken kart, güç kaybı kaydından sonra ölene kadar deneme kaydı yazar. Son yazılabilen kaydın süresi,
 * kondansatörlerin SD'yi ne kadar yaşattığını verir. Ölçüm bitince 0 yapılacak. */
#define TUTMA_OLCUMU          0

/* T6: otomatik kesinti testi. Açılış kaydına test bilgisi yazılır (t6_rapor.h), açılışta bip çalmaz.
 * Kart CubeIDE'den (debugger ile) başlatılırsa karttaki kayıtlardan sonuç raporunu yazar. Test bitince 0 yapılacak. */
#define T6_TESTI              0

/* T7: KKFS ile FatFs'in gerçek karttaki yazma hızı. Yalnızca debugger ile başlatılınca, kayıt başlamadan önce
 * bir kez çalışır (~1 dakika). Kartın sonundaki 8 MB'ı kullanır; kara kutunun kayıtlarına dokunmaz. Bitince 0. */
#define T7_HIZ                0
#define T7_ALAN_SONDAN        16384ul    /* KKFS alanının bittiği yer = kartın sonundan 8 MB geri */

#define SD_DENEME_MS          1000u      /* SD hatasında yeniden bağlanma denemeleri arası */

#define DOKUM_SURE_S          60u        /* butonla dökülecek süre: son 60 s (~600 kayıt) */
#define DOKUM_PAY_S           10u        /* olay örnekleri ve SD hatasında bekleyenler gecikmeli yazılır: erken başla */
#define DOKUM_PARCA           1u         /* her seferde yazılacak satır */
#define DOKUM_ARALIK_MS       5u         /* iki parça arası: ~200 satır/s (~13 KB/s), SWV taşmasın (D16) */

/* ---------------- Paylaşılan durum (kesme <-> ana döngü) ---------------- */
static olay_t olay;                           /* 100 Hz ivme tamponu + olay penceresi (olay.h) */
static ringbuf_t rb;                          /* kesme koyar, ana döngü alır (kilitsiz, tasarim.md §5.1) */
static volatile uint8_t  kayit_acik = 0;      /* 1: kesme kayıt üretir */
static volatile uint32_t ms_sayac = 0;        /* TIM6 tik sayısı */
static volatile uint32_t zaman_s = 0;         /* Unix zamanı: açılışta RTC'den, sonra kesme ilerletir */
static volatile uint16_t zaman_ms = 0;
static volatile uint8_t  rtc_gecersiz = 0;
static uint8_t zaman_tahmini = 0;             /* 1: RTC okunamadı, zaman son kayıttan tahmin edildi */
static volatile int16_t  sicaklik = 0;        /* 0,25 °C; ana döngü saniyede bir I2C'den günceller */

/* Güç kesintisi: kesme işaretler, ana döngü işler */
static volatile uint8_t  kesinti_var = 0;     /* 1: kesme kesintiyi doğruladı, ana döngü henüz işlemedi */
static volatile uint32_t kesinti_cyc = 0;     /* doğrulandığı an (DWT), işlem süresini ölçmek için */

/* Mavi buton (PA0): kesme titreşimi süzer, basılınca ana döngüye haber verir */
static volatile uint8_t  dokum_istegi = 0;

/* G6 ölçümü: iki TIM6 kesmesi arasındaki en uzun süre (DWT döngüsü; 168.000 = 1 ms) */
static volatile uint32_t tik_onceki = 0;
static volatile uint32_t tik_en_uzun = 0;

/* ---------------- Yalnızca ana döngünün kullandıkları ---------------- */
static kk_sdflash_t kkfs_sd;
static kkfs_t fs;
static uint8_t  kkfs_hazir = 0;
static uint8_t  kesik_mod = 0;                /* 1: güç kaybı kaydı yazıldı, SD'ye dokunulmuyor */
static uint32_t ekle_adet = 0, ekle_hata = 0;
static uint32_t ekle_en_az = 0xFFFFFFFFu, ekle_en_cok = 0;
static uint64_t ekle_toplam = 0;
static uint32_t olay_yazilan = 0, olay_t0 = 0; /* süren olayda SD'ye yazılan örnek, başladığı an */
static uint32_t ekle_dagilim[5];              /* <1 ms, 1-2 ms, 2-5 ms, 5-20 ms, >=20 ms */

/* SD hatası ve kurtarma */
static uint8_t    kayit_basladi = 0;          /* 1: açılış kaydı yazıldı, örnekleme başladı */
static uint8_t    yarim_var = 0;              /* 1: hata anında yazılmakta olan kayıt "yarim"da bekliyor */
static kk_kayit_t yarim;
static uint32_t   yarim_sira = 0;             /* o kaydın alacağı sıra numarası */
static uint32_t   sd_hata_t0 = 0, sd_son_deneme = 0, sd_kurtarma = 0;
static uint32_t   gec_guc_kaybi_s = 0;        /* SD yokken elektrik de kesildiyse o an; kart gelince yazılır */

static uint32_t son_mount_ms = 0;
static int t6_no = 0;                         /* T6: bu açılışın sırası; 0: test dışı (debugger bağlı) */

/* Veri dökümü: birkaç döngü turuna yayılır, durumu burada tutulur */
static struct {
  uint8_t        aktif;
  kkfs_okuyucu_t o;                           /* KKFS okuyucusu (zaman aralığını ikili aramayla bulur) */
  uint32_t       bas_s;                       /* aralığın başı */
  uint32_t       son_sira;                    /* döküm başladığında en son yazılmış kayıt: buraya kadar */
  uint32_t       adet;
  uint32_t       t0;
} dokum;

/* ======================= KESME TARAFI ======================= */

static olay_ornek_t son_ivme;                 /* en son ivme örneği (yalnızca kesme kullanır) */

/* Her 10 ms: ivmeyi okuyup olay tamponuna koyar; darbe varsa olay penceresi açılır */
static void ivme_ornegi_al(void)
{
  ivme_oku(&son_ivme.ax, &son_ivme.ay, &son_ivme.az);
  son_ivme.zaman_s  = zaman_s;
  son_ivme.zaman_ms = zaman_ms;
  olay_ornek_koy(&olay, &son_ivme);
}

/* Her 100 ms: sensörlerden bir kayıt oluşturup ring buffer'a koyar (birkaç µs) */
static void ornek_al(void)
{
  kk_kayit_t k;
  uint32_t n;

  memset(&k, 0, sizeof(k));
  k.tip      = KK_TIP_ORNEK;
  k.zaman_s  = zaman_s;
  k.zaman_ms = zaman_ms;
  k.ax = son_ivme.ax; k.ay = son_ivme.ay; k.az = son_ivme.az;   /* aynı tikte okundu */
  k.mesafe_cm = sonar_mesafe_cm(HAL_GetTick());
  if (k.mesafe_cm == SONAR_GECERSIZ) k.bayraklar |= KK_BAYRAK_MESAFE_GECERSIZ;
  if (rtc_gecersiz)                  k.bayraklar |= KK_BAYRAK_RTC_GECERSIZ;
  if (guc_durum() != GUC_NORMAL)     k.bayraklar |= KK_BAYRAK_KESINTIDE;   /* watchdog şüphelenirken alındı */
  k.sicaklik = sicaklik;
  k.isik     = isik_oku();
  n = titresim_al_sifirla();
  k.titresim = (uint8_t)(n > 255u ? 255u : n);

  rb_koy(&rb, &k);                            /* doluysa atılır ve rb.kayip artar (sessizce kaybolmaz) */
}

/* Buton: 20 ms boyunca aynı kalırsa kabul et (mekanik titreşimi süzer); basma anında istek bırak */
static void buton_tik_1ms(void)
{
  static uint8_t ham_onceki = 0, sabit = 0, ayni_ms = 0;
  uint8_t ham = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET);

  if (ham != ham_onceki) { ham_onceki = ham; ayni_ms = 0; }
  else if (ayni_ms < 20) ayni_ms++;

  if (ayni_ms == 20 && ham != sabit)
  {
    sabit = ham;
    if (sabit) dokum_istegi = 1;              /* basıldı (bırakma anı yok sayılır) */
  }
}

/* TIM6: her 1 ms */
static void tik_1ms(void)
{
  uint32_t simdi = DWT->CYCCNT;
  if (tik_onceki != 0 && simdi - tik_onceki > tik_en_uzun) tik_en_uzun = simdi - tik_onceki;
  tik_onceki = simdi;

  ms_sayac++;
  if (++zaman_ms >= 1000u)
  {
    zaman_ms = 0;
    zaman_s++;
  }
  guc_izle_1ms();
  buzzer_tik_1ms();
  buton_tik_1ms();

  if (kayit_acik && guc_durum() == GUC_KESIK)
  {
    kayit_acik  = 0;                          /* kesinti doğrulandı: yeni kayıt üretme */
    kesinti_cyc = DWT->CYCCNT;
    kesinti_var = 1;                          /* ana döngü tamponu boşaltıp güç kaybı kaydını yazacak */
  }

  if (kayit_acik && (ms_sayac % IVME_PERIYOT_MS) == 0)
  {
    ivme_ornegi_al();                         /* ornek_al'dan ÖNCE: 10 Hz kayıt bu örneği kullanır */
  }
  if (kayit_acik && (ms_sayac % ORNEK_PERIYOT_MS) == 0)
  {
    ornek_al();
  }
}

/* HAL'in kesme geri çağırmaları: her biri ilgili modüle yönlendirilir */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6) tik_1ms();
}

void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
  if (pin == GPIO_PIN_12) titresim_kenar_isr();
}

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2 && htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1)
  {
    sonar_yakala_isr(HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1),
                     HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_SET);
  }
}

void HAL_ADC_LevelOutOfWindowCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC2) guc_awd_isr();
}

/* ======================= KKFS'YE YAZMA ======================= */

/* Bütün kayıtlar karta buradan yazılır. Hata olursa kaydı saklar, kartı "hazır değil" yapar;
 * sd_kurtar() kartı geri getirince aynı kayıttan devam eder. */
static int kkfs_yaz(kk_kayit_t *k)
{
  if (!kkfs_hazir) return KK_ERR_IO;

  uint32_t sira = fs.sonraki_sira_no;
  int rc = kkfs_ekle(&fs, k);
  if (rc != KK_OK)
  {
    ekle_hata++;
    kkfs_hazir    = 0;
    yarim         = *k;
    yarim_sira    = sira;
    yarim_var     = 1;
    dokum.aktif   = 0;
    sd_hata_t0    = HAL_GetTick();
    sd_son_deneme = ms_sayac;
    HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_SET);     /* kırmızı LED */
    printf("!!! SD HATASI rc=%d (sira %lu): kayitlar RAM'de bekliyor, kart yeniden denenecek\n", rc, sira);
  }
  return rc;
}

/* Açılış / güç kaybı / güç geldi / SD geldi gibi olayları KKFS'ye yazar */
static int sistem_kaydi_yaz(uint8_t kod, uint32_t zaman)
{
  kk_kayit_t k;

  memset(&k, 0, sizeof(k));
  k.tip       = KK_TIP_SISTEM;
  k.ayrilmis  = kod;
  k.zaman_s   = zaman;
  k.bayraklar = rtc_gecersiz ? KK_BAYRAK_RTC_GECERSIZ : 0;
  if (kod == SISTEM_GUC_KAYBI) k.bayraklar |= KK_BAYRAK_KESINTIDE;
  return kkfs_yaz(&k);
}

/* ======================= BAŞLATMA ======================= */

/* Mavi buton şu an basılı mı? */
static int buton_basili(void)
{
  return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET;
}

/* SD kart -> KKFS: kartı başlatır, KKFS'yi bağlar. 1: hazır
 * KKFS bulunamazsa KENDİLİĞİNDEN FORMATLAMAZ: gevşek bir kablo dolu kartı "boş" gösterebilir ve bütün
 * kayıtlar silinirdi. Yeni kartı formatlamak için mavi buton basılı tutulur (format_izni). */
static int kkfs_ac(int format_izni)
{
  int rc = sd_baslat();
  if (rc != 0)
  {
    printf("SD BASLATILAMADI (adim %d)\n", -rc);
    return 0;
  }
  if (sd_kart_hazirla() != 0 || sd_kart.blok_sayisi <= KKFS_SD_ALAN_SONDAN)
  {
    printf("SD kapasitesi okunamadi\n");
    return 0;
  }
  rc = kk_sdflash_baslat(&kkfs_sd, &sd_kart, sd_kart.blok_sayisi - KKFS_SD_ALAN_SONDAN, KKFS_SD_SEKTOR);
  if (rc != KK_OK) return 0;

  uint32_t t0 = HAL_GetTick();
  rc = kkfs_mount(&fs, &kkfs_sd.flash);
  if (rc == KK_ERR_CORRUPT && !format_izni)
  {
    printf("KKFS bulunamadi. Yeni kartsa formatlamak icin mavi butonu basili tut.\n");
    return 0;
  }
  if (rc == KK_ERR_CORRUPT)
  {
    printf("KKFS bulunamadi, buton basili -> formatlaniyor\n");
    rc = kkfs_format(&kkfs_sd.flash, rtc_unix());
    if (rc == KK_OK) rc = kkfs_mount(&fs, &kkfs_sd.flash);
  }
  son_mount_ms = HAL_GetTick() - t0;
  printf("KKFS mount: rc=%d, %lu ms, %s, segment %lu, sonraki sira no %lu, atlanan yuva %lu\n",
         rc, son_mount_ms, fs.mount_ikili ? "ikili arama" : "tam tarama",
         fs.segment_adedi, fs.sonraki_sira_no, fs.atlanan_yuva);
  return rc == KK_OK;
}

/* Program CubeIDE'nin debugger'ıyla mı çalışıyor? (elektrik kesilince sıfırlanır) */
#if T6_TESTI || T7_HIZ
static int debugger_var(void)
{
  return (CoreDebug->DHCSR & CoreDebug_DHCSR_C_DEBUGEN_Msk) != 0;
}
#endif

/* KKFS'ye en son yazılan kaydın zamanı (RTC okunamazsa zaman oradan sürsün, geriye gitmesin). 0: yok */
static uint32_t son_kayit_zamani(void)
{
  kk_kayit_t k;
  if (fs.aktif_sektor == 0 || fs.yazma_ofseti <= KKFS_BASLIK_BOYUT) return 0;
  uint32_t adres = fs.aktif_sektor * kkfs_sd.flash.sector_size + fs.yazma_ofseti - KK_KAYIT_BOYUT;
  if (kkfs_sd.flash.read(&kkfs_sd.flash, adres, &k, sizeof(k)) != KK_OK || !kk_kayit_gecerli(&k)) return 0;
  return k.zaman_s;
}

/* Açılış kaydını yazar ve örneklemeyi başlatır (kart ilk kez hazır olduğunda, bir kez) */
static void kaydi_baslat(void)
{
  uint32_t baslangic = rtc_unix();
  if (baslangic == 0)                                   /* saat okunamıyor: son kayıttan devam et, işaretle */
  {
    baslangic = son_kayit_zamani() + 1u;
    rtc_gecersiz = 1;
    zaman_tahmini = 1;
    printf("RTC okunamadi: zaman son kayittan surduruluyor (tahmini)\n");
  }

  /* "Cihaz bu anda açıldı" (kesintiden sonra açılışlar raporda buradan sayılır) */
  kk_kayit_t k;
  memset(&k, 0, sizeof(k));
  k.tip       = KK_TIP_SISTEM;
  k.ayrilmis  = SISTEM_ACILIS;
  k.zaman_s   = baslangic;
  k.bayraklar = rtc_gecersiz ? KK_BAYRAK_RTC_GECERSIZ : 0;
#if T6_TESTI
  if (debugger_var())
  {
    t6_rapor(&fs);
    uint32_t t = rtc_unix();                            /* tarama uzun sürer: saati yeniden al */
    if (t > baslangic) k.zaman_s = baslangic = t;
  }
  else
  {
    t6_no       = t6_son_acilis(&fs) + 1;
    k.ax        = T6_TEST_NO;
    k.ay        = (int16_t)t6_no;
    k.az        = (int16_t)son_mount_ms;
    k.mesafe_cm = (uint16_t)HAL_GetTick();
    k.isik      = (uint16_t)fs.atlanan_yuva;
    k.titresim  = (uint8_t)(RCC->CSR >> 25);
  }
  __HAL_RCC_CLEAR_RESET_FLAGS();
#endif
  if (kkfs_yaz(&k) == KK_OK)
  {
    printf("Acilis kaydi yazildi: sira no %lu\n", fs.sonraki_sira_no - 1u);
  }

  /* Zamanı RTC'den al. Bu andan sonra kesme her 100 ms'de kayıt, her 10 ms'de ivme örneği üretir. */
  rb_baslat(&rb);
  olay_baslat(&olay);
  __disable_irq();
  zaman_s  = baslangic;
  zaman_ms = 0;
  tik_en_uzun = 0;
  kayit_acik = 1;
  __enable_irq();
  kayit_basladi = 1;

  if (t6_no == 0) buzzer_cal(2000, 80);
  printf("Kayit basladi (%u ms periyot)\n", ORNEK_PERIYOT_MS);
}

#if T7_HIZ
_Static_assert(KKFS_SD_ALAN_SONDAN >= KKFS_SD_SEKTOR * 8u + T7_ALAN_SONDAN, "T7 alani KKFS alaniyla cakisiyor");
static uint32_t dwt_saat(void) { return DWT->CYCCNT; }
#endif

void uygulama_baslat(void)
{
  printf("\n=== Kara Kutu v1.0 ===\n");

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;   /* DWT döngü sayacı: µs ölçümleri için */
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  buzzer_baslat();
  HAL_TIM_Base_Start_IT(&htim6);                    /* 1 ms tik (henüz kayıt üretmiyor) */
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);       /* mesafe yankısı yakalama */

  i2c_hazirla();                                    /* LCD + RTC hattı kilitli kaldıysa aç */
  printf("Ivmeolcer WHO_AM_I = 0x%02X (beklenen 0x3F)\n", ivme_baslat());
  int rtc = rtc_hazirla();
  rtc_gecersiz = (rtc == 1 || rtc == 2);
  printf("RTC %s\n", rtc == 0 ? "gecerli" : rtc == 1 ? "gecersizdi -> derleme zamanina kuruldu" :
         rtc == 3 ? "geri kalmisti -> derleme zamanina ileri alindi" : "OKUNAMADI");
  int16_t s;
  if (rtc_sicaklik(&s) == 0) sicaklik = s;

  lcd_baslat();
  lcd_imlec(0, 0); lcd_yaz("Kara Kutu v1.0  ");
  lcd_imlec(0, 1); lcd_yaz("SD aciliyor...");
  guc_baslat();

  kkfs_hazir = (uint8_t)kkfs_ac(buton_basili());
#if T7_HIZ
  if (kkfs_hazir && debugger_var())
  {
    t7_hiz(&sd_kart, sd_kart.blok_sayisi - T7_ALAN_SONDAN, T7_ALAN_SONDAN, dwt_saat, SystemCoreClock / 1000000u);
  }
#endif
  if (kkfs_hazir)
  {
    kaydi_baslat();
  }
  else                                                 /* ana döngü denemeyi sürdürür (sd_kurtar) */
  {
    HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_SET);   /* kırmızı LED */
    buzzer_cal(400, 500);
    sd_hata_t0 = HAL_GetTick();
  }
}

/* ======================= ANA DÖNGÜ ======================= */

/* Tek kaydı KKFS'ye yazar, süreyi ölçer */
static void kaydi_yaz(kk_kayit_t *k)
{
  uint32_t c0 = DWT->CYCCNT;
  int rc = kkfs_yaz(k);
  uint32_t us = (DWT->CYCCNT - c0) / 168u;

  if (rc != KK_OK) return;                    /* kayıt "yarim"da saklandı, kart gelince yazılacak */
  ekle_adet++;
  ekle_toplam += us;
  if (us < ekle_en_az) ekle_en_az = us;
  if (us > ekle_en_cok) ekle_en_cok = us;
  ekle_dagilim[us < 1000u ? 0 : us < 2000u ? 1 : us < 5000u ? 2 : us < 20000u ? 3 : 4]++;
}

/* Ring buffer'daki bütün kayıtları KKFS'ye yazar. Kart hazır değilse kayıtlar tamponda bekler (6,4 s'lik yer) */
static void tamponu_yaz(void)
{
  kk_kayit_t k;
  while (kkfs_hazir && rb_al(&rb, &k)) kaydi_yaz(&k);
}

/* SD hatasından sonra saniyede bir: kartı yeniden başlat, KKFS'yi bağla, kaldığı yerden devam et */
static void sd_kurtar(void)
{
  if (ms_sayac - sd_son_deneme < SD_DENEME_MS) return;
  sd_son_deneme = ms_sayac;

  if (!kkfs_ac(!kayit_basladi && buton_basili())) return;    /* kayıt başladıktan sonra asla format yok */
  kkfs_hazir = 1;
  sd_kurtarma++;
  HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_RESET);

  if (!kayit_basladi)                         /* kart açılışta yoktu, yeni geldi */
  {
    kaydi_baslat();
    return;
  }
  if (yarim_var)
  {
    /* Hata anındaki kayıt karta ulaşmış olabilir: mount onu gördüyse sıra numarası ilerlemiştir */
    kk_kayit_t k = yarim;
    int kartta = fs.sonraki_sira_no > yarim_sira;
    yarim_var = 0;
    printf("Yarim kalan kayit (sira %lu): %s\n", yarim_sira, kartta ? "kartta saglam bulundu" : "yeniden yaziliyor");
    if (!kartta && kkfs_yaz(&k) != KK_OK) return;
  }
  if (gec_guc_kaybi_s != 0)
  {
    if (sistem_kaydi_yaz(SISTEM_GUC_KAYBI, gec_guc_kaybi_s) != KK_OK) return;
    gec_guc_kaybi_s = 0;
  }
  if (sistem_kaydi_yaz(SISTEM_SD_GELDI, zaman_s) != KK_OK) return;
  printf("SD GERI GELDI (%lu. kurtarma): kart %lu ms yoktu, tamponda %lu kayit bekliyor, kayip %lu\n",
         sd_kurtarma, HAL_GetTick() - sd_hata_t0, rb_doluluk(&rb), rb.kayip);
}

/* Olay varsa penceredeki örnekleri (2 s önce + 2 s sonra, 100 Hz) parça parça KKFS'ye yazar.
 * Tetiği çeken örnek KK_TIP_OLAY, diğerleri KK_TIP_ORNEK; hepsinde OLAY_ICINDE bayrağı var. */
static void olayi_yaz(void)
{
  olay_ornek_t s;
  int tetik_mi;

  if (!olay.aktif || !kkfs_hazir || kesik_mod) return;   /* kart yoksa pencere RAM'de bekler */

  if (olay_yazilan == 0)
  {
    olay_t0 = HAL_GetTick();
    HAL_GPIO_WritePin(GPIOD, LD3_Pin, GPIO_PIN_SET);     /* turuncu LED: olay yazılıyor */
    printf("*** OLAY #%lu algilandi\n", olay.olay_adedi);
  }
  for (uint32_t i = 0; i < OLAY_PARCA && kkfs_hazir && olay_al(&olay, &s, &tetik_mi); i++)
  {
    kk_kayit_t k;
    memset(&k, 0, sizeof(k));
    k.tip       = tetik_mi ? KK_TIP_OLAY : KK_TIP_ORNEK;
    k.bayraklar = KK_BAYRAK_OLAY_ICINDE | KK_BAYRAK_MESAFE_GECERSIZ;   /* bu örneklerde yalnızca ivme var */
    if (rtc_gecersiz) k.bayraklar |= KK_BAYRAK_RTC_GECERSIZ;
    k.zaman_s   = s.zaman_s;
    k.zaman_ms  = s.zaman_ms;
    k.ax = s.ax; k.ay = s.ay; k.az = s.az;
    k.mesafe_cm = SONAR_GECERSIZ;
    kaydi_yaz(&k);
    olay_yazilan++;
  }
  if (!olay.aktif)
  {
    HAL_GPIO_WritePin(GPIOD, LD3_Pin, GPIO_PIN_RESET);
    printf("*** OLAY bitti: %lu ornek yazildi, %lu ms surdu, ezilen %lu\n",
           olay_yazilan, HAL_GetTick() - olay_t0, olay.ezilen);
    olay_yazilan = 0;
  }
}

/* Saniyede bir: LCD ve konsol */
static void durum_goster(void)
{
  static uint32_t i2c_hata_s = 0;
  rtc_zaman_t z;
  char satir[24];
  int16_t s;

  int i2c_var = (rtc_sicaklik(&s) == 0);
  if (i2c_var) sicaklik = s;
  else if (!kesik_mod && ++i2c_hata_s % 10u == 1u)       /* ilk hatada ve sonra 10 s'de bir */
  {
    printf("I2C (LCD+RTC) cevap vermiyor, kurtarma deneniyor\n");
    if (i2c_hazirla() == 0) lcd_baslat();
  }
  if (i2c_var && zaman_tahmini)                          /* saat geri geldi: tahmini zamanı düzelt (yalnız ileri) */
  {
    uint32_t t = rtc_unix();
    if (t > zaman_s) { __disable_irq(); zaman_s = t; __enable_irq(); rtc_gecersiz = 0; zaman_tahmini = 0; }
  }
  s = sicaklik;                               /* okunamadıysa son bilinen değer */
  int16_t s_tam = (int16_t)(s / 4), s_kesir = (int16_t)((s < 0 ? -s : s) % 4 * 25);

  if (!kesik_mod && i2c_var && rtc_oku(&z) == 0)
  {
    snprintf(satir, sizeof satir, "%02u:%02u:%02u %3d.%02dC", z.saat, z.dakika, z.saniye, s_tam, s_kesir);
    lcd_imlec(0, 0); lcd_yaz(satir);
  }
  if (!kesik_mod && i2c_var)
  {
    if (kkfs_hazir) snprintf(satir, sizeof satir, "Kayit:%-10lu", fs.sonraki_sira_no - 1u);
    else            snprintf(satir, sizeof satir, "SD HATA! bekle  ");
    if (kkfs_hazir && t6_no > 0) snprintf(satir, sizeof satir, "T6 #%-4d %-7lu", t6_no, fs.sonraki_sira_no - 1u);
    lcd_imlec(0, 1); lcd_yaz(satir);
  }

  printf("[%5lu s] kayit %lu (son sira %lu) | tampon en cok %lu/%u, kayip %lu | "
         "ekleme us en az/ort/en cok %lu/%lu/%lu | tik en uzun %lu us | 5V %lu mV\n",
         ms_sayac / 1000u, ekle_adet, kkfs_hazir ? fs.sonraki_sira_no - 1u : 0ul,
         rb.en_yuksek, RB_KAPASITE, rb.kayip,
         ekle_adet ? ekle_en_az : 0ul, ekle_adet ? (uint32_t)(ekle_toplam / ekle_adet) : 0ul, ekle_en_cok,
         tik_en_uzun / 168u, hat5v_mv());
}

/* 10 saniyede bir: ekleme süresi dağılımı (rapor için) */
static void dagilim_goster(void)
{
  printf("Ekleme suresi dagilimi: <1ms %lu | 1-2ms %lu | 2-5ms %lu | 5-20ms %lu | >=20ms %lu | hata %lu, kurtarma %lu\n",
         ekle_dagilim[0], ekle_dagilim[1], ekle_dagilim[2], ekle_dagilim[3], ekle_dagilim[4], ekle_hata, sd_kurtarma);
}

/* ======================= VERİ DÖKÜMÜ ======================= */

/* Son DOKUM_SURE_S saniyenin kayıtlarını dökmeye başlar */
static void dokum_baslat(void)
{
  uint32_t simdi_s = zaman_s;
  uint32_t bas_s = simdi_s > DOKUM_SURE_S ? simdi_s - DOKUM_SURE_S : 0;

  if (kkfs_okuyucu_ac(&fs, &dokum.o, bas_s > DOKUM_PAY_S ? bas_s - DOKUM_PAY_S : 0, 0xFFFFFFFFu) != KK_OK) return;
  dokum.aktif    = 1;
  dokum.bas_s    = bas_s;
  dokum.son_sira = fs.sonraki_sira_no - 1u;   /* dökümü sırasında eklenenleri dökme: sonsuza uzamasın */
  dokum.adet     = 0;
  dokum.t0       = HAL_GetTick();
  buzzer_cal(1500, 50);
  printf("D,# DOKUM BASLADI: zaman %lu..%lu (son %u s), son sira %lu\n",
         bas_s, simdi_s, DOKUM_SURE_S, dokum.son_sira);
  printf("D,sira,tip,kod,zaman_s,zaman_ms,ax,ay,az,mesafe_cm,sicaklik_c4,isik,titresim,bayraklar,crc\n");
}

/* Bir parça (en çok DOKUM_PARCA satır) döker; bitince özet yazar */
static void dokum_adim(void)
{
  kk_kayit_t k;

  for (uint32_t i = 0; i < DOKUM_PARCA; i++)
  {
    int rc = kkfs_sonraki(&dokum.o, &k);
    if (rc != KK_OK || k.sira_no > dokum.son_sira)
    {
      dokum.aktif = 0;
      buzzer_cal(1500, 50);
      printf("D,# DOKUM BITTI: %lu kayit, %lu ms, aralik basini bulmak icin %lu baslik okundu%s\n",
             dokum.adet, HAL_GetTick() - dokum.t0, dokum.o.baslik_okuma,
             (rc == KK_OK || rc == KKFS_BITTI) ? "" : " (OKUMA HATASI)");
      return;
    }
    if (k.zaman_s < dokum.bas_s) continue;    /* DOKUM_PAY_S yüzünden okunan, aralıktan eski kayıt */
    printf("D,%lu,%u,%u,%lu,%u,%d,%d,%d,%u,%d,%u,%u,%u,%08lX\n",
           k.sira_no, k.tip, k.ayrilmis, k.zaman_s, k.zaman_ms, k.ax, k.ay, k.az,
           k.mesafe_cm, k.sicaklik, k.isik, k.titresim, k.bayraklar, k.crc32);
    dokum.adet++;
  }
}

/* Kesinti doğrulandı: tamponu boşalt, güç kaybı kaydını yaz, SD'ye dokunmayı bırak.
 * Gerçek kesintide bunların hepsi kondansatördeki enerjiyle yapılmak zorunda: süre ölçülür (D4). */
static void kesinti_isle(void)
{
  uint32_t bekleyen = rb_doluluk(&rb);
  uint32_t ilk_sira = fs.sonraki_sira_no;

  dokum.aktif = 0;                                      /* döküm varsa yarıda kesilir: SD artık yalnız kayda */
  tamponu_yaz();                                        /* 1) tamponda bekleyen kayıtlar SD'ye */
  int kart_vardi = kkfs_hazir;
  int rc = sistem_kaydi_yaz(SISTEM_GUC_KAYBI, zaman_s); /* 2) "elektrik burada gitti" */
  uint32_t us = (DWT->CYCCNT - kesinti_cyc) / 168u;     /* doğrulamadan buraya kadar geçen süre */
  if (!kart_vardi) gec_guc_kaybi_s = zaman_s;           /* kart zaten yoktu: gelince yazılacak */
  kesik_mod = 1;                                        /* 3) artık SD'ye yazma yok */
  lcd_arka_isik(0);                                     /* 4) akımı azalt */
  HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_SET);      /* kırmızı LED: kesik */

#if TUTMA_OLCUMU
  while (kkfs_hazir && guc_durum() == GUC_KESIK)        /* D4: enerji bitene kadar yaz */
  {
    kk_kayit_t k;
    uint32_t gecen = (DWT->CYCCNT - kesinti_cyc) / 168000u;
    if (gecen > 20000u) break;                          /* kart USB'den de besleniyor: ölçüm anlamsız */
    memset(&k, 0, sizeof(k));
    k.tip       = KK_TIP_SISTEM;
    k.ayrilmis  = SISTEM_TUTMA;
    k.bayraklar = KK_BAYRAK_KESINTIDE;
    k.zaman_s   = zaman_s;
    k.zaman_ms  = (uint16_t)gecen;
    kkfs_yaz(&k);
  }
#endif

  printf("!!! GUC KESINTISI (t = %lu ms): tamponda %lu kayit vardi, yazildi; guc kaybi kaydi %s "
         "(sira %lu..%lu); dogrulamadan bu yana %lu us\n",
         guc_kesinti_ms(), bekleyen, rc == KK_OK ? "YAZILDI" : "YAZILAMADI",
         ilk_sira, fs.sonraki_sira_no - 1u, us);
  if (olay_yazilan > 0)
  {
    printf("    suren olay: %lu ornek yazildi, kalani elektrik geri gelirse RAM'den yazilacak\n", olay_yazilan);
  }
}

/* Kart kapanmadan elektrik geri geldi: kayda devam */
static void guc_geri_geldi(void)
{
  kesik_mod = 0;
  lcd_arka_isik(1);
  if (kkfs_hazir)
  {
    HAL_GPIO_WritePin(GPIOD, LD5_Pin, GPIO_PIN_RESET);
    sistem_kaydi_yaz(SISTEM_GUC_GELDI, zaman_s);
  }
  kayit_acik = kayit_basladi;                           /* örneklemeye devam; kart yoksa RAM'de birikir */
  printf("Guc geri geldi (%lu mV): ornekleme devam ediyor, SD %s\n", hat5v_mv(),
         kkfs_hazir ? "hazir" : "yeniden denenecek");
}

void uygulama_dongu(void)
{
  static uint32_t son_sonar = 0, son_saniye = 0, son_dagilim = 0, son_dokum = 0;
  uint32_t simdi = ms_sayac;

  /* Güç kesintisi EN ÖNCE: kesme işaretlediyse hemen işle (her ms enerji demek) */
  if (kesinti_var)
  {
    kesinti_var = 0;
    kesinti_isle();
  }
  else if (kesik_mod && guc_durum() == GUC_NORMAL)
  {
    guc_geri_geldi();                         /* kart kapanmadan elektrik geri geldi */
  }

  if (!kkfs_hazir && !kesik_mod && guc_durum() == GUC_NORMAL) sd_kurtar();

  tamponu_yaz();
  olayi_yaz();                                /* süren olay varsa bir parça daha yaz */

  /* Veri dökümü: buton istediyse başlat; sürüyorsa bir parça daha (kayıt hiç aksamasın diye parça parça) */
  if (dokum_istegi)
  {
    dokum_istegi = 0;
    if (!kkfs_hazir || kesik_mod)
    {
      printf("Dokum yapilamiyor: SD kart hazir degil\n");
      buzzer_cal(300, 300);                   /* kalın bip: olmadı */
    }
    else if (!dokum.aktif) dokum_baslat();
  }
  if (dokum.aktif && simdi - son_dokum >= DOKUM_ARALIK_MS)
  {
    son_dokum = simdi;
    dokum_adim();
  }

  if (simdi - son_sonar >= 100u)
  {
    son_sonar = simdi;
    sonar_tetikle();
  }
  if (simdi - son_saniye >= 1000u)
  {
    son_saniye = simdi;
    durum_goster();
    HAL_GPIO_TogglePin(GPIOD, LD4_Pin);       /* yeşil LED: "çalışıyorum" */
  }
  if (simdi - son_dagilim >= 10000u)
  {
    son_dagilim = simdi;
    dagilim_goster();
  }
}