#include <ArduinoBLE.h>
#include "Arduino_LED_Matrix.h"

ArduinoLEDMatrix matrix;

// --- DEFINISI IKON LED MATRIX 
byte icon_standby[8][12] = {
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,1,0,0,1,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,0,0,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0},
  {0,0,0,0,0,1,1,0,0,0,0,0}
}; // Tanda Seru (Standby)

byte icon_connected[8][12] = {
  {0,0,0,0,0,0,0,0,0,0,0,1},
  {0,0,0,0,0,0,0,0,0,0,1,1},
  {0,0,0,0,0,0,0,0,0,1,1,0},
  {0,0,0,0,0,0,0,0,1,1,0,0},
  {1,1,0,0,0,0,0,1,1,0,0,0},
  {0,1,1,0,0,0,1,1,0,0,0,0},
  {0,0,1,1,0,1,1,0,0,0,0,0},
  {0,0,0,1,1,1,0,0,0,0,0,0}
}; // Centang (Terhubung)

byte icon_disconnected[8][12] = {
  {1,1,0,0,0,0,0,0,0,0,1,1},
  {0,1,1,0,0,0,0,0,0,1,1,0},
  {0,0,1,1,0,0,0,0,1,1,0,0},
  {0,0,0,1,1,0,0,1,1,0,0,0},
  {0,0,0,0,1,1,1,1,0,0,0,0},
  {0,0,0,1,1,0,0,1,1,0,0,0},
  {0,0,1,1,0,0,0,0,1,1,0,0},
  {1,1,0,0,0,0,0,0,0,0,1,1}
}; // Silang X (Terputus)

// --- DEFINISI PIN L298N ---
const int ENA = 9;
const int IN1 = 8;
const int IN2 = 7;

const int IN3 = 5;
const int IN4 = 4;
const int ENB = 3;

// --- DEFINISI PIN ULTRASONIK & BUZZER ---
const int TRIG_PIN   = 10;
const int ECHO_PIN   = 11;
const int BUZZER_PIN = 12;

// --- PENGATURAN 3 ZONA JARAK & KECEPATAN PWM ---
const int DIST_STOP_CM = 10;   // STOP jika < 10 cm
const int DIST_SLOW_CM = 25;   // SLOW jika 10 - 25 cm (SAFE jika > 25 cm)

const int SPEED_FULL = 200;    // Kecepatan normal (SAFE / mundur / belok)
const int SPEED_SLOW = 125;    // Kecepatan lambat (SLOW - sesuaikan jika roda kurang torsi)

// Timer non-blocking
const unsigned long SENSOR_INTERVAL = 70;  // Baca sensor tiap 70 ms
const unsigned long BEEP_INTERVAL   = 250; // Kecepatan kedip buzzer saat SLOW
unsigned long lastSensorCheck = 0;
unsigned long lastBeepToggle  = 0;
bool buzzerState = false;

enum Zone { ZONE_SAFE, ZONE_SLOW, ZONE_STOP };
Zone currentZone = ZONE_SAFE;
char currentCommand = 'S';

// Setup BLE Service & Characteristic
BLEService robotService("19B10000-E8F2-537E-4F6C-D104768A1214"); 
BLEByteCharacteristic commandChar("19B10001-E8F2-537E-4F6C-D104768A1214", BLERead | BLEWrite);

void setup() {
  Serial.begin(115200);
  matrix.begin();

  // Pin L298N
  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  // Pin Ultrasonik & Buzzer
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  setMotorSpeed(SPEED_FULL);
  stopRobot();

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
  Serial.println("BLE Aktif! Sistem 3 Zona Siap...");
  matrix.renderBitmap(icon_standby, 8, 12);
}

void loop() {
  BLEDevice central = BLE.central();

  if (central) {
    Serial.print("HP Terhubung: "); Serial.println(central.address());
    matrix.renderBitmap(icon_connected, 8, 12);

    while (central.connected()) {
      unsigned long now = millis();

      // 1. Cek jarak ultrasonik secara berkala
      if (now - lastSensorCheck >= SENSOR_INTERVAL) {
        lastSensorCheck = now;
        updateZoneByDistance();
      }

      // 2. Kelola bunyi buzzer putus-putus khusus di zona SLOW
      if (currentZone == ZONE_SLOW && (now - lastBeepToggle >= BEEP_INTERVAL)) {
        lastBeepToggle = now;
        buzzerState = !buzzerState;
        digitalWrite(BUZZER_PIN, buzzerState);
      }

      // 3. Cek perintah masuk dari HP via BLE
      if (commandChar.written()) {
        char command = (char)commandChar.value();
        Serial.print("Perintah masuk: "); Serial.println(command);
        executeCommand(command);
      }
    }
    
    // Safety saat HP terputus
    Serial.println("HP Terputus! Menghentikan robot...");
    stopRobot();
    digitalWrite(BUZZER_PIN, LOW);
    currentZone = ZONE_SAFE;
    matrix.renderBitmap(icon_disconnected, 8, 12);

    delay(2000);
    matrix.renderBitmap(icon_standby, 8, 12);
  }
}

// --- LOGIKA 3 ZONA (SAFE, SLOW, STOP) ---

void updateZoneByDistance() {
  int distance = readDistanceCM();

  if (distance > 0 && distance < DIST_STOP_CM) {
    // ZONA STOP (< 10 cm)
    if (currentZone != ZONE_STOP) {
      Serial.print("[STOP] Halangan: "); Serial.print(distance); Serial.println(" cm");
    }
    currentZone = ZONE_STOP;
    digitalWrite(BUZZER_PIN, HIGH); // Alarm bunyi terus

    if (currentCommand == 'F') {
      stopRobot();
    }

  } else if (distance >= DIST_STOP_CM && distance <= DIST_SLOW_CM) {
    // ZONA SLOW (10 - 25 cm)
    if (currentZone != ZONE_SLOW) {
      Serial.print("[SLOW] Halangan: "); Serial.print(distance); Serial.println(" cm");
    }
    currentZone = ZONE_SLOW;

    // Turunkan kecepatan otomatis jika sedang melaju maju
    if (currentCommand == 'F') {
      setMotorSpeed(SPEED_SLOW);
    }

  } else {
    // ZONA SAFE (> 25 cm)
    if (currentZone != ZONE_SAFE) {
      Serial.println("[SAFE] Jalur aman");
    }
    currentZone = ZONE_SAFE;
    buzzerState = false;
    digitalWrite(BUZZER_PIN, LOW); // Buzzer mati

    // Kembalikan kecepatan normal jika sedang melaju maju
    if (currentCommand == 'F') {
      setMotorSpeed(SPEED_FULL);
    }
  }
}

int readDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 15000);
  if (duration == 0) return 999;
  return duration * 0.034 / 2;
}

// --- FUNGSI KONTROL PERGERAKAN ---

void setMotorSpeed(int pwmSpeed) {
  analogWrite(ENA, pwmSpeed);
  analogWrite(ENB, pwmSpeed);
}

void executeCommand(char cmd) {
  switch (cmd) {
    case 'F':
      if (currentZone == ZONE_STOP) {
        Serial.println("Maju ditolak: Zona STOP!");
        stopRobot();
      } else if (currentZone == ZONE_SLOW) {
        setMotorSpeed(SPEED_SLOW);
        moveForward();
      } else {
        setMotorSpeed(SPEED_FULL);
        moveForward();
      }
      break;
    case 'B':
      setMotorSpeed(SPEED_FULL);
      moveBackward();
      break;
    case 'L':
      setMotorSpeed(SPEED_FULL);
      turnLeft();
      break;
    case 'R':
      setMotorSpeed(SPEED_FULL);
      turnRight();
      break;
    case 'S':
      stopRobot();
      break;
    default:
      stopRobot();
      break;
  }
}

void moveForward() {
  currentCommand = 'F';
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); // Kiri Maju
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); // Kanan Maju
}

void moveBackward() {
  currentCommand = 'B';
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // Kiri Mundur
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  // Kanan Mundur
}

void turnLeft() {
  currentCommand = 'L';
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // Kiri Mundur
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH); // Kanan Maju
}

void turnRight() {
  currentCommand = 'R';
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); // Kiri Maju
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);  // Kanan Mundur
}

void stopRobot() {
  currentCommand = 'S';
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}
