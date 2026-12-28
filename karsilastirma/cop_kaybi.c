/* T17: En kötü SD modelinde (yazılan blok tümüyle anlamsız veri olur) BİR kesinti kaç onaylı kayıt götürür?
 * Kullanım: cop_kaybi <model: 0 atomik, 1 yarım blok, 2 çöp> <kesinti sayısı> <tohum>
 * Her kayıp yalnızca bir kez, oluştuğu kesintide sayılır. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kkfs.h"
#include "kk_kayit.h"
#include "kk_sdflash.h"
#include "sd_sim.h"

#define SEKTOR      2048u        /* karttaki gerçek alan ile aynı: 8 MB */
#define TUR_EN_COK  400u         /* kesinti en çok bu kadar blok yazma sonra */
#define PENCERE     2000u        /* her açılışta denetlenen son kayıt sayısı */
#define KAYIT_SINIR 8000000u

static uint8_t kartta[KAYIT_SINIR];   /* 1: onaylandı ve henüz kaybolmadı */
static uint8_t okunan[KAYIT_SINIR];
static uint32_t rng;
static uint32_t rastgele(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

int main(int argc, char **argv)
{
    static sd_sim_t sd;
    static kk_sdflash_t a;
    kkfs_t fs;
    kk_kayit_t k;
    uint32_t no = 0;                                   /* son onaylı kaydın numarası (zaman_s alanında) */
    uint32_t kayipli = 0, toplam = 0, en_cok = 0, bozuk = 0;
    uint32_t cok_dolu = 0, cok_diger = 0;              /* 15'ten fazla kayıp: "dolu" işareti yazılırken / başka anda */

    if (argc != 4) return 2;
    uint32_t model = (uint32_t)atoi(argv[1]), tur = (uint32_t)atoi(argv[2]);
    rng = (uint32_t)atoi(argv[3]);
    if (sd_sim_olustur(&sd, SEKTOR * 8u, (sd_yirtik_t)model, rng) != KK_OK) return 2;
    kk_sdflash_baslat(&a, &sd.blok, 0, SEKTOR);
    if (kkfs_format(&a.flash, 1) != KK_OK || kkfs_mount(&fs, &a.flash) != KK_OK) return 2;

    for (uint32_t t = 0; t < tur; t++) {
        uint32_t once;
        sd_sim_kes(&sd, (int32_t)(rastgele() % TUR_EN_COK));
        for (;;) {                                     /* elektrik kesilene kadar yaz */
            if (no + 2u >= KAYIT_SINIR) return 3;
            memset(&k, 0, sizeof(k));
            k.tip = KK_TIP_ORNEK;
            k.zaman_s = no + 1u;
            k.isik = (uint16_t)rastgele();
            k.ax = (int16_t)(k.zaman_s * 7u);
            once = fs.sonraki_sira_no;
            if (kkfs_ekle(&fs, &k) != KK_OK) break;
            kartta[++no] = 1;
        }
        /* Kayıt yazıldı ama çağrı başarısız: kesinti, segment başlığına "dolu" işareti yazılırken geldi */
        int dolu_ani = fs.sonraki_sira_no == once + 1u;

        sd_sim_elektrik_ver(&sd);
        kk_sdflash_onbellek_bosalt(&a);
        if (kkfs_mount(&fs, &a.flash) != KK_OK) { printf("ACILAMADI (kesinti %lu)\n", (unsigned long)t); return 1; }

        uint32_t bas = no > PENCERE ? no - PENCERE : 1u, son = 0, kayip = 0;
        memset(okunan + bas, 0, no + 2u - bas);
        kkfs_okuyucu_t o;
        if (kkfs_okuyucu_ac(&fs, &o, bas, 0xFFFFFFFFu) == KK_OK) {
            while (kkfs_sonraki(&o, &k) == KK_OK) {
                if (k.ax != (int16_t)(k.zaman_s * 7u) || k.zaman_s <= son || k.zaman_s > no + 1u) { bozuk++; continue; }
                son = k.zaman_s;
                okunan[son] = 1;
            }
        }
        for (uint32_t i = bas; i <= no; i++) {
            if (kartta[i] && !okunan[i]) { kartta[i] = 0; kayip++; }
        }
        if (okunan[no + 1u]) kartta[++no] = 1;         /* onaylanmadan kalan ama karta yetişen kayıt */

        toplam += kayip;
        if (kayip > 0) kayipli++;
        if (kayip > en_cok) en_cok = kayip;
        if (kayip > 15u) { if (dolu_ani) cok_dolu++; else cok_diger++; }
    }
    printf("model %lu tohum %-7s| %lu kesinti, %lu kayit | kayipli kesinti %lu, kayip %lu, ortalama %.1f, en cok %lu | "
           "15'ten fazla: 'dolu' isareti aninda %lu, baska anda %lu | bozuk kabul %lu\n",
           (unsigned long)model, argv[3], (unsigned long)tur, (unsigned long)no, (unsigned long)kayipli,
           (unsigned long)toplam, kayipli ? (double)toplam / kayipli : 0.0, (unsigned long)en_cok,
           (unsigned long)cok_dolu, (unsigned long)cok_diger, (unsigned long)bozuk);
    sd_sim_yok_et(&sd);
    return 0;
}
