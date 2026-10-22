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