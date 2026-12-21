"""
dokum_coz.py - Kara kutunun butonla yaptığı veri dökümünü (SWV konsol çıktısı) çözer, doğrular ve çizer.

Kullanım:
    python araclar/dokum_coz.py docs/test_kayitlari/D16_dokum_ham.txt [--cikti klasor]

Yaptıkları:
  1. "D," ile başlayan satırları ayıklar (arada akan durum satırları yok sayılır).
  2. Satırda CRC sütunu varsa: 32 byte'lık kaydı yeniden kurup KKFS'nin CRC32'sini hesaplar; tutmayan satır
     BOZUK sayılır (SWV hattında karışmış). CRC yoksa (eski döküm) yalnızca alan sayısı ve değer aralığı denetlenir.
  3. Sıra numarası boşluklarını, sistem kayıtlarını (açılış / güç kaybı / güç geldi) raporlar.
  4. Olay pencerelerini (OLAY_ICINDE bayraklı 100 Hz ivme) ayrıca denetler ve <ad>_olay.png çizer.
  5. <ad>.csv (yalnızca sağlam satırlar) ve <ad>.png (ivme, ışık, sıcaklık; kesintiler işaretli) üretir.
"""
import argparse
import os
import struct
import sys
from datetime import datetime, timezone

ALANLAR = ["sira", "tip", "kod", "zaman_s", "zaman_ms", "ax", "ay", "az",
           "mesafe_cm", "sicaklik_c4", "isik", "titresim", "bayraklar"]
TIP_ORNEK, TIP_OLAY, TIP_SISTEM = 0xA1, 0xA2, 0xA3
SISTEM_ADI = {1: "acilis", 2: "guc kaybi", 3: "guc geldi", 4: "SD geldi"}
BAYRAK_ADI = {1: "OLAY_ICINDE", 2: "MESAFE_GECERSIZ", 4: "RTC_GECERSIZ", 8: "KESINTIDE"}
TR = timezone.utc   # RTC yerel saatte (Türkiye) kurulu ve rtc_unix() saat alanlarını dönüştürmeden çevirir:
                    # zaman_s "yerel saati UTC gibi" tutar, bu yüzden çevirirken saat dilimi EKLENMEZ


def kk_crc32(veri: bytes) -> int:
    """kkfs/src/kk_crc32.c ile birebir aynı (STM32 donanım CRC'si uyumlu): 32 bit kelimeler, MSB önce."""
    crc = 0xFFFFFFFF
    for i in range(0, len(veri) - 3, 4):
        crc ^= struct.unpack_from("<I", veri, i)[0]
        for _ in range(32):
            crc = ((crc << 1) ^ 0x04C11DB7) if (crc & 0x80000000) else (crc << 1)
            crc &= 0xFFFFFFFF
    return crc


def kayit_bytes(r: dict) -> bytes:
    """kk_kayit_t'nin ilk 28 byte'ı (kk_kayit.h ile aynı yerleşim, küçük-uçlu)."""
    return struct.pack("<BBHIIHhhhHhHBB", r["tip"], 32, r["bayraklar"], r["sira"], r["zaman_s"],
                       r["zaman_ms"], r["ax"], r["ay"], r["az"], r["mesafe_cm"], r["sicaklik_c4"],
                       r["isik"], r["titresim"], r["kod"])


def satir_coz(satir: str):
    """Bir 'D,...' veri satırını çözer. Dönüş: (kayıt, durum) — durum 'CRC_OK', 'CRC_YOK' ya da hata açıklaması."""
    parca = satir[2:].strip().split(",")
    crc_var = len(parca) == len(ALANLAR) + 1
    if len(parca) not in (len(ALANLAR), len(ALANLAR) + 1):
        return None, "alan sayisi %d" % len(parca)
    try:
        r = {ad: int(parca[i]) for i, ad in enumerate(ALANLAR)}
        crc = int(parca[-1], 16) if crc_var else None
    except ValueError:
        return None, "sayi degil"
    try:
        b = kayit_bytes(r)
    except struct.error:
        return None, "deger araligi disinda"
    if crc_var:
        return (r, "CRC_OK") if kk_crc32(b) == crc else (None, "CRC tutmadi")
    if r["tip"] not in (TIP_ORNEK, TIP_OLAY, TIP_SISTEM):
        return None, "tip gecersiz"
    return r, "CRC_YOK"


def an(r):
    return r["zaman_s"] + r["zaman_ms"] / 1000


def olaylari_bul(kayitlar):
    """OLAY_ICINDE bayraklı kayıtları pencerelere ayırır (arada > 1 s boşluk = yeni pencere)."""
    gruplar = []
    for r in kayitlar:                                    # sıra numarasına göre dizili
        if r["bayraklar"] & 1:
            if not gruplar or an(r) - an(gruplar[-1][-1]) > 1 or an(r) < an(gruplar[-1][-1]):
                gruplar.append([])
            gruplar[-1].append(r)
    return gruplar


def olay_ozeti(o):
    tetik = [r for r in o if r["tip"] == TIP_OLAY]
    aralik = [round((an(b) - an(a)) * 1000) for a, b in zip(o, o[1:])]
    if not tetik:
        return "%d ornek, TETIK KAYDI YOK (dokum araliginin disinda kalmis olabilir)" % len(o)
    t = an(tetik[0])
    zirve = max(max(abs(r[k]) for k in ("ax", "ay", "az")) for r in o) * 0.06
    return ("%d ornek, %d tetik (ilki sira %d, %s) | tetikten once %.2f s, sonra %.2f s | "
            "ornek araligi %d..%d ms | en buyuk |ivme| %.0f mg%s"
            % (len(o), len(tetik), tetik[0]["sira"], datetime.fromtimestamp(t, TR).strftime("%H:%M:%S.%f")[:-3],
               t - an(o[0]), an(o[-1]) - t, min(aralik), max(aralik), zirve,
               " (KIRPILMIS: +-2 g siniri)" if zirve > 1950 else ""))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dosya")
    ap.add_argument("--cikti", default=None, help="CSV ve PNG'nin yazılacağı klasör (varsayılan: dosyanın yanı)")
    a = ap.parse_args()

    satirlar = open(a.dosya, encoding="utf-8", errors="replace").read().splitlines()
    kayitlar, bozuk, ozet = [], [], []
    for n, s in enumerate(satirlar, 1):
        if not s.startswith("D,"):
            continue
        if s.startswith("D,#") or s.startswith("D,sira"):
            ozet.append(s[2:].strip())
            continue
        r, durum = satir_coz(s)
        if r is None:
            bozuk.append((n, durum, s[:90]))
        else:
            kayitlar.append(r)

    crc_li = sum(1 for _ in kayitlar) and all("crc" in o for o in ozet if o.startswith("sira"))
    print("=== %s ===" % a.dosya)
    for o in ozet:
        if o.startswith("#"):
            print("  kart:", o[1:].strip())
    print("  saglam satir: %d, bozuk satir: %d, dogrulama: %s"
          % (len(kayitlar), len(bozuk), "CRC32 (kaydin kendi muhru)" if crc_li else "yalnizca bicim (CRC sutunu yok)"))
    for n, durum, s in bozuk[:20]:
        print("    bozuk satir %d (%s): %s" % (n, durum, s))

    if not kayitlar:
        sys.exit("veri yok")
    kayitlar.sort(key=lambda r: r["sira"])
    ilk, son = kayitlar[0]["sira"], kayitlar[-1]["sira"]
    eksik = (son - ilk + 1) - len(kayitlar)
    bosluklar = [(kayitlar[i - 1]["sira"], kayitlar[i]["sira"]) for i in range(1, len(kayitlar))
                 if kayitlar[i]["sira"] != kayitlar[i - 1]["sira"] + 1]
    print("  sira %d..%d: beklenen %d, gelen %d, eksik %d (%d bosluk)"
          % (ilk, son, son - ilk + 1, len(kayitlar), eksik, len(bosluklar)))

    for r in kayitlar:
        if r["tip"] == TIP_SISTEM:
            t = datetime.fromtimestamp(r["zaman_s"], TR).strftime("%Y-%m-%d %H:%M:%S")
            bay = [ad for b, ad in BAYRAK_ADI.items() if r["bayraklar"] & b]
            print("  SISTEM kaydi: sira %d, %s, %s %s" % (r["sira"], t, SISTEM_ADI.get(r["kod"], r["kod"]), bay))
    ornek = [r for r in kayitlar if r["tip"] == TIP_ORNEK and not r["bayraklar"] & 1]    # 10 Hz akış
    olaylar = olaylari_bul(kayitlar)
    for i, o in enumerate(olaylar, 1):
        print("  OLAY %d: %s" % (i, olay_ozeti(o)))
    if ornek:
        sic = [r["sicaklik_c4"] / 4 for r in ornek]
        print("  ornek kayit: %d | sicaklik %.2f..%.2f C | isik %d..%d | mesafe gecerli %d / %d"
              % (len(ornek), min(sic), max(sic), min(r["isik"] for r in ornek), max(r["isik"] for r in ornek),
                 sum(1 for r in ornek if not r["bayraklar"] & 2), len(ornek)))

    # ---- CSV ----
    klasor = a.cikti or os.path.dirname(os.path.abspath(a.dosya))
    os.makedirs(klasor, exist_ok=True)
    ad = os.path.splitext(os.path.basename(a.dosya))[0]
    csv_yol = os.path.join(klasor, ad + ".csv")
    with open(csv_yol, "w", encoding="utf-8") as f:
        f.write(",".join(ALANLAR + ["zaman_yerel", "ax_mg", "ay_mg", "az_mg", "sicaklik_c"]) + "\n")
        for r in kayitlar:
            t = datetime.fromtimestamp(r["zaman_s"] + r["zaman_ms"] / 1000, TR).strftime("%H:%M:%S.%f")[:-3]
            f.write(",".join(str(r[k]) for k in ALANLAR) + ",%s,%.0f,%.0f,%.0f,%.2f\n"
                    % (t, r["ax"] * 0.06, r["ay"] * 0.06, r["az"] * 0.06, r["sicaklik_c4"] / 4))
    print("  CSV:", csv_yol)

    # ---- Grafik ----
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("  (matplotlib yok: grafik cizilmedi)")
        return
    t0 = ornek[0]["zaman_s"] + ornek[0]["zaman_ms"] / 1000
    # Veri olmayan aralıklarda (kesinti, eksik satır) çizgi birleştirilmesin: araya boşluk (NaN) koy
    t, sira_ornek = [], []
    for r in ornek:
        x = r["zaman_s"] + r["zaman_ms"] / 1000 - t0
        if t and x - t[-1] > 0.25:
            t.append(float("nan")); sira_ornek.append(None)
        t.append(x); sira_ornek.append(r)
    ornek = sira_ornek

    def deger(r, f):
        return float("nan") if r is None else f(r)
    fig, ax = plt.subplots(3, 1, figsize=(10, 7.5), sharex=True)
    for alan, renk, etiket in (("ax", "#1f6fb4", "X"), ("ay", "#2a9d55", "Y"), ("az", "#c0392b", "Z")):
        ax[0].plot(t, [deger(r, lambda q, a=alan: q[a] * 0.06) for r in ornek], lw=1, color=renk, label=etiket)
    ax[0].set_ylabel("ivme (mg)")
    ax[0].legend(loc="upper left", ncol=3, fontsize=8)
    ax[1].plot(t, [deger(r, lambda q: q["isik"]) for r in ornek], lw=1, color="#b8860b")
    ax[1].set_ylabel("isik (ADC)")
    ax[2].plot(t, [deger(r, lambda q: q["sicaklik_c4"] / 4) for r in ornek], lw=1, color="#7d3c98")
    ax[2].set_ylabel("sicaklik (C)")
    ax[2].set_xlabel("zaman (s, dokumun ilk orneginden itibaren)")
    for r in kayitlar:                                    # sistem kayıtları: dikey çizgi
        if r["tip"] == TIP_SISTEM:
            x = r["zaman_s"] - t0
            for e in ax:
                e.axvline(x, color="red" if r["kod"] == 2 else "green", ls="--", lw=1)
            ax[0].text(x, ax[0].get_ylim()[1], " " + SISTEM_ADI.get(r["kod"], "?"), fontsize=8,
                       color="red" if r["kod"] == 2 else "green", va="top")
    for o in olaylar:
        for r in o:
            if r["tip"] == TIP_OLAY:
                for e in ax:
                    e.axvline(an(r) - t0, color="darkorange", ls=":", lw=1.2)
                ax[0].text(an(r) - t0, ax[0].get_ylim()[0], " olay", fontsize=8, color="darkorange", va="bottom")
    for e in ax:
        e.grid(alpha=0.3)
    fig.suptitle("Kara kutu dokumu: sira %d..%d (%d saglam kayit, %d eksik)" % (ilk, son, len(kayitlar), eksik))
    fig.tight_layout()
    png_yol = os.path.join(klasor, ad + ".png")
    fig.savefig(png_yol, dpi=120)
    print("  Grafik:", png_yol)

    cizilecek = [o for o in olaylar if any(r["tip"] == TIP_OLAY for r in o)][:4]
    if cizilecek:
        fig, eks = plt.subplots(len(cizilecek), 1, figsize=(10, 3.2 * len(cizilecek)), squeeze=False)
        for o, e in zip(cizilecek, eks[:, 0]):
            t = an([r for r in o if r["tip"] == TIP_OLAY][0])
            for alan, renk in (("ax", "#1f6fb4"), ("ay", "#2a9d55"), ("az", "#c0392b")):
                e.plot([an(r) - t for r in o], [r[alan] * 0.06 for r in o], lw=1, color=renk, label=alan[1].upper())
            e.axvline(0, color="darkorange", ls=":", lw=1.2)
            e.set_ylabel("ivme (mg)")
            e.set_title("Tetik: " + datetime.fromtimestamp(t, TR).strftime("%Y-%m-%d %H:%M:%S"), fontsize=9)
            e.grid(alpha=0.3)
        eks[0, 0].legend(loc="upper left", ncol=3, fontsize=8)
        eks[-1, 0].set_xlabel("tetige gore zaman (s)")
        fig.tight_layout()
        olay_yol = os.path.join(klasor, ad + "_olay.png")
        fig.savefig(olay_yol, dpi=120)
        print("  Olay grafigi:", olay_yol)


if __name__ == "__main__":
    main()
