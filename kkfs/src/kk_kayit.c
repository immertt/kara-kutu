#include "kk_kayit.h"
#include "kk_crc32.h"

void kk_kayit_muhurle(kk_kayit_t *k)
{
    k->uzunluk = KK_KAYIT_BOYUT;
    k->crc32 = kk_crc32(k, offsetof(kk_kayit_t, crc32));
}

int kk_kayit_gecerli(const kk_kayit_t *k)
{
    if (k->tip != KK_TIP_ORNEK && k->tip != KK_TIP_OLAY && k->tip != KK_TIP_SISTEM) {
        return 0;
    }
    if (k->uzunluk != KK_KAYIT_BOYUT) {
        return 0;
    }
    return k->crc32 == kk_crc32(k, offsetof(kk_kayit_t, crc32));
}

int kk_kayit_bos(const void *yuva)
{
    const uint8_t *p = (const uint8_t *)yuva;
    for (uint32_t i = 0; i < KK_KAYIT_BOYUT; i++) {
        if (p[i] != 0xFF) {
            return 0;
        }
    }
    return 1;
}
