#include "ble_vesc.h"

// Singleton instance for static callback access
static BLEVescManager* g_instance = nullptr;

// ----------------------------------------------------------------------------
// BLE Callbacks
// ----------------------------------------------------------------------------

class VescClientCallbacks : public BLEClientCallbacks {
public:
    void onConnect(BLEClient* pClient) override {
        Serial.println("[BLE] Client connected callback");
    }
    
    void onDisconnect(BLEClient* pClient) override {
        Serial.println("[BLE] Client disconnected callback");
        if (g_instance) {
            g_instance->handleDisconnect();
        }
    }
};

class VescAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
public:
    void onResult(BLEAdvertisedDevice advertisedDevice) override {
        if (!g_instance) return;
        
        if (advertisedDevice.haveName()) {
            String deviceName = advertisedDevice.getName().c_str();
            String nameUpper = deviceName;
            nameUpper.toUpperCase();
            
            // Check if this is a VESC device
            bool isVesc = false;
            if (nameUpper.indexOf("VESC") >= 0) {
                isVesc = true;
            }
            if (nameUpper.indexOf("BLE UART") >= 0) {
                isVesc = true;
            }
            
            if (isVesc) {
                BLEDeviceInfo device;
                device.name = deviceName;
                device.address = advertisedDevice.getAddress().toString().c_str();
                device.rssi = advertisedDevice.getRSSI();
                device.isRandom = (advertisedDevice.getAddressType() == BLE_ADDR_TYPE_RANDOM);
                
                g_instance->addDiscoveredDevice(device);
            }
        }
    }
};

// Static notification callback
static void notifyCallbackStatic(BLERemoteCharacteristic* pChar, uint8_t* pData, 
                                  size_t length, bool isNotify) {
    if (g_instance) {
        g_instance->processReceivedData(pData, length);
    }
}

// ----------------------------------------------------------------------------
// Constructor / Destructor
// ----------------------------------------------------------------------------

BLEVescManager::BLEVescManager() 
    : pClient(nullptr)
    , pRemoteCharTX(nullptr)
    , pRemoteCharRX(nullptr)
    , pBLEScan(nullptr)
    , state(BLE_STATE_IDLE)
    , lastConnectedIndex(-1)
    , autoReconnectEnabled(true)
    , lastReconnectAttempt(0)
    , reconnectAttempts(0)
    , lastPeakSampleTime(0)
    , peakCurrent(0)
    , callbacks(nullptr)
{
    g_instance = this;
    currentSamples.reserve(PEAK_CURRENT_WINDOW_SECONDS * (1000 / PEAK_CURRENT_SAMPLE_RATE_MS));
}

BLEVescManager::~BLEVescManager() {
    if (pClient) {
        if (pClient->isConnected()) {
            pClient->disconnect();
        }
        delete pClient;
    }
    g_instance = nullptr;
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void BLEVescManager::begin() {
    Serial.println("[BLE] Initializing BLE...");
    
    BLEDevice::init("VESC-Dashboard");
    
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new VescAdvertisedDeviceCallbacks());
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(BLE_SCAN_INTERVAL);
    pBLEScan->setWindow(BLE_SCAN_WINDOW);
    
    state = BLE_STATE_IDLE;
    Serial.println("[BLE] Initialized");
}

// ----------------------------------------------------------------------------
// Device Discovery Helper
// ----------------------------------------------------------------------------

void BLEVescManager::addDiscoveredDevice(const BLEDeviceInfo& device) {
    // Check if device already in list
    bool found = false;
    for (auto& d : discoveredDevices) {
        if (d.address == device.address) {
            found = true;
            d.rssi = device.rssi;  // Update RSSI
            break;
        }
    }
    
    if (!found) {
        discoveredDevices.push_back(device);
        Serial.printf("[BLE] Found VESC: %s (%s) RSSI: %d\n",
                     device.name.c_str(), device.address.c_str(), device.rssi);
    }
}

// ----------------------------------------------------------------------------
// Disconnect Handler
// ----------------------------------------------------------------------------

void BLEVescManager::handleDisconnect() {
    if (state == BLE_STATE_CONNECTED) {
        state = BLE_STATE_DISCONNECTED;
        reconnectAttempts = 0;
        if (callbacks) {
            callbacks->onDisconnected();
        }
    }
}

// ----------------------------------------------------------------------------
// Scanning
// ----------------------------------------------------------------------------

void BLEVescManager::startScan() {
    Serial.println("[BLE] Starting scan...");
    
    discoveredDevices.clear();
    state = BLE_STATE_SCANNING;
    
    pBLEScan->clearResults();
    pBLEScan->start(BLE_SCAN_TIME_SECONDS, false);
    
    state = BLE_STATE_SCAN_COMPLETE;
    
    Serial.printf("[BLE] Scan complete. Found %d VESC devices.\n", discoveredDevices.size());
    
    if (callbacks) {
        callbacks->onScanComplete(discoveredDevices);
    }
}

void BLEVescManager::stopScan() {
    if (state == BLE_STATE_SCANNING) {
        pBLEScan->stop();
        state = BLE_STATE_SCAN_COMPLETE;
    }
}

bool BLEVescManager::isScanning() {
    return state == BLE_STATE_SCANNING;
}

const std::vector<BLEDeviceInfo>& BLEVescManager::getDiscoveredDevices() {
    return discoveredDevices;
}

// ----------------------------------------------------------------------------
// Connection
// ----------------------------------------------------------------------------

bool BLEVescManager::connect(int deviceIndex) {
    if (deviceIndex < 0 || deviceIndex >= (int)discoveredDevices.size()) {
        Serial.println("[BLE] Invalid device index");
        return false;
    }
    
    const BLEDeviceInfo& device = discoveredDevices[deviceIndex];
    lastConnectedIndex = deviceIndex;
    
    return connect(device.address, device.isRandom);
}

bool BLEVescManager::connect(const String& address, bool isRandom) {
    Serial.printf("[BLE] Connecting to: %s (type: %s)\n", 
                  address.c_str(), isRandom ? "random" : "public");
    
    state = BLE_STATE_CONNECTING;
    
    // Clean up existing connection
    if (pClient) {
        if (pClient->isConnected()) {
            pClient->disconnect();
        }
        delete pClient;
        pClient = nullptr;
    }
    
    // Create new client
    pClient = BLEDevice::createClient();
    pClient->setClientCallbacks(new VescClientCallbacks());
    
    // Try to connect with specified address type first
    BLEAddress bleAddress(address.c_str());
    esp_ble_addr_type_t addrType = isRandom ? BLE_ADDR_TYPE_RANDOM : BLE_ADDR_TYPE_PUBLIC;
    
    Serial.printf("[BLE] Attempting connection with %s address type...\n", 
                  isRandom ? "RANDOM" : "PUBLIC");
    
    if (!pClient->connect(bleAddress, addrType)) {
        // Try the other address type
        addrType = isRandom ? BLE_ADDR_TYPE_PUBLIC : BLE_ADDR_TYPE_RANDOM;
        Serial.printf("[BLE] First attempt failed, trying %s address type...\n",
                      isRandom ? "PUBLIC" : "RANDOM");
        
        if (!pClient->connect(bleAddress, addrType)) {
            Serial.println("[BLE] Connection failed");
            state = BLE_STATE_DISCONNECTED;
            delete pClient;
            pClient = nullptr;
            return false;
        }
    }
    
    Serial.println("[BLE] Connected! Stabilizing...");
    delay(2000);  // Critical stabilization delay for VESC BLE modules
    
    // Get Nordic UART Service
    Serial.println("[BLE] Getting UART service...");
    BLEUUID serviceUUID(NUS_SERVICE_UUID);
    BLERemoteService* pService = pClient->getService(serviceUUID);
    
    if (!pService) {
        Serial.println("[BLE] Nordic UART service not found");
        Serial.println("[BLE] Available services:");
        std::map<std::string, BLERemoteService*>* services = pClient->getServices();
        for (auto& svc : *services) {
            Serial.printf("  - %s\n", svc.first.c_str());
        }
        pClient->disconnect();
        delete pClient;
        pClient = nullptr;
        state = BLE_STATE_DISCONNECTED;
        return false;
    }
    
    Serial.println("[BLE] Found UART service");
    
    // Get characteristics
    if (!setupCharacteristics(pService)) {
        pClient->disconnect();
        delete pClient;
        pClient = nullptr;
        state = BLE_STATE_DISCONNECTED;
        return false;
    }
    
    // Store connected device info
    for (auto& d : discoveredDevices) {
        if (d.address == address) {
            connectedDevice = d;
            break;
        }
    }
    if (connectedDevice.address.isEmpty()) {
        connectedDevice.address = address;
        connectedDevice.name = "VESC";
        connectedDevice.isRandom = isRandom;
    }
    
    state = BLE_STATE_CONNECTED;
    reconnectAttempts = 0;
    telemetry.reset();
    protocol.clearBuffer();
    
    Serial.println("[BLE] Connection complete!");
    
    if (callbacks) {
        callbacks->onConnected(connectedDevice);
    }
    
    // Send initial commands
    delay(500);
    sendAlive();
    delay(300);
    sendGetValues();
    
    return true;
}

bool BLEVescManager::setupCharacteristics(BLERemoteService* pService) {
    // Get TX characteristic (for receiving data from VESC)
    Serial.println("[BLE] Getting TX characteristic...");
    BLEUUID txUUID(NUS_TX_CHAR_UUID);
    pRemoteCharTX = pService->getCharacteristic(txUUID);
    
    if (!pRemoteCharTX) {
        Serial.println("[BLE] TX characteristic not found");
        return false;
    }
    
    // Get RX characteristic (for sending data to VESC)
    Serial.println("[BLE] Getting RX characteristic...");
    BLEUUID rxUUID(NUS_RX_CHAR_UUID);
    pRemoteCharRX = pService->getCharacteristic(rxUUID);
    
    if (!pRemoteCharRX) {
        Serial.println("[BLE] RX characteristic not found");
        return false;
    }
    
    Serial.println("[BLE] Found both characteristics");
    
    // Register for notifications
    if (pRemoteCharTX->canNotify()) {
        Serial.println("[BLE] Registering for notifications...");
        pRemoteCharTX->registerForNotify(notifyCallbackStatic);
        
        // Write to CCCD descriptor
        BLERemoteDescriptor* pDescriptor = pRemoteCharTX->getDescriptor(BLEUUID((uint16_t)0x2902));
        if (pDescriptor) {
            uint8_t notifyValue[] = {0x01, 0x00};
            pDescriptor->writeValue(notifyValue, 2, true);
            Serial.println("[BLE] CCCD descriptor written");
        }
        
        Serial.println("[BLE] Notifications enabled");
    } else {
        Serial.println("[BLE] TX characteristic cannot notify");
        return false;
    }
    
    delay(500);  // Allow notification setup to complete
    return true;
}

void BLEVescManager::disconnect() {
    if (pClient && pClient->isConnected()) {
        pClient->disconnect();
    }
    state = BLE_STATE_DISCONNECTED;
    autoReconnectEnabled = false;  // Disable auto-reconnect on manual disconnect
}

bool BLEVescManager::isConnected() {
    return state == BLE_STATE_CONNECTED && pClient && pClient->isConnected();
}

// ----------------------------------------------------------------------------
// Auto-reconnection
// ----------------------------------------------------------------------------

void BLEVescManager::enableAutoReconnect(bool enable) {
    autoReconnectEnabled = enable;
}

bool BLEVescManager::attemptReconnect() {
    if (!autoReconnectEnabled) {
        return false;
    }
    
    if (reconnectAttempts >= VESC_MAX_RECONNECT_ATTEMPTS) {
        Serial.println("[BLE] Max reconnect attempts reached");
        state = BLE_STATE_IDLE;
        return false;
    }
    
    unsigned long now = millis();
    if (now - lastReconnectAttempt < VESC_RECONNECT_INTERVAL_MS) {
        return false;
    }
    
    lastReconnectAttempt = now;
    reconnectAttempts++;
    
    Serial.printf("[BLE] Reconnect attempt %d/%d\n", reconnectAttempts, VESC_MAX_RECONNECT_ATTEMPTS);
    
    state = BLE_STATE_RECONNECTING;
    
    if (!connectedDevice.address.isEmpty()) {
        if (connect(connectedDevice.address, connectedDevice.isRandom)) {
            return true;
        }
    } else if (lastConnectedIndex >= 0 && lastConnectedIndex < (int)discoveredDevices.size()) {
        if (connect(lastConnectedIndex)) {
            return true;
        }
    }
    
    state = BLE_STATE_DISCONNECTED;
    return false;
}

// ----------------------------------------------------------------------------
// Communication
// ----------------------------------------------------------------------------

void BLEVescManager::sendGetValues() {
    uint8_t packet[16];
    size_t length;
    protocol.buildGetValuesPacket(packet, &length);
    sendPacket(packet, length);
}

void BLEVescManager::sendAlive() {
    uint8_t packet[16];
    size_t length;
    protocol.buildAlivePacket(packet, &length);
    sendPacket(packet, length);
}

void BLEVescManager::sendGetDecodedPpm() {
    uint8_t packet[16];
    size_t length;
    protocol.buildGetDecodedPpmPacket(packet, &length);
    sendPacket(packet, length);
}

void BLEVescManager::sendGetDecodedAdc() {
    uint8_t packet[16];
    size_t length;
    protocol.buildGetDecodedAdcPacket(packet, &length);
    sendPacket(packet, length);
}

void BLEVescManager::sendCommand(uint8_t command) {
    uint8_t packet[16];
    size_t length;
    protocol.buildPacket(packet, &length, command);
    sendPacket(packet, length);
}

void BLEVescManager::sendPacket(const uint8_t* data, size_t length) {
    if (!isConnected() || !pRemoteCharRX) {
        return;
    }
    
    pRemoteCharRX->writeValue((uint8_t*)data, length);
}

// ----------------------------------------------------------------------------
// Data Processing
// ----------------------------------------------------------------------------

void BLEVescManager::processReceivedData(uint8_t* data, size_t length) {
    // Add bytes to protocol buffer
    for (size_t i = 0; i < length; i++) {
        protocol.addReceivedByte(data[i]);
    }
    
    // Try to parse complete packets
    while (protocol.hasCompletePacket()) {
        if (protocol.parsePacket(telemetry)) {
            // Update peak current tracking
            updatePeakCurrent(abs(telemetry.currentIn));
            telemetry.peakCurrent = peakCurrent;
            
            if (callbacks) {
                callbacks->onTelemetryReceived(telemetry);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Telemetry Access
// ----------------------------------------------------------------------------

const VescTelemetry& BLEVescManager::getTelemetry() {
    return telemetry;
}

bool BLEVescManager::hasFreshData() {
    if (!telemetry.valid) {
        return false;
    }
    return (millis() - telemetry.lastUpdate) < VESC_DATA_STALE_TIMEOUT_MS;
}

// ----------------------------------------------------------------------------
// State Access
// ----------------------------------------------------------------------------

BLEState BLEVescManager::getState() {
    return state;
}

const BLEDeviceInfo& BLEVescManager::getConnectedDevice() {
    return connectedDevice;
}

void BLEVescManager::setCallbacks(BLEVescCallbacks* cb) {
    callbacks = cb;
}

// ----------------------------------------------------------------------------
// Main Loop Update
// ----------------------------------------------------------------------------

void BLEVescManager::update() {
    // Handle reconnection
    if (state == BLE_STATE_DISCONNECTED && autoReconnectEnabled) {
        attemptReconnect();
    }
    
    // Check connection health
    if (state == BLE_STATE_CONNECTED) {
        if (pClient && !pClient->isConnected()) {
            Serial.println("[BLE] Connection lost");
            state = BLE_STATE_DISCONNECTED;
            if (callbacks) {
                callbacks->onDisconnected();
            }
        }
    }
}

// ----------------------------------------------------------------------------
// Peak Current Tracking
// ----------------------------------------------------------------------------

void BLEVescManager::updatePeakCurrent(float current) {
    unsigned long now = millis();
    
    // Sample at defined rate
    if (now - lastPeakSampleTime >= PEAK_CURRENT_SAMPLE_RATE_MS) {
        lastPeakSampleTime = now;
        currentSamples.push_back(current);
        
        // Remove old samples (older than window)
        int maxSamples = PEAK_CURRENT_WINDOW_SECONDS * (1000 / PEAK_CURRENT_SAMPLE_RATE_MS);
        while ((int)currentSamples.size() > maxSamples) {
            currentSamples.erase(currentSamples.begin());
        }
        
        // Find peak
        peakCurrent = 0;
        for (float sample : currentSamples) {
            if (sample > peakCurrent) {
                peakCurrent = sample;
            }
        }
    }
}

float BLEVescManager::getPeakCurrent() {
    return peakCurrent;
}

void BLEVescManager::resetPeakCurrent() {
    currentSamples.clear();
    peakCurrent = 0;
}
