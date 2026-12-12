#include <ArduinoBLE.h>
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;


// --- DEFINISI IKON LED MATRIX (8 baris x 12 kolom) ---
byte icon_standby[8][12] = {
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,1,0,0,1,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0}
}; // Gambar: Tanda Seru (Standby/Menunggu)





byte icon_connected[8][12] = {
  {0,0,0,0,0,0,0,0,0,0,0,1},
  {0,0,0,0,0,0,0,0,0,0,1,1},
  {0,0,0,0,0,0,0,0,0,1,1,0},
  {0,0,0,0,0,0,0,0,1,1,0,0},
  {1,1,0,0,0,0,0,1,1,0,0,0},
  {0,1,1,0,0,0,1,1,0,0,0,0},
  {0,0,1,1,0,1,1,0,0,0,0,0},
  {0,0,0,1,1,1,0,0,0,0,0,0}
}; // Gambar: Centang (Terhubung)


byte icon_disconnected[8][12] = {
  {1,1,0,0,0,0,0,0,0,0,1,1},
  {0,1,1,0,0,0,0,0,0,1,1,0},
  {0,0,1,1,0,0,0,0,1,1,0,0},
  {0,0,0,1,1,0,0,1,1,0,0,0},
  {0,0,0,0,1,1,1,1,0,0,0,0},
  {0,0,0,1,1,0,0,1,1,0,0,0},
  {0,0,1,1,0,0,0,0,1,1,0,0},
  {1,1,0,0,0,0,0,0,0,0,1,1}
}; // Gambar: Silang X (Terputus)



// Definisi Pin L298N ke Arduino
// Motor Kiri (A)
const int ENA = 9;  // Pin PWM untuk kecepatan motor kiri
const int IN1 = 8;
const int IN2 = 7;

// Motor Kanan (B)
const int IN3 = 5;
const int IN4 = 4;
const int ENB = 3;  // Pin PWM untuk kecepatan motor kanan

// Setup BLE Service & Characteristic
BLEService robotService("19B10000-E8F2-537E-4F6C-D104768A1214"); 
// Kita gunakan tipe Byte untuk menerima karakter ASCII tunggal
BLEByteCharacteristic commandChar("19B10001-E8F2-537E-4F6C-D104768A1214", BLERead | BLEWrite);

void setup() {
  Serial.begin(115200);

// Inisialisasi LED Matrix
  matrix.begin();

  // Deklarasi pin sebagai OUTPUT
  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  // Setel kecepatan awal (0-255)
  analogWrite(ENA, 200); 
  analogWrite(ENB, 200);
  stopRobot(); // Pastikan robot diam saat menyala

  // Inisialisasi BLE
  if (!BLE.begin()) {
    Serial.println("Gagal memulai BLE!");
    while (1);
  }

  BLE.setLocalName("RoboCar_R4");
  BLE.setAdvertisedService(robotService);
  robotService.addCharacteristic(commandChar);
  BLE.addService(robotService);

  BLE.advertise();
  Serial.println("BLE Aktif! Siap menerima komando...");

  // Tampilkan ikon standby di LED Matrix
  matrix.renderBitmap(icon_standby, 8, 12);
}

void loop() {
  BLEDevice central = BLE.central();

  if (central) {
    Serial.print("HP Terhubung: "); Serial.println(central.address());

    // Tampilkan ikon centang saat koneksi berhasil
    matrix.renderBitmap(icon_connected, 8, 12);

    while (central.connected()) {
      if (commandChar.written()) {
        char command = (char)commandChar.value(); // Konversi byte ke karakter
        Serial.print("Perintah masuk: "); Serial.println(command);
        executeCommand(command);
      }
    }
    
    Serial.println("HP Terputus! Menghentikan robot demi keamanan...");
    stopRobot(); // Fitur safety (Dead man's switch)
    // Tampilkan ikon X saat terputus
    matrix.renderBitmap(icon_disconnected, 8, 12);

    // Tahan ikon X selama 2 detik agar terlihat, lalu kembali ke standby
    delay(2000);
    matrix.renderBitmap(icon_standby, 8, 12);
  }
}

// --- FUNGSI KONTROL PERGERAKAN ---

void executeCommand(char cmd) {
  switch (cmd) {
    case 'F': moveForward(); break;
    case 'B': moveBackward(); break;
    case 'L': turnLeft(); break;
    case 'R': turnRight(); break;
    case 'S': stopRobot(); break;
    default: stopRobot(); break;
  }
}

void moveForward() {
  digitalWrite(IN1, LOW); 
  digitalWrite(IN2, HIGH); // Kiri Maju
  digitalWrite(IN3, LOW);
   digitalWrite(IN4, HIGH); // Kanan Maju
}

void moveBackward() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW); // Kiri Mundur
  digitalWrite(IN3, HIGH);
   digitalWrite(IN4, LOW); // Kanan Mundur
}

void turnLeft() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW); // Kiri Mundur
  digitalWrite(IN3, LOW); 
  digitalWrite(IN4, HIGH); // Kanan Maju
}

void turnRight() {
  digitalWrite(IN1, LOW);
   digitalWrite(IN2, HIGH); // Kiri Maju
  digitalWrite(IN3, HIGH);
   digitalWrite(IN4, LOW); // Kanan Mundur
}

void stopRobot() {
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}
