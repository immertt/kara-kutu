/*
 * sd_kart.h - microSD kart sürücüsü (SPI2) ve KKFS blok arayüzü
 */
#ifndef SD_KART_H
#define SD_KART_H

#include <stdint.h>
#include "kk_blok.h"

/* Kartı SPI modunda başlatır (CMD0, CMD8, ACMD41, CMD58), sonra SPI'ı 10,5 MHz'e çıkarır.
 * 0: başarılı, eksi: hangi adımda kaldığı (-1 CMD0 ... -4 CMD58) */
int sd_baslat(void);

/* 512 byte'lık bir bloğu okur / yazar. 0: başarılı */
int sd_blok_oku(uint32_t blok, uint8_t *buf);
int sd_blok_yaz(uint32_t blok, const uint8_t *buf);

/* CSD'den kartın blok sayısını okur. 0: okunamadı */
uint32_t sd_blok_sayisi(void);

/* KKFS'ye verilecek blok aygıtı. sd_kart_hazirla() başarılı olunca doldurulur. */
extern kk_blok_t sd_kart;

/* sd_baslat()'tan sonra çağrılır: sd_kart'ı doldurur. 0: hazır, -1: kapasite okunamadı */
int sd_kart_hazirla(void);

#endif /* SD_KART_H */
