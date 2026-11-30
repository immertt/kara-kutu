const fs = require("fs");
const path = require("path");
const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell, ImageRun,
  AlignmentType, HeadingLevel, WidthType, ShadingType, BorderStyle, LevelFormat,
  Footer, PageNumber, PageBreak, TableLayoutType, VerticalAlign,
} = require("./node_modules/docx");

const FONT = "Times New Roman";
const BODY = 9070;           // A4 genişlik 11906 - 2 x 1418 kenar boşluğu
const BLUE = "0B3D6E";

/* ---------- yardımcılar ---------- */
// "**kalın**" ve "_italik_" işaretlerini TextRun'lara çevirir
function runs(text, base = {}) {
  const out = [];
  const re = /(\*\*[^*]+\*\*|_[^_]+_)/g;
  let last = 0, m;
  while ((m = re.exec(text)) !== null) {
    if (m.index > last) out.push(new TextRun({ text: text.slice(last, m.index), ...base }));
    const t = m[0];
    if (t.startsWith("**")) out.push(new TextRun({ text: t.slice(2, -2), bold: true, ...base }));
    else out.push(new TextRun({ text: t.slice(1, -1), italics: true, ...base }));
    last = m.index + t.length;
  }
  if (last < text.length) out.push(new TextRun({ text: text.slice(last), ...base }));
  return out;
}
const P = (text, opt = {}) => new Paragraph({
  children: runs(text), alignment: AlignmentType.JUSTIFIED,
  spacing: { after: 120, line: 300 }, ...opt,
});
const H1 = (t) => new Paragraph({ text: t, heading: HeadingLevel.HEADING_1 });
const H2 = (t) => new Paragraph({ text: t, heading: HeadingLevel.HEADING_2 });
const B = (text) => new Paragraph({
  children: runs(text), numbering: { reference: "madde", level: 0 },
  alignment: AlignmentType.JUSTIFIED, spacing: { after: 60, line: 288 },
});
const caption = (t) => new Paragraph({
  children: runs(t, { size: 20, italics: false }), alignment: AlignmentType.CENTER,
  spacing: { before: 60, after: 200 },
});
const tcap = (t) => new Paragraph({
  children: runs(t, { size: 20 }), alignment: AlignmentType.LEFT,
  spacing: { before: 120, after: 60 }, keepNext: true,
});

const border = { style: BorderStyle.SINGLE, size: 4, color: "9AAFC7" };
const borders = { top: border, bottom: border, left: border, right: border };

function table(headers, rows, widths) {
  const sum = widths.reduce((a, b) => a + b, 0);
  const w = widths.map((x) => Math.round((x / sum) * BODY));
  w[w.length - 1] += BODY - w.reduce((a, b) => a + b, 0);
  const cell = (txt, i, head) => new TableCell({
    width: { size: w[i], type: WidthType.DXA },
    borders,
    shading: head ? { fill: BLUE, type: ShadingType.CLEAR, color: "auto" } : undefined,
    margins: { top: 50, bottom: 50, left: 90, right: 90 },
    verticalAlign: VerticalAlign.CENTER,
    children: [new Paragraph({
      children: runs(String(txt), { size: 20, color: head ? "FFFFFF" : undefined, bold: head ? true : undefined }),
      spacing: { after: 0, line: 252 },
    })],
  });
  return new Table({
    width: { size: BODY, type: WidthType.DXA },
    columnWidths: w,
    layout: TableLayoutType.FIXED,
    rows: [
      new TableRow({ tableHeader: true, children: headers.map((h, i) => cell(h, i, true)) }),
      ...rows.map((r, ri) => new TableRow({
        cantSplit: true,
        children: r.map((c, i) => {
          const tc = cell(c, i, false);
          return tc;
        }),
      })),
    ],
  });
}

function figure(file, wPx, hPx, widthDxa) {
  const widthPt = widthDxa / 20;               // DXA -> pt
  const widthPx = Math.round(widthPt * 96 / 72);
  const heightPx = Math.round(widthPx * hPx / wPx);
  return new Paragraph({
    alignment: AlignmentType.CENTER, spacing: { before: 120, after: 0 }, keepNext: true,
    children: [new ImageRun({
      type: "png", data: fs.readFileSync(path.join(__dirname, file)),
      transformation: { width: widthPx, height: heightPx },
    })],
  });
}

const blank = (n = 1) => Array.from({ length: n }, () => new Paragraph({ text: "", spacing: { after: 0 } }));
const centered = (t, size, bold = false, after = 120, color) => new Paragraph({
  alignment: AlignmentType.CENTER, spacing: { after },
  children: [new TextRun({ text: t, size, bold, color, font: FONT })],
});

/* ---------- KAPAK ---------- */
const kapak = [
  centered("T.C.", 26, true, 60),
  centered("ERCİYES ÜNİVERSİTESİ", 26, true, 60),
  centered("MÜHENDİSLİK FAKÜLTESİ", 26, true, 60),
  centered("BİLGİSAYAR MÜHENDİSLİĞİ BÖLÜMÜ", 26, true, 60),
  ...blank(5),
  centered("DESIGN PROJECT", 32, true, 120, BLUE),
  centered("ARA RAPOR", 32, true, 600, BLUE),
  centered("Güç Kesintisine Dayanıklı Veri Kayıt Cihazı", 36, true, 80),
  centered("(Mini Kara Kutu)", 32, false, 600),
  ...blank(5),
  centered("Hazırlayan", 24, true, 60),
  centered("İbrahim Mert AKBAŞ — 1030510753", 24, false, 300),
  centered("Danışman", 24, true, 60),
  centered("Dr. Öğr. Üyesi Fehim KÖYLÜ", 24, false, 300),
  ...blank(4),
  centered("Kayseri, Kasım 2026", 24, false, 0),
];

/* ---------- İÇERİK ---------- */
const icerik = [
  H1("ÖZET"),
  P("Bu projede, uçaklardaki kara kutulara benzeyen ve **elektrik aniden kesildiğinde bile kaydedilmiş veriyi kaybetmeyen** bir veri kayıt cihazı geliştirilmektedir. Cihaz STM32F407 mikrodenetleyicisi üzerine kurulmuş olup hareket (ivme), titreşim, mesafe ve ışık sensörlerinden veri toplamakta, her kayda pil destekli bir gerçek zaman saatinden alınan tarih ve saat damgasını eklemektedir."),
  P("Projenin özgün kısmı, hazır dosya sistemleri yerine bu amaca özel olarak tasarlanan **KKFS (Kara Kutu Dosya Sistemi)**'dir. KKFS, flash belleğin fiziksel kurallarına uygun, günlük yapılı (log-structured) ve dairesel çalışan bir dosya sistemidir; her kayıt CRC32 ile mühürlenir, böylece elektrik kesintisinde yarım kalan veri asla geçerli kabul edilmez."),
  P("Ara rapor dönemi itibarıyla **bütün sensörler ve çevre birimleri çalışır durumdadır**, KKFS'nin tamamı (biçimlendirme, açılış, kayıt ekleme, zaman aralığı sorgusu) yazılmış ve **199 otomatik testle** doğrulanmıştır. En önemli sonuç olarak KKFS, simülasyonda **10.000 rastgele elektrik kesintisine** maruz bırakılmış ve **hiçbir veri kaybı ya da bozulma** gözlenmemiştir. Kalan çalışmalar SD kart entegrasyonu, ana yazılımın birleştirilmesi ve gerçek donanımda kesinti testleridir."),

  H1("1. GİRİŞ VE AMAÇ"),
  P("Gömülü sistemlerde veri kaydının en zayıf noktası, yazma işleminin ortasında elektriğin kesilmesidir. Yaygın kullanılan FAT gibi dosya sistemleri veriyi aynı yerin üzerine güncellediği için, böyle bir anda hem eski hem de yeni veri bozulabilir. Flash bellekler ayrıca yalnızca blok blok silinebilir ve sınırlı sayıda silme ömrüne sahiptir. Bu proje, bu üç soruna (güç kesintisi, silme kısıtı, yıpranma) aynı anda çözüm getiren bir kayıt sistemi tasarlamayı ve gerçeklemeyi amaçlamaktadır."),
  P("Tasarımın başında ölçülebilir gereksinimler belirlenmiş ve bütün sonraki kararlar bu gereksinimlere dayandırılmıştır (Tablo 1)."),
  tcap("**Tablo 1.** Sistem gereksinimleri"),
  table(["#", "Gereksinim", "Ölçüt"], [
    ["G1", "Sürekli kayıt", "Tüm sensörler 10 Hz ile kaydedilir"],
    ["G2", "Olay kaydı", "Olaydan 2 s önce + 2 s sonra, ivme 100 Hz"],
    ["G3", "Zaman damgası", "Elektrik kesilse bile saat korunur"],
    ["G4", "Bozulma tespiti", "Yarım kalmış hiçbir kayıt geçerli kabul edilmez"],
    ["G5", "Güç kesintisine dayanıklılık", "Kesintiden sonra yalnızca son birkaç yüz ms kaybolabilir"],
    ["G6", "Kesintisiz örnekleme", "Belleğe yazma/silme, sensör okumayı durdurmaz"],
    ["G7", "Yıpranma dengesi", "Bellek sektörleri eşit oranda silinir"],
    ["G8", "Sorgulama", "Belirli bir saat aralığındaki kayıtlar hızlıca bulunur"],
  ], [8, 32, 60]),

  H1("2. SİSTEM MİMARİSİ"),
  P("Sistemin blok diyagramı Şekil 1'de verilmiştir. Zamanı kritik işler (sensör örnekleme) **kesmelerde**, yavaş işler (bellek, ekran) **ana döngüde** yürütülür; iki taraf arasındaki veri aktarımı kilitsiz bir dairesel tampon (ring buffer) ile yapılır."),
  figure("sekil1.png", 2100, 1140, BODY),
  caption("**Şekil 1.** Sistemin blok diyagramı (turuncu: entegrasyonu süren birimler)"),
  tcap("**Tablo 2.** Donanım bileşenleri ve kullanılan arayüzler"),
  table(["Bileşen", "Arayüz", "Görev"], [
    ["STM32F407VG (Discovery kartı)", "—", "Ana işlemci, 168 MHz"],
    ["LIS3DSH ivmeölçer (kart üzerinde)", "SPI1", "3 eksen ivme, darbe tespiti"],
    ["DS3231 RTC + AT24C32 EEPROM", "I2C3", "Pil destekli gerçek zaman, sıcaklık"],
    ["16×2 LCD + PCF8574", "I2C3", "Durum ekranı (5 V, 5V toleranslı pinler üzerinden)"],
    ["SW-520D titreşim sensörü", "EXTI (harici kesme)", "Ani sarsıntı tetikleyicisi"],
    ["HC-SR04 ultrasonik sensör", "TIM2 input capture", "Mesafe (µs hassasiyetinde süre ölçümü)"],
    ["LDR (GL5528) + 10 kΩ", "ADC1", "Ortam ışığı"],
    ["Pasif buzzer", "TIM3 PWM", "Uyarı sesi"],
    ["5V hattı gerilim bölücü", "ADC2 + analog watchdog", "Güç kesintisinin algılanması"],
    ["microSD kart modülü", "SPI2", "KKFS'nin kayıt ortamı (entegrasyon sürüyor)"],
  ], [38, 22, 40]),

  H1("3. YAPILAN ÇALIŞMALAR"),
  H2("3.1 Geliştirme Ortamı ve Temel Altyapı"),
  P("Geliştirme STM32CubeIDE ve STM32CubeMX ile yapılmış, saat yapılandırması harici 8 MHz kristal üzerinden 168 MHz'e ayarlanmıştır. Projenin tüm geçmişi **Git** ile tutulmakta; her konu ayrı bir dalda (branch) geliştirilip test edildikten sonra ana dala birleştirilmektedir (şu ana kadar 18 kayıt noktası, 10 konu dalı). Bu aşamada sonraki bütün çalışmaların temelini oluşturan şu yapılar kurulmuştur:"),
  B("**Hata ayıklama çıktısı:** printf çıktısı, ITM/SWO hattı üzerinden ek donanım olmadan bilgisayara yönlendirildi."),
  B("**Buton titreşimi (debounce):** Basit zaman kontrolünün bırakma anındaki titreşimi kaçırdığı ölçümle gösterildi; yerine \"sinyal 20 ms boyunca sabit kaldı mı?\" ilkesine dayanan bir filtre yazıldı."),
  B("**Zamanlayıcı kesmesi:** TIM6, 1 ms'lik sistem kalp atışı olarak yapılandırıldı. Ana döngü bilerek 2 saniye bekletildiğinde bile kesme tabanlı işlerin aksamadan sürdüğü deneyle gösterildi."),
  B("**PWM:** Buzzer sesi işlemci yerine TIM3 donanımı tarafından üretilmektedir."),

  H2("3.2 Sensörlerin Entegrasyonu"),
  P("Proje formunda belirtilen bütün sensörler çalışır hale getirilmiştir. Her sensör, farklı bir donanım birimini ve haberleşme yöntemini öğrenmek amacıyla bilinçli olarak farklı bir arayüzle bağlanmıştır (Tablo 3)."),
  tcap("**Tablo 3.** Sensör entegrasyonu ve karşılaşılan mühendislik sorunları"),
  table(["Sensör", "Sonuç", "Karşılaşılan sorun ve çözümü"], [
    ["LIS3DSH ivmeölçer (SPI)", "Kimlik 0x3F; düz konumda Z ≈ 1015 mg", "İlk okumada 0xFF geliyordu. Sebebi: SPI birimi ilk işlemde açıldığı için saat hattı seçim sinyalinden sonra seviye değiştiriyor, çip bir bit kayıyordu. SPI önceden etkinleştirilerek çözüldü."],
    ["DS3231 RTC (I2C)", "Saniye hassasiyetinde zaman; kart kapalıyken de sayıyor", "Saatin geçerliliği OSF bayrağıyla kontrol ediliyor; yalnızca geçersizse derleme zamanına ayarlanıyor. Elektrik kesintisi testi başarılı."],
    ["16×2 LCD (I2C)", "Tarih, saat ve ivme ekranda", "LCD 5 V ile çalışıyor; I2C hatları için 5V toleranslı (FT) pinler seçilerek seviye dönüştürücü ihtiyacı ortadan kaldırıldı. Sürücü kütüphane kullanılmadan yazıldı."],
    ["SW-520D (EXTI)", "Sarsıntının şiddeti kenar sayısıyla ölçülüyor", "Okuma ile sıfırlama arasında kesme gelirse sayım kaybolabilir; kritik bölge (kesmeleri kısa süre kapatma) ile çözüldü."],
    ["HC-SR04 (input capture)", "±1 cm doğruluk", "Engel yokken sensör ~148 ms'lik geçersiz darbe üretiyor; 25 ms üstü \"menzil dışı\" olarak işaretleniyor (veri doğrulama)."],
    ["LDR (ADC)", "Karanlık ≈ 470, oda ≈ 1650, fener ≈ 3900 (/4095)", "Ölçülen değerden geri hesaplanan LDR direnci (~15 kΩ) üreticinin verdiği 10–20 kΩ aralığıyla uyumlu."],
  ], [20, 26, 54]),

  H2("3.3 Flash Bellek Deneyi ve Depolama Kararı"),
  P("Dosya sistemini tasarlamadan önce flash belleğin davranışı STM32'nin kendi dahili flash'ı üzerinde ölçülmüştür. Ölçümde, kod çalıştırmadan her saat tikinde artan **DWT döngü sayacı** ile yazılımla sayılan milisaniye sayacı aynı anda kullanılmıştır (Tablo 4)."),
  tcap("**Tablo 4.** Dahili flash deneyi sonuçları"),
  table(["Adım", "Okunan değer", "Gözlem"], [
    ["128 KB sektör silme", "0xFF", "DWT: **1123 ms** — yazılım sayacı: yalnızca 1 ms"],
    ["0xF0 yazma", "0xF0", "Yazma, bitleri 1 → 0 yapabiliyor"],
    ["Üstüne 0x0F yazma", "**0x00**", "0 → 1 yapılamıyor; sonuç eski ve yeni değerin AND'i"],
  ], [26, 18, 56]),
  P("Program kodu da aynı flash'ta bulunduğu için silme sırasında işlemci komut okuyamamakta ve **1,1 saniye boyunca tamamen donmaktadır**; bu sürede kesmeler de çalışmamıştır (LED'ler durmuş, susturulamayan buzzer çalmaya devam etmiştir). Kayıtların dahili flash'a yazılması bu yüzden G6 gereksinimini ihlal eder; kara kutu, tam da kaza anında bir saniye kör kalabilir. Bu ölçüm, **kayıtların harici bir bellekte tutulması** kararının dayanağıdır."),

  H2("3.4 KKFS: Kara Kutu Dosya Sistemi"),
  P("KKFS'nin temel ilkesi, flash'ın kurallarından doğrudan türetilmiştir: **\"Asla eski verinin üstüne yazma, her zaman bir sonraki boş yere ekle.\"** Bellek; bir süper blok ve 4 KB'lık segmentlerden oluşan dairesel bir günlük (log) olarak düzenlenmiştir (Şekil 2). Her kayıt sabit 32 byte'tır; bu boyut, bir flash sayfasına (256 B) tam 8 kayıt sığmasını ve kayıtların hiçbir zaman sayfa sınırını aşmamasını sağlar. Kaydın son 4 byte'ı, STM32'nin donanım CRC birimiyle birebir aynı sonucu veren bir CRC32'dir."),
  figure("sekil2.png", 2100, 840, BODY),
  caption("**Şekil 2.** KKFS: (a) dairesel bellek yerleşimi, (b) segment yapısı, (c) açılış algoritması"),
  P("Tasarımın öne çıkan özellikleri şunlardır:"),
  B("**Güç kesintisine dayanıklılık:** Açılışta RAM'deki hiçbir bilgiye güvenilmez; gerçek durum flash taranarak bulunur. CRC'si tutmayan (yarım kalmış) kayıtlar atlanır. Segment durumu yalnızca bit düşürerek (0xFF → 0x7F → 0x3F) güncellenir; bu, silme gerektirmeyen tek adımlık bir işlemdir."),
  B("**Kendiliğinden yıpranma dengesi:** Segmentler sırayla ve dairesel kullanıldığı için her sektör tur başına tam bir kez silinir; ek bir algoritmaya gerek kalmaz. 8 MB'lık bir bellekte 10 Hz kayıt ile sektör başına silme ömrü ≈ 82 yıl olarak hesaplanmıştır."),
  B("**İndekssiz zaman sorgusu:** Her segment başlığı ilk kaydın zamanını içerdiği için başlangıç noktası **ikili arama** ile bulunur. Ayrı bir indeks yapısı tutulmaz."),
  B("**Donanımdan bağımsızlık:** KKFS belleğe yalnızca üç fonksiyonluk bir arayüz (oku, yaz, sil) üzerinden erişir. Böylece aynı kod hem bilgisayarda bir flash simülatörü üzerinde test edilebilmekte hem de değiştirilmeden karta taşınabilmektedir."),

  H2("3.5 Kesmeler ile Ana Döngü Arasındaki Tampon"),
  P("Sensör kesmeleri ile belleğe yazan ana döngü, 64 kayıtlık bir **tek üretici – tek tüketici (SPSC)** dairesel tampon ile ayrılmıştır. Her değişkeni yalnızca bir taraf değiştirdiği için kilit gerekmemekte; derleyicinin işlem sırasını değiştirmesi bellek bariyerleriyle engellenmektedir. Tampon dolarsa kayıtlar sessizce kaybolmaz, bir sayaçla raporlanır."),

  H2("3.6 Güç Kesintisinin Algılanması"),
  P("Elektriğin gittiği anı olabildiğince erken yakalamak için işlemcinin kendi 3 V beslemesi yerine **5V hattı** izlenmektedir; çünkü kart üzerindeki regülatör 3 V'u sonuna kadar sabit tuttuğu için 3 V hattındaki düşüş ancak son anda görülür. 5V hattı bir gerilim bölücüyle ADC2'ye bağlanmış ve ADC'nin **analog watchdog** özelliği kullanılmıştır: karşılaştırmayı donanım yapar, işlemci yalnızca eşik aşıldığında kesme alır."),
  P("Geliştirme sırasında yapılan ölçümler tasarımdaki bir varsayımı düzeltmiştir: kartın \"5V\" hattı, karttaki koruma diyotu nedeniyle gerçekte **≈ 4,15–4,3 V**'tur ve ilk seçilen 4,4 V eşiği açılışta yanlış alarma yol açmıştır. Ayrıca tek bir ADC örneğindeki mikrosaniyelik düşüşlerin alarm ürettiği görülmüştür. Sorunlar şu şekilde giderilmiştir: eşik 3,6 V'a indirilmiş, alarm **3 ms boyunca doğrulanmadan** kesinleşmeyecek şekilde filtrelenmiş ve geri dönüş için 3,7 V **histerezis** eklenmiştir. Son testte sakin durumda **sıfır yanlış alarm** alınmış, kasıtlı olarak yapılan iki kesintinin ikisi de algılanmıştır."),

  H1("4. TEST VE DOĞRULAMA"),
  P("Bütün ölçüm ve testler; tarih, kod sürümü (Git commit), ortam, yöntem ve ham çıktı dosyasıyla birlikte proje deposundaki bir **test kayıt defterinde** tutulmaktadır. Böylece her sonuç, aynı sürüme dönülerek birebir tekrarlanabilmektedir. Özet Tablo 5'te verilmiştir."),
  tcap("**Tablo 5.** Test ve ölçüm sonuçlarının özeti"),
  table(["#", "Test / ölçüm", "Sonuç"], [
    ["D1", "Dahili flash silme deneyi", "128 KB silme 1123 ms, işlemci donuyor"],
    ["T1", "KKFS birim testleri (format, mount, ekleme senaryoları)", "Tüm senaryolar geçti"],
    ["T2", "**10.000 rastgele elektrik kesintisi**", "**0 ihlal** — 1.452.064 kayıt, 11.751 yarım kayıt doğru atlandı"],
    ["T3", "Mutasyon testi (testin kendisinin doğrulanması)", "Bilerek eklenen hata yakalandı (5.658 ihlal)"],
    ["T4", "Zaman sorgusu (ikili arama), 8 MB dolu bellek", "11 başlık okuma (doğrusal arama: 2.047)"],
    ["T5", "Tampon boyutu, en kötü durum simülasyonu", "En yüksek doluluk 40/64, 0 kayıp"],
    ["T2c", "Tüm testlerin farklı derleyici/mimaride tekrarı", "199/199, bütün sayılar birebir aynı"],
    ["D5–D6", "LDR ve 5V hattı ölçümleri, ADC kalibrasyonu", "ADC ile multimetre arasında ≈ %1 fark"],
    ["T10", "Güç kesintisi algılama", "0 yanlış alarm; 2/2 kesinti algılandı"],
  ], [9, 46, 45]),

  H2("4.1 10.000 Rastgele Elektrik Kesintisi Testi"),
  P("Projenin ana iddiasını sınayan bu testte, flash belleğin kurallarını (AND ile yazma, sektör silme, sayfa sınırı) birebir uygulayan bir simülatör kullanılmıştır. Simülatör, rastgele seçilen bir anda elektriği keser; o anda yapılmakta olan yazma ya da silme işlemi **yarım kalır** (bitlerin yalnızca bir kısmı değişir). Her kesintiden sonra sistem yeniden açılmış ve flash, KKFS'nin kodundan bağımsız bir **denetçi** tarafından taranarak beş kural kontrol edilmiştir:"),
  B("**K1:** Açılış her zaman başarılı olmalıdır."),
  B("**K2:** Kaydedildiği bildirilen hiçbir kayıt kaybolmamalı, sıra numaralarında boşluk olmamalıdır."),
  B("**K3:** Bozuk ya da eski hiçbir kayıt geçerli kabul edilmemelidir."),
  B("**K4:** Açılıştan sonra sıra numarası, son geçerli kayıttan devam etmelidir."),
  B("**K5:** Okuma arayüzü, denetçinin bulduğu kayıtların aynısını aynı sırayla vermelidir."),
  P("10.000 kesinti boyunca **1.452.064 kayıt** yazılmış, dairesel günlük **11.508 segment** boyunca defalarca başa sarmış ve **11.751 kayıt** kesinti nedeniyle yarım kalmıştır. Beş kuralın hiçbirinde **tek bir ihlal görülmemiştir**."),
  P("Bir testin \"sıfır hata\" sonucunun anlamlı olabilmesi için o testin gerçek hataları yakalayabildiğinin gösterilmesi gerekir. Bu amaçla koda bilerek bir hata eklenmiştir (**mutasyon testi**). İlk denemede testin bu hatayı kaçırdığı görülmüş ve testteki kör nokta tespit edilip giderilmiştir; düzeltilmiş test aynı hatayı **5.658 ihlalle** yakalamıştır. Böylece doğrulama yönteminin kendisi de doğrulanmıştır."),

  H1("5. PLAN DEĞİŞİKLİKLERİ VE KARŞILAŞILAN SORUNLAR"),
  P("Tasarımda kayıt ortamı olarak, silme işlemini işlemciyi durdurmadan kendi içinde yapan **W25Q SPI flash** modülü öngörülmüştü. Bu modül piyasada bulunamadığı için kayıt ortamı olarak **microSD kart** seçilmiştir. KKFS'nin donanımdan bağımsız arayüzü sayesinde dosya sisteminin kodu değişmemektedir: SD kart, flash kurallarını yazılımla taklit eden ince bir adaptör katmanı aracılığıyla ham blok aygıtı olarak kullanılacaktır. Bu sayede 10.000 kesinti testinin sonuçları geçerliliğini korumakta, ayrıca aynı kart üzerinde FatFs ile karşılaştırma yapılabilmektedir. SD kartın kendi iç denetleyicisi bulunduğu için yıpranma dengesinin ölçümü simülasyon üzerinde yapılacak ve bu durum final raporunda açıkça belirtilecektir."),
  P("Breadboard üzerindeki temas dirençleri ve dizüstü bilgisayarın USB çıkışındaki dalgalanmalar, güç algılama eşiklerinin geliştirme düzeneğine göre ayarlanmasını gerektirmiştir. Final düzenekte (harici 5 V kaynak, Schottky diyot ve sağlam bağlantılar) eşikler yükseltilecek ve testler tekrarlanacaktır."),

  H1("6. KALAN ÇALIŞMALAR VE TAKVİM"),
  tcap("**Tablo 6.** Teslim tarihine (3 Aralık 2026) kadar iş planı"),
  table(["Tarih", "Çalışma"], [
    ["18–21 Kasım", "SD kart adaptörü ve SPI sürücüsü; KKFS'nin karta taşınması, ilk gerçek kayıtlar"],
    ["22–25 Kasım", "Ana yazılım: sensörler → tampon → KKFS; olay öncesi/sonrası kayıt; LCD üzerinden sorgu. Kondansatörlü ayakta tutma devresi ve kesinti anındaki süre ölçümü"],
    ["26–28 Kasım", "Arduino ve röle ile gerçek donanımda otomatik elektrik kesme testi (≥ 500 kesinti); KKFS – FatFs hız karşılaştırması"],
    ["29 Kasım – 2 Aralık", "Final raporu, sunum, cihazın kutulanması ve demo provası"],
  ], [24, 76]),

  H1("7. SONUÇ"),
  P("Ara rapor dönemi itibarıyla projenin sensör, haberleşme ve dosya sistemi katmanları tamamlanmıştır. Projenin temel iddiası olan güç kesintisine dayanıklılık, KKFS'nin 10.000 rastgele kesinti altında sıfır veri kaybıyla çalışması ve test yönteminin mutasyon testiyle doğrulanmasıyla simülasyon düzeyinde gösterilmiştir. Bundan sonraki aşamada aynı iddia gerçek donanım üzerinde, SD kart ve otomatik elektrik kesme düzeneğiyle sınanacaktır. Tasarım sürecinde yapılan ölçümlerin (dahili flash'ın silme davranışı, 5V hattının gerçek değeri) birden fazla tasarım kararını yönlendirmiş olması, ölçüme dayalı bir mühendislik yaklaşımının izlendiğini göstermektedir."),

  H1("KAYNAKLAR"),
  P("[1] STMicroelectronics, _RM0090: STM32F405/415, STM32F407/417, STM32F427/437 and STM32F429/439 Reference Manual_."),
  P("[2] STMicroelectronics, _LIS3DSH: MEMS digital output motion sensor, Datasheet_."),
  P("[3] Analog Devices (Maxim Integrated), _DS3231: Extremely Accurate I²C-Integrated RTC/TCXO/Crystal, Datasheet_."),
  P("[4] Winbond Electronics, _W25Q64JV: 3V 64M-bit Serial Flash Memory, Datasheet_."),
  P("[5] SD Association, _SD Specifications Part 1: Physical Layer Simplified Specification_."),
  P("[6] M. Rosenblum, J. K. Ousterhout, \"The Design and Implementation of a Log-Structured File System,\" _ACM Transactions on Computer Systems_, vol. 10, no. 1, 1992."),
  P("[7] C. Lee, D. Sim, J. Hwang, S. Cho, \"F2FS: A New File System for Flash Storage,\" _13th USENIX Conference on File and Storage Technologies (FAST '15)_, 2015."),
  P("[8] ARM Limited, _littlefs: A little fail-safe filesystem designed for microcontrollers_, github.com/littlefs-project/littlefs."),
];

/* ---------- BELGE ---------- */
const doc = new Document({
  creator: "İbrahim Mert Akbaş",
  title: "Design Project Ara Rapor - Mini Kara Kutu",
  styles: {
    default: { document: { run: { font: FONT, size: 24 } } },
    paragraphStyles: [
      { id: "Heading1", name: "Heading 1", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FONT, size: 28, bold: true, color: BLUE },
        paragraph: { spacing: { before: 360, after: 160 }, keepNext: true, keepLines: true, outlineLevel: 0 } },
      { id: "Heading2", name: "Heading 2", basedOn: "Normal", next: "Normal", quickFormat: true,
        run: { font: FONT, size: 25, bold: true, color: "1F5A94" },
        paragraph: { spacing: { before: 240, after: 100 }, keepNext: true, keepLines: true, outlineLevel: 1 } },
    ],
  },
  numbering: {
    config: [{
      reference: "madde",
      levels: [{ level: 0, format: LevelFormat.BULLET, text: "•", alignment: AlignmentType.LEFT,
        style: { paragraph: { indent: { left: 540, hanging: 270 } } } }],
    }],
  },
  sections: [
    {
      properties: { page: { size: { width: 11906, height: 16838 }, margin: { top: 1418, bottom: 1418, left: 1418, right: 1418 } } },
      children: kapak,
    },
    {
      properties: { page: { size: { width: 11906, height: 16838 }, margin: { top: 1418, bottom: 1418, left: 1418, right: 1418 },
        pageNumbers: { start: 1 } } },
      footers: { default: new Footer({ children: [new Paragraph({ alignment: AlignmentType.CENTER,
        children: [new TextRun({ children: [PageNumber.CURRENT], size: 20, font: FONT })] })] }) },
      children: icerik,
    },
  ],
});

const out = process.argv[2] || path.join(__dirname, "ara_rapor.docx");
Packer.toBuffer(doc).then((buf) => { fs.writeFileSync(out, buf); console.log("yazildi:", out); });
