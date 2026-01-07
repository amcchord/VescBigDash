#include "ble_vesc.h"
#include "esp_log.h"

static const char* TAG = "BLE";

// Singleton instance for static callback access
static BLEVescManager* g_instance = nullptr;

// ----------------------------------------------------------------------------
// NimBLE Client Callbacks
// ----------------------------------------------------------------------------

class VescClientCallbacks : public NimBLEClientCallbacks {
public:
    void onConnect(NimBLEClient* pClient) override {
        ESP_LOGI(TAG, "Client connected callback");
    }
    
    void onDisconnect(NimBLEClient* pClient) override {
        ESP_LOGI(TAG, "Client disconnected callback");
        if (g_instance) {
            g_instance->handleDisconnect();
        }
    }
    
    bool onConnParamsUpdateRequest(NimBLEClient* pClient, const ble_gap_upd_params* params) override {
        // Accept the connection parameter update
        return true;
    }
};

// ----------------------------------------------------------------------------
// NimBLE Scan Callbacks
// ----------------------------------------------------------------------------

class VescScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
public:
    void onResult(NimBLEAdvertisedDevice* advertisedDevice) override {
        if (!g_instance) return;
        
        if (advertisedDevice->haveName()) {
            String deviceName = advertisedDevice->getName().c_str();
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
                device.address = advertisedDevice->getAddress().toString().c_str();
                device.rssi = advertisedDevice->getRSSI();
                // NimBLE address type
                device.isRandom = (advertisedDevice->getAddress().getType() != BLE_ADDR_PUBLIC);
                
                g_instance->addDiscoveredDevice(device);
            }
        }
    }
};

// Static notification callback
static void notifyCallbackStatic(NimBLERemoteCharacteristic* pChar, uint8_t* pData, 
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
        NimBLEDevice::deleteClient(pClient);
    }
    g_instance = nullptr;
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void BLEVescManager::begin() {
    ESP_LOGI(TAG, "Initializing NimBLE...");
    
    NimBLEDevice::init("VESC-Dashboard");
    
    // Set power level for better range
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
    
    pBLEScan = NimBLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new VescScanCallbacks(), false);
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(BLE_SCAN_INTERVAL);
    pBLEScan->setWindow(BLE_SCAN_WINDOW);
    
    state = BLE_STATE_IDLE;
    ESP_LOGI(TAG, "NimBLE initialized");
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
        ESP_LOGI(TAG, "Found VESC: %s (%s) RSSI: %d",
                 device.name.c_str(), device.address.c_str(), device.rssi);
    }
}

// ----------------------------------------------------------------------------
// Scan Complete Handler
// ----------------------------------------------------------------------------

void BLEVescManager::handleScanComplete() {
    if (state == BLE_STATE_SCANNING) {
        state = BLE_STATE_SCAN_COMPLETE;
        ESP_LOGI(TAG, "Scan complete. Found %d VESC devices.", discoveredDevices.size());
        
        if (callbacks) {
            callbacks->onScanComplete(discoveredDevices);
        }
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
    ESP_LOGI(TAG, "Starting scan...");
    
    discoveredDevices.clear();
    state = BLE_STATE_SCANNING;
    
    pBLEScan->clearResults();
    
    // Blocking scan - simpler and more reliable
    NimBLEScanResults results = pBLEScan->start(BLE_SCAN_TIME_SECONDS, false);
    
    // Scan complete
    handleScanComplete();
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
        ESP_LOGE(TAG, "Invalid device index");
        return false;
    }
    
    const BLEDeviceInfo& device = discoveredDevices[deviceIndex];
    lastConnectedIndex = deviceIndex;
    
    return connect(device.address, device.isRandom);
}

bool BLEVescManager::connect(const String& address, bool isRandom) {
    ESP_LOGI(TAG, "========== CONNECT START ==========");
    ESP_LOGI(TAG, "Connecting to: %s (type: %s)", 
             address.c_str(), isRandom ? "random" : "public");
    
    state = BLE_STATE_CONNECTING;
    
    // Clean up existing client
    if (pClient) {
        ESP_LOGI(TAG, "Cleaning up previous connection...");
        if (pClient->isConnected()) {
            pClient->disconnect();
            delay(300);
        }
        NimBLEDevice::deleteClient(pClient);
        pClient = nullptr;
        delay(200);
    }
    
    // Clear characteristic pointers
    pRemoteCharTX = nullptr;
    pRemoteCharRX = nullptr;
    
    ESP_LOGI(TAG, "Free heap before createClient: %d", ESP.getFreeHeap());
    
    // Create new client
    ESP_LOGI(TAG, "Creating NimBLE client...");
    pClient = NimBLEDevice::createClient();
    if (!pClient) {
        ESP_LOGE(TAG, "Failed to create NimBLE client");
        state = BLE_STATE_DISCONNECTED;
        return false;
    }
    
    pClient->setClientCallbacks(new VescClientCallbacks(), false);
    
    // Set connection parameters for better reliability
    pClient->setConnectionParams(12, 12, 0, 200);  // min, max interval, latency, timeout
    pClient->setConnectTimeout(10);  // 10 second timeout
    
    ESP_LOGI(TAG, "NimBLE client created successfully");
    
    // Connect with address
    NimBLEAddress bleAddress(address.c_str(), isRandom ? BLE_ADDR_RANDOM : BLE_ADDR_PUBLIC);
    
    ESP_LOGI(TAG, "Attempting connection...");
    
    bool connectResult = pClient->connect(bleAddress);
    
    ESP_LOGI(TAG, "pClient->connect() returned: %s", connectResult ? "true" : "false");
    
    if (!connectResult) {
        ESP_LOGE(TAG, "Connection failed");
        ESP_LOGI(TAG, "Free heap after failure: %d", ESP.getFreeHeap());
        state = BLE_STATE_DISCONNECTED;
        NimBLEDevice::deleteClient(pClient);
        pClient = nullptr;
        return false;
    }
    
    ESP_LOGI(TAG, "Connected! Getting services...");
    
    // Get the Nordic UART Service
    ESP_LOGI(TAG, "Looking for NUS service: %s", NUS_SERVICE_UUID);
    NimBLERemoteService* pService = pClient->getService(NUS_SERVICE_UUID);
    
    if (!pService) {
        ESP_LOGE(TAG, "Nordic UART service not found!");
        
        // List available services for debugging
        ESP_LOGI(TAG, "Available services:");
        std::vector<NimBLERemoteService*>* services = pClient->getServices(true);
        if (services) {
            for (auto* svc : *services) {
                ESP_LOGI(TAG, "  Service: %s", svc->getUUID().toString().c_str());
            }
        }
        
        pClient->disconnect();
        NimBLEDevice::deleteClient(pClient);
        pClient = nullptr;
        state = BLE_STATE_DISCONNECTED;
        return false;
    }
    
    ESP_LOGI(TAG, "Found UART service!");
    
    // Get characteristics
    ESP_LOGI(TAG, "Setting up characteristics...");
    if (!setupCharacteristics(pService)) {
        ESP_LOGE(TAG, "Failed to setup characteristics");
        pClient->disconnect();
        NimBLEDevice::deleteClient(pClient);
        pClient = nullptr;
        state = BLE_STATE_DISCONNECTED;
        return false;
    }
    ESP_LOGI(TAG, "Characteristics setup complete");
    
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
    
    ESP_LOGI(TAG, "========== CONNECTION COMPLETE ==========");
    
    if (callbacks) {
        ESP_LOGI(TAG, "Calling onConnected callback...");
        callbacks->onConnected(connectedDevice);
    }
    
    // Send initial commands
    ESP_LOGI(TAG, "Sending initial commands...");
    delay(200);
    sendAlive();
    delay(100);
    sendGetValues();
    
    ESP_LOGI(TAG, "Initial commands sent, returning true");
    return true;
}

bool BLEVescManager::setupCharacteristics(NimBLERemoteService* pService) {
    // Get TX characteristic (for receiving data from VESC)
    ESP_LOGI(TAG, "Getting TX characteristic...");
    pRemoteCharTX = pService->getCharacteristic(NUS_TX_CHAR_UUID);
    
    if (!pRemoteCharTX) {
        ESP_LOGE(TAG, "TX characteristic not found");
        return false;
    }
    ESP_LOGI(TAG, "TX characteristic found");
    
    // Get RX characteristic (for sending data to VESC)
    ESP_LOGI(TAG, "Getting RX characteristic...");
    pRemoteCharRX = pService->getCharacteristic(NUS_RX_CHAR_UUID);
    
    if (!pRemoteCharRX) {
        ESP_LOGE(TAG, "RX characteristic not found");
        return false;
    }
    ESP_LOGI(TAG, "RX characteristic found");
    
    ESP_LOGI(TAG, "Found both characteristics");
    
    // Register for notifications
    if (pRemoteCharTX->canNotify()) {
        ESP_LOGI(TAG, "Subscribing to notifications...");
        if (pRemoteCharTX->subscribe(true, notifyCallbackStatic)) {
            ESP_LOGI(TAG, "Notifications enabled");
        } else {
            ESP_LOGE(TAG, "Failed to subscribe to notifications");
            return false;
        }
    } else {
        ESP_LOGE(TAG, "TX characteristic cannot notify");
        return false;
    }
    
    delay(200);  // Allow notification setup to complete
    ESP_LOGI(TAG, "setupCharacteristics complete");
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
        ESP_LOGI(TAG, "Max reconnect attempts reached");
        state = BLE_STATE_IDLE;
        return false;
    }
    
    unsigned long now = millis();
    if (now - lastReconnectAttempt < VESC_RECONNECT_INTERVAL_MS) {
        return false;
    }
    
    lastReconnectAttempt = now;
    reconnectAttempts++;
    
    ESP_LOGI(TAG, "Reconnect attempt %d/%d", reconnectAttempts, VESC_MAX_RECONNECT_ATTEMPTS);
    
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
    
    pRemoteCharRX->writeValue(data, length, false);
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
            ESP_LOGI(TAG, "Connection lost");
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
