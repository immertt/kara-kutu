// Final raporu üretir:  node rapor.js [cikti.docx]   (gereken paket: npm install docx)
const fs = require("fs");
const path = require("path");
const {
  Document, Packer, Paragraph, TextRun, Table, TableRow, TableCell, ImageRun,
  AlignmentType, HeadingLevel, WidthType, ShadingType, BorderStyle, LevelFormat,
  Footer, PageNumber, TableLayoutType, VerticalAlign, TableOfContents, ExternalHyperlink,
} = require("docx");

const FONT = "Times New Roman";
const BODY = 9070;           // A4 genişlik 11906 - 2 x 1418 kenar boşluğu
const BLUE = "0B3D6E";

/* ---------- yardımcılar ---------- */
// "**kalın**" ve "~italik~" işaretlerini TextRun'lara çevirir
function runs(text, base = {}) {
  return text.split(/(\*\*[^*]+\*\*|~[^~]+~)/g).filter(Boolean).map((t) => {
    if (t.startsWith("**")) return new TextRun({ text: t.slice(2, -2), ...base, bold: true });
    if (t.startsWith("~")) return new TextRun({ text: t.slice(1, -1), ...base, italics: true });
    return new TextRun({ text: t, ...base });
  });
}
const P = (text, opt = {}) => new Paragraph({
  children: runs(text), alignment: AlignmentType.JUSTIFIED, spacing: { after: 120, line: 300 }, ...opt,
});
const H1 = (t) => new Paragraph({ text: t, heading: HeadingLevel.HEADING_1 });
const H2 = (t) => new Paragraph({ text: t, heading: HeadingLevel.HEADING_2 });
const liste = (reference, instance = 0) => (text) => new Paragraph({
  children: runs(text), numbering: { reference, level: 0, instance },
  alignment: AlignmentType.JUSTIFIED, spacing: { after: 60, line: 288 },
});
const B = liste("madde");
const K = (text) => new Paragraph({
  children: runs(text), indent: { left: 440, hanging: 440 }, alignment: AlignmentType.LEFT, spacing: { after: 80, line: 276 },
});
const caption = (t) => new Paragraph({
  children: runs(t, { size: 20 }), alignment: AlignmentType.CENTER, spacing: { before: 60, after: 200 },
});
const tcap = (t) => new Paragraph({
  children: runs(t, { size: 20 }), alignment: AlignmentType.LEFT, spacing: { before: 160, after: 60 }, keepNext: true, keepLines: true,
});
const sonra = () => new Paragraph({ children: [], spacing: { after: 60, line: 120 } });   // tablodan sonra boşluk

const border = { style: BorderStyle.SINGLE, size: 4, color: "9AAFC7" };
const borders = { top: border, bottom: border, left: border, right: border };

function table(headers, rows, widths, bolunur = false) {
  const sum = widths.reduce((a, b) => a + b, 0);
  const w = widths.map((x) => Math.round((x / sum) * BODY));
  w[w.length - 1] += BODY - w.reduce((a, b) => a + b, 0);
  const cell = (txt, i, head, bagli) => new TableCell({
    width: { size: w[i], type: WidthType.DXA }, borders,
    shading: head ? { fill: BLUE, type: ShadingType.CLEAR, color: "auto" } : undefined,
    margins: { top: 50, bottom: 50, left: 90, right: 90 },
    verticalAlign: VerticalAlign.CENTER,
    children: [new Paragraph({
      children: runs(String(txt), head ? { size: 20, color: "FFFFFF", bold: true } : { size: 20 }),
      spacing: { after: 0, line: 252 }, keepNext: bagli,
    })],
  });
  const kisa = !bolunur && rows.length <= 9;      // kısa tablolar sayfada bölünmesin
  return new Table({
    width: { size: BODY, type: WidthType.DXA }, columnWidths: w, layout: TableLayoutType.FIXED,
    rows: [
      new TableRow({ tableHeader: true, cantSplit: true, children: headers.map((h, i) => cell(h, i, true, true)) }),
      ...rows.map((r, ri) => new TableRow({ cantSplit: true, children: r.map((c, i) => cell(c, i, false, kisa && ri < rows.length - 1)) })),
    ],
  });
}

function boyut(file) {              // PNG / JPEG piksel boyutu
  const b = fs.readFileSync(file);
  if (file.endsWith(".png")) return [b.readUInt32BE(16), b.readUInt32BE(20)];
  for (let i = 2; i < b.length;) {
    const m = b[i + 1], n = b.readUInt16BE(i + 2);
    if (m >= 0xC0 && m <= 0xC3) return [b.readUInt16BE(i + 7), b.readUInt16BE(i + 5)];
    i += 2 + n;
  }
  throw new Error(file);
}
function figure(ad, widthDxa, alt) {
  const file = path.join(__dirname, "sekiller", ad);
  const [w, h] = boyut(file);
  const px = Math.round(widthDxa / 15);
  return new Paragraph({
    alignment: AlignmentType.CENTER, spacing: { before: 120, after: 0 }, keepNext: true,
    children: [new ImageRun({
      type: ad.endsWith(".png") ? "png" : "jpg", data: fs.readFileSync(file),
      transformation: { width: px, height: Math.round(px * h / w) },
      altText: { title: ad, description: alt, name: ad },
    })],
  });
}

const blank = (n = 1) => Array.from({ length: n }, () => new Paragraph({ children: [], spacing: { after: 0 } }));
const centered = (t, size, bold = false, after = 120, color) => new Paragraph({
  alignment: AlignmentType.CENTER, spacing: { after }, children: [new TextRun({ text: t, size, bold, color, font: FONT })],
});

/* ---------- KAPAK ---------- */
const kapak = [
  centered("T.C.", 26, true, 60),
  centered("ERCİYES ÜNİVERSİTESİ", 26, true, 60),
  centered("MÜHENDİSLİK FAKÜLTESİ", 26, true, 60),
  centered("BİLGİSAYAR MÜHENDİSLİĞİ BÖLÜMÜ", 26, true, 60),
  ...blank(5),
  centered("DESIGN PROJECT", 32, true, 120, BLUE),
  centered("FİNAL RAPORU", 32, true, 600, BLUE),
  centered("Güç Kesintisine Dayanıklı Veri Kayıt Cihazı", 36, true, 80),
  centered("(Mini Kara Kutu)", 32, false, 600),
  ...blank(5),
  centered("Hazırlayan", 24, true, 60),
  centered("İbrahim Mert AKBAŞ", 24, false, 40),
  centered("1030510753", 24, false, 300),
  centered("Danışman", 24, true, 60),
  centered("Dr. Öğr. Üyesi Fehim KÖYLÜ", 24, false, 300),
  ...blank(4),
  centered("Kayseri, Ocak 2027", 24, false, 0),
];

const icindekiler = [
  new Paragraph({ children: [new TextRun({ text: "İÇİNDEKİLER", bold: true, size: 28, color: BLUE, font: FONT })], spacing: { after: 200 } }),
  new TableOfContents("İçindekiler", { hyperlink: true, headingStyleRange: "1-2" }),
];

/* ---------- İÇERİK ---------- */
const icerik = [
  H1("ÖZET"),
  P("Bu projede, elektrik herhangi bir anda kesilse bile kaydettiği veriyi kaybetmeyen bir veri kayıt cihazı (mini kara kutu) geliştirilmiştir. Cihaz STM32F407 mikrodenetleyicisi üzerinde çalışır; ivme, titreşim, mesafe, ışık ve sıcaklık verilerini saniyede 10 kez, tarih ve saat damgasıyla microSD karta kaydeder. Bir darbe algıladığında, darbeden 2 saniye önceki ve 2 saniye sonraki ivmeyi ayrıca 100 Hz hızla saklar."),
  P("Projenin özgün kısmı, bu iş için sıfırdan yazılan **KKFS (Kara Kutu Dosya Sistemi)**’dir. KKFS eski kayıtları hiç değiştirmez, her yeni kaydı CRC32 ile mühürleyip sona ekler ve açılışta kaldığı yeri belleğin kendisinden bulur. Elektrik gittiğinde cihazı kısa süre ayakta tutan kondansatörlü bir devre, son kayıtların yazılmasına zaman tanır."),
  P("KKFS, bilgisayar simülasyonunda **10.000 rastgele elektrik kesintisine** maruz bırakılmış, 1.452.064 kaydın hiçbiri kaybolmamış ve hiçbir bozuk kayıt geçerli sayılmamıştır. Test, 10 farklı rastgelelik başlangıcı ve üç bellek modeliyle toplam **300.000 kesintiye** genişletilmiş, sonuç değişmemiştir. Yazılan bloğun tümüyle bozulduğu en kötü varsayımda kayıt kaybolabilmekte, ancak bozuk veri yine geçerli sayılmamaktadır. Gerçek donanımda, röleyle yapılan **171 elektrik kesintisinin 171’inde** cihaz güç kaybını kaydetmiş, yeniden açılmış ve kayıtlarda boşluk oluşmamıştır. Aynı kalıcılık güvencesiyle çalışan hazır FatFs dosya sistemine göre KKFS, gerçek kartta yaklaşık **1,8 kat** hızlıdır."),
  P("**Anahtar kelimeler:** gömülü sistemler, STM32, günlük yapılı dosya sistemi, güç kesintisi, veri bütünlüğü, CRC, microSD"),

  /* ================= 1 ================= */
  H1("1. GİRİŞ"),
  H2("1.1 Problem"),
  P("Bir kayıt cihazının verisine en çok ihtiyaç duyulan an, çoğu zaman cihazın elektriğinin de kesildiği andır: kaza, düşme ya da arıza. Gömülü sistemlerde veri kaydının en zayıf noktası da budur. Elektrik, belleğe yazma işleminin ortasında kesilirse o an yazılan veri yarım kalır. Dosya boyu ve yer bilgisi gibi tabloları sabit bir yerde güncelleyen dosya sistemlerinde, yarım kalan bir tablo güncellemesi yalnızca son kaydı değil, daha önce yazılmış veriyi de erişilmez hale getirebilir. Yaygın uygulamalar üzerinde yapılan bir çalışma da, çökmeden sonra verinin tutarlı kalmasının kullanılan dosya sisteminin davranışına büyük ölçüde bağlı olduğunu göstermiştir [2]."),
  P("Flash belleklerin iki kısıtı işi zorlaştırır: dolu bir alan, silinmeden yeniden yazılamaz ve her alanın silinme sayısı sınırlıdır. Bu yüzden hep aynı yeri güncelleyen bir tasarım belleği hızla yıpratır."),
  H2("1.2 Amaç ve gereksinimler"),
  P("Projenin amacı, elektrik hangi anda kesilirse kesilsin **kaydedildiği bildirilmiş veriyi kaybetmeyen** ve **bozuk veriyi asla doğru diye sunmayan** bir kayıt cihazı tasarlamak, gerçeklemek ve bu iddiayı ölçerek kanıtlamaktır. Tasarımın başında ölçülebilir gereksinimler belirlenmiş (Tablo 1), kararlar bunlara dayandırılmıştır. Her gereksinimin karşılanma durumu Bölüm 6.8’de verilmiştir."),
  tcap("**Tablo 1.** Sistem gereksinimleri"),
  table(["#", "Gereksinim", "Ölçüt"], [
    ["G1", "Sürekli kayıt", "Tüm sensörler 10 Hz ile kaydedilir"],
    ["G2", "Olay kaydı", "Olaydan 2 s önce ve 2 s sonra, ivme 100 Hz"],
    ["G3", "Zaman damgası", "Elektrik kesilse bile saat korunur"],
    ["G4", "Bozulma tespiti", "Yarım kalmış hiçbir kayıt geçerli kabul edilmez"],
    ["G5", "Güç kesintisine dayanıklılık", "Kesintiden sonra en çok son birkaç yüz ms kaybolabilir"],
    ["G6", "Kesintisiz örnekleme", "Belleğe yazma ve silme, sensör okumayı durdurmaz"],
    ["G7", "Yıpranma dengesi", "Bellek sektörleri eşit oranda silinir"],
    ["G8", "Sorgulama", "Belirli bir saat aralığındaki kayıtlar hızlıca bulunur"],
  ], [8, 32, 60]),
  sonra(),

  /* ================= 2 ================= */
  H1("2. BENZER ÇÖZÜMLER VE YAKLAŞIM"),
  P("**FatFs** [4], mikrodenetleyicilerde en yaygın kullanılan hazır dosya sistemlerinden biridir. Yazdığı kart bilgisayarda doğrudan açılır. Buna karşılık FAT yapısında dosya boyu ve küme zinciri sabit yerdeki tablolarda tutulur; bu tabloların bir günlüğü ya da sağlama toplamı yoktur. Verinin karta gerçekten geçmesi için her kayıttan sonra ~f_sync~ çağrılması gerekir."),
  P("**littlefs** [5], mikrodenetleyiciler için güç kesintisine dayanıklı olacak biçimde tasarlanmış genel amaçlı bir dosya sistemidir; verinin üstüne yazmak yerine yeni kopya oluşturur. **Günlük yapılı dosya sistemi** fikri ise Rosenblum ve Ousterhout’un çalışmasına dayanır [1]: bütün değişiklikler tek bir günlüğün sonuna eklenir. Flash bellekler için geliştirilen F2FS de bu fikri kullanır [6]."),
  P("Kara kutunun ihtiyacı genel amaçlı bir dosya sisteminden çok daha dardır: tek bir kayıt akışı vardır, kayıtlar sabit boyutludur, hiç değiştirilmez ve en eskiler zamanla silinebilir. Bu projede, yalnızca bu ihtiyaca göre tasarlanmış küçük bir günlük yapılı sistem yazılmıştır. Bu seçim üç şey sağlar: ayrıca güncellenen bir tablo olmadığı için kesintide bozulacak bir tablo da yoktur; kod küçük olduğundan kesinti davranışı sistemli biçimde sınanabilir; dosya sisteminin iç işleyişi proje kapsamında baştan sona öğrenilir. Bedeli, KKFS’nin genel amaçlı olmaması ve kartın bilgisayarda doğrudan açılamamasıdır. KKFS ile FatFs’in ölçümlü karşılaştırması Bölüm 6.6’dadır; littlefs ile ölçümlü karşılaştırma yapılmamıştır."),

  /* ================= 3 ================= */
  H1("3. DONANIM"),
  H2("3.1 Genel yapı"),
  P("Sistemin blok diyagramı Şekil 1’de, kurulan düzenek Şekil 2’de, kullanılan birimler Tablo 2’dedir. Merkezde STM32F407G-DISC1 geliştirme kartı bulunur. İvmeölçer kartın üzerindedir, diğer birimler breadboard üzerinden bağlanmıştır."),
  figure("sekil1.png", BODY, "Sistemin blok diyagramı: sensörler, STM32F407, microSD kart ve güç kesintisi alt sistemi"),
  caption("**Şekil 1.** Sistemin blok diyagramı"),
  figure("foto_duzenek.jpg", 7300, "Kurulan düzeneğin üstten görünümü"),
  caption("**Şekil 2.** Kurulan düzenek. Solda kara kutu (kart, LCD, sensörler, SD modülü), sağda güç tutma devresi ile kesinti testini yapan Arduino Nano ve röle"),
  tcap("**Tablo 2.** Donanım birimleri ve bağlantıları"),
  table(["Birim", "Arayüz", "Pinler", "Görev"], [
    ["LIS3DSH ivmeölçer [8] (kart üzerinde)", "SPI1", "PA5–PA7, PE3", "3 eksen ivme, darbe algılama"],
    ["microSD modülü (HW-125), 8 GB kart", "SPI2", "PB13–PB15, PD8", "KKFS’nin kayıt ortamı"],
    ["DS3231 gerçek zaman saati [9]", "I2C3", "PA8, PC9", "Pil destekli saat, sıcaklık"],
    ["16×2 LCD (PCF8574)", "I2C3", "PA8, PC9", "Durum ekranı"],
    ["HC-SR04 ultrasonik sensör", "TIM2 giriş yakalama", "PB11, PA15", "Mesafe"],
    ["SW-520D titreşim sensörü", "Harici kesme", "PB12", "Sarsıntı sayacı"],
    ["LDR (GL5528) + 10 kΩ", "ADC1", "PC2", "Ortam ışığı"],
    ["Pasif buzzer", "TIM3 PWM", "PC6", "Uyarı sesi"],
    ["Besleme gerilimi bölücüsü", "ADC2 + analog watchdog", "PC1", "Kesintinin algılanması"],
  ], [33, 22, 19, 26]),
  sonra(),
  figure("foto_moduller.jpg", 5700, "Breadboard üzerinde microSD modülü, DS3231 ve HC-SR04"),
  caption("**Şekil 3.** Ana breadboard. Soldan sağa: microSD modülü, DS3231 saat modülü, HC-SR04 mesafe sensörü"),
  H2("3.2 Sensörler"),
  P("Her sensör çalıştırılırken ölçülen değer, beklenen değerle karşılaştırılmıştır. İvmeölçer düz konumda yaklaşık 1 g, LDR oda ışığında üreticinin verdiği aralıkta (yaklaşık 15 kΩ) sonuç vermiştir. Geçerli olmayan ölçümler kayda sayı gibi yazılmaz: mesafe sensörü menzilinde cisim yoksa ya da saat okunamıyorsa kayda bir “geçersiz” bayrağı konur. Böylece kaydı inceleyen kişi, ölçülmüş değer ile bilinmeyeni ayırt edebilir."),
  H2("3.3 Kayıt ortamının seçimi"),
  P("İlk soru, kayıtların mikrodenetleyicinin kendi flash belleğinde tutulup tutulamayacağıydı. Yapılan deneyde 128 KB’lık bir sektörün silinmesi **1.123 ms** sürmüş, program da aynı bellekten çalıştığı için bu sürede işlemci tamamen durmuştur. Kara kutunun kaza anında bir saniyeden uzun süre kör kalması G6 gereksinimini ihlal edeceğinden harici bellek kullanılmıştır."),
  P("Tasarımda önce W25Q serisi bir SPI flash öngörülmüştü. Modül temin edilemediği için microSD karta geçilmiştir. KKFS belleğe yalnızca “oku, yaz, sil” işlevlerinden oluşan bir arayüzle eriştiğinden dosya sisteminin kodu değişmemiş, araya SD kartı flash gibi gösteren ince bir adaptör eklenmiştir."),
  H2("3.4 Güç tutma devresi"),
  P("Elektrik kesildiğinde cihazın son kayıtları yazabilmesi için kısa bir süre daha çalışması gerekir. Bu enerjiyi üç adet 3300 µF kondansatör sağlar (Şekil 4 ve Şekil 5). Devrenin çalışması şöyledir:"),
  B("**D1 diyotu**, kondansatördeki enerjinin kaynağa geri akmasını engeller. Kesinti algılama ucu (PC1) diyottan ~önce~ alınmıştır. Elektrik gidince bu nokta hemen sıfıra iner, kart ise kondansatörden çalışmaya devam eder; böylece kesinti, gerilim düşmeden önce fark edilir."),
  B("**100 Ω direnç**, kondansatörlerin kaynağı zorlamadan dolmasını sağlar. **D2 diyotu**, boşalırken bu direnci devre dışı bırakır."),
  B("**1 kΩ direnç**, giriş noktasını toprağa boşaltır. İlk denemede bu direnç yoktu ve giriş gerilimi kesintiden sonra düşmemişti; en olası neden D1’in çok küçük ters kaçak akımıdır. Direnç eklendikten sonra giriş, ilk ölçümden (8 ms) itibaren 0 V görülmüştür."),
  figure("sekil3.png", BODY, "Güç tutma devresinin şeması"),
  caption("**Şekil 4.** Güç tutma ve kesinti algılama devresi (röle yalnızca test düzeneğine aittir)"),
  figure("foto_guc.jpg", 4900, "Üç kondansatör, diyotlar, dirençler ve Arduino Nano"),
  caption("**Şekil 5.** Güç tutma devresi: 3 × 3300 µF kondansatör, diyotlar ve dirençler; sağda testi yöneten Arduino Nano"),
  P("Boşalma eğrisinden hesaplanan toplam sığa 9.985–10.011 µF’tır; etiket değeri olan 9.900 µF ile uyumludur."),

  /* ================= 4 ================= */
  H1("4. YAZILIM"),
  H2("4.1 Kesmeler ve ana döngü"),
  P("Yazılımın temel kuralı, zamanı kritik işleri yavaş işlerden ayırmaktır (Şekil 6). Sensör örnekleme, 1 ms’de bir çalışan TIM6 kesmesinde yapılır ve SD karta hiç dokunmaz. Karta yazma, ekran ve konsol işleri ana döngüdedir. Kart meşgul olsa bile örnekleme zamanında sürer."),
  figure("sekil4.png", BODY, "Kesme, RAM tamponları ve ana döngü arasındaki veri akışı"),
  caption("**Şekil 6.** Yazılımın veri akışı"),
  P("İki taraf arasında 64 kayıtlık bir **ring buffer** vardır. Tek bir üretici (kesme) ve tek bir tüketici (ana döngü) olduğu, her sayacı yalnızca bir taraf değiştirdiği için kilit gerekmez. Tampon dolarsa kayıtlar sessizce kaybolmaz, sayılır ve raporlanır."),
  H2("4.2 Olay kaydı"),
  P("Kesme, ivmeyi saniyede 100 kez okuyup son 5,12 saniyeyi tutan 512 örneklik bir RAM tamponuna yazar. Bir eksendeki ivme, son yaklaşık 80 ms’nin ortalamasından **500 mg’dan fazla** saparsa olay başlar. Tetikten önceki 200 örnek zaten tamponda bulunduğu için cihaz “olaydan öncesini” de kaydedebilir; ardından gelen 200 örnek de eklenir."),
  P("Eşik ölçülerek seçilmiştir: kart masada dururken art arda iki 10 Hz örnek arasındaki fark en çok 13 mg, elle eğilirken en çok 286 mg olmuştur. Yavaş hareketlerde ortalama ivmeyi takip ettiği için kartı eğmek olay sayılmaz."),
  H2("4.3 Elektrik kesintisi anı"),
  P("Besleme gerilimi ADC2 ile sürekli ölçülür. Gerilim 3,6 V’un altına indiğinde donanım (ADC’nin analog watchdog birimi [7]) kesme üretir. Kısa süreli gerilim çukurlarının yanlış alarm vermemesi için karar, gerilim **3 ms boyunca** düşük kalınca verilir. Kesinti kesinleşince örnekleme durur; ana döngü tamponda bekleyen kayıtları yazar, bir **“güç kaybı” kaydı** ekler, LCD arka ışığını kapatır ve SD karta dokunmayı bırakır. Elektrik, kart kapanmadan geri gelirse kayıt kaldığı yerden sürer; kart kapandıysa elektrik geldiğinde kendiliğinden açılır."),
  H2("4.4 SD kart hatalarından kurtulma"),
  P("Gevşek bir kablo ya da darbe SD kartın bağlantısını koparabilir. Bu durumda örnekleme RAM’de sürer, kart saniyede bir yeniden başlatılmaya çalışılır ve yarım kalan kayıttan devam edilir. Yarım kalan kaydın karta ulaşıp ulaşmadığı sıra numarasından anlaşılır; böylece aynı kayıt iki kez yazılmaz. Kartla haberleşmede SD standardının [10] CRC denetimi açılmıştır: komutlar CRC7, veri blokları her iki yönde CRC16 taşır, yolda bozulan blok en çok üç kez denenir."),
  H2("4.5 Verinin dışarı alınması ve ekran"),
  P("Mavi butona basıldığında son 60 saniyenin kayıtları bilgisayara dökülür. Her satır, kaydın kendi CRC32 değerini de taşır; bilgisayardaki Python aracı her kaydı yeniden kurup CRC’sini hesaplar, tutmayan satırı reddeder. LCD’de saat, sıcaklık ve toplam kayıt sayısı görünür (Şekil 7)."),
  figure("foto_lcd.jpg", 5200, "Çalışan cihazın LCD ekranı"),
  caption("**Şekil 7.** Çalışan cihazın durum ekranı: saat, sıcaklık ve kayıt sayısı"),

  /* ================= 5 ================= */
  H1("5. KKFS: KARA KUTU DOSYA SİSTEMİ"),
  P("KKFS’nin tek bir ana kuralı vardır: **eski verinin üstüne yazma, her zaman bir sonraki boş yere ekle.** Bellek, bir süper blok ve 4 KB’lık segmentlerden oluşan dairesel bir günlük olarak düzenlenmiştir (Şekil 8). Son segment dolunca başa dönülür ve en eski segment silinip yeniden kullanılır. Kuralın tek istisnası, dolan segmentin başlığına konan “dolu” işaretidir; bunun en kötü durumdaki etkisi Bölüm 6.2’de ölçülmüştür."),
  P("Kartta KKFS’ye 8 MB’lık bir alan ayrılmıştır. Bu alan 2.047 segment ve yaklaşık 260.000 kayıt tutar; 10 Hz’de yaklaşık **7,2 saatlik** geçmişe karşılık gelir. Alan dolunca en eski kayıtların yerini yenileri alır."),
  figure("sekil2.png", BODY, "KKFS bellek yerleşimi, segment yapısı ve açılış adımları"),
  caption("**Şekil 8.** KKFS: (a) bellek yerleşimi, (b) segmentin içi, (c) açılış adımları"),
  H2("5.1 Kayıt yapısı"),
  P("Her kayıt 32 byte’tır (Tablo 3). Son 4 byte, önceki 28 byte’ın CRC32 değeridir. Elektrik yazma sırasında kesilirse CRC tutmaz ve kayıt yok sayılır; yarım kaydı tanımak için ek bir işarete gerek kalmaz."),
  tcap("**Tablo 3.** Kayıt yapısı (32 byte)"),
  table(["Byte", "Alan", "Açıklama"], [
    ["0–1", "tip, uzunluk", "Sürekli örnek, olay başlangıcı ya da sistem kaydı; uzunluk her zaman 32"],
    ["2–3", "bayraklar", "Olay içinde, mesafe geçersiz, saat geçersiz, kesinti sırasında"],
    ["4–7", "sıra no", "Her kayıtta 1 artar; kayıp ya da tekrar buradan anlaşılır"],
    ["8–13", "zaman", "Unix zamanı (saniye) ve milisaniye"],
    ["14–19", "ivme X, Y, Z", "Ham değer, 0,06 mg çözünürlük"],
    ["20–27", "mesafe, sıcaklık, ışık, titreşim", "cm; 0,25 °C; ADC değeri; kenar sayısı (1 byte ayrılmış)"],
    ["28–31", "CRC32", "0–27. byte’ların sağlama toplamı"],
  ], [12, 30, 58]),
  sonra(),
  H2("5.2 Açılış: “En son nerede kalmıştım?”"),
  P("Elektrik kesildiğinde RAM’deki her bilgi silinir. KKFS bu yüzden açılışta hiçbir ön bilgiye güvenmez, kaldığı yeri kartın içeriğinden bulur. İlk sürüm 2.047 segment başlığının hepsini okuyordu ve gerçek kartta açılış 3 saniye sürüyordu. Segmentler sırayla kullanıldığı için en yeni segment **ikili aramayla** bulunabilir; bu yöntemle en çok 14 başlık okumak yetmektedir. Beklenmedik bir tutarsızlık görülürse eski tam taramaya dönülür: hız kaybolur, doğruluk kaybolmaz. Blok önbelleğiyle birlikte açılış süresi **3.050 ms’den 27 ms’ye** inmiştir."),
  H2("5.3 Zaman aralığı sorgusu"),
  P("Her segmentin başlığında ilk kaydının zamanı yazılıdır. Bir saat aralığı istendiğinde başlangıç segmenti yine ikili aramayla bulunur; ayrı bir indeks tutulmaz. Tamamen dolu 8 MB’lık alanda başlangıç noktası **11 başlık** okunarak bulunmuştur; sırayla arama en kötü durumda 2.047 okuma gerektirirdi."),
  H2("5.4 Yıpranma dengesi"),
  P("Segmentler sırayla kullanıldığı için her sektör tur başına bir kez silinir; ek bir algoritma gerekmez. Simülasyonda 50 tur sonunda 63 sektörün hepsi tam 50 kez silinmiştir. Rastgele 2.000 kesintinin eklendiği koşuda ise sayı 50–58 arasında değişmiştir, çünkü yarıda kalan silme işlemi aynı sektörde yeniden yapılır."),
  H2("5.5 Donanımdan bağımsızlık"),
  P("KKFS’nin kaynak kodu bilgisayarda ve kartta birebir aynıdır. Bilgisayarda bellek yerine bir simülatör bağlanır. Bir sonraki bölümdeki yüz binlerce kesintilik testleri mümkün kılan karar budur: bu kadar kesintiyi gerçek kartta yapmak haftalar sürerdi."),

  /* ================= 6 ================= */
  H1("6. TESTLER VE SONUÇLAR"),
  P("Bütün testler tarih, kod sürümü, yöntem ve ham çıktı dosyasıyla birlikte proje deposundaki test defterinde (docs/test_sonuclari.md) tutulmuştur. Bilgisayar tarafında **318 otomatik denetim** vardır ve hepsi geçmektedir. Tablo 4 başlıca sonuçları özetler."),
  tcap("**Tablo 4.** Başlıca sonuçlar"),
  table(["Test", "Ortam", "Sonuç"], [
    ["**10.000 rastgele kesinti**", "Simülasyon", "1.452.064 kayıt, **0 ihlal**"],
    ["Çok tohumlu kesinti testi", "Simülasyon", "300.000 kesinti, 51.525.694 kayıt, **0 ihlal**"],
    ["**Röleyle elektrik kesme**", "Gerçek kart", "**171 / 171** başarılı, sıra boşluğu 0"],
    ["Sürekli kayıt, 95 s", "Gerçek kart", "950 kayıt, kayıp 0, tampon en çok 1 / 64"],
    ["Olay kaydı", "Gerçek kart", "400 / 400 örnek, hepsi 10 ms aralıklı"],
    ["SD hatasından kurtarma", "Simülasyon", "9.678 hatada 120.000 / 120.000 kayıt tam ve tek"],
    ["Açılış süresi", "Gerçek kart", "3.050 ms → 27 ms"],
    ["FatFs karşılaştırması", "Gerçek kart", "Kayıt başına 1,26 ms (KKFS), 2,23 ms (FatFs)"],
    ["Son sürüm döküm doğrulaması", "Gerçek kart", "707 / 707 satırda CRC doğru, boşluk 0"],
  ], [34, 20, 46]),
  sonra(),

  H2("6.1 10.000 rastgele elektrik kesintisi testi"),
  P("Projenin ana iddiasını sınayan testtir. Flash belleğin kurallarını uygulayan bir simülatör, her turda rastgele seçilen bir anda elektriği keser. O anda süren yazma ya da silme **yarım kalır**: bitlerin yalnızca bir kısmı değişir. Test bilerek 5 segmentlik küçük bir alanda yapılmıştır; böylece günlük binlerce kez başa sarar ve en riskli durumlar (segment değişimi, silme) sık sık kesintiye denk gelir."),
  P("Her kesintiden sonra sistem yeniden açılır ve bellek, KKFS’nin kodunu kullanmayan **bağımsız bir denetçi** tarafından okunur. Denetlenen kurallar ve sonuçlar Tablo 5’tedir."),
  tcap("**Tablo 5.** 10.000 kesinti testinde denetlenen kurallar ve sonuçlar"),
  table(["Kural", "Anlamı", "İhlal"], [
    ["K1", "Sistem her kesintiden sonra açılır", "**0**"],
    ["K2", "Yazıldığı bildirilen hiçbir kayıt kaybolmaz, sıra numaralarında boşluk olmaz", "**0**"],
    ["K3", "Bozuk ya da eski hiçbir kayıt geçerli sayılmaz", "**0**"],
    ["K4", "Sıra numarası son geçerli kayıttan devam eder", "**0**"],
    ["K5", "Okuma arayüzü, denetçinin bulduğu kayıtların aynısını aynı sırayla verir", "**0**"],
    ["K6", "Hızlı açılış ile tam taramalı açılış aynı sonucu bulur", "**0**"],
  ], [10, 76, 14]),
  sonra(),
  P("10.000 kesinti boyunca **1.452.064 kayıt** yazılmış, 11.508 segment açılmış (5 segmentlik alanda yaklaşık 2.300 tur) ve **11.751 kayıt** kesinti yüzünden yarım kalmıştır. Yarım kalanların hepsi tanınıp atlanmıştır. Günlük dolunca en eski segmentin silinmesi tasarımın gereğidir ve kayıp sayılmaz; denetçi, bellekte durması gereken kayıtların eksiksiz durduğunu denetler. Test aynı tohumla birebir tekrarlanabilir; farklı bir derleyicide (GCC 6.3 ve 16.2) ve 32/64 bit farkında bütün sayılar aynı çıkmıştır."),
  P("**Test gerçekten hata yakalayabiliyor mu?** Sıfır hata, ancak test hatayı görebiliyorsa anlamlıdır. Bunu sınamak için KKFS’ye bilerek bir hata eklenmiştir (mutasyon testi): yarım kalmış kaydın üstüne yazmak. Testin ilk hali bu hatayı **kaçırmıştır**, çünkü kesintiden sonra aynı kayıt aynı içerikle yeniden yazılıyor ve hata gizleniyordu. Her turda değişen bir alan eklenince test, aynı hatayı **5.658 ihlalle** yakalamıştır. Doğru kod düzeltilmiş testte de 0 ihlal vermiştir."),

  H2("6.2 300.000 kesintiye genişletme"),
  P("Tek bir rastgelelik başlangıcı (tohum) ile alınan sonuç şansa bağlı olabilir. Ayrıca SD kart, yazarken elektriği kesilen bir bloğun ne olacağını garanti etmez; SSD’ler üzerinde yapılan bir çalışma da yarım kalan ve bozulan yazmalar gözlemiştir [3]. Bu yüzden test 10 farklı tohumla ve üç bellek modeliyle yinelenmiştir (Tablo 6)."),
  tcap("**Tablo 6.** 10 tohum × 10.000 kesinti, üç bellek modeli"),
  table(["Bellek modeli", "Kesinti anındaki blok", "Kesinti", "Onaylanan kayıt", "İhlal"], [
    ["Flash", "Bitlerin bir kısmı değişir", "100.000", "14.551.530", "**0**"],
    ["SD, atomik", "Tamamen eski ya da tamamen yeni", "100.000", "18.485.923", "**0**"],
    ["SD, yarım blok", "Baş kısmı yeni, kalanı eski", "100.000", "18.488.241", "**0**"],
    ["**Toplam**", "", "**300.000**", "**51.525.694**", "**0**"],
  ], [18, 34, 15, 20, 13]),
  sonra(),
  P("Dördüncü ve en kötü modelde, yazılmakta olan 512 byte’lık bloğun **tamamen anlamsız veriye** dönüştüğü varsayılmıştır (10 tohum, 100.000 kesinti). Bu durumda aynı blokta bulunan, önceden yazılmış kayıtlar da kaybolur: kayıp yaşanan kesintilerde ortalama 9, neredeyse her zaman en çok 15 kayıt. Kesintilerin %0,7’sinde ise kayıp **126 kayda** (10 Hz’de 12,6 saniye) kadar çıkmıştır. Bunların hepsinde elektrik, dolan segmentin başlığına “dolu” işareti yazılırken kesilmiş, başlığı bozulan segmentin tamamı geçersiz kalmıştır. Yine de sistem her seferinde açılmış ve hiçbir bozuk kayıt geçerli sayılmamıştır. Yani en kötü durumda sonuç yanlış veri değil, eksik veridir. Güç tutma devresinin görevi, süren yazmanın tamamlanmasını sağlayarak bu durumu önlemektir."),

  H2("6.3 Gerçek donanımda elektrik kesintisi"),
  P("Simülasyon sonucunu gerçek donanımda sınamak için kartın beslemesini röleyle kesen, Arduino Nano tabanlı otomatik bir düzenek kurulmuştur. Nano elektriği 7–11 saniye arasında rastgele bir süre açık tutar, sonra 4 saniye keser. Testi zorlaştırmak için bu testte kart, güç kaybı kaydından sonra durmaz, **kapanana kadar deneme kaydı yazmaya devam eder**. Böylece elektrik her seferinde kart SD’ye yazarken biter. Sonuçlar kartın kendi kayıtlarından çıkarılmıştır (Tablo 7)."),
  tcap("**Tablo 7.** Gerçek kesinti testinin sonuçları"),
  table(["Ölçüm", "Sonuç"], [
    ["Elektrik kesintisi (kartın sayımı / Nano’nun sayımı)", "**171 / 171**"],
    ["Güç kaybı kaydı yazılan kesinti", "**171 / 171**"],
    ["İncelenen kayıt", "25.742"],
    ["Sıra boşluğu, geri giden sıra, CRC ile elenen yarım kayıt", "**0, 0, 0**"],
    ["Kesinti doğrulandıktan sonra yazılabilen süre", "en az 7 ms, ortalama 24 ms, en çok 32 ms"],
    ["Açılışta KKFS’nin hazır olması", "ortalama 33 ms, en çok 51 ms"],
  ], [60, 40]),
  sonra(),
  figure("grafik_t6.png", 7200, "171 kesintide yazılabilen sürenin dağılımı"),
  caption("**Şekil 9.** 171 gerçek kesintide, kesinti doğrulandıktan sonra karta yazılabilen süre"),
  P("Güç kaybı kaydı normalde yaklaşık 1 ms sürer (ölçülen: 0,89–1,03 ms). En kötü kesintide bile 7 ms kalmıştır. Hedeflenen 500 kesintinin 171’i yapılmıştır. 171 denemede hiç hata görülmemesi, gerçek hata oranının %95 güvenle **%1,8’in altında** olduğunu gösterir (üç kuralı: 3 / 171) [11]; daha küçük bir oran iddia etmek için daha çok deneme gerekir."),

  H2("6.4 Sürekli kayıt ve zamanlama"),
  P("95 saniyelik ölçümde 950 kayıt yazılmış, hiç kayıp olmamıştır. Bir kaydın karta yazılması ortalama 1,16 ms, en çok 12,9 ms sürmüştür; bu, iki örnek arasındaki 100 ms’nin yaklaşık sekizde biridir. Ring buffer’da hiçbir zaman birden fazla kayıt beklememiştir. İki kesme arasındaki en uzun süre 1.001 µs olduğundan, karta yazma örneklemeyi geciktirmemiştir (G6)."),
  P("Tamponun boyutu ayrıca en kötü duruma göre sınanmıştır: 100 Hz kayıt ve her silmenin 400 ms sürdüğü (ilk tasarımdaki W25Q64’ün en kötü değeri) varsayılan simülasyonda 64 yuvanın en çok 40’ı dolmuş, kayıp olmamıştır."),

  H2("6.5 Olay kaydı"),
  P("Şekil 10, son sürümde kaydedilen bir darbeyi gösterir. Kartın durduğu yüzeye vurulmuş, cihaz tetikten 2,00 s öncesini ve 1,99 s sonrasını eksiksiz kaydetmiştir. Tetikten önceki yaklaşık 0,6 saniyede görülen küçük salınım, olaydan öncesini saklamanın yararını gösterir: yalnızca tetikten sonrasını kaydeden bir cihaz bunu göremezdi."),
  figure("grafik_olay.png", 8200, "Darbe anındaki üç eksen ivme grafiği"),
  caption("**Şekil 10.** Gerçek kartta kaydedilen olay: üç eksen ivme, 100 Hz, 400 örnek"),
  P("Ayrı bir denemede kart bir süre dokunulmadan bırakılmış, elle eğilmiş ve yanlış tetik görülmemiştir. Aynı denemede SD hattı yaklaşık 10 saniye koparılmış, cihaz kendiliğinden kurtulmuş ve döküm 1.577 / 1.577 satırda doğru çıkmıştır. Bu sürede 64 kayıt tamponda bekleyip yazılmış, tampona sığmayan **37 kayıt kaybolmuş** ve cihaz bunları saymıştır."),

  H2("6.6 FatFs ile karşılaştırma"),
  P("“Hazır FatFs varken neden yeni bir dosya sistemi?” sorusu ölçümle yanıtlanmıştır. İki sistem aynı 32 byte’lık kayıtları yazmıştır. FatFs R0.12c, üç ayrı kullanım biçimiyle denenmiştir: her kayıtta ~f_sync~, 10 kayıtta bir ~f_sync~ ve hiç ~f_sync~ çağırmadan. Tablo 8 gerçek karttaki hızı, Tablo 9 simülasyondaki kesinti davranışını verir."),
  tcap("**Tablo 8.** Gerçek kartta yazma (3.000 kayıt, iki tur)"),
  table(["Sistem", "Ortalama süre (µs)", "Kayıt / s", "Blok yazma / kayıt", "“Yazıldı” denince kayıt kartta mı?"], [
    ["**KKFS**", "**1.264 / 1.255**", "**791 / 796**", "**1,07**", "Evet"],
    ["FatFs, her kayıtta f_sync", "2.228 / 2.228", "448 / 448", "2,03", "Evet"],
    ["FatFs, 10 kayıtta bir f_sync", "394 / 401", "2.538 / 2.493", "0,28", "Hayır, 10 kayda kadar bekler"],
    ["FatFs, f_sync yok", "68 / 69", "14.705 / 14.492", "0,06", "Hayır"],
  ], [27, 19, 17, 15, 22]),
  tcap("**Tablo 9.** Kesinti davranışı (simülasyon, her hücre 100.000 kesinti)"),
  table(["Sistem", "Blok atomik", "Yarım blok", "Blok anlamsız veri (en kötü)"], [
    ["**KKFS**", "**0 kayıp**", "**0 kayıp**", "Kayıplı kesintide ortalama 9, en çok 126 kayıt kaybolur; günlük açılır, bozuk kayıt kabulü 0"],
    ["FatFs, her kayıtta f_sync", "0 kayıp", "14 kesintide 4.178 kayıt kayıp, 1 kez dosya içeriği bozuk", "49.587 kez açılamadı, 46.166 kez içerik bozuk"],
    ["FatFs, 10 kayıtta bir f_sync", "Kesintilerin %81’inde ortalama 8 kayıt kayıp", "Ek olarak 14 kez kayıt durdu, 7 kez içerik bozuk", "37.520 kez açılamadı, 34.269 kez içerik bozuk"],
  ], [20, 21, 27, 32]),
  sonra(),
  P("Aynı güvenceyi veren iki seçenek (KKFS ve her kayıtta ~f_sync~ çağıran FatFs) karşılaştırıldığında KKFS yaklaşık **1,8 kat** hızlıdır. Nedeni, FatFs’in her kayıtta veriyle birlikte dizin bilgisini de yazması, KKFS’nin ise yalnızca veriyi yazmasıdır. Aynı neden kesinti davranışını da açıklar: FatFs’te yarım kalan bir tablo güncellemesi bütün dosyayı etkileyebilir, KKFS’de ise etki, o an yazılan segmentle sınırlı kalır. KKFS 616 byte, FatFs 1.112 byte RAM kullanmıştır."),
  P("Karşılaştırmanın sınırları da belirtilmelidir. Blok yazma gerçekten atomikse her kayıtta ~f_sync~ çağıran FatFs de veri kaybetmez; KKFS’nin üstünlüğü orada yalnızca daha az yazmasıdır. Son bir saniyenin kaybını göze alan bir uygulamada 10 kayıtta bir ~f_sync~ daha hızlıdır. Gerçek kartın yarım kalan bloğu nasıl bıraktığı bilinmemektedir; yarım blok ve anlamsız veri modelleri varsayımdır. Son olarak FatFs genel amaçlıdır, KKFS ise yalnızca sabit boyutlu kayıt tutar. Bu projedeki 10 ve 100 Hz için hepsi yeterince hızlıdır; seçimin nedeni hız değil, **kesintiye dayanıklılıktır**."),

  H2("6.7 Son sürümün doğrulanması"),
  P("Test modları kapatıldıktan sonra son sürüm (v1.0) yeniden sınanmıştır. Döküm 707 / 707 satırda doğru, sıra boşluğu 0’dır. Elektrik bir kez gerçekten kesilmiş, 4 saniye sonra geri verildiğinde cihaz kendiliğinden açılmış ve LCD’deki kayıt sayısı artmaya devam etmiştir."),

  H2("6.8 Gereksinimlerin karşılanması"),
  P("Tablo 10, Bölüm 1.2’deki gereksinimlerin her birini dayandığı ölçümle birlikte verir."),
  tcap("**Tablo 10.** Gereksinimler ve kanıtları"),
  table(["#", "Gereksinim", "Durum", "Kanıt"], [
    ["G1", "10 Hz sürekli kayıt", "Karşılandı", "95 s’de 950 kayıt, kayıp 0"],
    ["G2", "Olay kaydı", "Karşılandı", "Tetikten 2,00 s önce, 1,99 s sonra, 400 örnek"],
    ["G3", "Zaman damgası", "Karşılandı", "Pil destekli saat. Saatin ilk anda okunamadığı açılışlarda kayıt işaretlenir (kesinti testinde 25.742 kaydın 121’i)"],
    ["G4", "Bozulma tespiti", "Karşılandı", "Bütün kesinti testlerinde bozuk kayıt kabulü 0"],
    ["G5", "Kesintiye dayanıklılık", "Ölçülen koşullarda karşılandı", "Simülasyonda 300.000, gerçekte 171 kesintide onaylanmış kayıp 0. Yazılan bloğun tümüyle bozulduğu varsayımda ölçüt aşılır: en çok 126 kayıt, 12,6 s (Bölüm 6.2)"],
    ["G6", "Kesintisiz örnekleme", "Karşılandı", "Karta yazarken en uzun tik aralığı 1.002 µs"],
    ["G7", "Yıpranma dengesi", "Simülasyonda karşılandı", "Kesintisiz fark 0; SD kartın içindeki gerçek yıpranmayı kartın kendi denetleyicisi yönetir"],
    ["G8", "Sorgulama", "Karşılandı", "Dolu 8 MB’ta 11 başlık okuması"],
  ], [7, 22, 18, 53], true),
  sonra(),

  /* ================= 7 ================= */
  H1("7. KARŞILAŞILAN SORUNLAR VE ÇÖZÜMLERİ"),
  P("Aşağıdaki sorunların çoğu ancak gerçek donanımda ortaya çıkmıştır. Her birinde önce sorun ölçülmüş, sonra düzeltme yapılıp test yinelenmiştir (Tablo 11)."),
  tcap("**Tablo 11.** Başlıca sorunlar ve çözümleri"),
  table(["Sorun", "Neden", "Çözüm"], [
    ["Açılışta yanlış “elektrik gitti” alarmı", "Kartın “5V” hattı, üzerindeki diyot yüzünden gerçekte 4,15–4,3 V’tu; seçilen 4,4 V eşiği bunun üstündeydi", "Hat ölçüldü, eşik 3,6 V yapıldı; 3 ms doğrulama ve geri dönüş için 3,7 V sınırı eklendi"],
    ["Darbe anında kayıt kalıcı olarak durdu", "Vuruş SD kartın bağlantısını bir an kopardı; ilk sürüm hatadan sonra yeniden denemiyordu", "Kart saniyede bir yeniden başlatılıyor, kayıtlar bu sırada RAM’de bekliyor"],
    ["CRC denetimi eklenince kart hiç okunamadı", "SD kartlarda SPI kipinde CRC kapalı başlar; kartın gönderdiği değer anlamsızdı", "CMD59 ile denetim açıldı. Sorun önce bilgisayardaki kart taklidinde yeniden üretildi; gürültülü hatta fark edilmeyen bozulma 596’dan 0’a indi"],
    ["Üçüncü gerçek kesintide güç kaybı kaydı yazılamadı", "LCD ve saatin ortak I2C hattı kilitlenmiş, ana döngü ekranı bekliyordu", "Kilitlenen hat saat darbeleriyle kurtarılıyor, kesinti algılanınca ekran işi yarıda bırakılıyor. Sonraki 171 kesintinin hepsinde kayıt yazıldı"],
    ["Kesinti algılanmıyordu (devre denemesi)", "Röle açılınca giriş noktası boşta kalıyor, gerilimi düşmüyordu", "Giriş ile toprak arasına 1 kΩ direnç"],
    ["Bilgisayara dökümde 83 kayıt eksik geldi", "Hata ayıklama hattı hızlı dökümde taştı; karttaki veri sağlamdı", "Döküm yavaşlatıldı, her satıra CRC eklendi: 551 / 551 doğru"],
    ["Açılış 3 saniye sürüyordu", "2.047 başlığın hepsi okunuyordu", "İkili arama ve blok önbelleği: 27 ms"],
  ], [25, 36, 39]),
  sonra(),

  /* ================= 8 ================= */
  H1("8. SINIRLAR VE GELECEK ÇALIŞMALAR"),
  B("**Gerçek kesinti sayısı:** 171 kesinti, simülasyondaki sayının çok altındadır ve tek bir kart modeliyle yapılmıştır. Farklı marka kartlar farklı davranabilir."),
  B("**Kondansatör payı:** Kesinti tam bir segment değişimine denk gelirse gereken süre yaklaşık 30 ms’ye çıkabilir; bu, ölçülen ortalama süreden (24 ms) uzundur. Böyle bir anda güç kaybı kaydı ve tamponda bekleyen son kayıtlar yazılamayabilir. Testlerde bu durum görülmemiştir; daha büyük bir kondansatör payı artırır."),
  B("**En kötü bellek varsayımı:** Kart yarım kalan bloğu tümüyle bozarsa tek kesintide en çok 126 kayıt kaybolabilir (Bölüm 6.2). Buna yol açan “dolu” işaretini KKFS’nin hiçbir işlevi okumamaktadır; sonraki sürümde kaldırılırsa kaybın en çok 15 kayda inmesi beklenir."),
  B("**Uzun SD kopukluğu:** SD kart yaklaşık 6,4 saniyeden uzun süre erişilemez olursa tampona sığmayan yeni kayıtlar kaybolur ve sayılır."),
  B("**İvme aralığı:** İvmeölçer ±2 g’ye ayarlıdır; daha sert darbelerin tepesi kırpılır. Olay eşiği masa üstü ölçümlerine göre seçilmiştir, araçta kullanım için yeniden ayarlanmalıdır."),
  B("**Yazma büyütmesi:** SD kart 512 byte’lık bloklarla yazıldığından 32 byte’lık her kayıt için bir blok yeniden yazılır. SPI flash gibi küçük parçalar halinde yazılabilen bir bellekte bu maliyet ortadan kalkar."),
  B("**Mekanik yapı:** Devre breadboard üzerindedir. Gerçek kullanım için baskı devre ve darbeye dayanıklı bir kutu gerekir."),
  P("Gelecekte kesinti testinin farklı SD kartlarla ve daha çok sayıda yinelenmesi, littlefs ile ölçümlü karşılaştırma, baskı devre tasarımı ve kayıtların bilgisayarda doğrudan karttan okunması planlanabilir.", { spacing: { before: 120, after: 120, line: 300 } }),

  /* ================= 9 ================= */
  H1("9. SONUÇ"),
  P("Bu projede sensörlerden veri toplayan, darbeleri öncesiyle birlikte kaydeden ve elektrik kesintisine dayanan bir kayıt cihazı donanımı ve yazılımıyla tamamlanmıştır. Cihazın temelinde, bu iş için yazılan KKFS dosya sistemi vardır."),
  P("Ana iddia iki düzeyde sınanmıştır. Simülasyonda, ilk 10.000 kesintilik testte ve ardından 300.000 kesintide onaylanmış hiçbir kayıt kaybolmamış, bozuk hiçbir kayıt kabul edilmemiştir. En kötü bellek varsayımında bile sonuç yanlış veri değil, eksik veri olmuştur. Gerçek donanımda yapılan 171 kesintinin hepsinde cihaz güç kaybını kaydetmiş ve kaldığı yerden devam etmiştir. Testin kendisi de bilerek eklenen hatalarla sınanmış, bulunan kör nokta giderilmiştir."),
  P("Projenin öğrettiği en önemli ders, varsayımların ölçülmesi gerektiğidir. “5V” hattının gerçekte 4,2 V dolayında olması, dahili flash’ın silinirken işlemciyi durdurması ve ilk kesinti testinin bilerek eklenen bir hatayı kaçırması ancak ölçerek görülmüş; her biri tasarımı ya da testleri değiştirmiştir."),

  H1("KAYNAKLAR"),
  K("[1] M. Rosenblum, J. K. Ousterhout, “The Design and Implementation of a Log-Structured File System,” ~ACM Transactions on Computer Systems~, vol. 10, no. 1, 1992."),
  K("[2] T. S. Pillai et al., “All File Systems Are Not Created Equal: On the Complexity of Crafting Crash-Consistent Applications,” ~11th USENIX Symposium on Operating Systems Design and Implementation (OSDI ’14)~, 2014."),
  K("[3] M. Zheng, J. Tucek, F. Qin, M. Lillibridge, “Understanding the Robustness of SSDs under Power Fault,” ~11th USENIX Conference on File and Storage Technologies (FAST ’13)~, 2013."),
  K("[4] ChaN, ~FatFs: Generic FAT Filesystem Module~, sürüm R0.12c, elm-chan.org/fsw/ff."),
  K("[5] ~littlefs: A little fail-safe filesystem designed for microcontrollers~, github.com/littlefs-project/littlefs."),
  K("[6] C. Lee, D. Sim, J. Hwang, S. Cho, “F2FS: A New File System for Flash Storage,” ~13th USENIX Conference on File and Storage Technologies (FAST ’15)~, 2015."),
  K("[7] STMicroelectronics, ~RM0090: STM32F405/415, STM32F407/417, STM32F427/437 and STM32F429/439 Advanced Arm-based 32-bit MCUs, Reference Manual~."),
  K("[8] STMicroelectronics, ~LIS3DSH: MEMS Digital Output Motion Sensor, Datasheet~."),
  K("[9] Analog Devices (Maxim Integrated), ~DS3231: Extremely Accurate I²C-Integrated RTC/TCXO/Crystal, Datasheet~."),
  K("[10] SD Association, ~SD Specifications Part 1: Physical Layer Simplified Specification~."),
  K("[11] J. A. Hanley, A. Lippman-Hand, “If Nothing Goes Wrong, Is Everything All Right? Interpreting Zero Numerators,” ~JAMA~, vol. 249, no. 13, 1983."),

  H1("EK: PROJE DEPOSU"),
  new Paragraph({ alignment: AlignmentType.LEFT, spacing: { after: 120, line: 300 }, children: [
    ...runs("Kaynak kod, testler, ham ölçüm kayıtları ve bu raporun şekilleri GitHub deposundadır: "),
    new ExternalHyperlink({ link: "https://github.com/immertt/kara-kutu", children: [new TextRun({ text: "github.com/immertt/kara-kutu", color: "0563C1", underline: {} })] }),
  ] }),
  table(["Klasör", "İçerik"], [
    ["kkfs/", "Dosya sistemi, ring buffer, olay algılama ve bilgisayar testleri (test.bat)"],
    ["uygulama/", "Kartın ana yazılımı: sensörler, güç, SD sürücüsü, ekran, döküm"],
    ["test_sd/", "SD sürücüsünün kart taklidiyle testi"],
    ["nano_guc/", "Otomatik elektrik kesme düzeneğinin Arduino yazılımı"],
    ["karsilastirma/", "KKFS ve FatFs karşılaştırması, en kötü bellek modelinin ölçümü"],
    ["araclar/", "Dökümü doğrulayıp grafiğe çeviren Python aracı"],
    ["docs/", "Tasarım belgesi, test defteri ve ham kayıtlar"],
  ], [22, 78]),
];

/* ---------- BELGE ---------- */
const baslik = (size, color, before, after, outlineLevel) => ({
  run: { font: FONT, size, bold: true, color }, paragraph: { spacing: { before, after }, keepNext: true, keepLines: true, outlineLevel },
});
const sayfa = { size: { width: 11906, height: 16838 }, margin: { top: 1418, bottom: 1418, left: 1418, right: 1418 } };
const altbilgi = { default: new Footer({ children: [new Paragraph({ alignment: AlignmentType.CENTER,
  children: [new TextRun({ children: [PageNumber.CURRENT], size: 20, font: FONT })] })] }) };
const doc = new Document({
  creator: "İbrahim Mert Akbaş",
  title: "Design Project Final Raporu - Mini Kara Kutu",
  styles: { default: {
    document: { run: { font: FONT, size: 24, language: { value: "tr-TR" } } },
    heading1: baslik(28, BLUE, 360, 160, 0),
    heading2: baslik(25, "1F5A94", 240, 100, 1),
  },
  paragraphStyles: [["TOC1", "toc 1", 0], ["TOC2", "toc 2", 240]].map(([id, name, left]) => ({
    id, name, basedOn: "Normal", next: "Normal", run: { font: FONT, size: 22 },
    paragraph: { spacing: { before: 0, after: 40 }, indent: { left }, tabStops: [{ type: "right", position: BODY, leader: "dot" }] },
  })) },
  numbering: { config: [{ reference: "madde", levels: [{ level: 0, format: LevelFormat.BULLET, text: "•",
    alignment: AlignmentType.LEFT, style: { paragraph: { indent: { left: 540, hanging: 270 } } } }] }] },
  sections: [
    { properties: { page: sayfa }, children: kapak },
    { properties: { page: sayfa }, children: icindekiler },
    { properties: { page: { ...sayfa, pageNumbers: { start: 1 } } }, footers: altbilgi, children: icerik },
  ],
});

const out = process.argv[2] || path.join(__dirname, "final_rapor.docx");
Packer.toBuffer(doc).then((buf) => { fs.writeFileSync(out, buf); console.log("yazildi:", out); });
