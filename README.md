# Mini Kara Kutu: Güç Kesintisine Dayanıklı Veri Kayıt Cihazı

Elektrik herhangi bir anda kesilse bile kaydettiği veriyi kaybetmeyen bir veri kayıt cihazı.
STM32F407 üzerinde çalışır; ivme, titreşim, mesafe, ışık ve sıcaklığı saniyede 10 kez microSD karta yazar.
Darbe algılarsa 2 saniye öncesini ve 2 saniye sonrasını 100 Hz ile ayrıca saklar.

Kayıtlar, bu proje için sıfırdan yazılan **KKFS (Kara Kutu Dosya Sistemi)** ile tutulur.

**Erciyes Üniversitesi · Bilgisayar Mühendisliği · Design Project (2026–2027 Güz)**
Hazırlayan: İbrahim Mert Akbaş · Danışman: Dr. Öğr. Üyesi Fehim Köylü

📄 **[Final raporu (PDF)](docs/final_rapor/Final_Rapor.pdf)** · [Word](docs/final_rapor/Final_Rapor.docx) · [Test defteri](docs/test_sonuclari.md)

![Kurulan düzenek](docs/final_rapor/sekiller/foto_duzenek.jpg)

## Sonuçlar

| Test | Ortam | Sonuç |
|---|---|---|
| **10.000 rastgele elektrik kesintisi** | Simülasyon | 1.452.064 kayıt, **0 ihlal** |
| 10 tohum × 3 bellek modeli | Simülasyon | 300.000 kesinti, 51.525.694 kayıt, **0 ihlal** |
| **Röleyle elektrik kesme** | Gerçek kart | **171 / 171** başarılı, kayıtlarda boşluk yok |
| Olay kaydı | Gerçek kart | 400 / 400 örnek, hepsi 10 ms aralıklı |
| Açılış süresi | Gerçek kart | 3.050 ms → **27 ms** |
| Kayıt başına yazma süresi | Gerçek kart | KKFS **1,26 ms**, FatFs (her kayıtta `f_sync`) 2,23 ms |

**Sınır:** SD kartın yarım kalan bloğu tümüyle bozduğu en kötü varsayımda, tek kesintide en çok 126 kayıt (12,6 s) kaybolabilir;
bozuk kayıt o durumda da geçerli sayılmaz (raporda Bölüm 6.2 ve 8).

Yöntem, ham kayıtlar ve diğer sınırlar rapor ile [test defterinde](docs/test_sonuclari.md) yer alır.

## Nasıl çalışır?

![Sistemin blok diyagramı](docs/final_rapor/sekiller/sekil1.png)

- **Örnekleme** 1 ms'lik zamanlayıcı kesmesinde yapılır, karta yazma ana döngüdedir. Kart meşgul olsa da örnekleme aksamaz.
- **KKFS** eski verinin üstüne yazmaz. Her 32 byte'lık kaydı CRC32 ile mühürleyip sona ekler; yarım kalan kayıt CRC'si tutmadığı için atlanır.
- **Elektrik kesilince** 3 × 3300 µF kondansatör kartı kısa süre ayakta tutar; bekleyen kayıtlar ve bir "güç kaybı" kaydı yazılır.
- **Elektrik gelince** cihaz kendiliğinden açılır, kaldığı yeri karttan bulur ve kayda devam eder.

## Klasörler

| Klasör | İçerik |
|---|---|
| [`kkfs/`](kkfs) | Dosya sistemi, ring buffer, olay algılama (donanımdan bağımsız) ve bilgisayar testleri |
| [`uygulama/`](uygulama) | Kartın ana yazılımı: sensörler, güç izleme, SD sürücüsü, ekran, veri dökümü |
| [`01_blink/`](01_blink) | STM32CubeIDE projesi (karta yüklenen proje; adı ilk denemeden kalmıştır) |
| [`nano_guc/`](nano_guc) | Elektriği röleyle otomatik kesen Arduino Nano düzeneği |
| [`karsilastirma/`](karsilastirma) | KKFS ile FatFs karşılaştırması |
| [`test_sd/`](test_sd) | SD sürücüsünün SPI düzeyinde kart taklidiyle testi |
| [`araclar/`](araclar) | Kart dökümünü doğrulayıp CSV ve grafiğe çeviren Python aracı |
| [`docs/`](docs) | Raporlar, tasarım belgesi, test defteri, ham ölçüm kayıtları |

## Karta yükleme

STM32CubeIDE'de `File > Import > Existing Projects into Workspace` ile `01_blink/STM32CubeIDE` klasörünü seçin ve **Debug**
yapılandırmasıyla derleyin. Bütün ölçümler bu yapılandırmayla yapılmıştır; Release yapılandırması ayarlanmamıştır.

## Testleri çalıştırma (Windows, GCC gerekir)

```bat
kkfs\test.bat                :: 318 denetim, 10.000 kesinti testleri dahil (yaklaşık 20 saniye)
test_sd\test.bat             :: SD sürücüsü, gürültülü hat dahil
karsilastirma\t7.bat         :: KKFS / FatFs karşılaştırması
karsilastirma\cop_kaybi.bat  :: en kötü SD modelinde kesinti başına kayıp
```

`kkfs\test.bat` çıktısındaki "cop" modelinde görülen K2 sayısı bir hata değildir: yazılmakta olan bloğun tamamen
bozulduğu varsayılan en kötü durumun ölçümüdür (raporda Bölüm 6.2).

## Üçüncü taraf kod

`uygulama/fatfs/` ChaN'ın FatFs kütüphanesidir ve yalnızca karşılaştırmada kullanılır. `01_blink/Drivers/` STMicroelectronics
HAL ve ARM CMSIS dosyalarıdır. Bu dosyalar kendi lisanslarına tabidir.
