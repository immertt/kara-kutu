/*
 * sensorler.h - Kara kutunun sensörleri: ivmeölçer, ışık, mesafe, titreşim, gerçek zaman saati
 *
 * Donanım (tasarim.md §2.2):
 *   LIS3DSH ivmeölçer  : SPI1, CS = PE3
 *   LDR (ışık)         : ADC1 kanal 12 (PC2)
 *   HC-SR04 (mesafe)   : tetik PB11, yankı PA15 (TIM2 kanal 1, input capture, 1 µs çözünürlük)
 *   SW-520D (titreşim) : PB12, EXTI12 (her kenar sayılır)
 *   DS3231 (saat)      : I2C3, adres 0x68 — I2C yavaş olduğu için KESME İÇİNDE KULLANILMAZ
 */
#ifndef SENSORLER_H
#define SENSORLER_H

#include <stdint.h>

/* ---- İvmeölçer (LIS3DSH) ---- */
uint8_t ivme_baslat(void);                           /* 100 Hz, X/Y/Z açık; WHO_AM_I döndürür (0x3F beklenir) */
void    ivme_oku(int16_t *x, int16_t *y, int16_t *z); /* ham değer; mg = ham * 0,06 */

/* ---- Işık (LDR) ---- */
uint16_t isik_oku(void);                             /* 0 (karanlık) .. 4095 (çok aydınlık) */

/* ---- Mesafe (HC-SR04) ---- */
#define SONAR_GECERSIZ  0xFFFFu
void     sonar_tetikle(void);                        /* ana döngüden, ~100 ms'de bir */
void     sonar_yakala_isr(uint32_t sayac_us, int yukselen); /* TIM2 yakalama kesmesinden */
uint16_t sonar_mesafe_cm(uint32_t simdi_ms);         /* son ölçüm; eski ya da menzil dışıysa SONAR_GECERSIZ */

/* ---- Titreşim (SW-520D) ---- */
void     titresim_kenar_isr(void);                   /* EXTI12 kesmesinden */
uint32_t titresim_al_sifirla(void);                  /* son çağrıdan beri sayılan kenar */

/* ---- Gerçek zaman saati (DS3231) ---- */
typedef struct {
    uint8_t yil, ay, gun, saat, dakika, saniye;      /* yil: 2000'den itibaren */
} rtc_zaman_t;

int      i2c_hazirla(void);                          /* LCD + RTC hattını kilitliyse açar, I2C3'ü yeniden kurar; 0: hat sağlam */
int      rtc_hazirla(void);                          /* 0: geçerli, 1: durmuştu (derleme zamanına kuruldu), 2: okunamadı,
                                                       3: geri kalmıştı, derleme zamanına ileri alındı */
uint32_t rtc_unix(void);                             /* 1970'ten beri saniye; 0: okunamadı */
int      rtc_oku(rtc_zaman_t *z);                    /* 0: başarılı */
int      rtc_sicaklik(int16_t *ceyrek_derece);       /* DS3231'in iç sıcaklığı, 0,25 °C birimi; 0: başarılı */

#endif /* SENSORLER_H */
