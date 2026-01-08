#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <vector>
#include "config.h"

// ----------------------------------------------------------------------------
// WiFi Connection States
// ----------------------------------------------------------------------------

enum WiFiState {
    WIFI_STATE_DISCONNECTED,
    WIFI_STATE_CONNECTING,
    WIFI_STATE_CONNECTED_STA,
    WIFI_STATE_AP_MODE,
    WIFI_STATE_SCANNING
};

// ----------------------------------------------------------------------------
// Scanned Network Info
// ----------------------------------------------------------------------------

struct ScannedNetwork {
    String ssid;
    int32_t rssi;
    uint8_t encryptionType;
    bool isOpen;
    
    ScannedNetwork() : rssi(0), encryptionType(0), isOpen(false) {}
    ScannedNetwork(const String& s, int32_t r, uint8_t e) 
        : ssid(s), rssi(r), encryptionType(e), isOpen(e == WIFI_AUTH_OPEN) {}
};

// ----------------------------------------------------------------------------
// WiFi Manager Class
// ----------------------------------------------------------------------------

class WiFiManager {
public:
    WiFiManager();
    
    // Initialization and connection
    void begin();
    bool connectToKnownNetworks();
    void startAccessPoint();
    void disconnect();
    
    // Network scanning
    bool startScan();
    bool isScanComplete();
    std::vector<ScannedNetwork> getScannedNetworks();
    
    // State queries
    WiFiState getState();
    bool isConnected();
    bool isAccessPoint();
    String getIPAddress();
    String getSSID();
    int getRSSI();
    String getAPName();
    
    // Status string for display
    String getStatusString();
    
    // Update (call in loop)
    void update();
    
private:
    WiFiState state;
    WiFiState stateBeforeScan;  // State to return to after scan
    String apName;
    String currentSSID;
    unsigned long lastConnectAttempt;
    int currentNetworkIndex;
    bool scanInProgress;
    std::vector<ScannedNetwork> lastScanResults;
    
    void generateAPName();
    bool tryConnectNetwork(const char* ssid, const char* password);
    void processScanResults();
};

#endif // WIFI_MANAGER_H
