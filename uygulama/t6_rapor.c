/*
 * t6_rapor.c - Otomatik elektrik kesme testinin raporu
 */
#include <stdio.h>
#include "t6_rapor.h"

#define KOD_ACILIS     1u
#define KOD_GUC_KAYBI  2u
#define KOD_GUC_GELDI  3u
#define KOD_SD_GELDI   4u
#define KOD_TUTMA      5u

#define YUL(x) ((unsigned long)(x))

static int t6_acilisi_mi(const kk_kayit_t *k)
{
  return k->tip == KK_TIP_SISTEM && k->ayrilmis == KOD_ACILIS && k->ax == T6_TEST_NO;
}

int t6_son_acilis(const kkfs_t *fs)
{
  const kk_flash_t *f = fs->flash;
  uint32_t sektor = fs->aktif_sektor, ofs = fs->yazma_ofseti;
  kk_kayit_t k;

  if (fs->segment_adedi == 0) return 0;
  for (int i = 0; i < 800; i++)
  {
    if (ofs <= KKFS_BASLIK_BOYUT)
    {
      if (sektor == fs->en_eski_sektor) return 0;
      sektor = (sektor == 1u) ? f->sector_count - 1u : sektor - 1u;
      ofs = f->sector_size;
    }
    ofs -= KK_KAYIT_BOYUT;
    if (f->read(f, sektor * f->sector_size + ofs, &k, sizeof(k)) != KK_OK) return 0;
    if (kk_kayit_gecerli(&k) && t6_acilisi_mi(&k)) return k.ay;
  }
  return 0;
}

void t6_rapor(const kkfs_t *fs)
{
  kkfs_okuyucu_t o;
  kk_kayit_t k;
  const uint32_t yuva_seg = (fs->flash->sector_size - KKFS_BASLIK_BOYUT) / KK_KAYIT_BOYUT;
  const uint32_t yuva_top = yuva_seg * (fs->flash->sector_count - 1u);
  uint32_t onceki_yuva = 0, onceki_sira = 0, yarim = 0, kayit = 0, bosluk = 0, kayip = 0, geri = 0;
  uint32_t acilis = 0, por = 0, reset = 0, kayitli = 0, kayitsiz = 0, no_atlama = 0, geldi = 0, sd = 0, olay = 0, rtc_yok = 0;
  uint32_t t_adet = 0, t_ms = 0, t_en_az = 0xFFFFFFFFu, t_en_cok = 0, t_top = 0, t_kayit = 0, dag[9] = { 0 };
  uint32_t m_top = 0, m_en_cok = 0, h_top = 0, h_en_cok = 0;
  int basladi = 0, guc_kaybi = 0, onceki_no = 0;

  printf("T6: karttaki butun kayitlar taraniyor, bekle...\n");
  if (kkfs_okuyucu_ac(fs, &o, 0, 0xFFFFFFFFu) != KK_OK) return;
  o.sektor = fs->segment_adedi ? fs->en_eski_sektor : o.sektor;      /* saate göre değil, baştan */

  while (kkfs_sonraki(&o, &k) == KK_OK)
  {
    uint32_t yuva = (o.sektor - 1u) * yuva_seg + (o.ofs - KKFS_BASLIK_BOYUT) / KK_KAYIT_BOYUT - 1u;
    if (!basladi)
    {
      if (!t6_acilisi_mi(&k)) continue;
      basladi = 1;
    }
    else
    {
      yarim += (yuva + yuva_top - onceki_yuva) % yuva_top - 1u;       /* arada atlanan = CRC'si tutmayan yuva */
      if (k.sira_no <= onceki_sira) geri++;
      else if (k.sira_no != onceki_sira + 1u)
      {
        bosluk++;
        kayip += k.sira_no - onceki_sira - 1u;
      }
    }
    onceki_yuva = yuva;
    onceki_sira = k.sira_no;
    kayit++;
    if (k.bayraklar & KK_BAYRAK_RTC_GECERSIZ) rtc_yok++;
    if (k.tip == KK_TIP_OLAY) olay++;
    if (k.tip != KK_TIP_SISTEM) { continue; }

    switch (k.ayrilmis)
    {
      case KOD_GUC_KAYBI: guc_kaybi = 1; t_adet = 0; t_ms = 0; break;
      case KOD_TUTMA:     t_adet++; t_ms = k.zaman_ms; break;
      case KOD_GUC_GELDI: geldi++; guc_kaybi = 0; break;
      case KOD_SD_GELDI:  sd++; break;
      case KOD_ACILIS:
        if (acilis > 0)                                               /* önceki oturum nasıl kapandı? */
        {
          if (!(k.titresim & 0x04u))
          {
            reset++;                                                  /* elektrik gitmemiş: reset butonu / debugger */
          }
          else if (guc_kaybi)
          {
            kayitli++;
            t_kayit += t_adet;
            t_top += t_ms;
            if (t_ms < t_en_az) t_en_az = t_ms;
            if (t_ms > t_en_cok) t_en_cok = t_ms;
            dag[t_ms / 5u > 8u ? 8u : t_ms / 5u]++;
          }
          else
          {
            kayitsiz++;
            if (kayitsiz <= 20u) printf("  guc kaybi kaydi OLMADAN kapanma: acilis %d'den once, sira %lu\n",
                                        k.ay, YUL(k.sira_no));
          }
          if (k.ay != onceki_no + 1) no_atlama++;
        }
        onceki_no = k.ay;
        guc_kaybi = 0;
        acilis++;
        if (k.titresim & 0x04u) por++;                                /* CSR bit 27: PORRSTF */
        m_top += (uint16_t)k.az;  if ((uint16_t)k.az > m_en_cok) m_en_cok = (uint16_t)k.az;
        h_top += k.mesafe_cm;     if (k.mesafe_cm > h_en_cok) h_en_cok = k.mesafe_cm;
        break;
      default: break;
    }
  }

  printf("=== T6 RAPORU (test %d) ===\n", T6_TEST_NO);
  if (!acilis) { printf("T6 kaydi yok\n"); return; }
  printf("Acilis: %lu (elektrikle: %lu), acilis numarasi atlamasi: %lu\n", YUL(acilis), YUL(por), YUL(no_atlama));
  printf("Elektrik kesintisiyle kapanma: %lu; guc kaybi kaydi VAR: %lu, YOK: %lu | reset/debugger ile: %lu\n",
         YUL(kayitli + kayitsiz), YUL(kayitli), YUL(kayitsiz), YUL(reset));
  printf("Kayit: %lu; sira boslugu: %lu (%lu kayit), geri giden sira: %lu\n",
         YUL(kayit), YUL(bosluk), YUL(kayip), YUL(geri));
  printf("Yarim kalip CRC ile elenen yuva: %lu\n", YUL(yarim));
  if (kayitli)
  {
    printf("Kesintiden sonra yazilabilen sure: en az %lu, ortalama %lu, en cok %lu ms (%lu deneme kaydi)\n",
           YUL(t_en_az), YUL(t_top / kayitli), YUL(t_en_cok), YUL(t_kayit));
    printf("  dagilim (ms): 0-4:%lu 5-9:%lu 10-14:%lu 15-19:%lu 20-24:%lu 25-29:%lu 30-34:%lu 35-39:%lu 40+:%lu\n",
           YUL(dag[0]), YUL(dag[1]), YUL(dag[2]), YUL(dag[3]), YUL(dag[4]), YUL(dag[5]), YUL(dag[6]), YUL(dag[7]), YUL(dag[8]));
  }
  printf("Mount: ortalama %lu, en cok %lu ms | gucten kayda: ortalama %lu, en cok %lu ms\n",
         YUL(m_top / acilis), YUL(m_en_cok), YUL(h_top / acilis), YUL(h_en_cok));
  printf("Diger: kapanmadan guc geldi %lu, SD kurtarma %lu, olay %lu, saati gecersiz kayit %lu\n",
         YUL(geldi), YUL(sd), YUL(olay), YUL(rtc_yok));
  printf("=== T6 RAPORU BITTI ===\n");
}
