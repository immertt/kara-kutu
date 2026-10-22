# Kara Kutu — Deney ve Test Kayıtları

> Bu doküman, rapora girecek **bütün ölçüm ve test sonuçlarının** resmi kaydıdır.
> Her kayıt; tarih, commit, ortam, yöntem ve **ham çıktı dosyası** ile birlikte tutulur,
> böylece her sonuç aynı commit'e dönülerek **birebir tekrarlanabilir.**
>
> Ham çıktılar: `docs/test_kayitlari/`

| # | Tarih | Kayıt | Sonuç |
|---|---|---|---|
| D1 | 2026-10-22 | STM32 dahili flash deneyi | 128 KB silme **1123 ms**, CPU donuyor |
| T1 | 2026-10-22 | KKFS birim testleri | **152 / 152** kontrol geçti |
| T2 | 2026-10-22 | **10.000 rastgele elektrik kesintisi** | **0 ihlal** (1.452.064 kayıt) |
| T3 | 2026-10-22 | Mutasyon testi (testin testi) | Bilerek eklenen hata **yakalandı** (5.658 ihlal) |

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

## Geçerlilik sınırları (dürüstçe belirtilmesi gerekenler)

| Sınır | Etkisi / plan |
|---|---|
| Simülatör okuma işlemini enerji harcamayan bir işlem olarak modeller | Okuma flash içeriğini değiştirmediği için kesinti açısından etkisizdir |
| Yarım yazılan bitler "ya 0 ya 1" olarak modellenir | Gerçek çipte zayıf programlanmış (okumadan okumaya değişebilen) bitler olabilir → gerçek donanımda test (H6) |
| Simülatörde silme anında biter | Gerçek W25Q'da 45–400 ms; önden silme ile ele alınacak, gerçek donanımda ölçülecek |
| Tek tohum (2026) ile çalıştırıldı | Farklı tohumlarla tekrarlanabilir; H6'da çoklu tohum sonuçları eklenecek |
| Kanıt simülasyona dayanıyor | **H6:** Arduino + röle ile gerçek kartta ≥ 500 otomatik elektrik kesintisi |

---

## Bekleyen kayıtlar (planlanan)

| # | Kayıt | Hafta |
|---|---|---|
| D2 | W25Q gerçek silme / yazma süreleri (DWT) | H4–H5 |
| D3 | Mount süresi (gerçek W25Q, dolu flash) | H5 |
| D4 | Kesinti anında kondansatörün sağladığı süre (ölçüm) | H5 |
| T4 | Gerçek donanımda otomatik elektrik kesme testi | H6 |
| T5 | Yazma hızı: KKFS vs LittleFS vs FatFs | H6 |
| T6 | Yıpranma dağılımı (`silme_sayisi` histogramı) | H6 |
