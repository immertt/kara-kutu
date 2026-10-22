/*
 * flash_sim.h - Bilgisayarda çalışan sahte W25Q flash
 *
 * Flash'ın kurallarını birebir uygular:
 *   - Yeni çip ve silinmiş sektör: tüm byte'lar 0xFF
 *   - Yazma yalnızca 1 -> 0 yapabilir (sonuç = eski AND yeni)
 *   - Yazma sayfa sınırını geçemez
 *   - Silme yalnızca sektör bazında; her sektörün silme sayısı tutulur
 *
 * Ayrıca ELEKTRİK KESİNTİSİ taklit eder: flash_sim_kes(s, n) çağrıldıktan sonra
 * n "iş birimi" yapılınca elektrik gider. O sırada yapılan yazma ya da silme
 * YARIM kalır (gerçek çipte olduğu gibi), sonraki her işlem KK_ERR_POWER döner.
 *   İş birimi: yazılan her byte = 1, her sektör silme = FLASH_SIM_SILME_MALIYETI
 */
#ifndef FLASH_SIM_H
#define FLASH_SIM_H

#include <stdint.h>
#include "kk_flash.h"

#define FLASH_SIM_SAYFA            256u
#define FLASH_SIM_SEKTOR           4096u
#define FLASH_SIM_SILME_MALIYETI   256

typedef struct {
    kk_flash_t flash;          /* KKFS'ye verilecek arayüz */

    uint8_t  *mem;             /* flash içeriği */
    uint32_t *silme_sayisi;    /* her sektör kaç kez silindi */

    int32_t  butce;            /* elektrik kesilene kadar kalan iş birimi; < 0 ise sınırsız */
    int      kesik;            /* 1: elektrik yok */
    uint32_t rng;              /* tekrarlanabilir rastgelelik için durum */

    uint32_t okunan_byte;      /* istatistikler */
    uint32_t yazilan_byte;
    uint32_t silme_adedi;
} flash_sim_t;

/* sector_count sektörlük, tamamı 0xFF olan yeni bir flash oluşturur. tohum: rastgelelik başlangıcı */
int  flash_sim_olustur(flash_sim_t *s, uint32_t sector_count, uint32_t tohum);
void flash_sim_yok_et(flash_sim_t *s);

/* birim kadar iş yapıldıktan sonra elektriği keser */
void flash_sim_kes(flash_sim_t *s, int32_t birim);

/* elektriği geri verir (içerik kesinti anındaki gibi kalır) ve kesme planını iptal eder */
void flash_sim_elektrik_ver(flash_sim_t *s);

#endif /* FLASH_SIM_H */
