/**
 * PRACTICA 3C - BLE con ESP32
 * Servidor BLE con:
 * - Servicio personalizado
 * - Característica de lectura (ADC en GPIO36)
 * - Característica de escritura (LED en GPIO2)
 * - Mensajes de conexión/desconexión por Serial
 * 
 * Generado con IA para fines educativos
 * Universitat Politècnica de Catalunya (UPC)
 * Microprocesadores y Sistemas Digitales - Curso 2025-2026
 */

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#define SERVICE_UUID            "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHARACTERISTIC_ADC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define CHARACTERISTIC_LED_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a9"
#define CHARACTERISTIC_JSON_UUID "beb5483e-36e1-4688-b7f5-ea07361b26b0"  // NUEVO

#define LED_PIN 2
#define ADC_PIN 36

bool deviceConnected = false;
bool ledState = false;
int adcValue = 0;
unsigned long startTime = 0;

BLECharacteristic *pCharacteristicADC = nullptr;
BLECharacteristic *pCharacteristicLED = nullptr;
BLECharacteristic *pCharacteristicJSON = nullptr;  // NUEVO
BLEServer *pServer = nullptr;

unsigned long lastNotifyTime = 0;
unsigned long lastJSONUpdateTime = 0;  // NUEVO
const long notifyInterval = 1000;
const long jsonUpdateInterval = 500;   // NUEVO

// --- NUEVA FUNCIÓN: Generar string JSON con el estado actual ---
String getJSONString() {
  unsigned long uptimeSeconds = (millis() - startTime) / 1000;
  String ledStatus = ledState ? "true" : "false";
  
  String json = "{\"adc\":" + String(adcValue) +
                ",\"led\":" + ledStatus +
                ",\"uptime\":" + String(uptimeSeconds) + "}";
  
  return json;
}

class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("✅ [BLE] Cliente CONECTADO");
  }

  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("❌ [BLE] Cliente DESCONECTADO");
    pServer->getAdvertising()->start();
  }
};

class LedCharacteristicCallbacks: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pCharacteristic) {
    std::string value = pCharacteristic->getValue();
    
    if (value.length() > 0) {
      Serial.print("📝 [LED] Valor recibido: ");
      for (int i = 0; i < value.length(); i++) {
        Serial.printf("0x%02X ", value[i]);
      }
      Serial.println("");
      
      uint8_t state = value[0];
      
      if (state == 0x01) {
        digitalWrite(LED_PIN, HIGH);
        ledState = true;
        Serial.println("   → LED ENCENDIDO");
      } 
      else if (state == 0x00) {
        digitalWrite(LED_PIN, LOW);
        ledState = false;
        Serial.println("   → LED APAGADO");
      }
    }
  }
};

void setup() {
  Serial.begin(115200);
  Serial.println("");
  Serial.println("========================================");
  Serial.println("   PRÁCTICA 3C - BLE con ESP32");
  Serial.println("   VERSIÓN FINAL CON JSON");
  Serial.println("========================================");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  ledState = false;
  
  startTime = millis();

  BLEDevice::init("ESP32-BLE-Lab3");
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);

  // Característica ADC con NOTIFY
  pCharacteristicADC = pService->createCharacteristic(
    CHARACTERISTIC_ADC_UUID,
    BLECharacteristic::PROPERTY_READ |
    BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharacteristicADC->addDescriptor(new BLE2902());
  pCharacteristicADC->setValue("0");

  // Característica LED con WRITE
  pCharacteristicLED = pService->createCharacteristic(
    CHARACTERISTIC_LED_UUID,
    BLECharacteristic::PROPERTY_WRITE
  );
  pCharacteristicLED->setCallbacks(new LedCharacteristicCallbacks());
  pCharacteristicLED->setValue("0");

  // --- NUEVA Característica JSON con READ ---
  pCharacteristicJSON = pService->createCharacteristic(
    CHARACTERISTIC_JSON_UUID,
    BLECharacteristic::PROPERTY_READ
  );
  String initialJSON = getJSONString();
  pCharacteristicJSON->setValue(initialJSON.c_str());
  Serial.println("   ✅ Característica JSON creada (READ)");

  pService->start();

  BLEAdvertising *pAdvertising = pServer->getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06);
  pAdvertising->setMinPreferred(0x12);
  
  pServer->getAdvertising()->start();
  
  Serial.println("========================================");
  Serial.println("✅ Servidor BLE listo. Busca 'ESP32-BLE-Lab3'");
  Serial.println("   📢 NOTIFICACIONES ADC cada 1s");
  Serial.println("   📄 Característica JSON con estado");
  Serial.println("========================================");
}

void loop() {
  // Leer ADC
  adcValue = analogRead(ADC_PIN);
  
  // Actualizar valor interno de la característica ADC
  if (pCharacteristicADC != nullptr) {
    String adcString = String(adcValue);
    pCharacteristicADC->setValue(adcString.c_str());
  }
  
  // --- NUEVO: Actualizar JSON periódicamente ---
  unsigned long currentMillis = millis();
  if (currentMillis - lastJSONUpdateTime >= jsonUpdateInterval) {
    lastJSONUpdateTime = currentMillis;
    if (pCharacteristicJSON != nullptr) {
      String jsonString = getJSONString();
      pCharacteristicJSON->setValue(jsonString.c_str());
    }
  }
  
  // Enviar notificaciones ADC cada 1 segundo
  if (deviceConnected) {
    if (currentMillis - lastNotifyTime >= notifyInterval) {
      lastNotifyTime = currentMillis;
      
      if (pCharacteristicADC != nullptr) {
        String adcString = String(adcValue);
        pCharacteristicADC->setValue(adcString.c_str());
        pCharacteristicADC->notify();
        Serial.printf("📢 [NOTIFY] ADC = %d\n", adcValue);
        
        // Mostrar JSON actual para depuración
        Serial.println("   📄 JSON: " + getJSONString());
      }
    }
  }
  
  delay(10);
}