#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

// --- 配置信息 ---
static BLEUUID serviceUUID("c5878e5f-86f5-4949-8569-d3a541ea920a");
static BLEUUID    charUUID("71450645-7a45-491f-878c-2485e3f48d15");

static boolean doConnect = false;
static boolean connected = false;
static boolean doScan = false;
static BLERemoteCharacteristic* pRemoteCharacteristic;
static BLEAdvertisedDevice* myDevice;

// --- 数据处理变量 ---
float currentData = 0.0;
float maxData = -1.0; 
float minData = 500.0; // 初始值大于传感器的 400cm 最大量程
bool firstDataReceived = false;

// --- 数据计算与打印函数 ---
void aggregateData(float newData) {
    currentData = newData;
    
    if (!firstDataReceived) {
        maxData = newData;
        minData = newData;
        firstDataReceived = true;
    } else {
        if (newData > maxData) maxData = newData;
        if (newData < minData) minData = newData;
    }

    Serial.println("--- BLE DATA REPORT ---");
    Serial.print("Current Dist: "); Serial.print(currentData); Serial.println(" cm");
    Serial.print("Max Recorded: "); Serial.print(maxData);     Serial.println(" cm");
    Serial.print("Min Recorded: "); Serial.print(minData);     Serial.println(" cm");
    Serial.println("-----------------------");
}

// 接收服务器通知的回调
static void notifyCallback(
  BLERemoteCharacteristic* pBLERemoteCharacteristic,
  uint8_t* pData,
  size_t length,
  bool isNotify) {
    
    char buffer[length + 1];
    memcpy(buffer, pData, length);
    buffer[length] = '\0';
    
    float receivedValue = atof(buffer);
    aggregateData(receivedValue);
}

class MyClientCallback : public BLEClientCallbacks {
  void onConnect(BLEClient* pclient) {}
  void onDisconnect(BLEClient* pclient) {
    connected = false;
    Serial.println("Disconnected!");
  }
};

bool connectToServer() {
    Serial.print("Connecting to: ");
    Serial.println(myDevice->getAddress().toString().c_str());

    BLEClient* pClient = BLEDevice::createClient();
    pClient->setClientCallbacks(new MyClientCallback());
    pClient->connect(myDevice);
    
    BLERemoteService* pRemoteService = pClient->getService(serviceUUID);
    if (pRemoteService == nullptr) {
        pClient->disconnect();
        return false;
    }

    pRemoteCharacteristic = pRemoteService->getCharacteristic(charUUID);
    if (pRemoteCharacteristic == nullptr) {
        pClient->disconnect();
        return false;
    }

    if(pRemoteCharacteristic->canNotify())
        pRemoteCharacteristic->registerForNotify(notifyCallback);

    connected = true;
    return true;
}

// --- 修复了错误的扫描回调部分 ---
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
        // 确保在一行内完整判断，避免语法错误
        if (advertisedDevice.haveServiceUUID() && advertisedDevice.isAdvertisingService(serviceUUID)) {
            BLEDevice::getScan()->stop();
            myDevice = new BLEAdvertisedDevice(advertisedDevice);
            doConnect = true;
            doScan = true;
        }
    }
};

void setup() {
    Serial.begin(115200);
    BLEDevice::init("");
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
    pBLEScan->setInterval(1349);
    pBLEScan->setWindow(449);
    pBLEScan->setActiveScan(true);
    pBLEScan->start(5, false);
}

void loop() {
    if (doConnect) {
        if (connectToServer()) {
            Serial.println("Success: Connected to Server!");
        } else {
            Serial.println("Failed to connect.");
        }
        doConnect = false;
    }
    
    if (!connected && doScan) {
        BLEDevice::getScan()->start(0);
    }
    delay(1000);
}