/*
  Dry Box Pengering Lensa Kamera dengan Peltier + DHT22 — ESP32
  ============================================================
  Cara kerja:
  Lensa kamera berjamur bila disimpan di udara lembap (kelembapan
  di atas 60 persen). Alat ini menjaga udara di dalam kotak kedap
  (dry box) tetap kering: sensor DHT22 membaca suhu dan kelembapan,
  ESP32 menyalakan modul Peltier TEC1-12706 lewat MOSFET bila
  kelembapan di atas 45 persen. Sisi dingin Peltier mengembunkan
  uap air di udara kotak, kipas kecil meniup udara melewati sisi
  dingin itu supaya pengeringan merata. Begitu kelembapan turun di
  bawah 40 persen, Peltier dimatikan lagi. Selisih 5 persen ini
  disebut histeresis — supaya Peltier tidak hidup-mati terus di
  sekitar satu angka yang sama. Suhu dan kelembapan tampil di
  LCD 16x2, diperbarui tiap 2 detik.

  KEJUJURAN TEKNIS (baca dulu):
  - Peltier TEC1-12706 menarik arus besar (sampai sekitar 6 ampere
    di 12 volt). JANGAN catu dari pin 5V ESP32 — pakai adaptor 12V
    terpisah yang sanggup 6 ampere atau lebih.
  - Sisi PANAS Peltier WAJIB dipasang heatsink + kipas. Tanpa itu,
    panas menumpuk, sisi dingin ikut panas, dan modul bisa rusak.
    Kipas di rangkaian ini meniup sisi PANAS (buang panas ke luar
    kotak) sekaligus mengedarkan udara kotak melewati sisi dingin.
  - MOSFET yang dipakai IRLZ44N (logic-level): gate 3,3 volt dari
    ESP32 sudah cukup membukanya penuh. IRFZ44N TIDAK cocok langsung
    karena butuh tegangan gate sekitar 10 volt.
  - Peltier bersifat resistif, bukan induktif, jadi rangkaian ini
    tidak memakai dioda flyback.
  - Yang dikeringkan adalah udara di dalam kotak kedap yang tertutup
    rapat. Kotak yang bocor tidak akan pernah kering — tutup dan
    segelnya sama pentingnya dengan elektroniknya.
  - DHT22 hanya boleh dibaca tiap 2 detik atau lebih lambat. Baca
    lebih cepat dari itu menghasilkan angka yang salah.
  - Buzzer berbunyi bila kelembapan menembus 60 persen (zona jamur)
    — tanda segel kotak bocor atau Peltier tidak bekerja.

  Wiring:
    - DHT22: DATA -> GPIO4 (resistor pull-up 10 kOhm ke 3V3),
      VCC -> 3V3, GND -> GND.
    - LCD 16x2 I2C alamat 0x27: SDA -> GPIO21, SCL -> GPIO22,
      VCC -> 5V, GND -> GND.
    - MOSFET 1 (Peltier) IRLZ44N: Gate -> GPIO5 (lewat resistor
      100 Ohm), Drain -> kaki negatif Peltier, Source -> GND.
      Resistor 10 kOhm dari Gate ke GND supaya MOSFET mati saat
      ESP32 belum jalan (pull-down).
    - MOSFET 2 (kipas) IRLZ44N: Gate -> GPIO18 (lewat resistor
      100 Ohm), Drain -> kaki negatif kipas, Source -> GND.
      Resistor 10 kOhm dari Gate ke GND (pull-down).
    - Peltier TEC1-12706: kaki positif -> 12V adaptor,
      kaki negatif -> Drain MOSFET 1.
    - Kipas 5V: kaki positif -> 5V, kaki negatif -> Drain MOSFET 2.
    - LED indikator: anoda -> GPIO2 (lewat resistor 220 Ohm),
      katoda -> GND. LED nyala saat Peltier aktif.
    - Buzzer aktif 5V: positif -> GPIO19, negatif -> GND.
      Buzzer bunyi saat kelembapan di zona jamur (>= 60 persen).
    - Adaptor 12V: +12V ke Peltier, GND-nya DIGABUNG dengan GND ESP32.
      ESP32 dicatu lewat USB 5V terpisah.

  Library yang dibutuhkan:
    - DHT sensor library 1.4.7
    - Adafruit Unified Sensor 1.1.15
    - LiquidCrystal_I2C 1.1.2

  Video penjelasan (60 detik): link menyusul setelah upload
  Repo: https://github.com/oerban70-cloud/dry-box-kamera-peltier
*/

#include <Wire.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>

// ---------- Konfigurasi pin ----------
const uint8_t PIN_DHT22_DATA    = 4;   // data sensor DHT22
const uint8_t PIN_MOSFET_PELTIER = 5;  // gate MOSFET 1, HIGH = Peltier nyala
const uint8_t PIN_MOSFET_KIPAS  = 18;  // gate MOSFET 2, HIGH = kipas nyala
const uint8_t PIN_LED_AKTIF     = 2;   // LED indikator Peltier aktif
const uint8_t PIN_BUZZER        = 19;  // buzzer aktif, HIGH = bunyi
const uint8_t PIN_SDA_LCD       = 21;  // SDA bus I2C
const uint8_t PIN_SCL_LCD       = 22;  // SCL bus I2C

// ---------- Konfigurasi LCD ----------
const uint8_t ALAMAT_LCD = 0x27;  // alamat I2C LCD 16x2
const uint8_t KOLOM_LCD  = 16;    // lebar layar (karakter)
const uint8_t BARIS_LCD  = 2;     // jumlah baris layar

// ---------- Konfigurasi sensor ----------
const uint8_t TIPE_DHT = DHT22;  // tipe sensor DHT22

// ---------- Konfigurasi kelembapan dan histeresis ----------
// Jamur lensa mulai tumbuh di atas 60 persen. Target aman di bawah 45.
const float RH_NYALA   = 45.0;  // Peltier nyala bila RH >= nilai ini
const float RH_MATI    = 40.0;  // Peltier mati bila RH <= nilai ini
const float RH_BAHAYA  = 60.0;  // buzzer bunyi bila RH >= nilai ini (zona jamur)
const float RH_TIDAK_VALID = -1.0;  // penanda bila DHT22 gagal dibaca

// ---------- Konfigurasi waktu ----------
const unsigned long INTERVAL_BACA_MS = 2000;  // baca DHT22 tiap 2 detik
const unsigned long DURASI_BUNYI_MS = 500;    // buzzer bunyi 0,5 detik tiap siklus

// ---------- Objek perangkat ----------
DHT sensorDht(PIN_DHT22_DATA, TIPE_DHT);
LiquidCrystal_I2C layarLcd(ALAMAT_LCD, KOLOM_LCD, BARIS_LCD);

// ---------- Status berjalan ----------
float suhuTerakhir = 0.0;        // suhu terakhir yang berhasil dibaca (derajat C)
float kelembapanTerakhir = 0.0;  // kelembapan terakhir yang berhasil dibaca (%RH)
bool  sensorTerbaca = false;     // false bila DHT22 lepas / tidak merespons
bool  pengeringAktif = false;    // true selama Peltier + kipas menyala
bool  buzzerBerbunyi = false;    // true selama buzzer sedang bunyi
unsigned long waktuBacaTerakhir = 0;   // millis() saat baca sensor terakhir
unsigned long waktuBuzzerMulai = 0;    // millis() saat buzzer mulai bunyi

void setup() {
  Serial.begin(115200);
  pinMode(PIN_MOSFET_PELTIER, OUTPUT);
  pinMode(PIN_MOSFET_KIPAS, OUTPUT);
  pinMode(PIN_LED_AKTIF, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_MOSFET_PELTIER, LOW);
  digitalWrite(PIN_MOSFET_KIPAS, LOW);
  digitalWrite(PIN_LED_AKTIF, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  // Bus I2C untuk LCD (pin SDA/SCL sesuai wiring di atas).
  Wire.begin(PIN_SDA_LCD, PIN_SCL_LCD);

  // Sensor DHT22: mulai, lalu baca sekali di awal supaya layar langsung berisi angka.
  sensorDht.begin();

  // LCD: gagal init = tidak ada gunanya lanjut tanpa layar.
  layarLcd.init();
  layarLcd.backlight();
  layarLcd.clear();
  layarLcd.setCursor(0, 0);
  layarLcd.print("Dry Box Kamera");
  layarLcd.setCursor(0, 1);
  layarLcd.print("Peltier + DHT22");
  delay(1500);

  bacaSensor();
  perbaruiPengering();
  tampilkanLcd();
}

void loop() {
  // Baca sensor tiap 2 detik (DHT22 tidak boleh dibaca lebih cepat).
  if (millis() - waktuBacaTerakhir >= INTERVAL_BACA_MS) {
    waktuBacaTerakhir = millis();
    bacaSensor();
    perbaruiPengering();
    tampilkanLcd();
  }

  // Matikan buzzer setelah durasi bunyinya habis.
  if (buzzerBerbunyi && millis() - waktuBuzzerMulai >= DURASI_BUNYI_MS) {
    digitalWrite(PIN_BUZZER, LOW);
    buzzerBerbunyi = false;
  }
}

// Baca suhu + kelembapan dari DHT22. Gagal baca = status lama dipertahankan.
void bacaSensor() {
  float kelembapan = sensorDht.readHumidity();
  float suhu = sensorDht.readTemperature();

  // DHT22 mengembalikan NaN bila gagal dibaca.
  if (isnan(kelembapan) || isnan(suhu)) {
    sensorTerbaca = false;
    Serial.println("DHT22 gagal dibaca, memakai angka terakhir.");
    return;
  }

  kelembapanTerakhir = kelembapan;
  suhuTerakhir = suhu;
  sensorTerbaca = true;
  Serial.print("Suhu: ");
  Serial.print(suhuTerakhir);
  Serial.print(" C, RH: ");
  Serial.print(kelembapanTerakhir);
  Serial.println(" %");
}

// Histeresis: nyala di atas RH_NYALA, mati di bawah RH_MATI,
// di antaranya status dipertahankan. Kipas selalu ikut Peltier.
void perbaruiPengering() {
  if (!sensorTerbaca) {
    return;
  }

  if (kelembapanTerakhir >= RH_NYALA) {
    pengeringAktif = true;
  } else if (kelembapanTerakhir <= RH_MATI) {
    pengeringAktif = false;
  }

  digitalWrite(PIN_MOSFET_PELTIER, pengeringAktif ? HIGH : LOW);
  digitalWrite(PIN_MOSFET_KIPAS, pengeringAktif ? HIGH : LOW);
  digitalWrite(PIN_LED_AKTIF, pengeringAktif ? HIGH : LOW);

  // Buzzer: bunyi singkat tiap siklus baca selama RH di zona jamur.
  if (kelembapanTerakhir >= RH_BAHAYA && !buzzerBerbunyi) {
    digitalWrite(PIN_BUZZER, HIGH);
    buzzerBerbunyi = true;
    waktuBuzzerMulai = millis();
  }
}

// Tampilkan suhu, kelembapan, dan status pengering di LCD.
void tampilkanLcd() {
  layarLcd.clear();
  layarLcd.setCursor(0, 0);
  if (!sensorTerbaca) {
    layarLcd.print("DHT22 tidak ada!");
    layarLcd.setCursor(0, 1);
    layarLcd.print("Cek kabel DATA");
    return;
  }

  // Baris 1: "RH 43.5%  25.0C"
  layarLcd.print("RH ");
  layarLcd.print(kelembapanTerakhir, 1);
  layarLcd.print("%  ");
  layarLcd.print(suhuTerakhir, 1);
  layarLcd.print("C");

  // Baris 2: status pengering atau peringatan zona jamur.
  layarLcd.setCursor(0, 1);
  if (kelembapanTerakhir >= RH_BAHAYA) {
    layarLcd.print("AWAS! ZONA JAMUR");
  } else if (pengeringAktif) {
    layarLcd.print("Keringkan... ON");
  } else {
    layarLcd.print("Kering. OFF");
  }
}
