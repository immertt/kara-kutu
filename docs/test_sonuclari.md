# Kara Kutu — Deney ve Test Kayıtları

> Bu doküman, rapora girecek **bütün ölçüm ve test sonuçlarının** resmi kaydıdır.
> Her kayıt; tarih, commit, ortam, yöntem ve **ham çıktı dosyası** ile birlikte tutulur,
> böylece her sonuç aynı commit'e dönülerek **birebir tekrarlanabilir.**
>
> Ham çıktılar: `docs/test_kayitlari/`

| # | Tarih | Kayıt | Sonuç |
|---|---|---|---|
| D1 | 2026-10-22 | STM32 dahili flash deneyi | 128 KB silme **1123 ms**, CPU donuyor |
| D5 | 2026-10-24 | LDR ışık sensörü (gerilim bölücü + ADC) | Karanlık ~470 · oda ~1650 · fener ~3900 (/4095) |
| D6 | 2026-10-24 | 5V hattı ölçümü + ADC kalibrasyonu | Hat **4,14 V** (5 V değil!) · ADC–multimetre farkı **~%1** |
| T1 | 2026-10-22 | KKFS birim testleri | **152 / 152** kontrol geçti |
| T2 | 2026-10-22 | **10.000 rastgele elektrik kesintisi** | **0 ihlal** (1.452.064 kayıt) |
| T3 | 2026-10-22 | Mutasyon testi (testin testi) | Bilerek eklenen hata **yakalandı** (5.658 ihlal) |
| T4 | 2026-10-22 | Okuma + zaman sorgusu (ikili arama) | 2047 segmentte **11 başlık** okuma (doğrusal: 2047) |
| T2b | 2026-10-22 | 10.000 kesinti testinin tekrarı + **K5** (okuyucu) | **0 ihlal** (K1–K5), 179 / 179 |
| T5 | 2026-10-24 | Ring buffer + **tampon boyutu yeterliliği** (en kötü durum simülasyonu) | En yüksek doluluk **40 / 64**, **0 kayıp**; 199 / 199 |
| T2c | 2026-11-15 | T1–T5 tekrarı, **farklı derleyici** (GCC 16.2, 64-bit, temiz kurulum) | **199 / 199**, sayılar T2b ile birebir aynı |
| D8 | 2026-11-30 | microSD kartın SPI ile başlatılması ve ilk okuma (gerçek donanım) | 8 GB SDHC tanındı, ACMD41 3 ms, blok 0'da **55 AA** imzası doğru okundu |
| D9 | 2026-11-30 | microSD blok yazma (CMD24) + geri okuma doğrulaması | **20 / 20** doğru; yazma süresi en az 857, ort. 861, en çok **875 µs** (aynı blok) |
| D10 | 2026-11-30 | **KKFS ilk kez gerçek SD kartta** (format, mount, ekleme, geri okuma) | 3 açılışta 30 / 30 kayıt doğru, **boşluk 0**; kayıtlar **USB çıkarılıp takılınca korundu**; CMD0 kurtarma düzeltmesi çalıştı |
| D11 | 2026-11-30 | SD blok okumanın hızlandırılması (tek HAL çağrısı) | Mount 6,7 s → **3,0 s**, blok okuma ≈ 3,3 → **1,5 ms**; 40 / 40 kayıt doğru |
| T11 | 2026-11-30 | **SD adaptörü + 3 yırtılma modeliyle 10.000'er kesinti** | Atomik ve önek: **0 ihlal**; çöp (en kötü): kayıp var ama **bozuk kayıt kabulü 0**; 239 / 239 |
| T12 | 2026-11-30 | **Hızlı mount (ikili arama)** + tüm testlerin ve 10.000 kesinti testlerinin tekrarı (K6 eklendi) | 2047 segmentte en çok **14 başlık** (önce 2047); K6 = 0 (4 kesinti testinde de); **254 / 254** |
| D12 | 2026-11-30 | Hızlı mount gerçek SD kartta (aynı açılışta eski yöntemle karşılaştırmalı) | Mount **3.050 → 81 ms** (≈ 38 kat), 2.047 → **13 başlık**; sonuç tam taramayla **aynı**; 50 / 50 kayıt doğru |
| T13 | 2026-12-01 | SD adaptörüne **tek bloklu önbellek** + önbellek tutarlılık testleri, tüm testlerin tekrarı | Karttan okuma 2.281 → **189** blok (1000 kayıt); kesinti testlerinin sonuçları **birebir aynı**; **275 / 275** |
| D13 | 2026-12-01 | Önbellekli adaptörle gerçek SD kartta mount / ekleme / okuma | Mount 81 → **27 ms** (tam tarama 2.994 ms, sonuç **aynı**); tüm kayıtları okuma 77 → **10 ms**; 70 / 70 kayıt doğru |
| D14 | 2026-12-01 | **A1: 10 Hz sürekli kayıt** (kesme → ring buffer → KKFS), 95 s ölçüm | 950 kayıt, **kayıp 0**, tampon en çok **1 / 64**, tik en uzun **1.001 µs** (G6); ekleme ort. 1,16 ms, en çok 12,9 ms |
| D15 | 2026-12-01 | **A2: güç kesintisi yönetimi** (algıla → tamponu boşalt → güç kaybı kaydı → bekle → devam), 3 kasıtlı kesinti | **3 / 3** algılandı, güç kaybı kaydı **3 / 3 yazıldı**, doğrulamadan sonra işlem **887–954 µs**; sıra numaraları boşluksuz |
| D16 | 2026-12-01 | **A4: butonla veri dökümü** (KKFS zaman sorgusu gerçek kartta) + içerik denetimi | Kart 550 / 550 kaydı sırayla okudu, aralık başı **6 başlıkla** bulundu; sistem kayıtları ve sensör değerleri doğru. **Bulgu:** SWV hattı hızlı dökümde 13 yerde veri bozdu (83 kayıt) → döküm yavaşlatıldı + satıra CRC eklendi |
| D16b | 2026-12-01 | Veri dökümü, yavaşlatılmış + **CRC32 doğrulamalı** (önlemin sınanması) | **551 / 551** satır sağlam, **0 bozuk, 0 eksik**, her kayıt kendi mührüyle doğrulandı; aralık başı 7 başlıkla bulundu |
| T14 | 2026-12-21 | **Olay algılama + ön-tetik tamponu** (PC) ve tüm testlerin tekrarı | Pencere tam 200 + 200 örnek; durgun gürültü ve elle eğme tetiklemiyor; 7 / 7 mutasyon yakalandı; kesinti testleri değişmedi; **300 / 300** |
| D17 | 2026-12-21 | **A3: olay kaydı gerçek kartta** (masaya vurma) | 1. olay: **400 / 400 örnek**, 1.991 ms, ezilen 0, dokunulmayan 16 s'de yanlış tetik yok. **Bulgu:** 2. vuruşta SD kart hata verdi ve kayıt kalıcı durdu → kurtarma eklendi (T15) |
| T15 | 2026-12-21 | **SD hatasından kurtarma** (PC): kart düşer, yeniden bağlanır, yarım kayıttan devam | 9.678 hatada 120.000 / 120.000 kayıt **tam ve tek** (kayıp yok, tekrar yok); mutasyon yakalandı; toplam **312 / 312** |
| D18a | 2026-12-21 | v0.6'nın kartta ilk denemesi | **Başarısız:** kart başladı ama her okuma reddedildi (53 s, 0 kayıt). Sebep v0.6'daki CRC16 denetiminin eksikliği (CMD59 yok) → T16 |
| T16 | 2026-12-21 | **SD sürücüsü SPI düzeyinde kart taklidiyle** (PC), CMD59 + CRC7 + CRC16 iki yönde | Eski sürücü hatayı yeniden üretti (okuma 0 / 200), yeni sürücü **200 / 200**; gürültülü hatta 5.000 yaz + oku'da **sessiz bozulma 596 → 0** |
| D18 | 2026-12-21 | **A3 + SD kurtarma gerçek kartta** (v0.6.1): 3 olay, SD hattı ~10 s koparıldı, döküm | 3 / 3 olay kaydedildi (1.074 örnek, hepsi 10 ms aralıklı, tekrar yok); SD kendiliğinden kurtarıldı; döküm **1.577 / 1.577 CRC doğru, sıra boşluğu 0**; kayıp yalnızca tamponu aşan 37 örnek |
| D19 | 2026-12-21 | **Güç tutma devresi** (3 × 3300 µF, röle, STM32 bağlı değil) | Ölçülen sığa **9.985–10.011 µF**; kesintide giriş 8 ms içinde 0 V, çıkış yavaş iniyor; diyot kaçağının algılamayı geciktirdiği bulundu, 1 kΩ ile giderildi |
| **D4** | 2026-12-21 | **Gerçek elektrik kesintisi: kondansatörle yazılabilen süre** | Kart kesinti doğrulandıktan sonra **29 ve 31 ms** daha SD'ye yazabildi (26 ve 25 kayıt, hepsi sağlam). **Bulgu:** 3. kesintide I2C hattı kilitliyken güç kaybı kaydı yazılamadı → düzeltildi |
| **T6** | 2026-12-22 | **Gerçek donanımda otomatik elektrik kesintisi** (Nano + röle, rastgele an, kart yazarken) | **171 / 171** kesintide güç kaybı kaydı yazıldı; 25.742 kayıtta **sıra boşluğu 0**, yarım/bozuk 0; her açılış başarılı. Hedef 500'ün 171'i yapıldı |
| **T8** | 2026-12-22 | **Yıpranma dağılımı** (PC, 63 sektör, 50 tur) | Kesintisiz: her sektör **tam 50** silme (**fark 0**, ölçüt ≤ 1). 2.000 kesintiyle: 50–58, ortalama 52,3 |
| **T9** | 2026-12-22 | **Çok tohumlu kesinti testi** (PC): 10 tohum × 3 model × 10.000 kesinti | **300.000 kesinti, 51,5 milyon onaylanmış kayıt, 0 ihlal**; toplam PC denetimi **318 / 318** |
| **T7** | 2026-12-22 | **KKFS / FatFs karşılaştırması** (PC: model başına 100.000 kesinti; kart: gerçek hız) | Kayıt başına blok yazma: KKFS **1,08**, FatFs (her kayıtta `f_sync`) **2,02**. Yarım blokta KKFS **0** kayıp, FatFs 15 olay (biri bütün logu bozdu). Gerçek kartta kayıt başına ortalama **1,26 ms**'ye karşı **2,23 ms** |
| **D20** | 2026-12-22 | **Son sürüm (v1.0) doğrulaması**, test modları kapalı | Döküm **707 / 707** CRC doğru, sıra boşluğu 0; olay 400 / 400 örnek; gerçek kesintiden sonra kendiliğinden açılıp kayda devam etti; RTC düzeltildi |
| **T17** | 2026-12-28 | **En kötü SD modelinde kesinti başına kayıp** (PC, 10 tohum × 10.000 kesinti) | Kayıplı kesintide ortalama **8,8**, en çok **126** kayıt; 15'ten fazla kayıp kesintilerin %0,7'sinde. Bozuk kayıt kabulü 0. Eski "en fazla 15" ifadesi düzeltildi |
| T10 | 2026-10-24 | Güç kesintisi algılama (ADC watchdog + 3 ms doğrulama + histerezis) | Sakin durumda **0 yanlış alarm**; 2 kasıtlı kesintinin **2'si** algılandı |

---

## D1 — STM32 dahili flash deneyi

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Kod** | `h3-flash-deney` dalı (birleştirilmedi, arşiv) |
| **Donanım** | STM32F407G-DISC1 (MB997E), 168 MHz |
| **Yöntem** | Dahili flash'ın sektör 11'i (128 KB, `0x080E0000`) silindi, ardından aynı byte'a üst üste iki değer yazıldı. Süre DWT döngü sayacıyla (donanım) ve TIM6 kesmesiyle sayılan `msTicks` ile (yazılım) aynı anda ölçüldü. |

| Adım | Okunan | Gözlem |
|---|---|---|
| Silme (128 KB) | `0xFF` | DWT: **1123 ms** · msTicks: **1 ms** |
| `0xF0` yaz | `0xF0` | Yazma bitleri 1 → 0 yapabiliyor |
| Üstüne `0x0F` yaz | **`0x00`** | 0 → 1 yapılamıyor: sonuç = `0xF0 AND 0x0F` |

**Gözlemler:** Silme süresince dönen LED'ler durdu; açılış melodisinin son notası susturulamadan çalmaya devam etti
(TIM3 PWM donanımı çalışıyor, sesi kapatacak TIM6 kesmesi çalışamıyor).

**Sonuç:** Kod da aynı flash'ta olduğu için silme sırasında işlemci komut okuyamıyor ve **1,1 s boyunca tamamen donuyor**;
kesmeler işlenemiyor. Kayıtlar dahili flash'a yazılırsa kaza anında sistem kör kalabilir → **harici W25Q flash kararı** (tasarim.md, Bölüm 3).

---

## D5 — LDR ışık sensörü ölçümü

| | |
|---|---|
| **Tarih** | 2026-10-24 |
| **Kod** | `01_blink`, dal `h2-isik` (`isik_oku()`) |
| **Devre** | `3V — LDR (GL5528) — [PC2] — 10 kΩ — GND` · PC2 = ADC1_IN12, 12 bit, örnekleme 84 cycle |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-24_ldr_olcumu.txt` |

| Durum | ADC (0–4095) | Gerilim | Hesaplanan LDR direnci* |
|---|---|---|---|
| LDR parmakla kapalı | ~470 | ~0,35 V | ~77 kΩ |
| Oda ışığı | ~1650 | ~1,21 V | ~15 kΩ |
| Telefon feneri | ~3900 | ~2,86 V | ~0,5 kΩ |

\* `R_LDR = 10 kΩ × (4095 / ADC − 1)`. Oda ışığındaki ~15 kΩ, GL5528'in veri sayfasındaki 10–20 kΩ aralığıyla uyumludur.
Multimetreyle (Ω kademesi) yapılan ön denemede de aynı eğilim gözlendi: kapatınca direnç yükseldi, fenerde düştü.

**Neden 10 kΩ?** Sabit direnç, oda ışığındaki LDR direncine yakın seçildi. Böylece oda ışığında gerilim ölçeğin
ortasında kalır ve ölçüm hem aydınlığa hem karanlığa doğru hassas olur. Parmakla kapatmak tam karanlık sağlamadığı
için alt değer 0'a inmedi.

---

## D6 — 5V hattı ölçümü ve ADC kalibrasyonu

| | |
|---|---|
| **Tarih** | 2026-10-24 |
| **Kod** | `01_blink`, dal `h5-guc` (`hat5v_mv()`, ADC2 sürekli ölçüm + analog watchdog) |
| **Devre** | `kart 5V — 10 kΩ — [PC1 = ADC2_IN11] — 10 kΩ — GND` (bölücü oranı 1/2) |
| **Referans ölçüm** | Sunline DT-830D multimetre, DCV 20 V kademesi |

| Ölçüm | Değer |
|---|---|
| Multimetre (5V hattı – GND) | **4,14 V** |
| ADC (`ham × 3000 / 4095 × 2`) | **4,176 – 4,198 V** |
| Fark | +36 … +58 mV (**≈ %1**) |

**Bulgu 1: "5V hattı" gerçekte ≈ 4,15 V.** USB'den gelen gerilim, kartın içindeki bir diyottan geçtiği için ~0,8 V düşüyor
(ayrıca dizüstü bilgisayar USB çıkışı tam 5,00 V vermiyor). Bu diyot sayesinde, eklenecek kondansatörün enerjisi USB tarafına geri akmaz.

**Bulgu 2: Tasarım varsayımı düzeltildi.** İlk analog watchdog eşiği 4,4 V seçilmişti (5V hattının ~4,7 V olacağı varsayımıyla).
Normal çalışma gerilimi zaten eşiğin altında olduğu için sistem açılır açılmaz **yanlış alarm** verdi. Eşik **3,9 V'a** indirildi
(ADC = 2662) ve yeniden kurma için **4,0 V** histerezisi eklendi.

**Etkisi:** Tasarımdaki kondansatör hesabı (tasarim.md, Bölüm 8) 4,7 V → 3,2 V aralığını varsayıyordu. Gerçek kullanılabilir aralık
yaklaşık **3,9 V → 3,3 V**; yani kesinti uyarısından kapanmaya kadarki süre tahminden kısa olacak. **D4** ölçümüyle doğrulanacak.

**Hassasiyet:** ADC'nin ~%1 yüksek okuması, referans geriliminin (VDDA) tam 3,000 V varsayılmasından kaynaklanıyor olabilir.
Eşik seçimi için bu hassasiyet fazlasıyla yeterli.

---

## T1 — KKFS birim testleri (PC)

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Commit** | `8842097` (dal `h3-kkfs-sim`) |
| **Komut** | `kkfs\test.bat` |
| **Ortam** | Windows 11, MinGW GCC 6.3.0, `-std=c11 -Wall -Wextra -pedantic -O1`, Intel i7-1165G7 |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-22_kkfs_pc_testleri.txt` |
| **Sonuç** | **152 / 152 kontrol geçti**, derleyici uyarısı yok |

| Test grubu | Neyi sınıyor |
|---|---|
| CRC32 | STM32 donanım CRC birimiyle aynı sonuç (`0x12345678` → `0xDF8A8A2B`, `0x00000000` → `0xC704DD7B`) |
| Flash kuralları | Simülatör D1'deki davranışı birebir veriyor (AND ile yazma, sektör silme, sayfa sınırı, silme sayacı) |
| Kayıt formatı | Mühürleme, tek bit bozulmasının yakalanması, boş yuva tespiti |
| Kesinti (yazma / silme) | Yarım yazılan kayıt ve yarım silinen sektör geçerli sayılmıyor |
| `kkfs_format` | Süper blok içeriği ve CRC'si, yalnızca sektör 0'ın silinmesi, hata bildirimi |
| `kkfs_mount` (11 senaryo) | Boş flash, yarı dolu segment, eski formatlamadan kalan segment, yarım kayıt, bozuk yuvadan sonraki kayıtlar, yarım başlık, boş segment, "dolu" yazılamamış segment, başa sarmış log, uyumsuz süper blok |
| `kkfs_ekle` (6 senaryo) | İlk kayıt, yeniden açılışta aynı durum, segment dolması, dairesel kullanım ve silme sayısı, kayıt sırasında kesinti, segment açılırken kesinti |

---

## T2 — 10.000 rastgele elektrik kesintisi testi ⭐

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Commit** | `8842097` (dal `h3-kkfs-sim`) |
| **Komut** | `kkfs\test.bat` (`test_rastgele_kesinti(10000, 2026)`) |
| **Ortam** | T1 ile aynı · çalışma süresi ≈ **6,8 s** (tüm test paketi) |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-22_kkfs_pc_testleri.txt` |

### Yöntem
1. Flash simülatörü 6 sektörle (süper blok + **5 segment**) kuruldu; küçük tutularak dairesel logun binlerce kez başa sarması sağlandı.
2. Her turda simülatöre **rastgele** bir "elektrik bütçesi" verildi (0–9.999 iş birimi; yazılan her byte 1, her sektör silme 256 birim).
   Bütçe bitince elektrik kesildi. Kesinti anında yapılan işlem **yarım kaldı**:
   yazılan byte'ın hedeflenen 0 bitlerinin yalnızca bir kısmı oluştu, silinen sektörün bitleri rastgele bir kısmı 1'e döndü.
3. Elektrik gidene kadar `kkfs_ekle` ile kayıt yazıldı. `KK_OK` dönen her kayıt **onaylanmış** sayıldı.
4. Elektrik geri verildi, `kkfs_mount` çağrıldı ve flash **bağımsız bir denetçi** ile tarandı.
   Denetçi KKFS'nin kodunu kullanmaz; segmentleri ve kayıtları kendi başına okur.
5. Her kaydın verisi sıra numarasından türetildi (`ax`, `zaman_s`); ayrıca her turda değişen bir alan (`isik`) eklendi.
6. Rastgelelik **tohum 2026** ile üretildi: aynı tohumla test birebir aynı senaryoları tekrar oynatır.

### Her kesintiden sonra kontrol edilen kurallar
| # | Kural | Karşıladığı gereksinim |
|---|---|---|
| K1 | Mount **her zaman** başarılı | Sistem açılamaz hale gelmez |
| K2 | (a) Son onaylanan kayıt yerinde · (b) geçerli kayıtların sıra numaralarında **boşluk yok** · (c) hiçbir segment erken silinmemiş (her an ≥ 4 geçerli segment) | **G5** — onaylanmış veri kaybolmaz |
| K3 | Okunan kayıtlar kesin artan sırada ve her birinin verisi kendi sıra numarasıyla tutarlı | **G4** — bozuk/eski kayıt geçerli sayılmaz |
| K4 | Mount sonrası `sonraki_sira_no` = son geçerli kayıt + 1 | Kesinti sonrası numara atlaması/tekrarı yok |

### Sonuç
| Ölçüt | Değer |
|---|---|
| Elektrik kesintisi | **10.000** |
| Onaylanmış (yazıldığı bildirilen) kayıt | **1.452.064** |
| Açılan segment (dairesel log başa sarma) | **11.508** (5 segmentlik alanda ≈ 2.300 tur) |
| Kesinti nedeniyle yarım kalan ve doğru şekilde atlanan kayıt | **11.751** |
| K1 / K2 / K3 / K4 ihlali | **0 / 0 / 0 / 0** |

> **Rapor cümlesi:** KKFS, simülasyonda 10.000 rastgele elektrik kesintisine maruz bırakılmıştır.
> Bu süreçte 1.452.064 kayıt yazılmış, dairesel log 11.508 segment boyunca defalarca başa sarmış ve
> 11.751 kayıt kesinti nedeniyle yarım kalmıştır. Her kesintiden sonra sistem başarıyla açılmış;
> onaylanmış hiçbir kayıt kaybolmamış, yarım kalan hiçbir kayıt geçerli kabul edilmemiş ve
> sıra numaralarında hiçbir atlama ya da tekrar oluşmamıştır.

---

## T3 — Mutasyon testi (testin kendisinin doğrulanması)

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Amaç** | T2'nin "0 ihlal" sonucunun anlamlı olduğunu, yani testin gerçek bir hatayı **yakalayabildiğini** göstermek |
| **Bilerek eklenen hata** | `kkfs_mount`, yarım yazılmış bir yuvayı atlamak yerine **boş sayıp üstüne yazıyor** |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-22_mutasyon_testi.txt` |

| Deneme | Kod | Test | Sonuç |
|---|---|---|---|
| 1 | Doğru | T2 ilk sürüm | 0 ihlal |
| 2 | **Hatalı** | T2 ilk sürüm | **0 ihlal** ❗ — hata kaçtı (birim testleri 8 kontrolle yakaladı) |
| 3 | — | **Kör nokta bulundu** | Kesintiden sonra aynı sıra numaralı kayıt **birebir aynı byte'larla** yeniden yazılıyordu; flash'ın AND kuralı yarım kaydı "tamamlıyor" ve hatayı gizliyordu. Gerçekte sensör değerleri farklı olacağı için her turda değişen `isik` alanı eklendi. |
| 4 | **Hatalı** | T2 düzeltilmiş | **K2 = 5.658, K4 = 672 ihlal** ✅ yakalandı (toplam 10 kontrol kaldı) |
| 5 | Doğru | T2 düzeltilmiş | **0 ihlal** ✅ |

**Sonuç:** Doğrulama yönteminin kendisi de doğrulanmıştır. Mutasyon testi ayrıca test tasarımındaki bir
kör noktayı ortaya çıkarmış ve giderilmesini sağlamıştır.

---

## T4 — Okuma ve zaman aralığı sorgusu (ikili arama)

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Kod** | `kkfs_okuyucu_ac` + `kkfs_sonraki` — commit mesajı *"H3: okuma tarafi - okuyucu, ikili arama ile zaman sorgusu, K5"* (dal `h3-kkfs-sim`) |
| **Ortam** | T1 ile aynı |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-22_kkfs_okuma_ve_K5.txt` |
| **Sonuç** | Tüm okuma testleri geçti; toplam **179 / 179** |

| Senaryo | Sonuç |
|---|---|
| Boş dosya sistemi | Okunacak kayıt yok (`KKFS_BITTI`) |
| 300 kayıt, baştan sona okuma | 300 kayıt, sıra 1–300, eksiksiz ve sıralı |
| Başa sarmış log (3 segment, 1.000 kayıt) | Yalnızca hayatta kalan 365 kayıt (636–1000), en eskiden en yeniye |
| Zaman aralığı `[5600, 5609]` | Tam 10 kayıt (601–610) |
| Aralık segment sınırına denk geliyor | Kayıt 127 ve 128 doğru okunuyor |
| Aralık tüm kayıtlardan sonra | 0 kayıt |
| Yarım kalmış kayıt içeren aralık | Yarım kayıt atlanıyor, numaralarda boşluk yok |

### İkili arama ölçümü
W25Q64 boyutunda (2048 sektör = 8 MB) **tamamen dolu** bir flash (2047 segment, 259.969 kayıt) üzerinde bir zaman aralığı sorgusu:

| Yöntem | Okunan segment başlığı |
|---|---|
| Doğrusal arama (her başlığa bak) | 2.047 |
| **KKFS ikili arama** | **11** (= ⌈log₂ 2047⌉) |

> **Rapor cümlesi:** Zaman aralığı sorgusu, segment başlıklarındaki ilk kayıt zamanı üzerinde ikili arama yapar.
> 8 MB'lık dolu bir flash'ta (2047 segment) başlangıç noktası yalnızca 11 başlık okunarak bulunmuştur;
> doğrusal arama 2047 okuma gerektirirdi. Ayrı bir indeks yapısı tutulmaz: indeks, segment başlıklarının kendisidir.

**Bilinen varsayım:** Kayıt zamanları yazılış sırasıyla artmalıdır (RTC geri alınmamalı). RTC geçersizse kayıtlardaki
`RTC_GECERSIZ` bayrağı ile ele alınacaktır.

---

## T2b — 10.000 kesinti testi tekrarı, K5 eklenmiş hali

| | |
|---|---|
| **Tarih** | 2026-10-22 |
| **Kod** | T4 ile aynı commit |
| **Değişiklik** | T2'deki K1–K4'e ek olarak **K5:** her kesintiden sonra okuyucu (`kkfs_okuyucu_ac` + `kkfs_sonraki`), bağımsız denetçinin bulduğu kayıtların **aynısını, aynı sırayla** vermeli. Bu, mount'un her kesintiden sonra en eski segmenti ve segment sayısını doğru bulduğunu da kanıtlar. |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-22_kkfs_okuma_ve_K5.txt` |
| **Süre** | ≈ 9,6 s (tüm test paketi) |

| Ölçüt | Değer |
|---|---|
| Elektrik kesintisi | **10.000** |
| Onaylanmış kayıt | **1.452.064** |
| Açılan segment | **11.508** |
| Yarım kalan ve atlanan kayıt | **11.751** |
| K1 / K2 / K3 / K4 / **K5** ihlali | **0 / 0 / 0 / 0 / 0** |

Sayıların T2 ile birebir aynı olması beklenen bir sonuçtur: aynı tohum (2026) aynı kesinti senaryolarını üretir
ve yazma tarafının davranışı değişmemiştir. Bu, değişikliğin yazma tarafını bozmadığının da kanıtıdır.

---

## T5 — Ring buffer ve tampon boyutu yeterliliği

| | |
|---|---|
| **Tarih** | 2026-10-24 |
| **Kod** | `kkfs/include/ringbuf.h`, `kkfs/src/ringbuf.c` — dal `h3-ringbuf`, commit mesajı *"H3: ring buffer (SPSC, kilitsiz) + T5 tampon boyutu simulasyonu"* |
| **Ortam** | T1 ile aynı; `ringbuf.c` ayrıca STM32 derleyicisiyle (arm-none-eabi-gcc 14.3, Cortex-M4, `-O2 -pedantic`) uyarısız derlendi |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-24_ringbuf_ve_T5.txt` |
| **Sonuç** | **199 / 199** kontrol geçti |

### Ring buffer doğruluk testleri
| Senaryo | Sonuç |
|---|---|
| Boş tampon | Alınacak kayıt yok |
| İlk giren ilk çıkar (FIFO) | 10 kayıt, aynı sırayla |
| Dolu tampon (64 yuva) | 65. kayıt reddedildi, `kayip = 1`, eldeki 64 kayıt bozulmadı |
| Sayaçların `uint32_t` sınırını aşması (`0xFFFFFFF0` → `0x54`) | Sıra ve doluluk (`bas − son`) taşmadan sonra da doğru |
| 1.000.000 adımlık rastgele üretici/tüketici sırası | Sıra hiç bozulmadı; `üretilen = alınan + tamponda + kayıp` (hiçbir kayıt hesap dışı kalmadı) |

### Tampon boyutu simülasyonu (en kötü durum)
**Soru:** Tasarımda seçilen 64 yuva, flash'ın en yavaş işlemi sırasında gelen kayıtları karşılamaya yetiyor mu?

**Yöntem:** Zamana dayalı simülasyon, 1 adım = 10 ms.
- **Üretici (kesme):** Her adımda 1 kayıt, yani olay modundaki en yüksek hız olan **100 Hz.**
- **Tüketici (ana döngü):** Boştayken tampondaki kayıtları KKFS'ye yazar. Bir kayıt yeni segment açtırırsa (sektör silme),
  her seferinde W25Q64 veri sayfasındaki **en kötü silme süresi olan 400 ms** (40 adım) boyunca meşgul kalır.
  Gerçekte tipik süre 45 ms'dir; simülasyon bilinçli olarak en kötüyü varsayar.

| Ölçüt | Değer |
|---|---|
| Simüle edilen süre | 2.000 s (200.000 kayıt) |
| Sektör silme (her biri 400 ms) | **1.575** |
| **En yüksek tampon doluluğu** | **40 / 64 yuva** (%62,5) |
| Kaybolan kayıt | **0** |

> **Rapor cümlesi:** Ring buffer kapasitesi, olay modundaki en yüksek örnekleme hızı (100 Hz) ve W25Q64'ün
> en kötü sektör silme süresi (400 ms) varsayılarak 2.000 saniyelik bir simülasyonla sınanmıştır.
> 1.575 silme işlemi boyunca tampon en fazla 40 yuvaya kadar dolmuş ve hiçbir kayıt kaybolmamıştır.
> Seçilen 64 yuvalık kapasite, en kötü durumda dahi %37,5 güvenlik payı bırakmaktadır.

**Bilinen sınır:** Kilitsiz yapının doğruluğu derleyici bariyerine (`atomic_signal_fence`) dayanır. Bu tür sıralama hataları
PC testleriyle pratikte yakalanamaz; doğruluğu tasarım gerekçesine dayanır. Tek çekirdekli Cortex-M4'te yeterlidir;
DMA ya da çok çekirdekli bir sistemde donanım bariyeri (`__DMB`) gerekir.

---

## T2c — Tekrarlanabilirlik: farklı derleyici ve temiz ortam

| | |
|---|---|
| **Tarih** | 2026-11-15 |
| **Ortam** | Bilgisayar formatlandıktan sonra temiz kurulum · **MinGW-W64 GCC 16.2.0 (64-bit, UCRT)** — önceki koşular MinGW GCC 6.3.0 (32-bit) ile yapılmıştı |
| **Kod** | Değişiklik yok (master, commit `c5b3669`) |
| **Sonuç** | **199 / 199** kontrol geçti; 10.000 kesinti testinde K1–K5 = 0; tüm sayılar (1.452.064 kayıt, 11.508 segment, 11.751 yarım kayıt, tampon 40/64) önceki koşularla **birebir aynı** |

**Anlamı:** Sonuçlar belirli bir derleyiciye, sürüme ya da 32/64 bit farkına bağlı değildir; aynı tohumla aynı senaryolar
birebir yeniden üretilmiştir. Kod, tanımsız davranışa (undefined behavior) bağlı gizli bir hata içerseydi farklı
derleyici ve mimaride sonuçların değişmesi beklenirdi.

---

## D8 — microSD kartın SPI ile başlatılması (gerçek donanım)

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | `01_blink`, dal `h6-sd-surucu` — `sd_baslat`, `sd_blok_sayisi`, `sd_blok_oku` |
| **Donanım** | HW-125 microSD modülü (AMS1117 3,3 V regülatör + 74LVC125 seviye dönüştürücü), Syrox 8 GB microSDHC Class 10 · SPI2: PB13 SCK, PB14 MISO (pull-up), PB15 MOSI, PD8 CS · modül 5V hattından beslendi |
| **SPI hızı** | Başlatma 328 kHz (standart: < 400 kHz), sonrasında 10,5 MHz |

| Adım | Komut | Beklenen | Ölçülen |
|---|---|---|---|
| Sıfırlama / SPI moduna geçiş | CMD0 | R1 = 0x01 | **0x01** |
| Sürüm ve gerilim kontrolü | CMD8 (0x1AA) | R1 = 0x01, yankı 01 AA | **0x01, 01 AA** (SD sürüm 2) |
| Başlatmanın tamamlanması | ACMD41 (HCS) | R1 = 0x00 | **0x00, 3 ms** |
| Adresleme türü | CMD58 (OCR) | CCS biti | **OCR = C0FF8000** → SDHC, blok adresli |
| Kapasite | CMD9 (CSD v2) | ≈ 8 GB | **15.728.640 blok = 7.680 MiB** |
| İlk okuma | CMD17, blok 0 | Son iki byte 55 AA (MBR imzası) | **55 AA** ✓ |

**Anlamı:** SD kartla SPI üzerinden doğru konuşulduğu, kartın SDHC olduğu (adaptörün blok adreslemesiyle uyumlu) ve bloğun
bit bit doğru okunduğu kanıtlanmıştır. Modülün kartın ~4,2 V'luk "5V" hattından beslenmesi sorun yaratmamıştır.

---

## D9 — microSD blok yazma doğrulaması ve yazma süresi (gerçek donanım)

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | `01_blink`, dal `h6-sd-surucu` — `sd_blok_yaz` (CMD24), `sd_hazir_bekle` |
| **Donanım** | D8 ile aynı (SPI2 10,5 MHz) |
| **Yöntem** | Kartın sonundan 8. blok (15.728.632; MBR ve dosya bölümünden uzak) 20 kez yazıldı. Her turda farklı desen (`i·7 + tur`), yazmadan hemen sonra geri okunup 512 byte tek tek karşılaştırıldı. Süre DWT döngü sayacıyla ölçüldü (168 döngü = 1 µs); ölçüm komut gönderiminden kartın meşguliyeti bitene kadar olan **tam** süreyi kapsar. |
| **Ham kayıt** | `docs/test_kayitlari/D9_sd_yazma_2026-11-30.txt` |

| Ölçüm | Sonuç |
|---|---|
| Başarılı yazma + doğru geri okuma | **20 / 20**, 0 hata |
| Blok yazma süresi — en az | **857 µs** |
| Blok yazma süresi — ortalama | **861 µs** |
| Blok yazma süresi — en çok | **875 µs** |

**Anlamı:** SD karta yazma doğru çalışmaktadır; yazılan veri bit bit geri okunmuştur. 512 byte'ın SPI'dan aktarımı tek
başına ≈ 390 µs'dir (512 × 8 bit / 10,5 MHz); kalan ≈ 470 µs komut + kartın iç yazma (meşgul) süresidir.
Karşılaştırma: dahili flash'ta bir sektör silme 1.123 ms sürüyordu (D1); SD'de bir blok yazma ≈ 0,86 ms.

**Sınırı (dürüstçe):** 20 yazmanın hepsi **aynı bloğa** yapılmıştır. Kartın iç denetleyicisi aynı bloğa tekrar yazarken
önbellek kullanıyor olabilir; farklı bloklara ardışık yazmada kart arada bir "çöp toplama" yapar ve tek bir yazma
onlarca–yüzlerce ms sürebilir. **En kötü durum süresi** KKFS gerçek kartta çalıştırılırken çok sayıda farklı blok
üzerinde yeniden ölçülecektir (ring buffer yeterliliği bu değere göre değerlendirilecek).

### Ek: KKFS blok arayüzü üzerinden erişim (aynı gün, ikinci çalıştırma)

SD sürücüsü KKFS'nin `kk_blok_t` arayüzüne bağlandı (`sd_arayuz_oku`, `sd_arayuz_yaz`, `sd_kart_hazirla`).
Erişim artık sürücüye doğrudan değil, KKFS'nin kullanacağı fonksiyon işaretçileri üzerinden yapıldı.

| Kontrol | Sonuç |
|---|---|
| Arayüzle yaz → arayüzle oku → karşılaştır (blok 15.728.624) | **Doğru** |
| Kart dışı okuma (blok = blok sayısı) reddedildi mi (`KK_ERR_ARG`) | **Evet** |
| Kart dışı yazma (blok 0xFFFFFFFF) reddedildi mi (`KK_ERR_ARG`) | **Evet** |
| Yazma testinin tekrarı (20 tur) | 20 / 20; en az **861**, ort. **865**, en çok **877 µs** (ilk çalıştırmayla ±%1) |

---

## D10 — KKFS gerçek SD kartta

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | `01_blink`, dal `h6-sd-surucu` — kkfs/src projeye bağlantılı klasör olarak eklendi (PC testleriyle aynı dosyalar) |
| **KKFS alanı** | Blok 15.695.872 – 15.712.255 (kartın sonundan 16 MB geride, 2048 sektör × 4 KB = 8 MB) |
| **Ham kayıt** | `docs/test_kayitlari/D10_kkfs_sd_2026-11-30.txt` |

### 1. çalıştırma (boş kart)
| Ölçüm | Sonuç |
|---|---|
| Mount | Süper blok yok → `KK_ERR_CORRUPT` → **format** → mount başarılı (0 segment) |
| 10 kayıt ekleme (gerçek RTC, ivme, ışık verisi) | **10 / 10** başarılı, sıra no 1..10 |
| En uzun tek ekleme | **19,5 ms** (yeni segment açılışı: 8 blok silme + başlık) |
| Tüm kayıtları geri okuma | **10 kayıt, boşluk 0, DOĞRU** (37 ms) |
| Adaptör istatistiği | 2.073 blok okundu, 28 blok yazıldı |

### 2. çalıştırma (USB çıkarılıp takıldıktan sonra) — bulunan sorun
`CMD0 -> R1=0x34` (beklenen 0x01): kart başlatılamadı. 0x34 geçerli bir R1 değil (aynı anda "geçersiz komut + adres hatası
+ silme sırası hatası"). Olası sebep: USB takılınca kart eski programı **kendi başına** çalıştırıp SD'ye yazdı; ardından
debugger işlemciyi yeniden başlatırken pinler (CS, SCK) bir süre boşta kaldı ve kart yarım bir komutun ortasında kaldı.
Düzeltme: CMD0 10 kez denenir, her başarısız denemeden sonra kart 520 byte'lık saatle "boşaltılır".

### 3. ve 4. çalıştırma (CMD0 düzeltmesinden sonra)
| | 3. çalıştırma (USB takılı kaldı) | 4. çalıştırma (USB çıkarılıp takıldı) |
|---|---|---|
| CMD0 | 0x01, **1. denemede** | 0x01, **2. denemede** (ilk deneme başarısız → boşaltma → kurtarıldı) |
| Format gerekti mi | **Hayır** (mevcut KKFS bulundu) | **Hayır** |
| Mount | 6.700 ms, 1 segment, sonraki sıra no 11 | 6.733 ms, 1 segment, sonraki sıra no 21 |
| Eklenen | 10 kayıt (11..20), en uzun 4,27 ms | 10 kayıt (21..30), en uzun 4,26 ms |
| Geri okunan | **20 kayıt (1..20), boşluk 0, DOĞRU** | **30 kayıt (1..30), boşluk 0, DOĞRU** |

**Anlamı:**
- 1. çalıştırmada yazılan 1..10 numaralı kayıtlar, arada USB çıkarılıp takılmasına (elektrik tamamen kesilmesine) rağmen
  kartta kalmış ve sonraki açılışlarda okunmuştur. KKFS her açılışta kaldığı yeri doğru bulmuştur (11 → 21 → 31).
- 4. çalıştırmada ilk CMD0'ın başarısız, ikincisinin başarılı olması düzeltmenin gerçekten gerekli olduğunu ve
  işe yaradığını gösterir. Açıklama: USB takılınca program debugger'sız kendi başına çalışmaya başladı ve 6,7 s süren
  mount'un (yalnızca okuma) ortasında debugger işlemciyi yeniden başlattı; kart yarım bir blok okumasının ortasında
  kaldı. Boşaltma (520 byte saat) bu okumayı tamamladı. Bu yarıda kesilen açılışta hiç kayıt eklenmediği için
  sıra numaraları 21'den devam etmiştir.

**Bulunan performans sorunu:** Mount 6,7 s, tek kayıt ekleme ≈ 4,3 ms sürüyor. Sebep: `sd_blok_oku` 512 byte'ı
byte byte (512 ayrı HAL çağrısı) okuyor, bir blok okuma ≈ 3,3 ms. Mount 2.047 başlık okuduğu için yavaş.
Düzeltme: blok tek HAL çağrısıyla okunacak (bkz. D11).

---

## D11 — SD blok okumanın hızlandırılması

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Değişiklik** | `sd_blok_oku`: 512 ayrı 1 byte'lık HAL çağrısı yerine tek `HAL_SPI_TransmitReceive` (512 × 0xFF gönder, 512 byte al) |
| **Ham kayıt** | `docs/test_kayitlari/D11_sd_okuma_hizi_2026-11-30.txt` |

| Ölçüm | Önce (D10) | Sonra |
|---|---|---|
| Mount (2.047 başlık okuma) | 6.733 ms | **3.032 ms** |
| Bir blok okuma (mount süresi / 2.047) | ≈ 3,3 ms | **≈ 1,48 ms** |
| En uzun tek kayıt ekleme (10 ekleme içinde) | 4,26 ms | 6,47 ms |
| Tüm kayıtları geri okuma | 30 kayıt, DOĞRU | **40 kayıt (1..40), boşluk 0, DOĞRU** |

**Yorum:** Bir blok okumanın ≈ 1,8 ms'si HAL çağrılarının ek yüküymüş ve giderildi. Kalan ≈ 1,48 ms'nin yalnızca
≈ 0,39 ms'si veri aktarımıdır (512 B / 10,5 MHz); geri kalanı kartın CMD17'den sonra veriyi hazırlama süresidir
(kartın iç gecikmesi, yazılımla kısaltılamaz). Yani mount süresini bundan sonra kısaltmanın yolu **daha az blok okumaktır**
(algoritma ya da alan boyutu), SPI'ı hızlandırmak değil.
En uzun eklemenin 4,3 → 6,5 ms çıkması okuma değişikliğiyle ilgili değildir (okuma kısaldı); 10 örneğin en büyüğüdür ve
kartın iç yazma gecikmesindeki değişkenliği gösterir. Yazma süresi dağılımı ayrıca ölçülecektir.

---

## T11 — SD kart adaptörü ve SD kartın kesinti davranışı

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | `kkfs/src/kk_sdflash.c`, `kkfs/test_pc/sd_sim.c` — dal `h6-sd-adaptor` |
| **Ortam** | MinGW-W64 GCC 16.2.0 |
| **Ham çıktı** | `docs/test_kayitlari/2026-11-30_sd_adaptor_T11.txt` |
| **Sonuç** | **239 / 239** kontrol geçti; T2 sayıları değişmedi (1.452.064 kayıt, 0 ihlal) |

### Arka plan
SPI flash modülü temin edilemediği için kayıt ortamı microSD kart oldu. KKFS'nin kodu değiştirilmedi: SD kart, flash kurallarını
yazılımla taklit eden bir **adaptör** üzerinden kullanılır (oku: blok oku; yaz: blok oku → AND → blok yaz; sil: 8 bloğa 0xFF).

### Adaptör testleri
Flash kuralları (AND ile yazma, sektör silme, sayfa sınırı), adres eşlemesi (`bas_blok`), bloklar arası okuma, içeriği değiştirmeyen
yazmanın karta gönderilmemesi ve uçtan uca kullanım (rastgele çöp dolu karta format → 1.000 kayıt → yeniden açılış → 1.000'inin de okunması)
doğrulandı. **Maliyet:** 1.000 kayıt için 1.100 blok yazması — 32 B'lık kayıt için 512 B'lık blok yazıldığından ≈ 16× yazma büyütmesi.

### Kesinti testi: üç yırtılma modeli
SD standardı, yazılırken elektriği kesilen bir bloğun ne olacağını **garanti etmez**. Bu yüzden simülatörde üç model denendi
(her biri 10.000 rastgele kesinti, tohum 2026, kesinti birimi = blok yazma):

| Model | Kesinti anında blok | Onaylanan kayıt | K1 | K2 | K3 | K4 | K5 |
|---|---|---|---|---|---|---|---|
| Atomik | Ya tamamen eski ya tamamen yeni | 1.850.066 | 0 | 0 | 0 | 0 | 0 |
| Önek | Baştan bir kısmı yeni, kalanı eski | 1.850.407 | 0 | 0 | 0 | 0 | 0 |
| Çöp (en kötü) | Bütün blok anlamsız veri | 1.836.781 | 0 | **8.762** | **0** | 0 | 0 |

**Yorum:**
- **Önek modelinde bile kayıp yok:** Adaptör bir bloğu yeniden yazarken eski kayıtları **aynı byte'larla** yazar; blok yarım kalsa da bu byte'lar değişmez.
- **Çöp modelinde:** Yarım kalan bloktaki önceden onaylanmış kayıtlar kaybolur (çoğunlukla en fazla 15 kayıt ≈ 10 Hz'de 1,5 s;
  **düzeltme, 2026-12-28:** nadiren **126 kayda** kadar, bkz. T17). Ancak **K3 = 0:**
  hiçbir bozuk kayıt geçerli kabul edilmemiştir (CRC), **K1 = 0:** sistem her seferinde açılmıştır. En kötü durumda bile sonuç
  **"yanlış veri" değil, "eksik veri"dir.**
- **Önlem (çok katmanlı koruma):** Çöp modelindeki kayıp, ancak elektrik bir SD yazmasının **ortasında** kesilirse oluşur. Güç kesintisi
  algılama (T10) ve kondansatör ile, elektrik gittiği anda yeni yazma başlatılmayacak ve devam eden yazma kondansatör enerjisiyle
  tamamlanacaktır. Bu önlemin gerçek kartta etkinliği T6'da ölçülecektir.

---

## T10 — Güç kesintisi algılama

| | |
|---|---|
| **Tarih** | 2026-10-24 |
| **Kod** | `01_blink`, dal `h5-guc` — `HAL_ADC_LevelOutOfWindowCallback`, `guc_izle_1ms` |
| **Devre** | `kart 5V pini — 10 kΩ — [PC1 = ADC2_IN11] — 10 kΩ — GND` (bölücü 1/2) |
| **Ham çıktı** | `docs/test_kayitlari/2026-10-24_guc_algilama_T10.txt` |

### Yöntem
- **ADC2** kesintisiz ölçüm yapar; **analog watchdog** değer alt eşiğin altına düştüğü anda kesme üretir (donanım karşılaştırması).
- Watchdog yalnızca **şüphe** bildirir. Kararı **TIM6'nın 1 ms kesmesi** verir: değer **3 ms boyunca** hep eşiğin altında kalırsa
  gerçek kesinti; daha önce normale dönerse **geçici düşüş** olarak sayılır ve watchdog yeniden kurulur
  (butondaki titreşim filtresiyle aynı fikir).
- **Histerezis:** alarm 3,6 V'ta (ADC 2457), yeniden kurma ancak 100 ms boyunca 3,7 V (ADC 2526) üstünde kalınca.
- Eşik tek bir yerde tanımlı: açılışta CubeMX'in değeri `ADC2->LTR = ESIK_DUSUK;` ile donanım register'ına yazılarak ezilir.

### Geliştirme sürecinde bulunan ve giderilen sorunlar
| Sorun | Sebep | Çözüm |
|---|---|---|
| Açılışta yanlış alarm | İlk eşik (4,4 V), gerçek hat geriliminin (≈4,15–4,3 V, D6) üstündeydi | Eşik düşürüldü |
| Alarm "fırtınası" (yarım saniyede onlarca alarm) | Watchdog tek bir ADC örneğindeki µs'lik düşüşte tetikleniyordu; ayrıca alarmda çalan buzzer'ın akım darbeleri yeni düşüşler üretip kendini besleyen bir döngü oluşturuyordu | 3 ms doğrulama filtresi; alarmda buzzer kaldırıldı |
| Kablolara dokununca saniyelerce düşük okuma | Ölçüm yolundaki breadboard temas direnci (5V, 4 temas noktasından geçiyordu) | 5V doğrudan kart pininden alındı; geliştirme eşikleri 3,6 / 3,7 V'a çekildi |

### Sonuç
| Aşama | Sonuç |
|---|---|
| ~25 s hiçbir şeye dokunmadan | Hat 4,29–4,31 V'ta sabit, **0 alarm, 0 geçici düşüş** |
| Breadboard kablolarına elle dokunma | Alarm yok |
| Kasıtlı kesinti 1 ve 2 (kablo kart pininden çekildi) | **2 / 2 algılandı**; her ikisinde de geri takınca "güç geri geldi" doğru bildirildi |
| Filtrelenen geçici düşüş (tüm test) | 23 |
| Ek olaylar | 2 olay breadboard temasına bağlandı (kablo geri takılırken / el kabloların yakınındayken) |

**Not:** Bu aşamada multimetreyle yapılan noktasal ölçümler (kart 5V pini ≈4,39 V, breadboard ≈4,30 V, bölücü orta noktası ≈2,12 V)
problar elle tutulduğu için **yaklaşık** değerlerdir ve kesin veri olarak kullanılmamıştır. Yalnızca "kartın kendi 5V'u sağlam,
kayıp ölçüm yolunda" sonucunu nitel olarak desteklerler.

**Geçerlilik sınırı:** Breadboard düzeneğinde kablolar elle oynatıldığında bağlantı kısa süre gerçekten kopabildiği için
yazılımın ayırt edemeyeceği olaylar oluşabilmektedir. Final düzenekte (dış 5V + 1N5819 ile hat ≈4,7 V, sağlam bağlantılar)
eşikler 4,4 / 4,5 V'a yükseltilecek ve test tekrarlanacaktır.

---

## T12 — Hızlı mount: ikili arama (O(N) → O(log N))

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | dal `h7-hizli-mount` — `kkfs.c`: `tara_ikili`, `tara_dogrusal`, `mount_ortak`; yeni `kkfs_mount_dogrusal` (referans) |
| **Ortam** | GCC 16.2 (WinLibs), `kkfs/test.bat` |
| **Ham kayıt** | `docs/test_kayitlari/T12_hizli_mount_2026-11-30.txt` |

### Neden
D11'de gerçek kartta mount 3,0 s ölçüldü: KKFS açılışta 2.047 segment başlığının hepsini okuyordu ve kartın her blok
okuması ≈ 1,5 ms sürüyordu (≈ 1,1 ms'si kartın iç gecikmesi, yazılımla kısaltılamaz). Tek çözüm daha az okumaktı.

### Yöntem
Sıra numarası *q* olan segment her zaman sektör ((*q*−1) mod *M*) + 1'de durur (*M* = segment sektörü sayısı; yarım
kalan segment açılışı aynı sektöre aynı sırayla tekrarlandığı için kesintiler bu kuralı bozmaz). Bu yüzden sektör 1 ile
aynı turdaki sektörler kesintisiz bir ön blok oluşturur ve bloğun sonu (en yeni segment) **ikili aramayla** bulunur.
En eski segment, en yeninin sağındaki bir ya da iki sektördür. Beklenmeyen bir durumda (sektör 1 geçersiz, sağda
"yeni turdan" bir başlık vb.) **eski tam taramaya dönülür**: hız kaybolur, doğruluk kaybolmaz.

### Sonuçlar
| Test | Sonuç |
|---|---|
| 2.047 segment, 11 doluluk seviyesi (1, 2, 3, 1000, 2046, 2047, 2048, 2049, 3000, 4094, 4095 segment) | Hepsinde ikili arama yetti; en çok **14 başlık** okundu (tam tarama: 2.047); sonuç tam taramayla **aynı** |
| 39 sektörlük log, her segment başlığı **tek tek** bozuldu — başa sarmamış log | **39 / 39** sonuç aynı (2 durumda tam taramaya dönüldü) |
| Aynısı — başa sarmış log (103 segment) | **39 / 39** sonuç aynı (2 durumda tam taramaya dönüldü) |
| **K6** (yeni kural): her açılışta hızlı mount ile tam taramalı mount birebir aynı durumu bulmalı | 4 testte de **K6 = 0** (aşağıda) |

| 10.000 kesinti testi (tekrar, T2d) | K1–K5 | K6 | İkili arama yetti | Başlık okuma (ort. / en çok) |
|---|---|---|---|---|
| Flash (T2 ile aynı tohum) | 0 | **0** | 9.865 / 10.000 | 4,5 / 6 |
| SD atomik | 0 | **0** | 9.889 / 10.000 | 4,5 / 6 |
| SD önek | 0 | **0** | 9.880 / 10.000 | 4,5 / 6 |
| SD çöp (ölçüm) | K2 = 8.762, diğerleri 0 | **0** | 9.650 / 10.000 | 4,6 / 6 |

Onaylanan kayıt sayıları (1.452.064; 1.850.066; 1.850.407; 1.836.781) ve çöp modelindeki K2 = 8.762 değişiklikten
**önceki çalıştırmayla birebir aynıdır**. KKFS'nin yazma davranışı değişmemiş, yalnızca açılışta kaldığı yeri bulma
yolu değişmiştir. (Bu testlerde log 5 segmentlik olduğundan sık sık başa sarar; tam taramaya dönüş oranı, sektör 1'in
yeniden açıldığı anlarda kesilme olasılığı yüksek olduğu için ≈ %1–3'tür. 2.047 segmentte bu oran çok daha düşüktür.)

### Testin testi (mutasyon)
| Bilerek eklenen hata | Sonuç |
|---|---|
| İkili aramada "aynı tur" kontrolü kaldırıldı | Yakalandı (ikili arama yetmedi / okuma sınırı aşıldı); güvenlik ağı tam taramaya döndüğü için **sonuç yine doğru** kaldı |
| Tutarlılık denetimi (güvenlik ağı) kapatıldı | **Yakalandı**: bozuk başlık testinde 38 / 39 (iki senaryoda da) |

Mutasyon çalışması sırasında testin kendisinde iki zayıflık bulunup giderildi: başa sarmış senaryoda en yeni segment
sektör 3'e düştüğü için ikili arama bozuk sektörlerin üzerinden hiç geçmiyordu (en yeni sektör 25'e taşındı), ve
sonuç mesajındaki "39/39" sabit yazılmıştı (gerçek sayı yazdırılıyor).

**Sınırı:** Ardışık **iki** başlığın birden bozulduğu ve bunlardan birinin ikili aramanın baktığı noktaya denk geldiği
durumda tutarlılık denetimi bunu fark etmeyebilir. SD kartta eski segmentlere hiç yazılmadığı (yalnızca aktif segmente ve
açılan segmente yazıldığı) ve kartın kendi hata düzeltmesi olduğu için bu durum beklenmez; tam güvence gereken bir
uygulamada `kkfs_mount_dogrusal` kullanılabilir.

---

## D12 — Hızlı mount gerçek SD kartta

| | |
|---|---|
| **Tarih** | 2026-11-30 |
| **Kod** | dal `h7-hizli-mount` (T12'deki `kkfs.c`); `main.c` aynı açılışta önce `kkfs_mount`, sonra `kkfs_mount_dogrusal` çağırıp sonuçları karşılaştırır |
| **Ham kayıt** | `docs/test_kayitlari/D12_hizli_mount_kart_2026-11-30.txt` |

| Ölçüm | Tam tarama (eski) | İkili arama (yeni) |
|---|---|---|
| Mount süresi | 3.050 ms | **81 ms** (≈ 38 kat hızlı) |
| Okunan segment başlığı | 2.047 | **13** |
| Bulunan durum (aktif sektör, yazma konumu, sıra no, en eski, segment sayısı) | — | **Aynı** |

| Aynı açılışta devam | Sonuç |
|---|---|
| Eklenen | 10 kayıt (41..50), en uzun ekleme 2,47 ms |
| Tüm kayıtları geri okuma | **50 kayıt (1..50), boşluk 0, DOĞRU** (77 ms) |

**Yorum:** 81 ms'nin ≈ 20 ms'si başlık aramasıdır (13 × ≈ 1,5 ms). Kalanı, aktif segmentteki kayıt yuvalarının tek tek
okunmasıdır (40 kayıt + 1 boş yuva = 41 okuma). Adaptör 32 byte'lık her kayıt için 512 byte'lık bloğun tamamını karttan
yeniden okuduğundan, segment dolarken bu kısım ≈ 190 ms'ye kadar çıkabilir. Sonraki adım: adaptöre blok önbelleği.

---

## T13 — SD adaptörüne tek bloklu önbellek

| | |
|---|---|
| **Tarih** | 2026-12-01 |
| **Kod** | dal `h7-hizli-mount` — `kk_sdflash.c` (`blok_getir`, `onbellek_blok`, `kk_sdflash_onbellek_bosalt`) |
| **Ham kayıt** | `docs/test_kayitlari/T13_sd_onbellek_2026-12-01.txt` |

**Neden:** D12'de mount'un 81 ms'sinin ≈ 60 ms'si aktif segmentteki 32 byte'lık kayıtların tek tek okunmasıydı; adaptör
her biri için 512 byte'lık bloğun tamamını karttan yeniden okuyordu (bir blokta 16 kayıt var).

**Yöntem:** Adaptörün zaten var olan 512 byte'lık tamponu, hangi bloğun kopyası olduğunu tutan `onbellek_blok` ile
önbelleğe çevrildi. **Kural:** tampon yalnızca kartla birebir aynı olduğu kesin anlarda geçerlidir. Okuma/silme başlamadan,
yazmada ise tampon değiştirildiği an geçersiz yapılır; işlem başarıyla bitince yeniden geçerli olur. Kesinti ya da
hata durumunda önbellek geçersiz kalır ve sonraki okuma karttan yapılır.

| Test | Sonuç |
|---|---|
| 1.000 kayıt yaz + yeniden mount + hepsini oku (SD adaptör testi) | Karttan okunan blok **2.281 → 189** (2.092 istek önbellekten) |
| Önbellek testi: aynı bloktan iki okuma | Karta **1** kez gidildi |
| Önbellek testi: silme + yazma sonrası | Adaptörün verdiği içerik kartla **aynı** |
| Önbellek testi: yazma sırasında kesinti (çöp modeli) | Kesikken okuma `KK_ERR_POWER`; elektrik gelince **kartın gerçek (bozuk) içeriği** okundu, yazılamamış veri değil |
| Önbellek testi: silme 3. blokta kesildi | 8 bloğun hepsi kartla **aynı** okundu |
| Önbellek testi: kart adaptör dışından değiştirildi | Önbellek eski içeriği verdi (beklenen); `kk_sdflash_onbellek_bosalt` sonrası yeni içerik |
| 10.000 kesinti testleri (flash + SD atomik/önek/çöp) | Onaylanan kayıt sayıları ve tüm ihlal sayıları önbellekten **önceki çalıştırmayla birebir aynı** (K1–K6 = 0; çöpte K2 = 8.762) |
| Toplam | **275 / 275** |

**Testin testi (mutasyon) ve dürüst bir bulgu:** Kuralın en kritik satırı (yazmadan önce önbelleği geçersiz yapmak)
bilerek silindi. Önbellek testi bunu **yakaladı** (3 kontrol kaldı: kesintiden sonra yazılamamış veri gerçekmiş gibi
okundu). 10.000 kesinti testleri ise **yakalamadı**: kesintiden sonra KKFS her zaman önce süper bloğu (blok 0) okuduğu
için bayat kopya hemen önbellekten atılıyor. Yani bu hata bugünkü KKFS'de zarar vermezdi, ama bu durum bir rastlantıdır;
bu kuralı koruyan, önbellek birim testidir. Gerçek cihazda ise kesintide RAM zaten silindiği için önbellek açılışta
boştur (`kk_sdflash_baslat`).

---

## D13 — Önbellekli adaptör gerçek SD kartta

| | |
|---|---|
| **Tarih** | 2026-12-01 (kartın RTC'si 2026-11-30 23:46 gösteriyordu) |
| **Kod** | dal `h7-hizli-mount` (T13'teki `kk_sdflash.c`), `main.c` D12 ile aynı + önbellek istatistiği |
| **Ham kayıt** | `docs/test_kayitlari/D13_onbellek_kart_2026-12-01.txt` |

| Ölçüm | D11 (başlangıç) | D12 (ikili arama) | **D13 (+ önbellek)** |
|---|---|---|---|
| Mount | 3.032 ms | 81 ms | **27 ms** |
| Tüm kayıtları baştan sona okuma | 62 ms (40 kayıt) | 77 ms (50 kayıt) | **10 ms (70 kayıt)** |
| En uzun tek kayıt ekleme | 6,47 ms | 2,47 ms | 2,45 ms |
| Tam taramayla karşılaştırma | — | AYNI | **AYNI** (2.994 ms, 2.047 başlık) |
| Geri okuma | 40 / 40 | 50 / 50 | **70 / 70, boşluk 0, DOĞRU** |

Adaptör: 2.075 blok karttan okundu (≈ 2.048'i karşılaştırma için yapılan tam taramadan), **190 istek önbellekten** karşılandı.

**Yorum:** Mount, başlangıçtaki 3,0 s'ye göre **≈ 112 kat** hızlanmıştır (27 ms ≈ 1 süper blok + 13 başlık + aktif
segmentin 4 bloğu). "En uzun ekleme" düşmedi, çünkü bu sayı 10 eklemenin **en kötüsüdür**: 64 numaralı kayıt yeni bir
bloğa (aktif segmentin 5. bloğu) düşer; o blok önbellekte olmadığından önce karttan okunur (≈ 1,5 ms), sonra yazılır
(≈ 0,9 ms) → ≈ 2,4 ms. Aynı bloğa düşen diğer eklemelerde okuma önbellekten gelir. Ortalama ekleme süresi bu çalıştırmada
ölçülmedi; ana uygulamada ekleme süresi dağılımı ölçülecektir.

---

## D14 — A1: 10 Hz sürekli kayıt (ana uygulamanın ilk hali)

| | |
|---|---|
| **Tarih** | 2026-12-01 |
| **Kod** | dal `h8-ana-uygulama` — `uygulama/uygulama.c` (yeni), `sensorler.c`, `guc.c`, `arayuz.c`, `sd_kart.c` (main.c'den taşındı); `main.c` yalnızca CubeMX başlatması + `uygulama_baslat()` / `uygulama_dongu()` |
| **Mimari** | TIM6 kesmesi (1 ms) her 100 ms'de sensörlerden kayıt oluşturup ring buffer'a koyar (SD'ye dokunmaz); ana döngü tampondaki kayıtları `kkfs_ekle` ile SD'ye yazar, saniyede bir LCD + konsol |
| **Ham kayıt** | `docs/test_kayitlari/D14_a1_surekli_kayit_2026-12-01.txt` |

### Açılış (önceki çalıştırma debugger kapatılarak aniden durdurulmuştu)
Önceki çalıştırma ~7 dakika sürmüş, LCD'de en son "Kayit: 4190" görülmüş ve debugger kapatılarak durdurulmuştu.
Yeni açılışta: mount **22 ms** (ikili arama, 34 segment), **sonraki sıra no 4199** (ekranda görülen 4190'dan sonra kapanışa
kadar yazılanlarla tutarlı), atlanan yuva 0 → KKFS ani durdurmadan sonra kaldığı yeri doğru buldu.

### 95 saniyelik ölçüm
| Ölçüm | Sonuç | Yorum |
|---|---|---|
| Yazılan kayıt | 950 (sıra 4199 → 5148), hata 0 | 10 Hz, saniyede tam 10 kayıt (G1) |
| Ring buffer en yüksek doluluk | **1 / 64** | Ana döngü her kaydı bir sonraki gelmeden yazıyor |
| Kayıp kayıt | **0** | |
| İki 1 ms tiki arasındaki en uzun süre | **1.001 µs** | **Hiç tik kaçmadı/gecikmedi:** SD yazarken de örnekleme sürdü (G6) |
| Ekleme süresi en az / ortalama / en çok | 797 / 1.160 / **12.909 µs** | En kötü ekleme bile örnekleme periyodunun (100 ms) ~1/8'i |

**Ekleme süresi dağılımı (899 ekleme, 90. saniyede):**

| < 1 ms | 1–2 ms | 2–5 ms | 5–20 ms | ≥ 20 ms |
|---|---|---|---|---|
| 567 (%63) | 265 (%29) | 59 (%7) | 8 (%1) | **0** |

- **2–5 ms (59):** kayıt yeni bir 512 B bloğa geçtiğinde blok önce karttan okunur (bir blokta 16 kayıt → 899 / 16 ≈ 56
  beklenir; ölçülen 59). D13'teki açıklamayı doğrular.
- **5–20 ms (8):** yeni segment açılışı (8 blok silme + başlık); bir segmentte 127 kayıt → 899 / 127 ≈ 7 beklenir; ölçülen 8.
- **1–2 ms (265):** kartın kendi yazma süresindeki değişkenlik. Bu sınıf **dönemler halinde** görüldü (20–40. s ve
  80–90. s arasında arttı, arada hiç artmadı); kartın iç denetleyicisinin davranışı olduğu düşünülmektedir, kesin sebebi
  ölçülmedi.

**Sonuç:** 10 Hz'de sistemin çok büyük payı var: en kötü ekleme 12,9 ms, tampon hiç 1'in üstüne çıkmadı. Olay modunda
(100 Hz, kayıt başına 10 ms) segment açılışı sırasında 1–2 kaydın tamponda beklemesi beklenir; 64'lük tampon fazlasıyla
yeterlidir (T5'te 400 ms'lik en kötü silme varsayımıyla bile en çok 40 / 64 bulunmuştu).

---

## D15 — A2: güç kesintisi yönetimi

| | |
|---|---|
| **Tarih** | 2026-12-01 |
| **Kod** | dal `h8-ana-uygulama` — `uygulama.c`: `kesinti_isle`, `guc_geri_geldi`, `sistem_kaydi_yaz`; `arayuz.c`: `lcd_arka_isik` |
| **Yöntem** | T10'daki gibi: gerilim bölücünün üst ucu kartın 5V pininden çekildi (kart USB'den çalışmaya devam eder, ADC "elektrik gitti" görür); ~5–8 s sonra geri takıldı. 3 kez. |
| **Ham kayıt** | `docs/test_kayitlari/D15_a2_guc_kesintisi_2026-12-01.txt` |

**Davranış:** Watchdog alarmı 3 ms doğrulanınca kesme örneklemeyi durdurur; ana döngü (her turun başında) tamponda
bekleyenleri SD'ye yazar, `KK_TIP_SISTEM` / kod 2 "güç kaybı" kaydı ekler, SD'ye dokunmayı bırakır, LCD arka ışığını
kapatır. Elektrik geri gelirse (kart kapanmadan) kod 3 "güç geldi" kaydı yazılır ve örnekleme sürer. Watchdog'un
şüphelendiği sırada alınan örnekler `KK_BAYRAK_KESINTIDE` ile işaretlenir.

| Kesinti | t (ms) | Kesintiden önce son örnek | Güç kaybı kaydı | Doğrulamadan sonra işlem süresi | Geri gelince |
|---|---|---|---|---|---|
| 1 | 13.155 | 6769 | **6770 yazıldı** | **954 µs** | 6771 "güç geldi", örnekler 6772'den devam |
| 2 | 29.566 | 6856 | **6857 yazıldı** | **929 µs** | 6858 "güç geldi", 6859'dan devam |
| 3 | 45.048 | 6944 | **6945 yazıldı** | **887 µs** | 6946 "güç geldi", 6947'den devam |

- Üç kesintide de kesik kaldığı sürece **hiç kayıt yazılmadı** (kayıt sayısı sabit kaldı), ADC 0–82 mV gösterdi.
- Sıra numaraları **boşluksuz**: kesintiler ve geri dönüşler kayıt akışının içinde sistem kayıtları olarak yer aldı
  (örn. 2. kesinti: 6852–6856 örnek, 6857 güç kaybı, 6858 güç geldi, 6859… örnek).
- Kesintiler sırasında ve sonrasında **kayıp 0**, tampon en çok 1 / 64, tik en uzun 1.000–1.001 µs.

**Yorum ve sınır:** Ölçülen 0,9 ms, tamponun boş olduğu durumdur (10 Hz'de kayıtlar zaten anında yazılıyor): tek iş
güç kaybı kaydını yazmaktır (≈ 1 kayıt ekleme). Gerçek kesintide toplam süreye şunlar da eklenir: 3 ms doğrulama
filtresi + ana döngünün o anda yapmakta olduğu iş (en kötü: bir segment açılışı ≈ 13 ms, ya da saniyelik LCD/I2C
güncellemesi) + bekleyen kayıtlar + güç kaybı kaydının yeni segment açtırması (≈ 13 ms). Kaba üst sınır ≈ **30–40 ms**;
kondansatörün bu süreyi sağlayıp sağlamadığı **D4**'te gerçek kesintiyle ölçülecektir. Bu testte kart USB'den
beslenmeye devam ettiği için enerji yeterliliği **sınanmamıştır**; sınanan, algılama ve yazılımın davranışıdır.

---

## D16 — A4: butonla veri dökümü (ilk deneme) ve SWV hattı bulgusu

| | |
|---|---|
| **Tarih** | 2026-12-01 |
| **Kod** | dal `h8-ana-uygulama` — `uygulama.c`: `buton_tik_1ms`, `dokum_baslat`, `dokum_adim` (her döngüde 10 satır) |
| **Yöntem** | ~40 s kayıt → kasıtlı kesinti (bölücü kablosu 5 s çekildi) → ~20 s kayıt → mavi butona basıldı (son 60 s dökülür) |
| **Araç** | `araclar/dokum_coz.py` (D satırlarını ayıklar, doğrular, CSV + grafik üretir) |
| **Ham kayıt** | `docs/test_kayitlari/D16_dokum_ham.txt` (+ `.csv`, `.png`) |

**Kart tarafı (doğru):**
| Ölçüm | Sonuç |
|---|---|
| Dökülen aralık | sıra 7368 … 7917 = **550 kayıt**; kart "550 kayıt" bildirdi (tam ve sıralı okudu) |
| Aralığın başını bulma (G8, zaman sorgusu) | **6 başlık** okundu (ikili arama), döküm 443 ms |
| Döküm sırasında kayıt | kayıp 0, tampon en çok 1 / 64, tik en uzun 1.002 µs (döküm kaydı aksatmadı) |
| Sistem kayıtları | 7599: **güç kaybı** (kod 2, `KESINTIDE` bayrağı), 00:50:11 · 7600: **güç geldi** (kod 3), 00:50:16 → aradaki 5 s'lik boşluk kesintiyle birebir |
| İvme | durgunken X ≈ 56, Y ≈ 62, Z ≈ −1047 mg (≈ 1 g aşağı); son ~3 s'de kart elle oynatılınca değişim görüldü |
| Sıcaklık | 26,00–26,25 °C (DS3231 çözünürlüğü 0,25 °C) |
| Işık | 316–664 (ADC), ortamdaki değişimlerle tutarlı |
| Mesafe | 465 örneğin 8'inde geçerli (diğerlerinde menzil dışı → `MESAFE_GECERSIZ` bayrağı doğru konmuş) |

**Bulgu — SWV hattı (bilgisayar tarafı) veri kaybetti:** 550 satırdan 467'si sağlam geldi; **13 yerde** satırlar
birbirine karışmış ya da kısalmış, toplam **83 kayıt** konsola ulaşmadı. Kartın saydığı 550 ve sıra aralığı tam
olduğu için veri **kartta sağlamdır**; kayıp, 550 satırın 443 ms'de (≈ 135 KB/s) basılmasıyla ST-LINK/SWV hattının
taşmasından kaynaklanır.
**Önlem:** (1) Döküm yavaşlatıldı: 5 ms'de bir satır (≈ 200 satır/s, ≈ 13 KB/s). (2) Her satıra kaydın kendi CRC32'si
eklendi; `dokum_coz.py` 32 byte'lık kaydı yeniden kurup CRC'yi hesaplar, tutmayan satırı **bozuk** sayar (C kodundaki
CRC ile birebir aynı sonuç verdiği ve tek bir rakam değişikliğini yakaladığı denendi). Doğrulama D16b'de.

---

## D16b — Veri dökümü: yavaşlatılmış ve CRC32 doğrulamalı

| | |
|---|---|
| **Tarih** | 2026-12-01 |
| **Kod** | D16 + `DOKUM_ARALIK_MS = 5` (5 ms'de bir satır), satır sonunda kaydın CRC32'si |
| **Yöntem** | D16 ile aynı: ~40 s kayıt → kasıtlı kesinti (≈ 6 s) → ~20 s → buton |
| **Ham kayıt** | `docs/test_kayitlari/D16b_dokum_ham.txt` (+ `.csv`, `.png`) |

| Ölçüm | D16 (hızlı, CRC'siz) | **D16b** |
|---|---|---|
| Dökülen kayıt (kartın sayımı) | 550 | 551 (sıra 8468 … 9018) |
| Bilgisayara sağlam ulaşan | 467 (13 bozuk satır, 83 eksik) | **551 — 0 bozuk, 0 eksik** |
| Doğrulama | yalnızca biçim | **CRC32: her satır kaydın kendi mührüyle doğrulandı** |
| Döküm süresi | 443 ms | 2.824 ms |
| Aralık başını bulma (G8) | 6 başlık | 7 başlık |
| Döküm sırasında kayıt | kayıp 0, tik en uzun 1.002 µs | kayıp 0, tik en uzun **1.000 µs** |

İçerik: 8781 **güç kaybı** (`KESINTIDE`) 00:59:03 → 8782 **güç geldi** 00:59:09 (konsoldaki "GUC KESINTISI … sira 8781"
satırıyla aynı); bu çalıştırmada sensörün önünde bir cisim olduğu için mesafe 549 örneğin **532'sinde** geçerli.

**Sonuç:** Butonla döküm + bilgisayar aracı, kartın kaydettiği verinin **eksiksiz ve doğrulanmış** biçimde dışarı alınmasını
sağlar. Raporun grafikleri bu yolla üretilecektir (`araclar/dokum_coz.py`).

---

## T14 — Olay algılama ve ön-tetik tamponu (PC)

| | |
|---|---|
| **Tarih** | 2026-12-21 |
| **Kod** | dal `h8-ana-uygulama` — `kkfs/src/olay.c`, `kkfs/include/olay.h`; test: `test_olay` |
| **Ham kayıt** | `docs/test_kayitlari/T14_olay_2026-12-21.txt` |

**Olay tanımı:** bir eksende ivme, son ~80 ms'nin yürüyen ortalamasından **500 mg**'dan fazla saparsa. Eşik ölçümden
seçildi: D16b'de kart durgunken art arda iki 10 Hz örnek arasındaki fark ortanca 2 mg, en çok 13 mg; kart elle
eğilirken 100 ms'de en çok 286 mg. Yavaş eğmede ortalama ivmeyi takip ettiği için fark eşiğin altında kalır.

| Senaryo | Sonuç |
|---|---|
| Durgun + ±100 mg gürültü, 100 s | 0 tetik |
| 1 s içinde 1 g eğme | 0 tetik |
| 600 mg'lik tek örneklik darbe, 3 eksen × 2 yön | Her birinde 1 tetik; pencere tam 400 örnek, tetik doğru yerde |
| 480 mg / 520 mg | tetiklemez / tetikler |
| 10 s sürekli sarsıntı | 5 olay, 1.200 örnek, tekrar ve boşluk yok |
| Ana döngü 2 s takılırsa / 4 s takılırsa | 0 kayıp / kayıp **sayılır**, bozuk örnek verilmez |
| Güç kesintisinde iptal | Kalan örnek sayısı doğru, sonra yeni olay başlayabiliyor |

**Mutasyon:** 7 bilinçli hatanın (eksi yön, çift yazma koruması, ezilme denetimi, ısınma, pencere boyu, ortalama
güncelleme, olay sürerken yeni tetik) **7'si de** yakalandı. 10.000 kesinti testlerinin sayıları T13 ile birebir aynıdır.

**Sınırlar:** İvmeölçer ±2 g'ye ayarlıdır, daha sert darbelerin tepesi kırpılır. 100 Hz örnekleme, 10 ms'den kısa
darbelerin tepesini kaçırabilir. Eşik masa üstü ölçümlerine göre seçilmiştir; başka bir ortamda yeniden ayarlanmalıdır.

---

## D17 — A3: olay kaydı gerçek kartta ve bulunan zayıflık

| | |
|---|---|
| **Tarih** | 2026-12-21 |
| **Kod** | dal `h8-ana-uygulama`, uygulama v0.5 |
| **Yöntem** | Kart açıldı, bir süre dokunulmadı, sonra kartın yanına vuruldu; ~12 s sonra ikinci kez vuruldu |
| **Ham kayıt** | `docs/test_kayitlari/D17_olay_2026-12-21.txt` (konsol çıktısından kısaltılmış) |

| Ölçüm | Sonuç |
|---|---|
| İlk vuruştan önceki ~16 s | Yanlış tetik yok |
| Olay #1 | Algılandı; **400 örnek yazıldı**, 1.991 ms sürdü, ezilen 0 |
| Olay yazılırken 10 Hz akış | kayıp 0, ring buffer en çok 1 / 64, tik en uzun 1.000 µs |
| Olay #2 | 22 kayıt sonra **SD yazma hatası (rc = −2)**, hemen ardından 5V kesintisi doğrulandı; ikisi de vuruşla aynı anda |

**Bulgu:** Vuruş SD kartın bağlantısını ya da beslemesini bir an kopardı. Kart düzeldiği halde (5V hattı 3,85 V'un üstüne
döndü) v0.5 kaydı **bir daha başlatmadı**; 44 saniye boyunca hiçbir şey yazılmadı ve buton dökümü sessizce reddedildi.
Bir kara kutu için bu, tam ihtiyaç anında susmak demektir. İki vuruş arasında 5V okuması 4,33–4,36 V iken ikinci vuruştan
sonra 3,84–4,44 V arasında dalgalandı; bu, breadboard'da temas değiştiğini düşündürür (kesin yeri ölçülmedi).

**Düzeltme (v0.6):** (1) Hatada örnekleme durmaz, kayıtlar RAM'de bekler; kart saniyede bir yeniden başlatılıp KKFS bağlanır
ve yarım kalan kayıttan devam edilir (T15). (2) Karttan okunan her blok SD'nin **CRC16**'sı ile denetlenir. (3) KKFS
bulunamazsa kart artık **kendiliğinden formatlanmaz** (gevşek kablo dolu kartı boş gösterebilirdi); mavi buton gerekir.
(4) Kısa kesintide süren olay iptal edilmez, elektrik dönünce RAM'den yazılır.

---

## T15 — SD hatasından kurtarma (PC)

| | |
|---|---|
| **Tarih** | 2026-12-21 |
| **Kod** | test: `test_sd_kurtarma`; karar kuralı `uygulama.c` `sd_kurtar` ile aynı |
| **Ham kayıt** | `docs/test_kayitlari/T15_sd_kurtarma_2026-12-21.txt` |

Kart yazma sırasında düşer; adaptör ve KKFS sıfırdan bağlanır. Hata anındaki kayıt karta ulaşmış da olabilir, ulaşmamış da:
mount sonrası sıra numarası ilerlediyse kayıt karttadır, ilerlemediyse yeniden yazılır.

| Model | SD hatası | Kayıt kartta bulundu | Yeniden yazıldı | Sonuç |
|---|---|---|---|---|
| Atomik | 4.838 | 2.345 | 2.493 | 60.000 / 60.000 tam ve tek |
| Önek | 4.840 | 2.245 | 2.595 | 60.000 / 60.000 tam ve tek |

**Mutasyon:** "her zaman yeniden yaz" hatası yakalandı (çift kayıt oluştu). **Sınır:** çöp modelinde (yarım kalan blok tamamen
bozulur) aynı bloktaki eski kayıtlar kaybolabilir (bkz. T11). Kart ~6 saniyeden uzun yok olursa ring buffer dolar; atılan
kayıtlar sayılır. CRC16 işlevi bilinen iki değerle doğrulandı (512 × 0xFF → 0x7FA1, "123456789" → 0x31C3).

---

## D18a ve T16 — CRC denetimi: başarısız deneme, teşhis ve düzeltme

**D18a (kart, v0.6):** CMD0, CMD8, ACMD41 ve CMD58 her seferinde doğru cevap verdi, ama `KKFS mount` 53 saniye boyunca her
denemede 2 ms içinde rc = −2 döndü. Hiç kayıt yazılmadı, karttaki veriye dokunulmadı. MISO kablosu ~4 s çekilince
`CMD0 = 0xFF` görüldü, takılınca kart yeniden başlatılabildi (yeniden bağlanmanın ilk yarısı çalıştı).
Ham kayıt: `docs/test_kayitlari/D18a_v06_crc_2026-12-21.txt`.

**Teşhis:** v0.6 karttan gelen CRC16'yı denetlemeye başlamıştı. SPI modunda CRC, CMD59 ile açılmadıkça kapalıdır ve kartın
o alana koyduğu değer tanımsızdır; sürücü sağlam veriyi bozuk sanıp reddediyordu.

**T16 (PC, `test_sd/test.bat`):** SD kartın SPI davranışı byte düzeyinde taklit edildi (CMD59 yoksa CRC alanı rastgele).
Ham kayıt: `docs/test_kayitlari/T16_sd_spi_taklit_2026-12-21.txt`.

| | v0.6 sürücüsü | v0.6.1 sürücüsü |
|---|---|---|
| Temiz hat, 200 yaz + oku | okuma **0 / 200** (D18a'daki belirti) | **200 / 200**, içerik doğru |
| Gürültülü hat (her yönde ~4.000 byte'ta 1 bit bozulur), 5.000 yaz + oku | **596 sessiz bozulma** | **0 sessiz bozulma**; bildirilen hata: yazma 21, okuma 14 |

**Düzeltme (v0.6.1):** CMD59 ile denetim açılır; bütün komutlar doğru CRC7, yazılan bloklar doğru CRC16 taşır (kart bozuk
geleni kendisi reddeder); yolda bozulan blok en çok 3 kez denenir; CMD59'u desteklemeyen kartta denetimsiz çalışılır.
**Sınır:** taklit, standardın ilgili bölümünü modeller; gerçek kartta doğrulama D18'dedir.

---

## D18 — Olay kaydı ve SD kurtarma gerçek kartta

| | |
|---|---|
| **Tarih** | 2026-12-21 |
| **Kod** | dal `h8-ana-uygulama`, uygulama v0.6.1 |
| **Yöntem** | ~10 s dokunmadan → elle eğme → vurma → MISO kablosu çekildi (~10 s) ve takıldı → vurma → buton dökümü |
| **Ham kayıt** | `docs/test_kayitlari/D18_olay_ham.txt` (+ `.csv`, `.png`, `_olay.png`) |

| Ölçüm | Sonuç |
|---|---|
| Dokunulmayan süre ve elle eğme (X/Y'de ~450 mg'a varan değişim) | **Yanlış tetik yok** |
| Olay #1 | 400 örnek: tetikten önce 2,00 s, tetikten itibaren 1,99 s |
| Olay #2 ve #3 (aralarında 2,74 s) | 400 + 274 örnek; #3'ün penceresi #2'nin bittiği yerden başladı, **tekrar ve boşluk yok** |
| 100 Hz örnekleme | 1.074 olay örneğinin hepsi tam **10 ms** aralıklı |
| SD hattı koptuğunda | Hata yakalandı, örnekleme RAM'e sürdü; kablo takılınca kart yeniden başlatıldı, yarım kalan kayıt (12504) yeniden yazıldı |
| Kopukluk boyunca kayıp | Kart 10,1 s yoktu; 64 kayıt tamponda bekleyip yazıldı, tamponu aşan **37 kayıt kayboldu** ve sayıldı. Dökümdeki boşluk da tam 37 örnek (640,073 → 643,873) |
| Döküm | **1.577 / 1.577 satır CRC32 doğru**, sıra numaralarında boşluk yok |
| Tik en uzun | 1.000 µs (SD yokken ve olay yazılırken de) |

**Beklenmeyen olay:** Denemenin 51. saniyesinde kart yeniden başladı. Sıra numaraları kesintisiz sürdü (13415 → açılış
kaydı 13416). Sebep: mavi buton yerine yanlışlıkla siyah reset butonuna basıldı (kullanıcı doğruladı).

**Sınırlar:** SD ~6,4 s'den uzun yok olursa en yeni kayıtlar tampona sığmaz. İvmeölçer ±2 g ile sınırlıdır (bu denemede
en büyük değer 1.342 mg, kırpılma yok). Kartın RTC'si bilgisayar saatinden yaklaşık yarım saat geridir; aralıklar doğru,
mutlak saat kaymıştır.

---

## D19 — Güç tutma devresi, 1. aşama (STM32 bağlı değil)

| | |
|---|---|
| **Tarih** | 2026-12-21 |
| **Devre** | Ayrı breadboard: Nano 5V → röle (COM–NC) → D1 (1N5819) → ÇIKIŞ; ÇIKIŞ ─ 100 Ω ─ KOND (dolum), KOND ─ D2 (1N5819) ─ ÇIKIŞ (boşalma); 3 × 3300 µF; deneme yükü 220 Ω |
| **Ölçen** | Arduino Nano ADC'si (`nano_guc/nano_guc.ino`), her uç 10 kΩ üzerinden |

| Ölçüm | Kondansatörsüz | 3 × 3300 µF ile |
|---|---|---|
| Normal: GİRİŞ / ÇIKIŞ / KOND | 4,69 / 4,40 / 4,40 V | 4,69 / 4,40 / 4,39 V |
| Kesintide ÇIKIŞ | ilk ölçümde 0 V | 4,10 V'tan başlar, 4 s'de 0,74 V |
| Boşalmadan hesaplanan sığa | — | **10.011 ve 9.985 µF** (etiket: 9.900) |
| Kesintiden sonra yeniden dolma | — | ~5 s'de 4,3 V |

**Bulgu:** Kondansatör varken GİRİŞ, röle açıldığı halde sıfıra inmedi, ÇIKIŞ'ı birebir izledi (3,43 / 3,43 V ...). Röle açılınca bu
nokta boşta kalıyor; Schottky diyotun mikroamper düzeyindeki ters kaçağı onu ÇIKIŞ gerilimine çekmeye yetiyor (en olası açıklama;
kaçak ayrıca ölçülmedi). Kesinti bu noktadan algılanacağı için düzeltilmeden bırakılsaydı kart kesintiyi **zamanında fark etmezdi**.
Önlem: GİRİŞ ile GND arasına 1 kΩ boşaltma direnci. **Doğrulama:** direnç takıldıktan sonra iki kesintide de GİRİŞ, ilk ölçümden
(8 ms) itibaren **0,00 V**; ÇIKIŞ aynı anda 4,10 V; hesaplanan sığa 9.997 ve 9.996 µF.

---

## D4 — Gerçek elektrik kesintisi: kondansatörle yazılabilen süre

| | |
|---|---|
| **Tarih** | 2026-12-21 gecesi (kartın saati ~25 dk geri) |
| **Kod** | dal `h9-guc-tutma`, uygulama v0.7 (`TUTMA_OLCUMU = 1`), `nano_guc.ino` 2. aşama |
| **Düzenek** | D19 devresi; kart yalnızca bu devreden beslendi (ST-LINK USB'si çıkık), röle 4 s açıldı. Kaynak Nano'nun 5V pini: yük altında 4,3 V |
| **Yöntem** | Kart, güç kaybı kaydından sonra ölene kadar deneme kaydı yazdı; her kayıt kesintinin doğrulanmasından bu yana geçen ms'yi taşır. Sonuç sonraki açılışta SD karttan okundu |
| **Ham kayıt** | `docs/test_kayitlari/D4_tutma_suresi_2026-12-21.txt` |

| Kesinti | Güç kaybı kaydı | Sonrasında yazılan | Son yazma | Sıra bütünlüğü |
|---|---|---|---|---|
| 1 | 15012 ✓ | 26 kayıt | **29. ms** | 15038 → açılış 15039, boşluk yok |
| 2 | 15648 ✓ | 25 kayıt | **31. ms** | 15673 → açılış 15674, boşluk yok |
| 3 | **YOK** | — | — | açılış 16215; aşağıya bakınız |

**Hat gerilimi (Nano, 1. ve 3. kesinti):** kesinti öncesi ~4,0 V; röle açılınca D2 ve iç dirençler yüzünden **anında ~3,5 V**, sonra
~10 mV/ms düşüş (10.000 µF ile ~105 mA). Son yazma anında (3 ms doğrulama + 29-31 ms) hat **~3,2 V**. Tasarımda SD için
varsayılan 3,8 V sınırı fazla temkinliymiş; bu kart ve modülle yazma ~3,2 V'a kadar sürdü.

**Yeterli mi?** Güç kaybı kaydı normalde ~1 ms sürer (D15). En kötü durum: o anda süren bir segment açılışı (≤ 17 ms) + kaydın
kendisinin de segment açtırması (~13 ms) ≈ 30 ms, yani **sınırda**. Olağan durumda pay geniştir; istatistiği T6 verecektir.

**Bulgu (3. kesinti):** 2. kesintiden sonraki açılışta LCD + RTC'nin ortak I2C hattı kilitlendi (SDA 0'da kaldı). O sürümde her
ekran yenilemesi hattı bekleyerek ana döngüyü saniyenin yaklaşık 0,9'unda meşgul ediyordu; kesinti büyük olasılıkla bu beklemeye
denk geldi ve güç kaybı kaydına sıra gelmeden kart kapandı. Dosya sistemi sağlam kaldı (sıra numaraları sürüyor).
**Düzeltmeler (v0.7.2-v0.7.3):** açılışta ve hatada I2C hattı 9 saat darbesiyle kurtarılıyor (kartta görüldü: `SDA=0 → 1,
KURTARILDI`); hat bozukken LCD'ye yazılmıyor; kesinti algılanınca ekran yazımı yarıda bırakılıyor; RTC okunamazsa zaman son
kayıttan sürdürülüp işaretleniyor. **Veri notu:** 15674-19408 arası kayıtların saati geçersizdir (saat okunamıyordu).

---

## T6 — Gerçek donanımda otomatik elektrik kesintisi

| | |
|---|---|
| **Tarih** | 2026-12-22 gecesi (iki oturum: 48 + 123 kesinti) |
| **Kod** | dal `h9-guc-tutma`, uygulama v0.8 (`T6_TESTI = 1`, `TUTMA_OLCUMU = 1`), `nano_guc.ino`, `t6_rapor.c` |
| **Yöntem** | Nano, röleyle kartın beslemesini 7–11 s (rastgele) açık tutup 4 s keser. Kart her kesintide güç kaybı kaydından sonra **ölene kadar yazar**, yani elektrik her seferinde SD'ye yazma sürerken biter. Sonuç kartın kendi kayıtlarından çıkarılır |
| **Raporun denetimi** | `t6_rapor.c` PC'de sonucu bilinen 299 sahte kapanışla denendi, hepsini doğru sınıfladı |
| **Ham kayıt** | `docs/test_kayitlari/T6_2026-12-22.txt` (son rapor), `T6_ara_2026-12-22.txt` (48. kesintideki ara rapor) |

| Ölçüm | 48. kesintide (ara) | **171. kesintide (son)** |
|---|---|---|
| Elektrik kesintisiyle kapanma | 48 | **171** (Nano'nun sayacı da 171) |
| Güç kaybı kaydı yazılmış | 48 / 48 | **171 / 171** |
| Kayıt / sıra boşluğu / geri giden sıra | 10.913 / 0 / 0 | **25.742 / 0 / 0** |
| CRC ile elenen yarım yuva | 0 | **0** |
| Kesinti doğrulandıktan sonra yazılabilen süre (ms) | 7 / 26 / 32 | en az **7**, ortalama **24**, en çok **32** |
| Dağılım (ms) | | 5-9: 1 · 10-14: 6 · 15-19: 6 · 20-24: 56 · 25-29: 88 · 30-34: 14 |
| Mount (ms) | ort. 33, en çok 51 | ort. 33, en çok 51 |
| Reset / debugger ile kapanma (kesinti sayılmadı) | 3 | 5 |

**Anlamı:** 171 kesintinin her birinde elektrik, kart SD'ye yazarken bitti (güç kaybı kaydından sonra ölene kadar deneme kaydı
yazılıyor). Hiçbirinde kayıt kaybolmadı, iki kez yazılmadı, bozuk kayıt kabul edilmedi ve kart her seferinde açıldı. Güç kaybı
kaydı için gereken ~1 ms'ye karşılık en kötü durumda 7 ms kaldı. 0 hata / 171 deneme, gerçek hata oranının %95 güvenle
**%1,8'in altında** olduğunu söyler ("üç kuralı": 3 / 171); 500'e tamamlanırsa bu sınır %0,6'ya iner.

**Notlar:** Dört açılışta saat ilk anda okunamadı, ~1 s içinde kurtarıldı (44 kayıt "saat geçersiz" bayraklı). "Açılış numarası atlaması: 2" kayıp
değildir: kart uzun süre (> 800 kayıt) açık kalınca numara 1'den yeniden başlar. **Düzenek sorunu:** elektrik geri verilirken Nano'nun 5V'u çöküyor;
Nano sık sık resetlendi ve 46. kesintide USB bağlantısı kopup takıldı. Bu, test düzeneğine aittir, kara kutuya değil; Nano'ya bekçi (watchdog) eklendi
ve ikinci oturumda (123 kesinti) Nano çok kez resetlenmesine rağmen sayacıyla sürdü. Bir "olay" kaydı oluştu (büyük olasılıkla röle titreşimi).
Saatin ilk anda okunamadığı açılışlar: ~11 (121 kayıt bayraklı), hepsi kendiliğinden kurtuldu.

---

## T8 — Yıpranma dağılımı (G7)

| | |
|---|---|
| **Tarih** | 2026-12-22 |
| **Kod** | `kkfs/test_pc/test_main.c`, `test_yipranma` |
| **Yöntem** | 64 sektörlük benzetilmiş NOR flash, log 50 tur döndürülür. Silmeleri benzetim sayar (KKFS'nin kendi sayacına güvenilmez). İkinci koşuda rastgele anlarda 2.000 elektrik kesintisi |
| **Ham kayıt** | `docs/test_kayitlari/T8_T9_2026-12-22.txt` |

| Koşu | En az | Ortalama | En çok | Fark |
|---|---|---|---|---|
| Kesintisiz | 50 | 50,00 | 50 | **0** (ölçüt ≤ 1) |
| 2.000 kesinti | 50 | 52,33 | 58 | 8 |

**Notlar:** Kesintili koşuda fark, yarıda kalan segment açma işleminin aynı sektörde yeniden yapılmasından gelir; "fark ≤ 1" ölçütü
**yalnızca kesintisiz çalışmada** sağlanır. **Bilinen sınır:** silme yarıda kalırsa eski segment başlığı da kaybolur ve başlıktaki
`silme_sayisi` 1'den yeniden başlar (bu koşuda 63 sektörün 56'sında gerçek sayıdan farklı). Alan yalnızca istatistiktir, veri
bütünlüğünü etkilemez. **SD kartta** fiziksel yıpranmayı kartın kendi denetleyicisi yönetir; bu sonuç KKFS'nin yazma düzenini gösterir.

---

## T9 — Çok tohumlu kesinti testi

| | |
|---|---|
| **Tarih** | 2026-12-22 |
| **Soru** | T2/T11'deki "10.000 kesinti, 0 ihlal" sonucu tek bir rastgelelik başlangıcına (2026) mı özgü? |
| **Yöntem** | Aynı test, 10 farklı tohumla: 1, 7, 42, 123, 999, 31337, 65537, 271828, 314159, 20261222. Komut: `kkfs_test.exe <bölüm> <tohum>` |
| **Ham kayıt** | `docs/test_kayitlari/T8_T9_2026-12-22.txt` |

| Model | Kesinti | Onaylanmış kayıt | İhlal (K1–K6) |
|---|---|---|---|
| NOR flash | 100.000 | 14.551.530 | **0** |
| SD, blok atomik | 100.000 | 18.485.923 | **0** |
| SD, yarım blok (önek) | 100.000 | 18.488.241 | **0** |
| **Toplam** | **300.000** | **51.525.694** | **0** |

---

## T7 — KKFS ile FatFs karşılaştırması

| | |
|---|---|
| **Tarih** | 2026-12-22 |
| **Soru** | Hazır FatFs varken neden kendi dosya sistemimiz? |
| **Kod** | `karsilastirma/t7_fatfs.c`, `t7.bat`; FatFs **R0.12c** (STM32Cube F4 V1.28.3 içinden, değiştirilmedi), FAT32, 4 KB küme |
| **Yöntem** | İki sistem de aynı sahte SD karta aynı 32 byte'lık kayıtları yazar. Kesinti, 0–399 blok yazma sonra rastgele anda. Açılınca son 200 kayıt, FatFs'te ayrıca her 10 kesintide bir bütün dosya denetlenir. Log boyu ikisinde de ~8 MB. 10 tohum × 10.000 kesinti |
| **Ham kayıt** | `docs/test_kayitlari/T7_pc_2026-12-22.txt` |

**Maliyet (kesintisiz, 100.000 kayıt)**

| Sistem | Blok yazma / kayıt | Tek kayıtta en çok | "Yazıldı" dendiğinde kayıt kartta mı? |
|---|---|---|---|
| **KKFS** | **1,08** | 10 (segment açılışı) | Evet |
| FatFs, her kayıtta `f_sync` | 2,02 | 5 | Evet |
| FatFs, 10 kayıtta bir `f_sync` | 0,27 | 4 | Hayır, 10 kayda kadar bekler |
| FatFs, `f_sync` yok | 0,06 | 4 | Hayır |

**Kesinti (model başına 100.000 kesinti)**

| Sistem | Blok atomik | Yarım blok (önek) | Blok çöp (en kötü) |
|---|---|---|---|
| **KKFS** | **0 kayıp** | **0 kayıp** | Kayıplı kesintide ortalama ~9, en çok 126 kayıt gider (T17); log açılır, bozuk kayıt kabulü 0 |
| FatFs, her kayıtta `f_sync` | 0 kayıp | 14 kesintide 4.178 kayıt kayıp; 1 kez dosya içeriği bozuk | 49.587 kez dosya/hacim açılamadı, 46.166 kez içerik bozuk: **log gitti** |
| FatFs, 10 kayıtta bir | Kesintilerin %81'inde ortalama 8 kayıt kayıp | Ek olarak 14 kez kayıt durdu, 7 kez içerik bozuk | 37.520 / 34.269: log gitti |
| FatFs, `f_sync` yok (10.000 kesinti) | Hepsi kayıp | Hepsi kayıp | Hepsi kayıp |

**Düzeltme (2026-12-28):** KKFS'nin çöp modelindeki değeri burada önce "~13" yazılmıştı. `t7_fatfs.c` her açılışta son 200 kaydı
denetlediği için önceki kesintilerin kayıplarını yeniden sayıyordu. Her kaybı bir kez sayan T17 ölçümü ~9 verdi. 0 kayıp sonuçları etkilenmez.

**Nedeni:** FatFs her kayıtta veriyle birlikte **sabit yerdeki** dizin girdisini (dosya boyu) ve küme dolunca FAT tablosunu günceller. Dizin
bloğu yarım kalırsa boy yanlış, FAT girdisi yarım kalırsa zincir yanlış yere gider; CRC olmadığı için FatFs bunu fark etmez. KKFS'te
ayrıca güncellenen bir tablo yoktur: kesinti yalnızca o an yazılan bloğu etkiler ve CRC bozuk kaydı eler.

**Dürüst sınırlar:** (1) Blok yazma **atomikse** her kayıtta `f_sync` yapan FatFs de kayıp vermez; KKFS'nin oradaki üstünlüğü yarı yarıya az
yazmadır. (2) 10 kayıtta bir `f_sync`, son ~1 saniyeyi göze alan bir uygulamada KKFS'den **daha az** yazar. (3) Gerçek kartın yarım
bloğu nasıl bıraktığı bilinmiyor; önek ve çöp modelleri varsayımdır. (4) FatFs genel amaçlıdır (bilgisayarda açılır, çok dosya); KKFS yalnızca
sabit boyutlu kayıt tutar. (5) "Bozuk" ve "açılamadı" sayıları, her olaydan sonra hacim yeniden biçimlendirilerek toplanmıştır.

**Bellek (ARM, `-Os`):** kod KKFS (adaptör, kayıt ve CRC dahil) **2,2 KB**, FatFs **7,6 KB** (`ff.c`, kullanılmayan işlevler dahil, bağlayıcı bir
kısmını atabilir). RAM (kartta ölçüldü): KKFS **616**, FatFs **1.112** byte.

**Gerçek kartta hız** (2026-12-22, uygulama v0.9, `uygulama/t7_hiz.c`, `-O0`, SPI 10,5 MHz; aynı sürücü, aynı 8 MB'lık alan, sistem başına 3.000 kayıt, FatFs'te FAT16 / 1 KB küme; ham kayıt `docs/test_kayitlari/T7_kart_2026-12-22.txt`). Tur 1 / tur 2:

| Sistem | Ortalama (µs) | En az (µs) | En çok (ms) | Kayıt / s | Blok / kayıt |
|---|---|---|---|---|---|
| **KKFS** | **1.264 / 1.255** | 857 | 30,4 / 23,9 | **791 / 796** | 1,07 |
| FatFs, her kayıtta `f_sync` | 2.228 / 2.228 | 1.865 | 27,1 / 27,8 | 448 / 448 | 2,03 |
| FatFs, 10 kayıtta bir | 394 / 401 | 7 | 8,7 / 26,7 | 2.538 / 2.493 | 0,28 |
| FatFs, `f_sync` yok | 68 / 69 | 7 | 1,6 / 5,1 | 14.705 / 14.492 | 0,06 |

Yazılan 3.000 kaydın 3.000'i her koşuda doğru geri okundu. Aynı kalıcılık güvencesinde (çağrı dönünce kayıt kartta) KKFS **1,8 kat** hızlıdır;
nedeni yarı yarıya az blok yazmasıdır. En uzun süreler iki sistemde de benzerdir (~24–30 ms, KKFS'te segment açılışı ve kartın kendi meşguliyeti).
Kayıt hızı ihtiyacı saniyede 10 (olayda 100) olduğundan hepsi yeterlidir: seçim nedeni hız değil, kesinti dayanıklılığıdır.

---

## D20 — Son sürüm (v1.0) doğrulaması

| | |
|---|---|
| **Tarih** | 2026-12-22 |
| **Kod** | uygulama v1.0: `T6_TESTI`, `TUTMA_OLCUMU`, `T7_HIZ` = 0 |
| **Ham kayıt** | `docs/test_kayitlari/D20_v1.0_2026-12-22.txt` (+ `.csv`, `.png`, `_olay.png`) |

| Denetim | Sonuç |
|---|---|
| Buton dökümü (`dokum_coz.py`) | **707 / 707** satır CRC doğru, sıra 49119–49825, boşluk 0 |
| Olay kaydı (karta vurma) | 400 / 400 örnek, tetikten 2,00 s önce ve 1,99 s sonra, aralık 10 ms, ezilen 0 |
| Örnekleme (40 s) | Kayıp 0, tampon en çok 1 / 64, tik en uzun 1.002 µs, SD hatası 0 |
| Ekleme süresi (799 kayıt) | ortalama 1,32 ms, en çok 13,7 ms |
| RTC | Geri kaldığı anlaşıldı, derleme zamanına ileri alındı (kalan sapma: derleme ile ilk açılış arası) |
| Gerçek kesinti (Nano `k`, 1 kez) | 4 s sonra kendiliğinden açıldı, kayıt sürdü (LCD'de 50355 → 50365 …; gözlem, dökümü alınmadı) |

**Not:** Dökümde mesafe 306 sürekli kaydın yalnızca 16'sında geçerli: algılayıcının önünde menzil içinde engel olmadığında "geçersiz" bayrağı konur.

---

## T17 — En kötü SD modelinde kesinti başına kayıp

| | |
|---|---|
| **Tarih** | 2026-12-28 |
| **Neden** | Final rapor denetlenirken "en fazla 15 kayıt kaybolur" ifadesinin hiç ölçülmediği görüldü |
| **Program** | `karsilastirma/cop_kaybi.c` (çalıştırma: `cop_kaybi.bat`); KKFS kodu v1.0 ile aynı, 8 MB'lık alan |
| **Ham kayıt** | `docs/test_kayitlari/T17_cop_modeli_2026-12-28.txt` |

**Yöntem:** Kesinti anında yazılan 512 byte'lık blok tümüyle rastgele veriye dönüşür. Her kesintiden sonra son 2.000 kayıt okunur;
onaylanmış olup artık okunamayanlar, yalnızca kayboldukları kesintide sayılır.

| Ölçüm (100.000 kesinti, 18.290.948 kayıt) | Sonuç |
|---|---|
| Kayıp yaşanan kesinti | 87.298 |
| Kayıplı kesintide ortalama / en çok kayıp | **8,8 / 126 kayıt** (10 Hz'de 12,6 s) |
| 15'ten fazla kayıp | 678 kesinti (%0,7); **hepsi** segment başlığına "dolu" işareti yazılırken |
| Bozuk kayıt kabulü, açılamama | **0, 0** |
| Kontrol: atomik ve önek modelleri (10.000'er kesinti) | kayıp 0 |

**Açıklama:** Segmentin 127. kaydı yazılınca başlıktaki durum "dolu" yapılır; bunun için başlığın bulunduğu blok yeniden yazılır. Bu blok
tümüyle bozulursa segmentin başlığı, dolayısıyla içindeki onaylanmış 126 kaydın tamamı geçersiz kalır. Atomik ve önek modellerinde
bu yazma güvenlidir, çünkü başlığın geri kalanı aynı byte'larla yazılır.

**Sonraki sürüm için:** "Dolu" işaretini KKFS'nin hiçbir işlevi okumuyor; kaldırılırsa kaybın en fazla 15 kayda inmesi beklenir.
v1.0 donmuş ve bu haliyle sınanmış olduğu için kod değiştirilmedi.

---

## Geçerlilik sınırları (dürüstçe belirtilmesi gerekenler)

| Sınır | Etkisi / plan |
|---|---|
| Simülatör okuma işlemini enerji harcamayan bir işlem olarak modeller | Okuma flash içeriğini değiştirmediği için kesinti açısından etkisizdir |
| Yarım yazılan bitler "ya 0 ya 1" olarak modellenir | Gerçek çipte zayıf programlanmış (okumadan okumaya değişebilen) bitler olabilir → gerçek kartta 171 kesinti (T6) |
| Simülatörde silme anında biter | W25Q kullanılmadı. SD kartta segment açılışı (8 blok silme + başlık) ölçüldü: en çok ~13–30 ms (D14, T7) |
| İlk koşular tek tohumla (2026) yapıldı | 10 farklı tohumla tekrarlandı: 300.000 kesinti, 0 ihlal (T9) |
| Gerçek kartta kesinti sayısı sınırlı | 171 / 171 başarılı (T6); hedeflenen 500 tamamlanmadı, gerçek hata oranı için üst sınır %1,8 (%95 güven) |

