#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>

#define RST_PIN 9
#define SS_PIN 10
#define GREEN_LED 7
#define RED_LED 6
#define BUZZER 5

MFRC522 rfid(SS_PIN, RST_PIN);
LiquidCrystal_I2C lcd(0x27, 16, 2);

bool adminMode = false;
byte currentUID[4];

// EEPROM Haritası:
// Adres 0: 0xAA ise Admin tanımlı.
// Adres 1-4: Admin UID
// Adres 5: Kayıtlı kullanıcı sayısı (N)
// Adres 6'dan itibaren: Kullanıcı UID'leri (4'er byte)

void setup() {
  Serial.begin(9600);
  SPI.begin();
  rfid.PCD_Init();
  lcd.init();
  lcd.backlight();

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  // Sistemi kontrol et
  if (EEPROM.read(0) != 0xAA) {
    lcd.clear();
    lcd.print("Sistem Bos!");
    lcd.setCursor(0, 1);
    lcd.print("Admin Kart Okut");
  } else {
    normalModEkrani();
  }
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return;

  // Okunan kartın UID'sini al
  for (byte i = 0; i < 4; i++) {
    currentUID[i] = rfid.uid.uidByte[i];
  }

  // 1. Durum: Sistemde Admin yoksa (İlk kurulum)
  if (EEPROM.read(0) != 0xAA) {
    adminAyarla(currentUID);
    rfid.PICC_HaltA();
    return;
  }

  // 2. Durum: Okutulan kart Admin kartı mı?
  if (isAdmin(currentUID)) {
    adminMode = !adminMode; // Modu değiştir (Açık/Kapalı)
    if (adminMode) {
      uyariSesi(2);
      lcd.clear();
      lcd.print("---ADMIN MODU---");
      lcd.setCursor(0, 1);
      lcd.print("Kart Ekle/Sil");
      digitalWrite(GREEN_LED, HIGH);
      digitalWrite(RED_LED, HIGH);
    } else {
      uyariSesi(1);
      digitalWrite(GREEN_LED, LOW);
      digitalWrite(RED_LED, LOW);
      normalModEkrani();
    }
  } 
  // 3. Durum: Admin modundaysak (Kart Ekle/Sil)
  else if (adminMode) {
    int userIndex = findUser(currentUID);
    if (userIndex >= 0) {
      deleteUser(userIndex); // Varsa sil
    } else {
      addUser(currentUID);   // Yoksa ekle
    }
  } 
  // 4. Durum: Normal moddaysak (Geçiş Kontrolü)
  else {
    if (findUser(currentUID) >= 0) {
      gecisIzni();
    } else {
      gecisRed();
    }
  }

  rfid.PICC_HaltA(); // Okumayı durdur
  delay(1000); // Peş peşe okumayı engelle
}

// --- YARDIMCI FONKSİYONLAR ---

void adminAyarla(byte* uid) {
  EEPROM.write(0, 0xAA); // Admin tanımlandı işareti
  for (int i = 0; i < 4; i++) {
    EEPROM.write(1 + i, uid[i]);
  }
  EEPROM.write(5, 0); // Kullanıcı sayısı başlangıçta 0
  
  lcd.clear();
  lcd.print("Admin Kaydedildi!");
  uyariSesi(3);
  delay(2000);
  normalModEkrani();
}

bool isAdmin(byte* uid) {
  for (int i = 0; i < 4; i++) {
    if (EEPROM.read(1 + i) != uid[i]) return false;
  }
  return true;
}

int findUser(byte* uid) {
  byte userCount = EEPROM.read(5);
  for (int i = 0; i < userCount; i++) {
    bool match = true;
    for (int j = 0; j < 4; j++) {
      if (EEPROM.read(6 + (i * 4) + j) != uid[j]) {
        match = false;
        break;
      }
    }
    if (match) return i; // Kullanıcının indexini döndür
  }
  return -1; // Bulunamadı
}

void addUser(byte* uid) {
  byte userCount = EEPROM.read(5);
  if (userCount >= 250) {
    lcd.clear(); lcd.print("Hafiza Dolu!");
    uyariSesi(longBeep); delay(2000); return;
  }
  for (int i = 0; i < 4; i++) {
    EEPROM.write(6 + (userCount * 4) + i, uid[i]);
  }
  EEPROM.write(5, userCount + 1);
  lcd.clear(); lcd.print("Kart Eklendi!");
  uyariSesi(1); delay(1500);
  lcd.clear(); lcd.print("---ADMIN MODU---"); lcd.setCursor(0,1); lcd.print("Kart Ekle/Sil");
}

void deleteUser(int index) {
  byte userCount = EEPROM.read(5);
  // Silinen kartın yerine en sondaki kartı taşıyarak boşluğu kapat
  int lastUserIndex = userCount - 1;
  if (index != lastUserIndex) {
    for (int i = 0; i < 4; i++) {
      byte lastUserByte = EEPROM.read(6 + (lastUserIndex * 4) + i);
      EEPROM.write(6 + (index * 4) + i, lastUserByte);
    }
  }
  EEPROM.write(5, userCount - 1);
  lcd.clear(); lcd.print("Kart Silindi!");
  uyariSesi(2); delay(1500);
  lcd.clear(); lcd.print("---ADMIN MODU---"); lcd.setCursor(0,1); lcd.print("Kart Ekle/Sil");
}

void gecisIzni() {
  lcd.clear();
  lcd.print("Giris Basarili!");
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(BUZZER, HIGH); delay(200); digitalWrite(BUZZER, LOW);
  delay(1500);
  digitalWrite(GREEN_LED, LOW);
  normalModEkrani();
}

void gecisRed() {
  lcd.clear();
  lcd.print("Yetkisiz Kart!");
  digitalWrite(RED_LED, HIGH);
  for(int i=0; i<3; i++){ digitalWrite(BUZZER, HIGH); delay(100); digitalWrite(BUZZER, LOW); delay(100); }
  delay(1200);
  digitalWrite(RED_LED, LOW);
  normalModEkrani();
}

void normalModEkrani() {
  lcd.clear();
  lcd.print("Sistem Aktif");
  lcd.setCursor(0, 1);
  lcd.print("Kartinizi Okutun");
}

void uyariSesi(int kez) {
  for (int i = 0; i < kez; i++) {
    digitalWrite(BUZZER, HIGH); delay(100); digitalWrite(BUZZER, LOW); delay(100);
  }
}