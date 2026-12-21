/*
 * nano_guc.ino - Kara kutunun güç kesme düzeneği, 2. aşama: STM32 bağlı (D4 ölçümü)
 *                (1. aşama, STM32'siz sürüm: git geçmişinde / D19)
 *
 *   A0 (10k üzerinden) <- GIRIS : rölenin çıkışı, D1'den önce
 *   A1 (10k üzerinden) <- CIKIS : D1'den sonra (ileride kartın 5V pini)
 *   A2 (10k üzerinden) <- KOND  : kondansatörlerin artı ucu
 *   D7                 -> röle modülü IN
 *
 * Röle kontağı: COM - NC. Röle enerjisizken 5V GEÇER; Nano resetlense bile kartın elektriği kesilmez.
 * Seri Monitör 115200: 'k' yazıp gönder -> 4 saniye kesinti. İlk 240 ms, 2 ms'de bir ölçülüp tablo basılır.
 */
const uint8_t ROLE = 7;
const uint8_t ROLE_CEK = LOW;          // modüllerin çoğu LOW ile çeker; tersse HIGH yap
const uint8_t N = 120;                 // hızlı ölçüm sayısı (2 ms aralık = 240 ms)
uint16_t olc_g[N], olc_c[N];

// Nano'nun gerçek besleme gerilimi (mV): iç 1,1 V referansı ölçerek bulunur (%10'a kadar hata olabilir)
long vcc_mv() {
  ADMUX = _BV(REFS0) | _BV(MUX3) | _BV(MUX2) | _BV(MUX1);
  delay(5);
  ADCSRA |= _BV(ADSC);
  while (bit_is_set(ADCSRA, ADSC)) { }
  return 1125300L / ADC;               // 1,1 V x 1023 x 1000
}

float volt(uint8_t pin, long vcc) {
  analogRead(pin);                     // kanal değişince ilk okuma atılır
  long t = 0;
  for (uint8_t i = 0; i < 8; i++) t += analogRead(pin);
  return t / 8.0 * vcc / 1023.0 / 1000.0;
}

void satir(const char *ad, unsigned long ms, float g, float c, float k, long vcc) {
  Serial.print(ad);
  Serial.print(F(" t="));      Serial.print(ms);
  Serial.print(F(" ms | GIRIS ")); Serial.print(g, 2);
  Serial.print(F(" V | CIKIS "));  Serial.print(c, 2);
  Serial.print(F(" V | KOND "));   Serial.print(k, 2);
  Serial.print(F(" V | Nano 5V ")); Serial.println(vcc / 1000.0, 2);
}

void kesinti() {
  Serial.println(F("--- KESINTI: 4 s ---"));
  Serial.flush();
  unsigned long t0 = micros();
  digitalWrite(ROLE, ROLE_CEK);
  for (uint8_t i = 0; i < N; i++) {
    while (micros() - t0 < i * 2000UL) { }
    analogRead(A0); olc_g[i] = analogRead(A0);
    analogRead(A1); olc_c[i] = analogRead(A1);
  }
  long vcc = vcc_mv();
  delay(3700);
  digitalWrite(ROLE, !ROLE_CEK);
  delay(2000);                                 // kart açılırken 5V çöküyor, bu sırada seri yazı bozuluyordu

  uint8_t acildi = 0;                          // GIRIS'in 1 V altına indiği an = rölenin gerçekten açılması
  while (acildi < N - 1 && olc_g[acildi] * (float)vcc / 1023.0 > 1000) acildi++;
  Serial.print(F("Role ")); Serial.print(acildi * 2); Serial.println(F(" ms sonra acildi. Acilmadan itibaren:"));
  Serial.println(F("ms,GIRIS_mV,CIKIS_mV"));
  for (uint8_t i = 0; i < N; i++) {
    Serial.print((int)i * 2 - (int)acildi * 2); Serial.print(',');
    Serial.print((long)(olc_g[i] * (float)vcc / 1023.0)); Serial.print(',');
    Serial.println((long)(olc_c[i] * (float)vcc / 1023.0));
  }
  Serial.println(F("--- BITTI, elektrik geri verildi ---"));
}

void setup() {
  digitalWrite(ROLE, !ROLE_CEK);       // önce seviye, sonra çıkış: açılışta röle tıklamasın
  pinMode(ROLE, OUTPUT);
  Serial.begin(115200);
  Serial.println(F("\n=== Guc duzenegi, 2. asama (STM32 bagli) ===  'k' = 4 s kesinti"));
}

void loop() {
  static unsigned long son = 0;
  if (Serial.available() && Serial.read() == 'k') kesinti();
  if (millis() - son >= 1000) {
    son = millis();
    long vcc = vcc_mv();
    satir("   ", son, volt(A0, vcc), volt(A1, vcc), volt(A2, vcc), vcc);
  }
}
