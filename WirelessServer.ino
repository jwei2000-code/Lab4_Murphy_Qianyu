#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <stdlib.h>

// ================= NEW: HC-SR04 pin definitions =================
#define TRIG_PIN 9
#define ECHO_PIN 8
// ================================================================

BLEServer* pServer = NULL;
BLECharacteristic* pCharacteristic = NULL;
bool deviceConnected = false;
bool oldDeviceConnected = false;
unsigned long previousMillis = 0;
const long interval = 1000;

// ================= NEW: variables for sensor & DSP ===============
long duration;
float rawDistance;

// moving average filter
const int WINDOW_SIZE = 5;
float distanceBuffer[WINDOW_SIZE];
int bufferIndex = 0;
float denoisedDistance = 0;
// ================================================================

#define SERVICE_UUID        "c5878e5f-86f5-4949-8569-d3a541ea920a"
#define CHARACTERISTIC_UUID "71450645-7a45-491f-878c-2485e3f48d15"

class MyServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) {
        deviceConnected = true;
    };

    void onDisconnect(BLEServer* pServer) {
        deviceConnected = false;
    }
};

// ================= NEW: DSP function (moving average) =============
float movingAverage(float newValue) {
    distanceBuffer[bufferIndex] = newValue;
    bufferIndex = (bufferIndex + 1) % WINDOW_SIZE;

    float sum = 0;
    for (int i = 0; i < WINDOW_SIZE; i++) {
        sum += distanceBuffer[i];
    }
    return sum / WINDOW_SIZE;
}
// ================================================================

void setup() {
    Serial.begin(115200);
    Serial.println("Starting BLE work!");

    // ================= NEW: HC-SR04 pin setup =====================
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);
    // =============================================================

    BLEDevice::init("MurfCin");
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks());

    BLEService *pService = pServer->createService(SERVICE_UUID);

    pCharacteristic = pService->createCharacteristic(
        CHARACTERISTIC_UUID,
        BLECharacteristic::PROPERTY_READ |
        BLECharacteristic::PROPERTY_WRITE |
        BLECharacteristic::PROPERTY_NOTIFY
    );

    pCharacteristic->addDescriptor(new BLE2902());
    pCharacteristic->setValue("Waiting...");
    pService->start();

    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    Serial.println("BLE ready!");
}

void loop() {

    // ================= NEW: HC-SR04 distance measurement ==========
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);

    duration = pulseIn(ECHO_PIN, HIGH);
    rawDistance = duration * 0.034 / 2;  // cm
    // =============================================================

    // ================= NEW: DSP denoising ========================
    denoisedDistance = movingAverage(rawDistance);
    // =============================================================

    // ================= NEW: Serial print =========================
    Serial.print("Raw Distance: ");
    Serial.print(rawDistance);
    Serial.print(" cm | Denoised Distance: ");
    Serial.print(denoisedDistance);
    Serial.println(" cm");
    // =============================================================

    // ================= MODIFIED: BLE condition ===================
    if (deviceConnected) {
        if (denoisedDistance < 30.0) {
            unsigned long currentMillis = millis();
            if (currentMillis - previousMillis >= interval) {
                previousMillis = currentMillis;

                String msg = String(denoisedDistance, 2);
                pCharacteristic->setValue(msg);
                pCharacteristic->notify();

                Serial.print("BLE Notify: ");
                Serial.println(msg);
            }
        }
    }
    // =============================================================

    // disconnecting
    if (!deviceConnected && oldDeviceConnected) {
        delay(500);
        pServer->startAdvertising();
        Serial.println("Start advertising");
        oldDeviceConnected = deviceConnected;
    }

    // connecting
    if (deviceConnected && !oldDeviceConnected) {
        oldDeviceConnected = deviceConnected;
    }

    delay(200);
}
