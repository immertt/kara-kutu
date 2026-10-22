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

    /* 2) Tüm segment başlıklarını tara: geçerli olanlar arasında segment_sira'sı en büyük olanı bul */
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
    }

    /* 3) Hiç segment yok: flash yeni formatlanmış. İlk kayıt eklenirken segment açılacak. */
    if (en_yeni_sektor == 0) {
        fs->aktif_sektor    = 0;
        fs->yazma_ofseti    = flash->sector_size;   /* "dolu" gibi davran: yeni segment açılsın */
        fs->segment_sira    = 0;
        fs->sonraki_sira_no = 1;
        fs->takili          = 1;
        return KK_OK;
    }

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

    /* 1) Hedef sektör: bir sonraki; sona gelindiyse başa (1'e) dön. aktif 0 (hiç yok) ise 1. */
    hedef = (fs->aktif_sektor % (flash->sector_count - 1)) + 1;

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