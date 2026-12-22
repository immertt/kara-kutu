/*
 * t7_hiz.h - T7: gerçek SD kartta KKFS ile FatFs'in kayıt ekleme süresi
 *
 * Aynı SD sürücüsü, aynı alan, aynı 32 byte'lık kayıtlar. Alanın içeriği SİLİNİR: kara kutunun kendi
 * kayıtlarının durduğu alanın DIŞINDA bir yer verilmelidir.
 */
#ifndef T7_HIZ_H
#define T7_HIZ_H

#include <stdint.h>
#include "kk_blok.h"

/* kart: SD kart; [bas_blok, bas_blok + blok_sayisi): test alanı; saat: serbest çalışan sayaç (1 µs'de us_tik adım) */
void t7_hiz(const kk_blok_t *kart, uint32_t bas_blok, uint32_t blok_sayisi, uint32_t (*saat)(void), uint32_t us_tik);

#endif /* T7_HIZ_H */
