/*
 * nano_guc.ino - Kara kutunun elektriğini otomatik kesip açan test düzeneği (T6)
 *
 *   A0 (10k üzerinden) <- GIRIS : rölenin çıkışı, D1'den önce
 *   A1 (10k üzerinden) <- CIKIS : kartın 5V pini
 *   D7                 -> röle modülü IN      (kontak: COM - NC, röle enerjisizken 5V GEÇER)
 *
 * Seri Monitör 115200, komutlar (yaz + Enter):
 *   b  testi baştan başlat (sayaç 0, hedef HEDEF kesinti)      d  durdur (elektrik açık kalır)
 *   c  kaldığı yerden sürdür                                   ?  durum
 *   k  tek kesinti
 *
 * Sayaç EEPROM'dadır: Nano resetlense de (Seri Monitör açılınca, elektrik geri verilirken) test sürer.
 */
#include <EEPROM.h>
#include <avr/wdt.h>

const uint8_t  ROLE = 7;
const uint8_t  ROLE_CEK = LOW;
const uint16_t HEDEF = 500;                    // toplam kesinti
const uint16_t ACIK_EN_AZ = 7000, ACIK_EN_COK = 11000;   // ms; kondansatörün dolması ~5 s sürer
const uint16_t KAPALI = 4000;                  // ms; D4'te kart bu sürede her seferinde kapandı

struct Durum { uint16_t imza, sayac, suruyor, kapanmadi; } dur;
const uint16_t IMZA = 0x7601;
unsigned long sonraki;                         // bir sonraki kesintinin zamanı

/* Bekçi: elektrik geri verilirken 5V kısa süre çöküyor ve Nano takılıp kalabiliyor (22 Aralık, 46. kesinti).
 * Program 8 s boyunca bekciBesle() demezse kesme gelir ve program baştan başlar (sayaç EEPROM'dan sürer).
 * Donanım reseti yerine kesme: eski Nano önyükleyicisi watchdog resetinden sonra sonsuz döngüye girer. */
ISR(WDT_vect) {
  digitalWrite(ROLE, !ROLE_CEK);               // takılma anında röle çekiliyse bırak: kartın elektriği açık kalsın
  cli();
  asm volatile("jmp 0");
}

void bekciBesle() { wdt_reset(); }

void bekciKur() {
  cli();
  wdt_reset();
  MCUSR &= ~_BV(WDRF);
  WDTCSR = _BV(WDCE) | _BV(WDE);
  WDTCSR = _BV(WDIE) | _BV(WDP3) | _BV(WDP0);  // yalnızca kesme, 8 s
  sei();
}

void kaydet() { EEPROM.put(0, dur); }          // yalnızca değişen byte yazılır; 500 kesinti EEPROM ömrünün çok altında

float volt(uint8_t pin) {                      // yaklaşık: Nano'nun 5V'u 4,4 V kabul edilir
  analogRead(pin);
  return analogRead(pin) * 4.4 / 1023.0;
}

void durumYaz() {
  Serial.print(F("Kesinti ")); Serial.print(dur.sayac); Serial.print('/'); Serial.print(HEDEF);
  Serial.print(dur.suruyor ? F(" SURUYOR") : F(" DURDU"));
  Serial.print(F(" | GIRIS ")); Serial.print(volt(A0), 2);
  Serial.print(F(" V, CIKIS ")); Serial.print(volt(A1), 2);
  Serial.print(F(" V | role acilmayan: ")); Serial.println(dur.kapanmadi);
}

void planla() {
  sonraki = millis() + random(ACIK_EN_AZ, ACIK_EN_COK + 1);
}

void kes() {
  digitalWrite(ROLE, ROLE_CEK);
  delay(200);
  float g = volt(A0);
  if (g > 0.5) { dur.kapanmadi++; kaydet(); }  // röle açılmadı: bu kesinti gerçekleşmedi
  bekciBesle();
  delay(KAPALI - 200);
  float c = volt(A1);
  digitalWrite(ROLE, !ROLE_CEK);
  bekciBesle();
  delay(1500);                                 // kart açılırken 5V çöküyor, bu sırada yazma
  Serial.print('#'); Serial.print(dur.sayac);
  Serial.print(F(" kesildi: GIRIS ")); Serial.print(g, 2);
  Serial.print(F(" V, 4 s sonunda CIKIS ")); Serial.print(c, 2); Serial.println(F(" V"));
}

void setup() {
  digitalWrite(ROLE, !ROLE_CEK);
  pinMode(ROLE, OUTPUT);
  bekciKur();
  Serial.begin(115200);
  EEPROM.get(0, dur);
  if (dur.imza != IMZA) { dur.imza = IMZA; dur.sayac = 0; dur.suruyor = 0; dur.kapanmadi = 0; kaydet(); }
  randomSeed(((unsigned long)analogRead(A6) << 16) ^ analogRead(A7) ^ (dur.sayac * 7919UL) ^ micros());
  Serial.println(F("\n=== T6 otomatik kesinti ===  b: basla  d: dur  c: surdur  ?: durum  k: tek kesinti"));
  durumYaz();
  planla();
}

void loop() {
  bekciBesle();
  if (Serial.available()) {
    switch (Serial.read()) {
      case 'b': dur.sayac = 0; dur.kapanmadi = 0; dur.suruyor = 1; kaydet(); planla(); durumYaz(); break;
      case 'c': dur.suruyor = 1; kaydet(); planla(); durumYaz(); break;
      case 'd': dur.suruyor = 0; kaydet(); durumYaz(); break;
      case '?': durumYaz(); break;
      case 'k': kes(); planla(); break;
      default: break;
    }
  }
  if (dur.suruyor && (long)(millis() - sonraki) >= 0) {
    dur.sayac++;                               // önce say: Nano elektrik geri gelirken resetlenebilir
    if (dur.sayac >= HEDEF) dur.suruyor = 0;
    kaydet();
    kes();
    if (!dur.suruyor) Serial.println(F("*** TEST BITTI, elektrik acik kaldi ***"));
    planla();
  }
}
