/*
 * olay.c - Olay (darbe) algılama ve ön-tetik tamponu
 */
#include <stdatomic.h>
#include <string.h>
#include "olay.h"

void olay_baslat(olay_t *o)
{
    memset(o, 0, sizeof(*o));
}

/* Örnek, yakın geçmişin ortalamasından eşikten fazla sapıyor mu? Ortalamayı da günceller.
 * Yavaş eğmede ortalama ivmeyi takip eder, fark küçük kalır; darbede takip edemez, fark büyür. */
static int darbe_mi(olay_t *o, const olay_ornek_t *s)
{
    const int32_t v[3] = { s->ax, s->ay, s->az };
    int darbe = 0;

    for (int i = 0; i < 3; i++) {
        int32_t fark;
        if (o->yaz == 0) {
            o->ort[i] = v[i] * (1 << OLAY_ORT_KAYDIR);     /* ilk örnek: ortalama oradan başlasın */
        }
        fark = v[i] - o->ort[i] / (1 << OLAY_ORT_KAYDIR);
        if (fark > OLAY_ESIK || fark < -OLAY_ESIK) {
            darbe = 1;
        }
        o->ort[i] += fark;                                 /* ort = ort x 7/8 + yeni x 1/8 */
    }
    return darbe && o->yaz >= OLAY_ISINMA;
}

int olay_ornek_koy(olay_t *o, const olay_ornek_t *s)
{
    uint32_t n = o->yaz;                                   /* bu örneğin numarası */
    int darbe = darbe_mi(o, s);
    int yeni_olay = 0;

    o->ornek[n & (OLAY_TAMPON - 1u)] = *s;
    atomic_signal_fence(memory_order_release);             /* önce örnek, sonra sayaç (ringbuf.c ile aynı) */
    o->yaz = n + 1u;

    if (darbe && !o->aktif) {
        uint32_t bas = n > OLAY_ONCE ? n - OLAY_ONCE : 0u;
        if (o->olay_adedi > 0 && bas < o->bit) {
            bas = o->bit;                                  /* önceki olayda yazılanları ikinci kez yazma */
        }
        o->oku   = bas;
        o->tetik = n;
        o->bit   = n + OLAY_SONRA;
        o->olay_adedi++;
        atomic_signal_fence(memory_order_release);
        o->aktif = 1;                                      /* pencere artık ana döngünün */
        yeni_olay = 1;
    }
    return yeni_olay;
}

int olay_al(olay_t *o, olay_ornek_t *s, int *tetik_mi)
{
    if (!o->aktif) {
        return 0;
    }
    atomic_signal_fence(memory_order_acquire);

    while (o->oku != o->bit && o->oku != o->yaz) {
        uint32_t n = o->oku;
        atomic_signal_fence(memory_order_acquire);
        *s = o->ornek[n & (OLAY_TAMPON - 1u)];
        atomic_signal_fence(memory_order_acquire);
        o->oku = n + 1u;

        /* Kopyalarken kesme bu yuvanın üstüne yeni örnek yazdıysa kopya geçersizdir: say ve geç */
        if (o->yaz - n > OLAY_TAMPON) {
            o->ezilen++;
            continue;
        }
        *tetik_mi = (n == o->tetik);
        return 1;
    }
    if (o->oku == o->bit) {
        atomic_signal_fence(memory_order_release);
        o->aktif = 0;                                      /* bitti: kesme yeni olay başlatabilir */
    }
    return 0;
}

uint32_t olay_iptal(olay_t *o)
{
    uint32_t kalan = 0;
    if (o->aktif) {
        kalan = o->yaz - o->oku;
        o->bit   = o->oku;
        o->aktif = 0;
    }
    return kalan;
}