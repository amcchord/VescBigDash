#ifndef BLE_VESC_H
#define BLE_VESC_H

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#include <vector>
#include "config.h"
#include "vesc_protocol.h"

// ----------------------------------------------------------------------------
// BLE Device Info Structure
// ----------------------------------------------------------------------------

struct BLEDeviceInfo {
    String name;
    String address;
    int rssi;
    bool isRandom;
    
    BLEDeviceInfo() : rssi(0), isRandom(false) {}
};

// ----------------------------------------------------------------------------
// BLE VESC Connection States
// ----------------------------------------------------------------------------

enum BLEState {
    BLE_STATE_IDLE,
    BLE_STATE_SCANNING,
    BLE_STATE_SCAN_COMPLETE,
    BLE_STATE_CONNECTING,
    BLE_STATE_CONNECTED,
    BLE_STATE_DISCONNECTED,
    BLE_STATE_RECONNECTING
};

// ----------------------------------------------------------------------------
// Callback Interface
// ----------------------------------------------------------------------------

class BLEVescCallbacks {
public:
    virtual ~BLEVescCallbacks() = default;
    virtual void onScanComplete(const std::vector<BLEDeviceInfo>& devices) = 0;
    virtual void onConnected(const BLEDeviceInfo& device) = 0;
    virtual void onDisconnected() = 0;
    virtual void onTelemetryReceived(const VescTelemetry& telemetry) = 0;
};

// ----------------------------------------------------------------------------
// BLE VESC Manager Class
// ----------------------------------------------------------------------------

class BLEVescManager {
public:
    BLEVescManager();
    ~BLEVescManager();
    
    // Initialization
    void begin();
    
    // Scanning
    void startScan();
    void stopScan();
    bool isScanning();
    const std::vector<BLEDeviceInfo>& getDiscoveredDevices();
    
    // Connection
    bool connect(int deviceIndex);
    bool connect(const String& address, bool isRandom = true);
    void disconnect();
    bool isConnected();
    
    // Auto-reconnection
    void enableAutoReconnect(bool enable);
    bool attemptReconnect();
    
    // Communication
    void sendGetValues();
    void sendAlive();
    void sendGetDecodedPpm();
    void sendGetDecodedAdc();
    void sendCommand(uint8_t command);
    void sendPacket(const uint8_t* data, size_t length);
    
    // Telemetry
    const VescTelemetry& getTelemetry();
    bool hasFreshData();
    
    // State
    BLEState getState();
    const BLEDeviceInfo& getConnectedDevice();
    
    // Callbacks
    void setCallbacks(BLEVescCallbacks* callbacks);
    
    // Main loop processing
    void update();
    
    // Peak current tracking
    void updatePeakCurrent(float current);
    float getPeakCurrent();
    void resetPeakCurrent();
    
    // For internal use by callbacks
    void addDiscoveredDevice(const BLEDeviceInfo& device);
    void processReceivedData(uint8_t* data, size_t length);
    void handleDisconnect();
    
    // State (public for callbacks)
    BLEState state;
    std::vector<BLEDeviceInfo> discoveredDevices;
    BLEVescCallbacks* callbacks;
    
private:
    // BLE components
    BLEClient* pClient;
    BLERemoteCharacteristic* pRemoteCharTX;
    BLERemoteCharacteristic* pRemoteCharRX;
    BLEScan* pBLEScan;
    
    // State
    BLEDeviceInfo connectedDevice;
    int lastConnectedIndex;
    
    // Protocol handler
    VescProtocol protocol;
    VescTelemetry telemetry;
    
    // Reconnection
    bool autoReconnectEnabled;
    unsigned long lastReconnectAttempt;
    int reconnectAttempts;
    
    // Peak current tracking
    std::vector<float> currentSamples;
    unsigned long lastPeakSampleTime;
    float peakCurrent;
    
    // Internal functions
    bool setupCharacteristics(BLERemoteService* pService);
};

#endif // BLE_VESC_H
