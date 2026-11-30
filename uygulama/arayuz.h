/*
 * arayuz.h - Kullanıcıya dönük çıkışlar: 16x2 LCD (I2C3, PCF8574) ve buzzer (TIM3 PWM, PC6)
 */
#ifndef ARAYUZ_H
#define ARAYUZ_H

#include <stdint.h>

/* ---- LCD (HD44780 + PCF8574, 4-bit mod) — I2C kullandığı için kesme içinde çağrılmaz ---- */
void lcd_baslat(void);
void lcd_imlec(uint8_t sutun, uint8_t satir);
void lcd_yaz(const char *s);
void lcd_arka_isik(uint8_t acik);                  /* 0: kapat (kesintide akımı azaltmak için), 1: aç */

/* ---- Buzzer ---- */
void buzzer_baslat(void);                          /* PWM donanımını başlatır (sessiz) */
void buzzer_cal(uint32_t frekans_hz, uint16_t sure_ms);  /* beklemeden döner */
void buzzer_tik_1ms(void);                         /* TIM6 kesmesinden: süre dolunca susturur */

#endif /* ARAYUZ_H */
