#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <map>

#define LED_PIN 2
#define LED_ACTIVE_LOW false
#define TARGET_DISTANCE 1.0
#define TX_POWER -59
#define PATH_LOSS_FACTOR 2
#define RSSI_THRESHOLD -70 

#define SERVICE_UUID "12345678-1234-1234-1234-123456789ABC"
#define CHARACTERISTIC_UUID "87654321-4321-4321-4321-876543210987"

#define ALLOWED_DEVICE_ADDRESS "F8:5E:A0:0B:31:D6"
BLEServer* pServer = nullptr;
BLECharacteristic* pCharacteristic = nullptr;
bool deviceConnected = false;
bool isClose = false;
unsigned long lastBlinkTime = 0;
bool ledState = false;
std::map<String, int> clientRssiMap;

class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
    deviceConnected = true;
    String clientAddr = BLEAddress(param->connect.remote_bda).toString().c_str();
    if (clientAddr.equalsIgnoreCase(ALLOWED_DEVICE_ADDRESS)) {
      deviceConnected = true;
      clientRssiMap[clientAddr] = -100;
      Serial.println("Appareil autorisé connecté: " + clientAddr + " ! LED commence à clignoter.");
    } else {
      Serial.println("Connexion refusée pour: " + clientAddr);
      pServer->disconnectClient(param->connect.conn_id); // Déconnecter les appareils non autorisés
    }
  }

  void onDisconnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
    String clientAddr = BLEAddress(param->disconnect.remote_bda).toString().c_str();
    clientRssiMap.erase(clientAddr);
    deviceConnected = !clientRssiMap.empty();
    if (!deviceConnected) {
      isClose = false;
      digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW);
      Serial.println("Tous déconnectés.");
      BLEDevice::startAdvertising();
    }
  }
};

class MyCharacteristicCallbacks : public BLECharacteristicCallbacks {
  void onRead(BLECharacteristic* pCharacteristic) {
    
    if (deviceConnected) {
      for (auto const& pair : clientRssiMap) {
        float distance = pow(10.0, ((float)(TX_POWER - pair.second) / (10 * PATH_LOSS_FACTOR)));
        isClose = (distance <= TARGET_DISTANCE);
        if (isClose) {
          Serial.println("Appareil autorisé détecté à ≤1m ! LED fixe.");
        }
      }
    }
  }
};

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) {
    String clientAddr = advertisedDevice.getAddress().toString().c_str();
    clientRssiMap[clientAddr] = advertisedDevice.getRSSI();
    Serial.print("RSSI mesuré pour ");
    Serial.print(clientAddr.c_str());
    Serial.print(": ");
    Serial.println(clientRssiMap[clientAddr]);

    bool anyClose = false;
    for (auto const& pair : clientRssiMap) {
      float distance = pow(10.0, ((float)(TX_POWER - pair.second) / (10 * PATH_LOSS_FACTOR)));
      if (distance <= TARGET_DISTANCE) {
        anyClose = true;
        break;
      }
    }
    isClose = anyClose;
    if (isClose) {
      Serial.println("Client détecté à ≤1m ! LED fixe.");
    }
  }
};

void setup() {
  Serial.begin(115200);
  Serial.println("Démarrage de la clé BLE...");
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW);

  BLEDevice::init("MaCleESP32");
  BLEDevice::setPower(ESP_PWR_LVL_P3);
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService* pService = pServer->createService(SERVICE_UUID);

  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharacteristic->addDescriptor(new BLE2902());

  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06);
  BLEDevice::startAdvertising();
  Serial.println("Advertisement démarré.");
}

void loop() {
  if (deviceConnected) {
    if (isClose) {
      digitalWrite(LED_PIN, LED_ACTIVE_LOW ? LOW : HIGH);
    } else {
      unsigned long currentTime = millis();
      if (currentTime - lastBlinkTime >= 500) {
        ledState = !ledState;
        digitalWrite(LED_PIN, ledState ? (LED_ACTIVE_LOW ? LOW : HIGH) : (LED_ACTIVE_LOW ? HIGH : LOW));
        lastBlinkTime = currentTime;
      }
    }

    static unsigned long lastScanTime = 0;
    if (millis() - lastScanTime >= 10000) {
      BLEScan* pBLEScan = BLEDevice::getScan();
      pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
      pBLEScan->setActiveScan(true);
      pBLEScan->setInterval(100);
      pBLEScan->setWindow(99);
      pBLEScan->start(2, false);
      lastScanTime = millis();
    }
  }
  delay(100);
}