#include <NimBLEDevice.h>

#define BUTTON_PIN 9  // Встроенная кнопка BOOT на ESP32-C3
#define LED_PIN 8     // Встроенный светодиод на ESP32-C3 SuperMini

// Стандартные UUID сервиса FIDO2 / U2F по BLE (CTAP)
#define FIDO_SERVICE_UUID        "0000fffd-0000-1000-8000-00805f9b34fb"
#define FIDO_CONTROL_POINT_UUID  "f1d0fff1-deaa-ecee-b42f-c9ba7ed623bb"
#define FIDO_STATUS_UUID         "f1d0fff2-deaa-ecee-b42f-c9ba7ed623bb"
#define FIDO_CONTROL_LEN_UUID    "f1d0fff3-deaa-ecee-b42f-c9ba7ed623bb"
#define FIDO_SERVICE_REV_UUID    "00002a28-0000-1000-8000-00805f9b34fb"

NimBLECharacteristic* pStatusChar;
bool requestPending = false;

class ControlPointCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
    std::string rxValue = pCharacteristic->getValue();
    if (rxValue.length() > 0) {
      requestPending = true;
    }
  }
};

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH); // Выключаем светодиод (инверсная логика на C3)

  NimBLEDevice::init("SOAK9-FIDO2-Key");
  NimBLEDevice::setSecurityAuth(true, true, true);

  NimBLEServer* pServer = NimBLEDevice::createServer();
  NimBLEService* pFidoService = pServer->createService(FIDO_SERVICE_UUID);

  NimBLECharacteristic* pControlPoint = pFidoService->createCharacteristic(
    FIDO_CONTROL_POINT_UUID,
    NIMBLE_PROPERTY::WRITE
  );
  pControlPoint->setCallbacks(new ControlPointCallbacks());

  pStatusChar = pFidoService->createCharacteristic(
    FIDO_STATUS_UUID,
    NIMBLE_PROPERTY::NOTIFY
  );

  NimBLECharacteristic* pControlLen = pFidoService->createCharacteristic(
    FIDO_CONTROL_LEN_UUID,
    NIMBLE_PROPERTY::READ
  );
  uint8_t maxLen[2] = {0x00, 0x40}; // 64 байта
  pControlLen->setValue(maxLen, 2);

  NimBLECharacteristic* pRev = pFidoService->createCharacteristic(
    FIDO_SERVICE_REV_UUID,
    NIMBLE_PROPERTY::READ
  );
  uint8_t rev[3] = {0x31, 0x2E, 0x30}; // "1.0"
  pRev->setValue(rev, 3);

  pFidoService->start();

  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(FIDO_SERVICE_UUID);
  pAdvertising->setAppearance(0x03C0); // Generic HID / Security Key
  pAdvertising->start();

  Serial.println("SOAK9 BLE FIDO2 Key Ready!");
}

void loop() {
  if (requestPending) {
    // Мигаем светодиодом, ожидая нажатия BOOT
    digitalWrite(LED_PIN, (millis() / 150) % 2);
    if (digitalRead(BUTTON_PIN) == LOW) {
      delay(50);
      if (digitalRead(BUTTON_PIN) == LOW) {
        uint8_t ack = 0x00;
        pStatusChar->setValue(&ack, 1);
        pStatusChar->notify();
        requestPending = false;
        digitalWrite(LED_PIN, HIGH);
        Serial.println("User presence confirmed via BOOT!");
        delay(500);
      }
    }
  }
  delay(10);
}
