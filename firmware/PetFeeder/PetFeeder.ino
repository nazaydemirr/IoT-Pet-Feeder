/* =====================================================================
   AKILLI MAMA KABI  -  ESP32 + HX711 + SG90 + Blynk  (hareket sensoru YOK)
   ---------------------------------------------------------------------
   BAGLANTILAR
     HX711  VCC -> 3V3       HX711 GND -> GND
     HX711  DT  -> D32       HX711 SCK -> D33
     Load cell: kirmizi E+, siyah E-, beyaz A-, yesil A+
     Servo  turuncu (sinyal) -> D13
     Servo  kirmizi -> 5V (VIN)     Servo kahverengi -> GND

   BLYNK PINLERI
     V0 Mama Ver butonu (Push)     V7  Sistem durumu
     V1 Hedef mama (g)             V8  Gunluk verilen mama
     V2 Mevcut agirlik (g)         V9  Dakikalik tuketim (grafik)
     V3 Son verilen mama           V10 Son mesaj
     V4 Gunluk tuketim

   DARA / SIFIRLAMA YOK: Agirlik HER ZAMAN asagidaki sabit kalibrasyona
   (KALIBRASYON ve BOS_OFFSET) gore hesaplanir. Kod bu degerleri hicbir
   zaman degistirmez. KALIBRASYON 14 Aralik kalibrasyonundan alindi,
   BOS_OFFSET 18 Aralik'ta kutuya monte edilmis bos kaba gore guncellendi.
   ===================================================================== */

// ---------------- Wi-Fi ve Blynk bilgileri ----------------
#include "secrets.h"
#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <ESP32Servo.h>
#include "HX711.h"
#include <time.h>

// ---------------- Pinler ----------------
const int SERVO_PIN  = 13;   // D13
const int HX_DT_PIN  = 32;   // D32
const int HX_SCK_PIN = 33;   // D33

// ---------------- Terazi (kalibrasyon sonucu) ----------------
const float KALIBRASYON = -420.07;   // degismedi
const long  BOS_OFFSET  = 590775;    // 18 Aralik: bos kap +10 g gosteriyordu -> duzeltildi
                                     // (eski deger 594976)

// Ekranda gosterim: 0'a cok yakin kucuk oynamalari 0 goster
const float SIFIR_BANDI = 1.5;       // -1.5 ile +1.5 g arasi ekranda 0.0 g gorunur

// ---------------- Servo ----------------
const int KAPALI = 0;               // kapak kapali acisi
const int ACIK   = 50;              // kapak acik acisi
const int ACIK_KALMA       = 600;   // normal darbede kapak acik kalma (ms)
const int ACIK_KALMA_YAKIN = 300;   // hedefe yakin kisa darbe (ms)
const int DARBE_SONRASI    = 500;   // darbe sonrasi mama otursun, sonra tart (ms)

// ---------------- Dokme ----------------
const float TOLERANS          = 1.0;   // hedefin 1 g altina gelince dur
const int   MAKS_DARBE        = 60;    // guvenlik siniri
const int   BOS_KONTROL_DARBE = 8;     // 8 darbede mama gelmezse hazne bos

// ---------------- Zamanlama ----------------
const unsigned long AGIRLIK_ARALIGI = 30000;  // 30 sn'de bir agirlik
const float         TUKETIM_ESIK    = 1.0;    // 1 g alti degisim gurultu sayilir

// ---------------- Blynk virtual pinleri ----------------
#define VP_MAMA_VER       V0
#define VP_HEDEF          V1
#define VP_AGIRLIK        V2
#define VP_SON_VERILEN    V3
#define VP_GUNLUK_TUKETIM V4
#define VP_DURUM          V7
#define VP_GUNLUK_VERILEN V8
#define VP_TUKETIM_GRAFIK V9
#define VP_SON_MESAJ      V10

// ---------------- Nesneler ve degiskenler ----------------
Servo servo;
HX711 terazi;
BlynkTimer timer;

int   hedefGram    = 20;
bool  dokuyor      = false;
bool  mamaIstendi  = false;
bool  teraziUyarisi = false;

float referansAgirlik = NAN;
float gunlukVerilen = 0;
float gunlukTuketim = 0;
float dakikaTuketim = 0;
int   sonGun = -1;

// =====================================================================
//  YARDIMCI FONKSIYONLAR
// =====================================================================
String saat() {
  struct tm t;
  if (getLocalTime(&t, 10)) {
    char b[6];
    strftime(b, sizeof(b), "%H:%M", &t);
    return String(b);
  }
  return "--:--";
}

void durumYaz(const String &d) {          // V7
  Serial.println("[DURUM] " + d);
  Blynk.virtualWrite(VP_DURUM, d);
}

void mesajYaz(const String &m) {          // V10
  String tam = saat() + " - " + m;
  Serial.println("[MESAJ] " + tam);
  Blynk.virtualWrite(VP_SON_MESAJ, tam);
}

// Gram cinsinden agirlik. HX711 veri vermezse NAN dondurur.
float agirlikOku(int ornek) {
  if (!terazi.wait_ready_timeout(1000)) return NAN;
  long ham = terazi.read_average(ornek);
  if (labs(ham) < 1000) return NAN;              // gecersiz (0) veri
  return (ham - terazi.get_offset()) / terazi.get_scale();
}

// Bekleme sirasinda Blynk baglantisini canli tutar
void bekle(unsigned long ms) {
  unsigned long t = millis();
  while (millis() - t < ms) {
    Blynk.run();
    delay(5);
  }
}

// =====================================================================
//  SERVO
// =====================================================================
void darbe(int acikKalma) {
  servo.write(ACIK);      // tek hamlede ac
  delay(acikKalma);
  servo.write(KAPALI);    // tek hamlede kapat
}

// =====================================================================
//  TERAZI
// =====================================================================
void agirlikGonder() {
  if (dokuyor) return;
  float w = agirlikOku(10);            // 10 olcum ortalamasi: daha sabit
  if (isnan(w)) {
    Serial.println("Terazi okunamadi");
    if (!teraziUyarisi) {
      teraziUyarisi = true;
      durumYaz("Terazi bağlantısı yok");
      mesajYaz("HX711 veri vermiyor: DT-D32, SCK-D33, VCC-3V3, GND kablolarını kontrol edin");
    }
    return;
  }
  if (teraziUyarisi) { teraziUyarisi = false; durumYaz("Hazır"); }

  float gosterilen = (fabs(w) < SIFIR_BANDI) ? 0.0 : w;   // bos kap = 0.0 g
  Blynk.virtualWrite(VP_AGIRLIK, gosterilen);
  Serial.printf("Kaptaki mama: %.1f g (olculen %.1f g)\n", gosterilen, w);

  // Tuketim: dokme disinda kaptaki mama azaldiysa = yendi
  if (isnan(referansAgirlik)) { referansAgirlik = w; return; }
  float fark = referansAgirlik - w;
  if (fark > TUKETIM_ESIK && fark < 300) {
    gunlukTuketim += fark;
    dakikaTuketim += fark;
    Blynk.virtualWrite(VP_GUNLUK_TUKETIM, gunlukTuketim);
    referansAgirlik = w;
  } else if (w - referansAgirlik > TUKETIM_ESIK || fark >= 300) {
    referansAgirlik = w;   // mama eklendi ya da kap kaldirildi
  }
}

void dakikalikTuketimGonder() {
  if (dakikaTuketim > 0) {
    Blynk.virtualWrite(VP_TUKETIM_GRAFIK, dakikaTuketim);
    dakikaTuketim = 0;
  }
}

// Gece yarisi gunluk sayaclari sifirla
void gunKontrol() {
  struct tm t;
  if (!getLocalTime(&t, 10)) return;
  if (sonGun == -1) { sonGun = t.tm_yday; return; }
  if (t.tm_yday != sonGun) {
    sonGun = t.tm_yday;
    gunlukVerilen = 0; gunlukTuketim = 0;
    Blynk.virtualWrite(VP_GUNLUK_VERILEN, 0);
    Blynk.virtualWrite(VP_GUNLUK_TUKETIM, 0);
    mesajYaz("Yeni gün: günlük sayaçlar sıfırlandı");
  }
}

// =====================================================================
//  MAMA VERME
// =====================================================================
void mamaVer(int hedef) {
  dokuyor = true;
  Blynk.virtualWrite(VP_MAMA_VER, 1);
  durumYaz("Mama veriliyor");

  float baslangic = agirlikOku(10);
  if (isnan(baslangic)) {
    durumYaz("Hata");
    mesajYaz("Terazi okunamadı, mama verilmedi");
    Blynk.virtualWrite(VP_MAMA_VER, 0);
    dokuyor = false;
    return;
  }
  mesajYaz("Mama veriliyor: hedef " + String(hedef) + " g");

  float dokulen = 0;
  String sonuc = "";
  bool hata = false;

  for (int i = 1; i <= MAKS_DARBE; i++) {
    float kalan    = hedef - dokulen;
    float ortalama = (i > 1) ? dokulen / (i - 1) : 0;
    bool  yakin    = (ortalama > 0 && kalan < ortalama * 2);

    darbe(yakin ? ACIK_KALMA_YAKIN : ACIK_KALMA);
    bekle(DARBE_SONRASI);

    float w = agirlikOku(5);
    if (isnan(w)) { sonuc = "Terazi okunamadı, durduruldu"; hata = true; break; }
    dokulen = w - baslangic;
    Serial.printf("Darbe %d%s: %.1f / %d g\n", i, yakin ? " (kisa)" : "", dokulen, hedef);

    if (dokulen >= hedef - TOLERANS) {
      sonuc = String(dokulen, 1) + " g mama verildi";
      break;
    }
    if (i == BOS_KONTROL_DARBE && dokulen < 1.0) {
      sonuc = "Mama gelmiyor: hazne boş ya da tıkalı";
      hata = true;
      Blynk.logEvent("hazne_bos", "Mama haznesi boş ya da tıkalı");
      break;
    }
  }
  if (sonuc.length() == 0) {
    sonuc = "Hedefe ulaşılamadı: " + String(dokulen, 1) + " g verildi";
    hata = true;
  }

  servo.write(KAPALI);
  if (dokulen < 0) dokulen = 0;
  gunlukVerilen += dokulen;
  Blynk.virtualWrite(VP_SON_VERILEN, dokulen);
  Blynk.virtualWrite(VP_GUNLUK_VERILEN, gunlukVerilen);
  Blynk.virtualWrite(VP_MAMA_VER, 0);
  dokuyor = false;

  durumYaz(hata ? "Hata" : "Hazır");
  mesajYaz(sonuc);
  agirlikGonder();
}

// =====================================================================
//  BLYNK
// =====================================================================
BLYNK_CONNECTED() {
  Blynk.syncVirtual(VP_HEDEF);
  Blynk.virtualWrite(VP_MAMA_VER, 0);
  Blynk.virtualWrite(VP_GUNLUK_VERILEN, gunlukVerilen);
  Blynk.virtualWrite(VP_GUNLUK_TUKETIM, gunlukTuketim);
  durumYaz("Hazır");
  mesajYaz("Cihaz bağlandı");
  agirlikGonder();
}

BLYNK_WRITE(VP_HEDEF) {
  hedefGram = constrain(param.asInt(), 1, 300);
  Serial.printf("Hedef gram: %d\n", hedefGram);
}

BLYNK_WRITE(VP_MAMA_VER) {
  if (param.asInt() == 1 && !dokuyor) mamaIstendi = true;
}

// WiFi / Blynk koparsa 10 sn'de bir yeniden dener
void baglantiKontrol() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi yok, yeniden deneniyor...");
    WiFi.disconnect();
    WiFi.begin(ssid, pass);
  } else if (!Blynk.connected()) {
    Serial.println("Blynk bagli degil, yeniden deneniyor...");
    Blynk.connect(3000);
  }
}

// =====================================================================
//  SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== AKILLI MAMA KABI ===");

  // Servo
  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, 500, 2400);
  servo.write(KAPALI);

  // Terazi: SABIT kalibrasyon + SABIT sifir (dara alinmaz)
  terazi.begin(HX_DT_PIN, HX_SCK_PIN);
  terazi.set_scale(KALIBRASYON);
  terazi.set_offset(BOS_OFFSET);
  delay(1000);                                   // HX711 uyansin
  for (int i = 0; i < 5; i++) {                  // ilk okumalari at
    if (terazi.wait_ready_timeout(1000)) terazi.read();
  }
  float ilk = agirlikOku(5);
  if (isnan(ilk)) Serial.println("!!! HX711 veri vermiyor - kablolari kontrol et");
  else            Serial.printf("Terazi hazir: %.1f g\n", ilk);

  // WiFi + Blynk (WiFi yoksa takilmaz, arka planda dener)
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Blynk.config(BLYNK_AUTH_TOKEN);
  Serial.print("WiFi'a baglaniliyor");
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(250); Serial.print("."); }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi baglandi.");
    Blynk.connect(5000);
  } else {
    Serial.println("!!! WiFi bulunamadi - hotspot acik mi? Denemeye devam ediyor.");
  }
  configTime(3 * 3600, 0, "pool.ntp.org", "time.google.com");   // Turkiye saati

  // Zamanlayicilar
  timer.setInterval(AGIRLIK_ARALIGI, agirlikGonder);
  timer.setInterval(60000L, dakikalikTuketimGonder);
  timer.setInterval(60000L, gunKontrol);
  timer.setInterval(10000L, baglantiKontrol);

  Serial.println("Hazir. Serial komutu: sayi yaz = o kadar gram mama ver");
}

// =====================================================================
//  LOOP
// =====================================================================
void loop() {
  Blynk.run();
  timer.run();

  if (mamaIstendi)  { mamaIstendi = false;  mamaVer(hedefGram); }

  if (Serial.available()) {
    String satir = Serial.readStringUntil('\n');
    satir.trim();
    if (satir.length() > 0) {
      int g = satir.toInt();
      if (g >= 1 && g <= 300 && !dokuyor) mamaVer(g);
    }
  }
}
