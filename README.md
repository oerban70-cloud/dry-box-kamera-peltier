# Dry Box Pengering Lensa Kamera — ESP32 + Peltier TEC1-12706 + DHT22

Lensa kameramu berjamur, padahal disimpan di lemari? Jamur lensa tumbuh
saat kelembapan di atas 60 persen. Alat kecil ini menjaga udara di dalam
kotak kedap (dry box) tetap kering: sensor DHT22 membaca suhu dan
kelembapan, ESP32 menyalakan modul Peltier TEC1-12706 lewat MOSFET
IRLZ44N bila kelembapan melewati 45 persen. Sisi dingin Peltier
mengembunkan uap air di udara kotak, kipas kecil meniup udara melewati
sisi dingin itu supaya pengeringan merata. Begitu kelembapan turun di
bawah 40 persen, Peltier dimatikan lagi (histeresis 5 persen, supaya
Peltier tidak hidup-mati terus). Suhu dan kelembapan tampil di LCD 16x2,
diperbarui tiap 2 detik. Kalau kelembapan menembus 60 persen — zona
jamur — buzzer berbunyi sebagai peringatan segel kotak bocor atau
Peltier tidak bekerja.

Video penjelasan (60 detik):
https://youtube.com/shorts/KuOxwjMUops

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| Peltier TEC1-12706 | Modul pengering (sisi dingin mengembunkan uap air, sisi panas ke heatsink + kipas) |
| DHT22 | Sensor suhu + kelembapan (baca tiap 2 detik) |
| MOSFET IRLZ44N (2x) | Saklar daya Peltier dan kipas (N-channel, logic-level) |
| Kipas 5V | Tiup sisi panas Peltier + edarkan udara kotak |
| LCD 16x2 I2C 0x27 | Tampil suhu, kelembapan + status |
| LED hijau + resistor 220 Ohm | Indikator Peltier aktif |
| Buzzer aktif 5V | Alarm bila kelembapan masuk zona jamur (60 persen) |
| Resistor 10 kOhm | Pull-up DATA DHT22 ke 3V3 |
| Resistor 100 Ohm (2x) | Seri gate kedua MOSFET |
| Resistor 10 kOhm (2x) | Pull-down gate kedua MOSFET ke GND |
| Adaptor 12V, minimal 6A | Catu Peltier (terpisah, JANGAN dari ESP32) |

## Wiring

| Dari | Ke |
|---|---|
| DHT22 DATA | ESP32 GPIO4 (pull-up 10 kOhm ke 3V3) |
| DHT22 VCC | ESP32 3V3 |
| LCD SDA / SCL | ESP32 GPIO21 / GPIO22 |
| LCD VCC | ESP32 VIN 5V |
| MOSFET 1 Gate (Peltier) | ESP32 GPIO5 (lewat resistor 100 Ohm, pull-down 10 kOhm ke GND) |
| MOSFET 1 Drain | Peltier kaki negatif |
| MOSFET 1 Source | GND |
| MOSFET 2 Gate (kipas) | ESP32 GPIO18 (lewat resistor 100 Ohm, pull-down 10 kOhm ke GND) |
| MOSFET 2 Drain | Kipas kaki negatif |
| MOSFET 2 Source | GND |
| Peltier kaki positif | +12V adaptor |
| Kipas kaki positif | 5V (VIN ESP32) |
| LED anoda | ESP32 GPIO2 (lewat resistor 220 Ohm) |
| LED katoda | GND |
| Buzzer positif | ESP32 GPIO19 |
| Buzzer negatif | GND |
| Adaptor GND | Digabung ke GND ESP32 |
| Semua GND | Digabung |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. DHT22 mengukur suhu dan kelembapan udara di dalam kotak, dibaca
   ESP32 tiap 2 detik (DHT22 tidak boleh dibaca lebih cepat dari itu).
2. Kalau kelembapan naik melewati 45 persen, ESP32 menyalakan kedua
   MOSFET — Peltier dan kipas hidup bersama. Sisi dingin Peltier
   mengembunkan uap air, kipas mengedarkan udara kotak melewati sisi
   dingin itu.
3. Kalau kelembapan turun sampai 40 persen, Peltier dan kipas dimatikan.
   Di antara 40 dan 45 persen, status terakhir dipertahankan
   (histeresis).
4. LCD menampilkan kelembapan satu desimal, suhu, dan status:
   "Keringkan... ON" saat Peltier aktif, "Kering. OFF" saat udara
   sudah cukup kering.
5. Kalau kelembapan menembus 60 persen, buzzer berbunyi singkat tiap
   siklus baca dan LCD menampilkan "AWAS! ZONA JAMUR" — tanda segel
   kotak bocor atau Peltier tidak bekerja.
6. Kalau DHT22 lepas atau gagal dibaca, status pengering dipertahankan
   dan LCD menampilkan "DHT22 tidak ada! Cek kabel DATA" — alat tidak
   pernah mengeringkan buta.

## Perhatian — baca sebelum merangkai

- Peltier TEC1-12706 menarik arus sampai sekitar 6 ampere di 12 volt.
  Pakai adaptor 12V yang sanggup 6 ampere atau lebih, dan JANGAN catu
  dari pin 5V ESP32.
- Sisi PANAS Peltier WAJIB dipasang heatsink + kipas. Tanpa itu, panas
  menumpuk, sisi dingin ikut panas, dan modul bisa rusak.
- MOSFET yang dipakai IRLZ44N (logic-level): gate 3,3 volt dari ESP32
  sudah cukup membukanya penuh. IRFZ44N TIDAK cocok langsung karena
  butuh tegangan gate sekitar 10 volt.
- Peltier bersifat resistif, bukan induktif, jadi rangkaian ini tidak
  memakai dioda flyback.
- Yang dikeringkan adalah udara di dalam kotak kedap yang tertutup
  rapat. Kotak yang bocor tidak akan pernah kering — tutup dan
  segelnya sama pentingnya dengan elektroniknya.
- Kipas 5V dicatu dari VIN ESP32 (5V dari USB). Pastikan catu USB
  ESP32 sanggup memberi arus kipas (biasanya 100–200 mA).

## Konfigurasi (di awal sketch)

- `RH_NYALA` (45.0) — Peltier nyala bila kelembapan mencapai nilai ini.
- `RH_MATI` (40.0) — Peltier mati bila kelembapan turun ke nilai ini.
- `RH_BAHAYA` (60.0) — buzzer bunyi bila kelembapan mencapai nilai ini.
- `PIN_DHT22_DATA` (4) / `PIN_MOSFET_PELTIER` (5) /
  `PIN_MOSFET_KIPAS` (18) — pin sensor dan gate.
- `PIN_LED_AKTIF` (2) / `PIN_BUZZER` (19) — pin indikator dan alarm.
- `PIN_SDA_LCD` (21) / `PIN_SCL_LCD` (22) — pin bus I2C LCD.
- `ALAMAT_LCD` (0x27) — alamat I2C LCD. Kalau LCD tidak tampil, coba
  0x3F.
- `INTERVAL_BACA_MS` (2000) — seberapa sering sensor dibaca.

## Library yang dibutuhkan

| Library | Versi | Keterangan |
|---|---|---|
| DHT sensor library | 1.4.7 | Sensor DHT22 |
| Adafruit Unified Sensor | 1.1.15 | Dependensi DHT |
| LiquidCrystal_I2C | 1.1.2 | LCD 16x2 I2C |

Semua library di atas juga tersedia sebagai ZIP di folder [`libraries/`](libraries/)
— install lewat Arduino IDE: Sketch → Include Library → Add .ZIP Library.

## Compile

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 DryBoxKameraPeltier
```

Terverifikasi 11 Des 2026: sketch 317.957 byte (24% flash),
RAM 24.656 byte (7%), ESP32 core 4.0.0.

## Lisensi

MIT — lihat [LICENSE](LICENSE).
