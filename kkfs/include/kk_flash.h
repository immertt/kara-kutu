/*
 * kk_flash.h - KKFS'nin flash belleğe eriştiği arayüz
 *
 * KKFS flash'a hiçbir zaman doğrudan erişmez; yalnızca bu yapıdaki üç fonksiyonu çağırır.
 * Bilgisayarda bu fonksiyonların arkasında RAM simülatörü (test_pc/flash_sim.c),
 * kartta ise W25Q sürücüsü durur. KKFS kodu iki ortamda da aynıdır.
 */
#ifndef KK_FLASH_H
#define KK_FLASH_H

#include <stdint.h>

/* Tüm KKFS fonksiyonlarının dönüş kodları */
#define KK_OK            0
#define KK_ERR_ARG      -1   /* geçersiz parametre (ör. sayfa sınırını aşan yazma) */
#define KK_ERR_IO       -2   /* flash işlemi başarısız */
#define KK_ERR_POWER    -3   /* elektrik kesik (yalnızca simülatörde) */
#define KK_ERR_CORRUPT  -4   /* veri bozuk / beklenmeyen içerik */
#define KK_ERR_FULL     -5   /* yer yok */

typedef struct kk_flash kk_flash_t;

struct kk_flash {
    uint32_t page_size;      /* tek seferde yazılabilecek en büyük blok (W25Q: 256 B)  */
    uint32_t sector_size;    /* silme birimi (W25Q: 4096 B)                            */
    uint32_t sector_count;   /* toplam sektör sayısı (W25Q64: 2048, W25Q128: 4096)    */

    /* addr'den itibaren len byte okur */
    int (*read)(const kk_flash_t *f, uint32_t addr, void *buf, uint32_t len);

    /* addr'den itibaren len byte yazar.
     * Kural 1: yalnızca 1 -> 0 yapabilir (sonuç = eski AND yeni).
     * Kural: yazma bir sayfa sınırını GEÇEMEZ (W25Q'da sayfanın başına sarar). */
    int (*prog)(const kk_flash_t *f, uint32_t addr, const void *buf, uint32_t len);

    /* Bir sektörün tamamını 0xFF yapar (Kural 2) */
    int (*erase)(const kk_flash_t *f, uint32_t sector);

    void *ctx;               /* uygulamaya özel veri (simülatör ya da sürücü durumu) */
};

#endif /* KK_FLASH_H */
