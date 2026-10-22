/*
 * kkfs.c - Kara Kutu Dosya Sistemi
 */
#include <string.h>
#include "kkfs.h"
#include "kk_crc32.h"

/* ================================================================== */
/*  Yardımcı fonksiyonlar (yalnızca bu dosyada kullanılır: static)     */
/* ================================================================== */

/* Bir sektörün flash'taki başlangıç adresi */
static uint32_t sektor_adresi(const kk_flash_t *flash, uint32_t sektor)
{
    return sektor * flash->sector_size;
}

/* Dairesel logda bir sonraki segment sektörü: 1, 2, ..., N-1, 1, 2, ...  (0 -> 1) */
static uint32_t sonraki_sektor(const kk_flash_t *flash, uint32_t sektor)
{
    return (sektor % (flash->sector_count - 1)) + 1;
}

/* Süper bloğu okur ve bu flash'a ait geçerli bir KKFS süper bloğu mu diye kontrol eder */
static int superblok_oku(const kk_flash_t *flash, kkfs_superblok_t *sb)
{
    int rc = flash->read(flash, 0, sb, sizeof(*sb));
    if (rc != KK_OK) {
        return rc;
    }
    if (sb->sihir != KKFS_SIHIR ||
        sb->surum != KKFS_SURUM ||
        sb->crc32 != kk_crc32(sb, offsetof(kkfs_superblok_t, crc32)) ||
        sb->sektor_boyutu != flash->sector_size ||
        sb->sektor_sayisi != flash->sector_count) {
        return KK_ERR_CORRUPT;
    }
    return KK_OK;
}

/* Başlık, BU formatlamaya ait geçerli bir segment başlığı mı? 1: evet */
static int baslik_gecerli(const kkfs_segment_baslik_t *b, uint32_t format_kimligi)
{
    return b->sihir == KKFS_SIHIR &&
           b->format_kimligi == format_kimligi &&
           b->crc32 == kk_crc32(b, offsetof(kkfs_segment_baslik_t, crc32));
}

/* ================================================================== */
/*  kkfs_format                                                        */
/* ================================================================== */
int kkfs_format(const kk_flash_t *flash, uint32_t format_kimligi)
{
    kkfs_superblok_t sb;
    int rc;

    if (flash == NULL || flash->sector_count < 3) {
        return KK_ERR_ARG;
    }

    memset(&sb, 0, sizeof(sb));
    sb.sihir          = KKFS_SIHIR;
    sb.surum          = KKFS_SURUM;
    sb.sektor_boyutu  = flash->sector_size;
    sb.sektor_sayisi  = flash->sector_count;
    sb.format_kimligi = format_kimligi;
    sb.ayrilmis2      = 0xFFFFFFFFu;
    sb.crc32          = kk_crc32(&sb, offsetof(kkfs_superblok_t, crc32));

    rc = flash->erase(flash, 0);
    if (rc != KK_OK) {
        return rc;
    }
    return flash->prog(flash, 0, &sb, sizeof(sb));
}

/* ================================================================== */
/*  kkfs_mount: "en son nerede kalmıştım?"                             */
/* ================================================================== */
int kkfs_mount(kkfs_t *fs, const kk_flash_t *flash)
{
    kkfs_superblok_t sb;
    kkfs_segment_baslik_t b;
    kkfs_segment_baslik_t en_yeni;
    uint32_t en_yeni_sektor = 0;          /* 0 = henüz bulunamadı (sektör 0 süper blok, segment olamaz) */
    uint32_t en_eski_sira = 0;
    int rc;

    if (fs == NULL || flash == NULL) {
        return KK_ERR_ARG;
    }
    memset(fs, 0, sizeof(*fs));
    memset(&en_yeni, 0, sizeof(en_yeni));
    fs->flash = flash;

    /* 1) Süper blok: bu flash KKFS mi? */
    rc = superblok_oku(flash, &sb);
    if (rc != KK_OK) {
        return rc;
    }
    fs->format_kimligi = sb.format_kimligi;

    /* 2) Tüm segment başlıklarını tara: en yeni (en büyük sıra) ve en eski (en küçük sıra) segmenti bul */
    for (uint32_t s = 1; s < flash->sector_count; s++) {
        rc = flash->read(flash, sektor_adresi(flash, s), &b, sizeof(b));
        if (rc != KK_OK) {
            return rc;
        }
        if (!baslik_gecerli(&b, fs->format_kimligi)) {
            continue;                     /* boş, yarım yazılmış ya da eski formatlamadan kalma */
        }
        if (en_yeni_sektor == 0 || b.segment_sira > en_yeni.segment_sira) {
            en_yeni = b;
            en_yeni_sektor = s;
        }
        if (fs->en_eski_sektor == 0 || b.segment_sira < en_eski_sira) {
            en_eski_sira = b.segment_sira;
            fs->en_eski_sektor = s;
        }
    }

    /* 3) Hiç segment yok: flash yeni formatlanmış. İlk kayıt eklenirken segment açılacak. */
    if (en_yeni_sektor == 0) {
        fs->aktif_sektor    = 0;
        fs->yazma_ofseti    = flash->sector_size;   /* "dolu" gibi davran: yeni segment açılsın */
        fs->segment_sira    = 0;
        fs->sonraki_sira_no = 1;
        fs->segment_adedi   = 0;
        fs->takili          = 1;
        return KK_OK;
    }

    /* Segment sıraları kesintisizdir: en eskiden en yeniye kadar hepsi geçerli */
    fs->segment_adedi = en_yeni.segment_sira - en_eski_sira + 1;

    /* 4) En yeni segmentin yuvalarını baştan tara: ilk BOŞ yuva = yazma konumu */
    fs->aktif_sektor    = en_yeni_sektor;
    fs->segment_sira    = en_yeni.segment_sira;
    fs->sonraki_sira_no = en_yeni.ilk_sira_no;      /* hiç geçerli kayıt yoksa buradan devam */
    fs->yazma_ofseti    = flash->sector_size;       /* boş yuva bulunamazsa segment dolu */

    for (uint32_t ofs = KKFS_BASLIK_BOYUT; ofs + KK_KAYIT_BOYUT <= flash->sector_size; ofs += KK_KAYIT_BOYUT) {
        kk_kayit_t k;
        rc = flash->read(flash, sektor_adresi(flash, en_yeni_sektor) + ofs, &k, sizeof(k));
        if (rc != KK_OK) {
            return rc;
        }
        if (kk_kayit_bos(&k)) {
            fs->yazma_ofseti = ofs;                 /* buraya hiç yazılmamış: bir sonraki kayıt buraya */
            break;
        }
        if (kk_kayit_gecerli(&k)) {
            fs->sonraki_sira_no = k.sira_no + 1;
        } else {
            fs->atlanan_yuva++;                     /* yarım yazılmış: üstüne yazılamaz, atla */
        }
    }

    fs->takili = 1;
    return KK_OK;
}

/* ================================================================== */
/*  Segment açma (kkfs_ekle'nin yardımcısı)                            */
/* ================================================================== */

/* Aktif segmentten sonraki sektörü siler ve yeni bir segment olarak açar.
 * ilk_zaman_s: bu segmente yazılacak ilk kaydın zamanı (zaman indeksi için) */
static int yeni_segment_ac(kkfs_t *fs, uint32_t ilk_zaman_s)
{
    const kk_flash_t *flash = fs->flash;
    kkfs_segment_baslik_t eski, yeni;
    uint32_t hedef;
    uint32_t silme_sayisi = 1;
    int rc;

    /* 1) Hedef sektör: dairesel logda bir sonraki (aktif 0 ise, yani hiç segment yoksa: 1) */
    hedef = sonraki_sektor(flash, fs->aktif_sektor);

    /* 2) Eski başlıktan silme sayısını devral (fiziksel yıpranma; format kimliğinden bağımsız) */
    rc = flash->read(flash, sektor_adresi(flash, hedef), &eski, sizeof(eski));
    if (rc != KK_OK) {
        return rc;
    }
    if (eski.sihir == KKFS_SIHIR &&
        eski.crc32 == kk_crc32(&eski, offsetof(kkfs_segment_baslik_t, crc32))) {
        silme_sayisi = eski.silme_sayisi + 1;
    }

    /* 3) Sektörü sil: içindeki en eski veriler burada gider */
    rc = flash->erase(flash, hedef);
    if (rc != KK_OK) {
        return rc;
    }

    /* 4) Yeni başlığı hazırla ve yaz (durum doğrudan "açık" olarak yazılır) */
    memset(&yeni, 0, sizeof(yeni));
    yeni.sihir          = KKFS_SIHIR;
    yeni.segment_sira   = fs->segment_sira + 1;
    yeni.silme_sayisi   = silme_sayisi;
    yeni.ilk_zaman_s    = ilk_zaman_s;
    yeni.ilk_sira_no    = fs->sonraki_sira_no;
    yeni.format_kimligi = fs->format_kimligi;
    yeni.crc32          = kk_crc32(&yeni, offsetof(kkfs_segment_baslik_t, crc32));
    yeni.durum          = KKFS_DURUM_ACIK;
    memset(yeni.ayrilmis, 0xFF, sizeof(yeni.ayrilmis));

    rc = flash->prog(flash, sektor_adresi(flash, hedef), &yeni, sizeof(yeni));
    if (rc != KK_OK) {
        return rc;
    }

    /* 5) RAM'deki durumu güncelle (yalnızca flash işlemleri başarılı olduysa) */
    if (fs->segment_adedi == 0) {
        fs->en_eski_sektor = hedef;                     /* ilk segment */
        fs->segment_adedi  = 1;
    } else if (hedef == fs->en_eski_sektor) {
        fs->en_eski_sektor = sonraki_sektor(flash, hedef);  /* en eski segment silindi */
    } else {
        fs->segment_adedi++;                            /* boş bir sektör kullanıldı */
    }
    fs->aktif_sektor = hedef;
    fs->segment_sira = yeni.segment_sira;
    fs->yazma_ofseti = KKFS_BASLIK_BOYUT;
    return KK_OK;
}

/* ================================================================== */
/*  kkfs_ekle                                                          */
/* ================================================================== */
int kkfs_ekle(kkfs_t *fs, kk_kayit_t *k)
{
    const kk_flash_t *flash;
    int rc;

    if (fs == NULL || k == NULL || !fs->takili) {
        return KK_ERR_ARG;
    }
    flash = fs->flash;

    /* 1) Aktif segmentte yer yoksa (ya da hiç segment yoksa) yeni segment aç */
    if (fs->yazma_ofseti + KK_KAYIT_BOYUT > flash->sector_size) {
        rc = yeni_segment_ac(fs, k->zaman_s);
        if (rc != KK_OK) {
            fs->takili = 0;
            return rc;
        }
    }

    /* 2) Sıra numarasını KKFS verir, sonra kayıt mühürlenir */
    k->sira_no = fs->sonraki_sira_no;
    kk_kayit_muhurle(k);

    /* 3) Kaydı yaz. Yuvalar 32 byte ve 32'nin katı adreslerde: sayfa sınırını asla geçmez. */
    rc = flash->prog(flash, sektor_adresi(flash, fs->aktif_sektor) + fs->yazma_ofseti, k, sizeof(*k));
    if (rc != KK_OK) {
        fs->takili = 0;
        return rc;
    }
    fs->yazma_ofseti += KK_KAYIT_BOYUT;
    fs->sonraki_sira_no++;

    /* 4) Segment tam dolduysa başlıktaki durumu "dolu" yap (0x7F -> 0x3F: yalnızca bit düşürme) */
    if (fs->yazma_ofseti + KK_KAYIT_BOYUT > flash->sector_size) {
        uint8_t durum = KKFS_DURUM_DOLU;
        rc = flash->prog(flash, sektor_adresi(flash, fs->aktif_sektor) + offsetof(kkfs_segment_baslik_t, durum),
                         &durum, 1);
        if (rc != KK_OK) {
            fs->takili = 0;
            return rc;
        }
    }
    return KK_OK;
}

/* ================================================================== */
/*  Okuma: kkfs_okuyucu_ac + kkfs_sonraki                              */
/* ================================================================== */

/* En eskiden itibaren indeks'inci segmentin sektörü (0 = en eski) */
static uint32_t indeksten_sektor(const kkfs_t *fs, uint32_t indeks)
{
    uint32_t segment_alani = fs->flash->sector_count - 1;
    return ((fs->en_eski_sektor - 1 + indeks) % segment_alani) + 1;
}

int kkfs_okuyucu_ac(const kkfs_t *fs, kkfs_okuyucu_t *o, uint32_t bas_s, uint32_t bit_s)
{
    const kk_flash_t *flash;
    uint32_t alt, ust, bulunan = 0;

    if (fs == NULL || o == NULL || !fs->takili) {
        return KK_ERR_ARG;
    }
    flash = fs->flash;

    memset(o, 0, sizeof(*o));
    o->fs    = fs;
    o->bas_s = bas_s;
    o->bit_s = bit_s;
    o->ofs   = KKFS_BASLIK_BOYUT;

    if (fs->segment_adedi == 0) {
        o->bitti = 1;                                  /* hiç kayıt yok */
        return KK_OK;
    }

    /* İkili arama: ilk_zaman_s <= bas_s olan EN SON segment.
     * Aranan zamandaki kayıt o segmentte (ya da sonrakilerde) başlar.
     * Hiçbiri yoksa (bas_s her şeyden önce) en eski segmentten (indeks 0) başlanır. */
    alt = 0;
    ust = fs->segment_adedi - 1;
    while (alt <= ust) {
        uint32_t orta = alt + (ust - alt) / 2;         /* (alt+ust)/2 taşabilir, bu yazım taşmaz */
        kkfs_segment_baslik_t b;
        int rc = flash->read(flash, sektor_adresi(flash, indeksten_sektor(fs, orta)), &b, sizeof(b));
        if (rc != KK_OK) {
            return rc;
        }
        o->baslik_okuma++;
        if (b.ilk_zaman_s <= bas_s) {
            bulunan = orta;                            /* aday; daha sonrası da olabilir: sağa bak */
            alt = orta + 1;
        } else {
            if (orta == 0) {
                break;                                 /* uint32_t'de 0 - 1 taşar: dur */
            }
            ust = orta - 1;                            /* bu segment çok yeni: sola bak */
        }
    }
    o->sektor = indeksten_sektor(fs, bulunan);
    return KK_OK;
}

int kkfs_sonraki(kkfs_okuyucu_t *o, kk_kayit_t *k)
{
    const kkfs_t *fs;
    const kk_flash_t *flash;
    int rc;

    if (o == NULL || k == NULL || o->fs == NULL) {
        return KK_ERR_ARG;
    }
    fs = o->fs;
    flash = fs->flash;

    while (!o->bitti) {
        int aktif_segmentte = (o->sektor == fs->aktif_sektor);
        uint32_t son = aktif_segmentte ? fs->yazma_ofseti : flash->sector_size;

        /* Segmentin sonuna gelindi mi? */
        if (o->ofs + KK_KAYIT_BOYUT > son) {
            if (aktif_segmentte) {
                o->bitti = 1;                          /* en yeni segment de bitti: kayıt kalmadı */
                break;
            }
            o->sektor = sonraki_sektor(flash, o->sektor);
            o->ofs = KKFS_BASLIK_BOYUT;
            continue;
        }

        rc = flash->read(flash, sektor_adresi(flash, o->sektor) + o->ofs, k, sizeof(*k));
        if (rc != KK_OK) {
            return rc;
        }
        o->ofs += KK_KAYIT_BOYUT;

        if (!kk_kayit_gecerli(k)) {
            continue;                                  /* yarım yazılmış yuva: atla */
        }
        if (k->zaman_s < o->bas_s) {
            continue;                                  /* aralığın başından önce: atla */
        }
        if (k->zaman_s > o->bit_s) {
            o->bitti = 1;                              /* aralığın sonu geçildi: sonrakiler daha da yeni */
            break;
        }
        return KK_OK;
    }
    return KKFS_BITTI;
}