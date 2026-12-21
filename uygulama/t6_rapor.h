/*
 * t6_rapor.h - Otomatik elektrik kesme testinin (T6) SD karttaki kayıtlardan çıkarılan sonucu
 *
 * Donanımdan bağımsızdır (yalnızca KKFS kullanır), bilgisayarda sonucu bilinen sahte kesintilerle denenir.
 *
 * Test sırasında AÇILIŞ kaydının boş alanları şunları taşır:
 *   ax = T6_TEST_NO, ay = açılış sırası, az = mount süresi (ms), mesafe_cm = güçten kayda kadar geçen süre (ms),
 *   isik = mount'ta atlanan yarım yuva sayısı, titresim = reset sebebi (RCC->CSR üst 7 bit)
 */
#ifndef T6_RAPOR_H
#define T6_RAPOR_H

#include "kkfs.h"

#define T6_TEST_NO  1                 /* yeni bir test turu için artır: rapor yalnızca bu numarayı sayar */

/* Karttaki en son T6 açılışının sırası (yalnızca son ~800 yuvaya bakar, hızlıdır). 0: yok */
int  t6_son_acilis(const kkfs_t *fs);

/* Bütün log'u tarayıp raporu yazar (yüz binlerce kayıtta ~1 dakika sürebilir) */
void t6_rapor(const kkfs_t *fs);

#endif /* T6_RAPOR_H */
