/*
 * olay.h - Olay (darbe) algılama ve ön-tetik tamponu (tasarim.md, Bölüm 5.2; gereksinim G2)
 *
 * Kesme her 10 ms'de bir ivme örneği koyar (100 Hz). Örnekler RAM'deki dairesel tamponda sürekli
 * döner; darbe algılanınca "tetikten önceki 200 + tetikten itibaren 200" örnek olay penceresi olur
 * ve ana döngü bunları tampondan sırayla alıp SD'ye yazar. Hiçbir örnek kopyalanmaz.
 *
 * Donanımdan bağımsızdır; bilgisayarda test edilir (T14).
 */
#ifndef OLAY_H
#define OLAY_H

#include <stdint.h>

#define OLAY_TAMPON     512u     /* 5,12 s; 2'nin kuvveti. Pencerenin gerisi: ana döngüye tanınan gecikme payı */
#define OLAY_ONCE       200u     /* tetikten önce: 2 s */
#define OLAY_SONRA      200u     /* tetikten itibaren: 2 s */
#define OLAY_ISINMA     50u      /* açılıştan sonraki ilk 0,5 s'de tetik yok (ortalama otursun) */
#define OLAY_ESIK       8333     /* 500 mg (ham birim: 0,06 mg). Durgun gürültü ~10 mg, elle eğme altta kalır */
#define OLAY_ORT_KAYDIR 3        /* yürüyen ortalama katsayısı 1/8: ~80 ms'lik geçmişi izler */

_Static_assert((OLAY_TAMPON & (OLAY_TAMPON - 1u)) == 0, "OLAY_TAMPON 2'nin kuvveti olmali");
_Static_assert(OLAY_TAMPON > OLAY_ONCE + 100u, "ana dongu icin en az 1 s pay kalmali");

typedef struct {
    int16_t  ax, ay, az;         /* ham ivme */
    uint16_t zaman_ms;
    uint32_t zaman_s;
} olay_ornek_t;

typedef struct {
    olay_ornek_t      ornek[OLAY_TAMPON];
    volatile uint32_t yaz;       /* şimdiye kadar konan örnek sayısı (yalnızca kesme değiştirir) */
    volatile uint8_t  aktif;     /* 1: olay penceresi açık. Kesme 1 yapar, ana döngü bitince 0 yapar */

    /* Pencere: aktif = 0 iken kesme, aktif = 1 iken ana döngü kullanır (aynı anda ikisi birden değil) */
    uint32_t oku;                /* ana döngünün alacağı bir sonraki örnek */
    uint32_t tetik;              /* tetiği çeken örnek */
    uint32_t bit;                /* pencerenin sonu (dahil değil) */

    int32_t  ort[3];             /* eksenlerin yürüyen ortalaması x 8 (yalnızca kesme) */
    uint32_t olay_adedi;         /* istatistik */
    uint32_t ezilen;             /* ana döngü yetişemediği için kaybolan örnek (0 olmalı) */
} olay_t;

/* Tamponu ve ortalamayı sıfırlar. Kesme örnek koymuyorken çağrılmalı. */
void olay_baslat(olay_t *o);

/* KESME: bir örnek koyar, darbe var mı bakar. Dönüş: 1 = bu örnek yeni bir olay başlattı */
int olay_ornek_koy(olay_t *o, const olay_ornek_t *s);

/* ANA DÖNGÜ: olay penceresindeki sıradaki örneği alır. *tetik_mi: tetiği çeken örnek mi.
 * Dönüş: 1 alındı; 0 şimdilik hazır örnek yok (ya da olay yok / bitti). */
int olay_al(olay_t *o, olay_ornek_t *s, int *tetik_mi);

/* ANA DÖNGÜ: olayı yarıda keser (güç kesintisi). Dönüş: yazılamadan kalan örnek sayısı */
uint32_t olay_iptal(olay_t *o);

#endif /* OLAY_H */