#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEClient.h>

#define LED_PIN 2 // Broche D2 (GPIO 2)
#define LED_ACTIVE_LOW false // LED active à l’état haut (HIGH = ON, LOW = OFF)
#define SCAN_TIME 5 // Durée du scan BLE en secondes
#define TARGET_DISTANCE 1.0 // Distance cible en mètres
#define TX_POWER -59 // Puissance d'émission typique en dBm (ajustez selon l'appareil)
#define PATH_LOSS_FACTOR 2 // Facteur de perte de propagation (environnement ouvert)

BLEClient* pClient = nullptr;
BLEAdvertisedDevice* targetDevice = nullptr;
bool deviceConnected = false;

class MyClientCallback : public BLEClientCallbacks {
  void onConnect(BLEClient* pclient) {
    deviceConnected = true;
    Serial.println("Appareil connecté !");
    digitalWrite(LED_PIN, LED_ACTIVE_LOW ? LOW : HIGH); // Allumer la LED à la connexion
  }

  void onDisconnect(BLEClient* pclient) {
    deviceConnected = false;
    Serial.println("Appareil déconnecté.");
    digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW); // Éteindre la LED à la déconnexion
    targetDevice = nullptr; // Réinitialiser pour permettre un nouveau scan
    delete pClient;
    pClient = nullptr;
  }
};

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) {
    if (!deviceConnected && !targetDevice) {
      Serial.print("Appareil trouvé : ");
      Serial.print(advertisedDevice.getName().c_str());
      Serial.print(" | Adresse : ");
      Serial.println(advertisedDevice.getAddress().toString().c_str());
      BLEDevice::getScan()->stop(); // Arrêter le scan
      targetDevice = new BLEAdvertisedDevice(advertisedDevice); // Stocker le premier appareil détecté
    }
  }
};

void setup() {
  Serial.begin(115200);
  Serial.println("Démarrage...");

  // Configurer la LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW); // Éteindre la LED au démarrage

  // Initialiser BLE
  BLEDevice::init("");
}

void loop() {
  if (!deviceConnected && !targetDevice) {
    // Lancer un scan pour trouver un appareil
    Serial.println("Lancement du scan BLE...");
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(99);
    pBLEScan->start(SCAN_TIME, false);
    pBLEScan->clearResults();
  } else if (targetDevice && !deviceConnected) {
    // Tenter de se connecter à l'appareil
    Serial.print("Tentative de connexion à : ");
    Serial.println(targetDevice->getAddress().toString().c_str());
    pClient = BLEDevice::createClient();
    pClient->setClientCallbacks(new MyClientCallback());
    if (pClient->connect(targetDevice)) {
      Serial.println("Connexion réussie.");
    } else {
      Serial.println("Échec de la connexion.");
      delete pClient;
      pClient = nullptr;
      targetDevice = nullptr; // Réinitialiser pour retenter un scan
    }
  } else if (deviceConnected && pClient) {
    // Obtenir le RSSI de la connexion active
    int rssi = pClient->getRssi();
    Serial.print("RSSI : ");
    Serial.print(rssi);
    Serial.print(" dBm");

    // Calculer la distance
    float distance = pow(10.0, ((float)(TX_POWER - rssi) / (10 * PATH_LOSS_FACTOR)));
    Serial.print(" | Distance estimée : ");
    Serial.print(distance);
    Serial.println(" m");

    // Contrôler la LED en fonction de la distance
    if (distance <= TARGET_DISTANCE) {
      digitalWrite(LED_PIN, LED_ACTIVE_LOW ? LOW : HIGH); // Allumer la LED
      Serial.println("LED allumée (distance ≤ 1m)");
    } else {
      digitalWrite(LED_PIN, LED_ACTIVE_LOW ? HIGH : LOW); // Éteindre la LED
      Serial.println("LED éteinte (distance > 1m)");
    }
  }

  delay(1000); // Attendre 1 seconde avant le prochain cycle
}