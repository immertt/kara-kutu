/*
 * sd_sim.h - Bilgisayarda çalışan sahte SD kart (512 B'lık bloklar)
 *
 * - Yeni kart rastgele "çöp" içerikle başlar (kullanılmış bir kartı taklit eder).
 * - Blok yazma silme gerektirmez (SD kartın iç denetleyicisi bunu kendisi halleder).
 * - ELEKTRİK KESİNTİSİ: sd_sim_kes(s, n) çağrıldıktan sonra n blok yazılınca elektrik gider.
 *   O sırada yazılan blok, seçilen YIRTILMA MODELİNE göre yarım kalır; sonraki her işlem
 *   KK_ERR_POWER döner. SD standardı bu durumda ne olacağını garanti etmediği için üç model vardır.
 */
#ifndef SD_SIM_H
#define SD_SIM_H

#include <stdint.h>
#include "kk_blok.h"

#define SD_SIM_BLOK  512u

typedef enum {
    SD_YIRTIK_ATOMIK = 0,   /* blok ya tamamen eski ya tamamen yeni kalır            */
    SD_YIRTIK_ONEK   = 1,   /* baştan rastgele bir kısmı yeni, geri kalanı eski      */
    SD_YIRTIK_COP    = 2    /* bloğun tamamı rastgele anlamsız veri olur (en kötü)   */
} sd_yirtik_t;

typedef struct {
    kk_blok_t   blok;           /* adaptöre verilecek arayüz */
    uint8_t    *mem;
    sd_yirtik_t model;
    int32_t     butce;          /* elektrik kesilene kadar kalan blok yazma; < 0 ise sınırsız */
    int         kesik;
    uint32_t    rng;

    uint32_t    okunan_blok;    /* istatistikler */
    uint32_t    yazilan_blok;
    uint32_t    yirtik_blok;    /* kesinti anında yarım kalan blok sayısı */
} sd_sim_t;

int  sd_sim_olustur(sd_sim_t *s, uint32_t blok_sayisi, sd_yirtik_t model, uint32_t tohum);
void sd_sim_yok_et(sd_sim_t *s);
void sd_sim_kes(sd_sim_t *s, int32_t blok_yazma);
void sd_sim_elektrik_ver(sd_sim_t *s);

#endif /* SD_SIM_H */
