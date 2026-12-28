# Kara Kutu — Tasarım Dokümanı

> **Not (2026-12-28):** Bu belge projenin başındaki tasarımı ve kararların gerekçesini gösterir; bazı bölümleri sonradan
> değişmiştir. Kayıt ortamı W25Q flash yerine microSD karttır, güç devresinde 3 × 3300 µF kondansatör vardır, açılış ikili
> aramayla yapılır. Son durum: [final raporu](final_rapor/Final_Rapor.pdf) ve [test defteri](test_sonuclari.md).

> **Durum:** Başlangıç tasarımı, v0.3 (2026-10-22) · **Hazırlayan:** İbrahim Mert Akbaş
>
> **Proje:** Güç Kesintisine Dayanıklı Veri Kayıt Cihazı (Mini Kara Kutu)
>
> **Ders:** Design Project · **Danışman:** Dr. Öğr. Üyesi Fehim Köylü
>
> Bu doküman her tasarım kararını ve **neden** öyle seçildiğini kayıt altına alır.
> `⚠️ AÇIK SORU` ile işaretli maddeler bu belge yazılırken açıktı; hepsinin sonucu Bölüm 11'dedir.

---

## 1. Amaç ve gereksinimler

Cihaz, sensörlerden sürekli veri toplayıp kalıcı belleğe yazar. Bir **olay** (darbe/sarsıntı)
anında olaydan **önceki ve sonraki** birkaç saniyeyi yüksek çözünürlükle saklar.
Elektrik herhangi bir anda kesilse bile **daha önce yazılmış veri bozulmaz** ve cihaz yeniden
açıldığında kaldığı yerden devam eder.

| # | Gereksinim | Ölçüt |
|---|---|---|
| G1 | Sürekli kayıt | Tüm sensörler **10 Hz** ile kaydedilir |
| G2 | Olay kaydı | Olaydan **2 s önce + 2 s sonra**, ivme **100 Hz** |
| G3 | Zaman damgası | Her kayıt gerçek tarih/saat taşır; elektrik kesilince saat kaybolmaz |
| G4 | Bozulma tespiti | Yarım kalmış veya bozulmuş hiçbir kayıt "geçerli" kabul edilmez |
| G5 | Güç kesintisine dayanıklılık | Kesinti sonrası açılışta veri kaybı **yalnızca son birkaç yüz ms** ile sınırlı |
| G6 | Kesintisiz örnekleme | Belleğe yazma/silme, sensör örneklemesini **durdurmaz** |
| G7 | Yıpranma dengesi | Flash sektörleri eşit oranda silinir |
| G8 | Sorgulama | "Şu saat aralığındaki kayıtlar" hızlıca bulunabilir |

---

## 2. Donanım

### 2.1 Bileşenler

| Bileşen | Arayüz | Görevi |
|---|---|---|
| STM32F407VG (Cortex-M4F, 168 MHz, 1 MB flash, 192 KB RAM) | — | Ana işlemci |
| LIS3DSH ivmeölçer (kart üzerinde) | SPI1 | 3 eksen ivme, darbe tespiti |
| DS3231 RTC + AT24C32 EEPROM | I2C3 | Pil destekli gerçek zaman, sıcaklık |
| 16x2 LCD + PCF8574 | I2C3 | Durum ekranı |
| SW-520D titreşim/eğim sensörü | EXTI | Ani sarsıntı tetikleyicisi |
| HC-SR04 ultrasonik | TIM2 input capture | Mesafe |
| LDR (alınacak) | ADC | Ortam ışığı |
| Pasif buzzer | TIM3 PWM | Uyarı sesi |
| **W25Q64/128 SPI flash (alınacak)** | SPI2 | **Ana kayıt belleği (kendi dosya sistemimiz)** |
| MicroSD kart (alınacak) | SPI2 | Karşılaştırma (FatFs) ve PC'ye aktarım |
| 3300 µF + 1N5819 (alınacak) | — | Kesinti anında kısa süreli enerji |
| Arduino Nano + röle modülü (alınacak) | — | Test düzeneği: kara kutunun elektriğini otomatik kesip açar |

### 2.2 Pin tablosu

| Pin | Görev | Not |
|---|---|---|
| PA0 | Kullanıcı butonu | Kart üzerinde |
| PD12–PD15 | 4 LED | Kart üzerinde |
| PB3 | SWO (printf → ITM) | Hata ayıklama |
| PA5 / PA6 / PA7, PE3 | SPI1 SCK/MISO/MOSI, CS | LIS3DSH (kart içi) |
| PA8 / PC9 | I2C3 SCL / SDA | RTC 0x68, EEPROM 0x57, LCD 0x27 — **5V toleranslı (FT)** |
| PC6 | TIM3_CH1 PWM | Buzzer (220 Ω seri) |
| PB12 | EXTI12, dahili pull-up | SW-520D |
| PB11 | GPIO çıkış | HC-SR04 Trig |
| PA15 | TIM2_CH1 input capture | HC-SR04 Echo (5V) — **FT** |
| PB13 / PB14 / PB15 | SPI2 SCK/MISO/MOSI | ⚠️ Planlanan: W25Q + SD |
| PD8 / PD9 | GPIO çıkış | ⚠️ Planlanan: W25Q CS / SD CS |
| PC1 | ADC1_IN11 | ⚠️ Planlanan: besleme gerilimi izleme (Bölüm 8) |
| PC2 | ADC1_IN12 | ⚠️ Planlanan: LDR |

### 2.3 Zamanlayıcılar

| Timer | Ayar | Görev |
|---|---|---|
| TIM6 | 1 kHz kesme | Sistem "kalp atışı": örnekleme zamanlaması, buton, buzzer süresi |
| TIM3 | PWM | Buzzer frekansı |
| TIM2 | 32 bit, 1 MHz, input capture | HC-SR04 darbe süresi (µs) |
| DWT CYCCNT | 168 MHz döngü sayacı | Performans ölçümü (benchmark) |

---

## 3. Neden harici flash? (Deney sonucu)

STM32'nin dahili flash belleği ile yapılan deney (`h3-flash-deney` dalı):

| Ölçüm | Sonuç |
|---|---|
| 128 KB sektör silme süresi (DWT ile) | **1123 ms** |
| Aynı sürede yazılımla sayılan süre (msTicks) | **1 ms** |
| `0xF0` üstüne `0x0F` yazma | **`0x00`** (yazma = AND) |

**Yorum:** Program kodu da aynı flash'ta durduğu için silme sırasında işlemci komut okuyamaz ve
**tamamen donar**. Kesmeler 1,1 saniye boyunca çalışmadı (LED'ler durdu, buzzer susturulamadı).
Kara kutu verisini dahili flash'a yazmak **G6'yı ihlal eder**: kaza anında sistem 1 saniye kör kalabilir.

**Karar:** Kayıtlar **harici W25Q flash**'a yazılır. Silme işlemi çipin kendi içinde yapılır,
işlemci beklemeden çalışmaya devam eder; silme birimi de 128 KB yerine **4 KB**'dır.

---

## 4. Flash belleğin kuralları → tasarım ilkeleri

| Flash kuralı | Sonuç | Tasarım ilkesi |
|---|---|---|
| Silinmiş hal = tüm bitler 1 (`0xFF`) | `0xFF` "boş" demektir | Hiçbir geçerli alan `0xFF` ile başlamaz |
| Yazma yalnızca 1 → 0 yapabilir | Yerinde güncelleme imkânsız | **Asla üstüne yazma, hep sona ekle** (log-structured) |
| 1 → 0 bit çevirmek serbest | Silmeden "işaretleme" mümkün | Durum bilgisi bit bit düşürülerek güncellenir |
| Silme yalnızca 4 KB'lık sektörlerle | Küçük değişiklik büyük maliyet | Sektörler **bütün halinde** doldurulur ve silinir |
| Silme yavaş (W25Q64: tipik 45 ms, en kötü 400 ms) | Yazıcı beklemeye girebilir | Bir sonraki sektör **önceden** silinir; araya tampon konur |
| Sınırlı silme ömrü (W25Q: ~100.000) | Hep aynı sektör silinirse ölür | Sektörler **sırayla, dairesel** kullanılır |

---

## 5. Veri akışı mimarisi

```
 ┌──────────────── KESMELER (üretici) ────────────────┐      ┌──── ANA DÖNGÜ (tüketici) ────┐
 │                                                    │      │                              │
 │  TIM6 (1 kHz) ── her 10 ms ──► ivme oku (SPI1)     │      │                              │
 │                    │                               │      │   ring buffer'dan kayıt al   │
 │                    ├──► ön-tetik tamponu (RAM)     │      │             │                │
 │                    │     son 2 s @ 100 Hz          │      │             ▼                │
 │                    │                               │      │   KKFS: sona ekle (append)   │
 │                    └── her 100 ms ──► KAYIT oluştur├─────►│             │                │
 │  EXTI12 (titreşim) ──► kenar sayacı               │ RING │             ▼                │
 │  TIM2  (HC-SR04)   ──► son mesafe                 │BUFFER│   W25Q (SPI2) sayfa yaz      │
 │  RTC (saniyede 1)  ──► zaman tabanı               │      │   gerekirse sektör sil       │
 └────────────────────────────────────────────────────┘      │   LCD güncelle (I2C3)        │
                                                              └──────────────────────────────┘
```

**İlke:** Zamanı kritik işler (örnekleme) **kesmelerde**, yavaş işler (flash, LCD, I2C)
**ana döngüde** yapılır. İkisi arasındaki **ring buffer**, yavaş tarafın gecikmesini emer.

### 5.1 Ring buffer

- **Tek üretici (kesme) – tek tüketici (ana döngü)** yapısıdır. Üretici yalnızca `head`'i,
  tüketici yalnızca `tail`'i değiştirir; bu yüzden **kilit (kritik bölge) gerekmez**.
  Cortex-M4'te 32 bitlik hizalı okuma/yazma tek komutta yapıldığı için indeksler bölünmeden okunur.
- Boyut **2'nin kuvveti** seçilir (`indeks & (N-1)`): bölme yerine tek bir AND komutu.
- **Boyut hesabı:** W25Q'da en kötü sektör silme süresi 400 ms.
  Olay sırasında 100 Hz × 0,4 s = **40 kayıt** birikebilir → **64 kayıtlık** tampon (64 × 32 B = 2 KB).
- Tampon dolarsa en yeni kayıt atılır ve bir **"kayıp sayacı"** artırılır (sessizce kaybolmaz, raporlanır).

### 5.2 Ön-tetik tamponu (olay öncesi)

- İvme 100 Hz ile **sürekli** RAM'deki dairesel bir tampona yazılır: 2 s = 200 örnek.
- Olay tetiklendiğinde bu 200 örnek + sonraki 200 örnek, olay kaydı olarak flash'a aktarılır.
- Bu tampon yalnızca işlemci tarafından kullanıldığı için **CCM RAM**'e (64 KB, işlemciye
  özel hızlı bellek) yerleştirilebilir. ⚠️ AÇIK SORU (performans ölçülerek karar verilecek)

---

## 6. Kayıt formatı

Tüm kayıtlar **sabit 32 byte**'tır.

**Neden sabit ve 32 byte?**

- W25Q sayfa boyutu 256 B → bir sayfaya tam **8 kayıt** sığar, hiçbir kayıt sayfa sınırını geçmez.
- Sabit boyut, bir kaydın adresini hesapla bulmayı sağlar (`adres = başlangıç + n × 32`).
- 4'ün katı olduğu için STM32'nin **donanım CRC birimi** (32 bitlik kelimelerle çalışır) doğrudan kullanılabilir.

| Ofset | Boyut | Alan | Açıklama |
|---|---|---|---|
| 0 | 1 | `tip` | `0xA1` örnek · `0xA2` olay başlangıcı · `0xA3` sistem (açılış, güç kaybı) |
| 1 | 1 | `uzunluk` | 32 (ileride farklı boyutlara izin vermek için) |
| 2 | 2 | `bayraklar` | bit0: olay içinde · bit1: mesafe geçersiz · bit2: RTC geçersiz · bit3: kesinti sırasında yazıldı |
| 4 | 4 | `sira_no` | Her kayıtta 1 artan sayaç; **kayıtların sırasını kesin belirler** |
| 8 | 4 | `zaman_s` | Unix zamanı (1970'ten beri saniye), DS3231'den |
| 12 | 2 | `zaman_ms` | 0–999 ms |
| 14 | 2 | `ax` | ivme X (ham, int16) |
| 16 | 2 | `ay` | ivme Y |
| 18 | 2 | `az` | ivme Z |
| 20 | 2 | `mesafe_cm` | `0xFFFF` = menzil dışı / geçersiz |
| 22 | 2 | `sicaklik` | DS3231 iç sıcaklığı, 0,25 °C birimi |
| 24 | 2 | `isik` | LDR ADC değeri (0–4095) |
| 26 | 1 | `titresim` | Son pencerede sayılan kenar sayısı |
| 27 | 1 | — | Ayrılmış (`0x00`) |
| 28 | 4 | `crc32` | Ofset 0–27'nin CRC32'si (donanım CRC birimi) |

**Neden `tip` asla `0xFF` değil?** Silinmiş alan `0xFF`'tir. Okuyucu `0xFF` görünce
"burası boş, kayıtlar burada bitiyor" diye anlar.

**Neden CRC?** Elektrik bir kaydın yazılmasının ortasında kesilirse kaydın bir kısmı yazılmış,
bir kısmı `0xFF` kalmış olur. CRC tutmayan kayıt **yok sayılır** (G4).

---

## 7. KKFS: Kara Kutu Dosya Sistemi

### 7.1 Yerleşim (W25Q64 = 8 MB = 2048 sektör × 4 KB)

```
 Sektör:   0          1          2                                        2047
         ┌──────────┬──────────┬──────────┬───── ··· ─────┬──────────┐
         │ SÜPER    │ SEGMENT  │ SEGMENT  │               │ SEGMENT  │
         │ BLOK     │    1     │    2     │               │   2047   │
         └──────────┴──────────┴──────────┴───── ··· ─────┴──────────┘
                     ◄──────── dairesel log: en eski üzerine yazılır ────────►
```

- **Süper blok (sektör 0):** Yalnızca formatlamada bir kez yazılır: sihirli sayı `"KKFS"`,
  sürüm, sektör boyutu/sayısı, **format kimliği**, CRC32. Açılışta "bu flash KKFS mi?" sorusunu cevaplar.
- **Formatlama yalnızca sektör 0'ı siler.** Tüm flash'ı silmek ~92 s sürerdi (2048 × 45 ms) ve gereksizdir,
  çünkü her segment kullanılmadan hemen önce zaten silinir. Eski formatlamadan kalan segmentler,
  başlıklarındaki `format_kimligi` süper bloktakiyle uyuşmadığı için açılışta yok sayılır.
- **Segment = 1 sektör (4 KB):** 32 B başlık + **127 kayıt**.

### 7.2 Segment başlığı (32 B)

| Ofset | Boyut | Alan | Açıklama |
|---|---|---|---|
| 0 | 4 | `sihir` | `"KKFS"` |
| 4 | 4 | `segment_sira` | Her yeni segmentte 1 artar → **en yeni segmenti bulmak için** |
| 8 | 4 | `silme_sayisi` | Bu sektör kaç kez silindi → **yıpranma ölçümü** |
| 12 | 4 | `ilk_zaman_s` | Segmentin ilk kaydının zamanı → **zaman indeksi** |
| 16 | 4 | `ilk_sira_no` | Segmentin ilk kaydının sıra numarası |
| 20 | 4 | `format_kimligi` | Süper bloktaki kimlikle aynı olmalı; değilse segment **eski bir formatlamadan** kalmıştır ve yok sayılır |
| 24 | 4 | `crc32` | Ofset 0–23'ün CRC32'si |
| 28 | 1 | `durum` | `0xFF` boş → `0x7F` açık → `0x3F` dolu (**yalnızca bit düşürülerek** değişir) |
| 29 | 3 | — | `0xFF` |

`durum` alanı CRC'nin dışında tutulur, çünkü segment açıldıktan sonra değişir.
Bit düşürmek (1 → 0) flash'ta **silmeden** yapılabildiği için durum güncellemesi tek bir yazma işlemidir.

### 7.3 İşlemler

**Ekleme (append):**

1. Kaydı açık segmentteki bir sonraki boş 32 B'lık yuvaya yaz.
2. Segment dolduysa `durum` alanını `0x3F` (dolu) yap ve bir sonraki sektöre geç.
3. Bir sonraki sektör (önceden silinmiş olmalı) için başlığı yaz, `durum`u `0x7F` (açık) yap.

**Önden silme:** Açık segment **yarıya geldiğinde**, sıradaki sektörün silme işlemi başlatılır.
Silme çipin içinde sürer; ana döngü bu sırada W25Q'nun "meşgul" bitini **beklemeden** kontrol eder.

**Açılış (mount), yani "en son nerede kalmıştım?":**

1. Süper bloğu oku → KKFS değilse formatla.
2. 2047 segment başlığını tara (toplam ~65 KB okuma, tahmini ~0,1 s).
3. CRC'si geçerli ve `segment_sira`sı en büyük olan segment = **en yeni segment**.
4. O segmentin kayıtlarını baştan sona oku; CRC'si tutan **son kayıttan sonrası** = yazma konumu.
5. `sira_no` ve `segment_sira` kaldığı yerden devam eder.

**Güç kesintisinde ne olur?**

| Kesinti anı | Açılışta ne olur? | Kayıp |
|---|---|---|
| Kayıt yazılırken | Son kaydın CRC'si tutmaz, yok sayılır | Yalnızca o kayıt |
| Segment başlığı yazılırken | Başlık CRC'si tutmaz; segment boş sayılır, bir önceki segment en yeni kabul edilir | Yok |
| Sektör silinirken | Sektör yarı silik kalır; başlık CRC'si tutmaz, yeniden silinir | Yok (zaten eskiydi) |
| RAM'deki tampon boşaltılmadan | Kondansatör enerjisiyle tampon flash'a yazılır (Bölüm 8) | ≤ birkaç yüz ms |

### 7.4 Yıpranma dengesi (wear leveling)

Segmentler **sırayla ve dairesel** kullanıldığı için her sektör tur başına **tam bir kez** silinir.
Eşit yıpranma ek bir algoritmaya gerek kalmadan tasarımın kendisinden gelir.

**Ömür hesabı** (W25Q64, 10 Hz sürekli kayıt):

- Bir segment = 127 kayıt = 12,7 s; tüm flash (2047 segment) ≈ **7,2 saatte** bir tur.
- Her sektör 7,2 saatte bir silinir → 100.000 silme ömrü ≈ **82 yıl**.
- Her segmentteki `silme_sayisi` alanı sayesinde bu dağılım **ölçülüp grafiğe dökülebilir** (H6).

**Kapasite:** 2047 × 127 × 32 B ≈ 8 MB → 10 Hz'de **~7,2 saatlik** geçmiş (W25Q128 ile ~14,4 saat).
Dolunca en eski veri üzerine yazılır: kara kutu her zaman **en yeni** geçmişi saklar.

### 7.5 Zaman indeksi (sorgulama)

Segmentler `segment_sira`ya göre sıralı ve her başlıkta `ilk_zaman_s` var.
"14:05–14:10 arası" sorgusu:

1. Segment başlıkları üzerinde **ikili arama (binary search)** → başlangıç segmenti, O(log N) ≈ 11 adım.
2. O segmentten itibaren kayıtları sırayla oku, bitiş zamanını geçince dur.

Ayrı bir indeks yapısı tutmaya gerek yoktur; indeks zaten segment başlıklarının içindedir.

---

## 8. Güç kesintisi yönetimi

```
 USB 5V ──►|── 1N5819 ──┬──────► kart 5V girişi ──► LDO (3,0 V) ──► STM32
           Schottky     │
                     3300 µF          ┌── gerilim bölücü ──► PC1 (ADC, analog watchdog)
                        │             │
                       GND ───────────┘
```

- **Diyot:** Kondansatördeki enerjinin USB tarafına geri akmasını engeller.
- **Algılama:** STM32'nin dahili PVD birimi 3 V hattını izler; ancak LDO 3 V'u sonuna kadar
  sabit tuttuğu için PVD **çok geç** tetiklenir. Bu yüzden **5V hattı** bir gerilim bölücü ve
  ADC'nin **analog watchdog** özelliğiyle izlenir: 5V belirli bir eşiğin altına düştüğü an kesme gelir.
  ⚠️ AÇIK SORU (iki yöntem de denenip ölçülecek)
- **Kesme geldiğinde:** LCD arka ışığı kapatılır (akımı düşürmek için), ring buffer'daki tüm kayıtlar
  ve bir `0xA3` "güç kaybı" kaydı flash'a yazılır.

> ⚠️ **Güncelleme (2026-10-24, ölçüm D6):** Kartın 5V hattı USB'den bir diyotla beslendiği için gerçekte **≈ 4,15 V**'tur.
> Watchdog eşiği 4,4 V yerine **3,9 V** (yeniden kurma 4,0 V, histerezis) seçildi. Aşağıdaki hesap 4,7 V varsayımıyla
> yapılmıştı; kullanılabilir aralık gerçekte ~3,9 → 3,3 V'tur ve sonuç D4 ölçümüyle güncellenecektir.

**Kondansatör hesabı (ön tahmin, ölçülerek doğrulanacak):**

- Yük akımı ≈ 150 mA; boşaltılacak en kötü durum: 64 kayıt = 2 KB = 8 sayfa × 3 ms (maks.) ≈ **25 ms**.
- Kullanılabilir gerilim düşümü: ~4,7 V (diyot sonrası) → ~3,2 V (LDO'nun alt sınırı) = 1,5 V.
- `C = I × t / ΔV = 0,15 × 0,025 / 1,5 ≈ 2500 µF` → **3300 µF yeterli** (arka ışık kapatılırsa pay artar).

> ⚠️ **Güncelleme (2026-12-21): algılama noktası kondansatörün ÖNÜNE alınacak.** SD modülünün AMS1117 regülatörü ~1,1 V
> düşüm ister; kartın en az 2,7 V'a ihtiyacı olduğundan 5V hattı ~3,8 V'un altına inince SD yazamaz. Kesinti eşiği ise
> 3,6 V: hat kondansatörle yavaş düşerse kesinti, SD'nin sınırı geçildikten SONRA anlaşılırdı. Yeni devre:
>
> ```
> dış 5V ──[röle]──┬──►|── 1N5819 ──┬──────────► kart 5V pini, SD modülü
>                  │                │
>            10k/10k bölücü     3 x 3300 µF
>               └► PC1              │
>                  GND             GND
> ```
> Röle açılınca diyotun giriş tarafı hemen düşer (kondansatör orayı besleyemez) ve kesinti ~3 ms'de doğrulanır.
> Ön hesap (ölçülecek): 5,0 − 0,35 = 4,65 V → 3,8 V; 9.900 µF × 0,85 V / 0,2 A ≈ **42 ms**. Kaba ihtiyaç 30-40 ms (D15).

---

## 9. Yazılım yapısı

Mevcut `01_blink` projesi bir **deneme tahtası**dır. Asıl yazılım iki parçadan oluşur:

```
DesignProject/
├── kkfs/                       ← DONANIMDAN BAĞIMSIZ kütüphane
│   ├── include/   kk_flash.h (arayüz), kk_crc32.h, kk_kayit.h, kkfs.h
│   ├── src/       kk_crc32.c, kk_kayit.c, kkfs.c, ringbuf.c
│   ├── test_pc/   flash_sim (sahte W25Q + elektrik kesme), test_main.c
│   └── test.bat   bilgisayarda derle + testleri çalıştır
└── kara_kutu/                  ← STM32CubeIDE projesi (kart yazılımı)
    ├── Core/      CubeMX'in ürettiği kod + main.c
    └── drivers/   lis3dsh, ds3231, lcd1602, hcsr04, w25q, buzzer
```

> Not: Kütüphane klasörü bilerek `kkfs/` adıyla CubeMX projesinin **dışında** tutulur.
> Windows büyük/küçük harf ayırmadığı için `core/` adlı bir klasör, CubeMX'in ürettiği `Core/` ile çakışırdı.

**Kritik karar: `kkfs/` donanımdan bağımsız yazılır.** KKFS flash'a doğrudan değil, üç fonksiyonluk
bir arayüz üzerinden erişir: `oku()`, `yaz()`, `sil()`. Böylece:

- W25Q gelmeden önce KKFS **bilgisayarda**, flash kurallarına uyan bir **RAM simülatörü** üzerinde geliştirilir.
- Simülatör **rastgele anlarda elektrik kesebilir** (yarım sayfa yazılmış bırakır). Binlerce kesinti
  denenir ve her seferinde "açılış başarılı mı, geçerli kayıtlar sağlam mı, bozuk kayıt kabul edildi mi?"
  diye kontrol edilir. Bu, G4 ve G5'in **otomatik kanıtı** olur.
- Aynı kod hiç değişmeden karta taşınır; yalnızca arayüzün arkasına W25Q sürücüsü bağlanır.

---

## 10. Doğrulama ve karşılaştırma planı (H6)

> Gerçekleşen bütün ölçüm ve test sonuçları `docs/test_sonuclari.md` dosyasında kayıt altındadır.
> (2026-10-22: 10.000 rastgele kesinti testi **0 ihlal** — bkz. T2.)

| Test | Yöntem | Başarı ölçütü |
|---|---|---|
| Simülasyonda kesinti | Rastgele 10.000 kesinti (PC) | %100 başarılı açılış, 0 bozuk kayıt kabulü |
| Gerçek kesinti | Harici kontrolcü (Arduino Nano) + röle/MOSFET ile otomatik güç kesme, ≥ 500 döngü | Kayıp ≤ son tampon içeriği |
| Yazma hızı | DWT ile kayıt/saniye | KKFS vs LittleFS (W25Q) vs FatFs (SD) |
| Açılış süresi | DWT | < 0,5 s |
| Yıpranma dağılımı | `silme_sayisi` alanlarının histogramı | Sektörler arası fark ≤ 1 |
| Örnekleme kesintisizliği | Flash silerken TIM6 tik kaybı | 0 kayıp tik |

---

## 11. Açık sorular ve sonuçları

| # | Soru | Sonuç |
|---|---|---|
| S1 | W25Q64 mü W25Q128 mü? SD kart modülü alınabildi mi? | W25Q temin edilemedi; microSD kart (HW-125 modülü) kullanıldı |
| S2 | Sürekli kayıt için 10 Hz yeterli mi? | 10 Hz ile devam edildi; darbelerde ayrıca 100 Hz olay kaydı var |
| S3 | Olay eşiği: titreşim ≥ 4 kenar **ve/veya** ivme farkı > ? g | Yalnızca ivme: son ~80 ms ortalamasından 500 mg'dan fazla sapma (T14, D16b) |
| S4 | İvmeölçer ölçeği ±2 g mi, ±8 g mi? (Darbe ±2 g'yi aşabilir) | ±2 g; daha sert darbelerin tepesi kırpılır (raporda Bölüm 8) |
| S5 | Kesinti algılama: PVD mi, ADC analog watchdog mu? | ADC analog watchdog, 3 ms doğrulama ile (T10) |
| S6 | Ön-tetik tamponu CCM RAM'de mi, normal RAM'de mi? | Normal RAM |
| S7 | LittleFS/FatFs karşılaştırmasının kapsamı danışmanın beklentisine uygun mu? | FatFs ile ölçülerek karşılaştırıldı (T7); littlefs ile ölçüm yapılmadı |

---

## 12. Sürüm geçmişi

| Sürüm | Tarih | Değişiklik |
|---|---|---|
| v0.1 | 2026-10-22 | İlk taslak |
| v0.2 | 2026-10-22 | Bölüm 9: klasör yapısı gerçek düzene göre güncellendi (`kkfs/` + `kara_kutu/`) |
| v0.3 | 2026-10-22 | Bölüm 7: `format_kimligi` eklendi; formatlama yalnızca sektör 0'ı siler |
