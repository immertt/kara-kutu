#include "kk_crc32.h"
#include <string.h>

uint32_t kk_crc32(const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;

    for (uint32_t i = 0; i + 4 <= len; i += 4) {
        uint32_t word;
        memcpy(&word, p + i, 4);          /* hizalanmamış adreslerde de güvenli okuma */
        crc ^= word;
        for (int bit = 0; bit < 32; bit++) {
            crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04C11DB7u : (crc << 1);
        }
    }
    return crc;
}
