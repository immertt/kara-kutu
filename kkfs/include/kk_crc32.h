/*
 * kk_crc32.h - STM32 donanım CRC birimiyle birebir aynı sonucu veren CRC-32
 *
 * Polinom 0x04C11DB7, başlangıç 0xFFFFFFFF, 32 bitlik kelimeler halinde işlenir,
 * bit sırası ters çevrilmez, sonuç XOR'lanmaz (STM32F4 CRC biriminin varsayılan davranışı).
 * Bu sayede kartta yazılımla ya da donanım CRC birimiyle hesaplanan değerler aynı olur.
 */
#ifndef KK_CRC32_H
#define KK_CRC32_H

#include <stdint.h>

/* len 4'ün katı olmalıdır. Byte'lar küçük-uçlu (little-endian) 32 bitlik kelimeler olarak okunur. */
uint32_t kk_crc32(const void *data, uint32_t len);

#endif /* KK_CRC32_H */
