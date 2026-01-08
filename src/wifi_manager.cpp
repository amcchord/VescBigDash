#include "wifi_manager.h"
#include "storage.h"

// ----------------------------------------------------------------------------
// Compile-Time Credentials (if wifi_credentials.h exists)
// ----------------------------------------------------------------------------

#if __has_include("wifi_credentials.h")
    #include "wifi_credentials.h"
    #define HAS_COMPILE_TIME_CREDENTIALS 1
#else
    // No compile-time credentials - will use NVS stored networks only
    const WiFiNetwork COMPILE_TIME_NETWORKS[] = {};
    const int COMPILE_TIME_NETWORKS_COUNT = 0;
    #define HAS_COMPILE_TIME_CREDENTIALS 0
#endif

// ----------------------------------------------------------------------------
// Constructor
// ----------------------------------------------------------------------------

WiFiManager::WiFiManager() 
    : state(WIFI_STATE_DISCONNECTED)
    , stateBeforeScan(WIFI_STATE_DISCONNECTED)
    , lastConnectAttempt(0)
    , currentNetworkIndex(0)
    , scanInProgress(false)
{
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void WiFiManager::begin() {
    Serial.println("[WiFi] Initializing...");
    
    // Generate AP name based on MAC
    generateAPName();
    
    // Start WiFi
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    
    Serial.printf("[WiFi] MAC Address: %s\n", WiFi.macAddress().c_str());
    Serial.printf("[WiFi] AP Name will be: %s\n", apName.c_str());
    
    #if HAS_COMPILE_TIME_CREDENTIALS
        Serial.printf("[WiFi] Compile-time networks: %d\n", COMPILE_TIME_NETWORKS_COUNT);
    #else
        Serial.println("[WiFi] No compile-time credentials (wifi_credentials.h not found)");
    #endif
    
    Serial.printf("[WiFi] NVS stored networks: %d\n", storage.getWifiNetworkCount());
}

// ----------------------------------------------------------------------------
// AP Name Generation
// ----------------------------------------------------------------------------

void WiFiManager::generateAPName() {
    // Get MAC address
    uint8_t mac[6];
    WiFi.macAddress(mac);
    
    // Generate hex string from last 2 bytes
    char hexStr[5];
    snprintf(hexStr, sizeof(hexStr), "%02X%02X", mac[4], mac[5]);
    
    apName = "VESCDASH-" + String(hexStr);
}

// ----------------------------------------------------------------------------
// Connect to Known Networks
// ----------------------------------------------------------------------------

bool WiFiManager::connectToKnownNetworks() {
    Serial.println("[WiFi] Attempting to connect to known networks...");
    
    state = WIFI_STATE_CONNECTING;
    
    // First try compile-time networks (highest priority)
    #if HAS_COMPILE_TIME_CREDENTIALS
    for (int i = 0; i < COMPILE_TIME_NETWORKS_COUNT; i++) {
        const WiFiNetwork& network = COMPILE_TIME_NETWORKS[i];
        Serial.printf("[WiFi] Trying compile-time: %s\n", network.ssid);
        
        if (tryConnectNetwork(network.ssid, network.password)) {
            Serial.printf("[WiFi] Connected to: %s\n", network.ssid);
            Serial.printf("[WiFi] IP Address: %s\n", WiFi.localIP().toString().c_str());
            currentSSID = network.ssid;
            state = WIFI_STATE_CONNECTED_STA;
            return true;
        }
    }
    #endif
    
    // Then try NVS stored networks
    std::vector<StoredWifiNetwork> storedNetworks = storage.getWifiNetworks();
    for (size_t i = 0; i < storedNetworks.size(); i++) {
        const StoredWifiNetwork& network = storedNetworks[i];
        
        // Skip if this SSID was already tried from compile-time list
        bool alreadyTried = false;
        #if HAS_COMPILE_TIME_CREDENTIALS
        for (int j = 0; j < COMPILE_TIME_NETWORKS_COUNT; j++) {
            if (network.ssid == COMPILE_TIME_NETWORKS[j].ssid) {
                alreadyTried = true;
                break;
            }
        }
        #endif
        
        if (alreadyTried) {
            continue;
        }
        
        Serial.printf("[WiFi] Trying stored: %s\n", network.ssid.c_str());
        
        if (tryConnectNetwork(network.ssid.c_str(), network.password.c_str())) {
            Serial.printf("[WiFi] Connected to: %s\n", network.ssid.c_str());
            Serial.printf("[WiFi] IP Address: %s\n", WiFi.localIP().toString().c_str());
            currentSSID = network.ssid;
            state = WIFI_STATE_CONNECTED_STA;
            return true;
        }
    }
    
    Serial.println("[WiFi] Failed to connect to any known network");
    state = WIFI_STATE_DISCONNECTED;
    return false;
}

bool WiFiManager::tryConnectNetwork(const char* ssid, const char* password) {
    WiFi.disconnect();
    delay(100);
    
    WiFi.begin(ssid, password);
    
    unsigned long startTime = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startTime > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.printf("[WiFi] Timeout connecting to %s\n", ssid);
            return false;
        }
        delay(100);
        Serial.print(".");
    }
    Serial.println();
    
    return true;
}

// ----------------------------------------------------------------------------
// Access Point Mode
// ----------------------------------------------------------------------------

void WiFiManager::startAccessPoint() {
    Serial.printf("[WiFi] Starting Access Point: %s\n", apName.c_str());
    
    WiFi.disconnect();
    delay(100);
    
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apName.c_str(), AP_PASSWORD, AP_CHANNEL, 0, AP_MAX_CONNECTIONS);
    
    IPAddress ip = WiFi.softAPIP();
    Serial.printf("[WiFi] AP IP Address: %s\n", ip.toString().c_str());
    
    state = WIFI_STATE_AP_MODE;
    currentSSID = apName;
}

// ----------------------------------------------------------------------------
// Disconnect
// ----------------------------------------------------------------------------

void WiFiManager::disconnect() {
    if (state == WIFI_STATE_AP_MODE) {
        WiFi.softAPdisconnect(true);
    } else {
        WiFi.disconnect();
    }
    state = WIFI_STATE_DISCONNECTED;
    currentSSID = "";
}

// ----------------------------------------------------------------------------
// Network Scanning
// ----------------------------------------------------------------------------

bool WiFiManager::startScan() {
    if (scanInProgress) {
        Serial.println("[WiFi] Scan already in progress");
        return false;
    }
    
    Serial.println("[WiFi] Starting network scan...");
    
    // Save current state to restore after scan
    stateBeforeScan = state;
    
    // If in AP mode, we need to switch to STA+AP mode for scanning
    if (state == WIFI_STATE_AP_MODE) {
        WiFi.mode(WIFI_AP_STA);
    } else {
        WiFi.mode(WIFI_STA);
    }
    
    // Start async scan
    WiFi.scanNetworks(true);  // true = async
    scanInProgress = true;
    state = WIFI_STATE_SCANNING;
    
    return true;
}

bool WiFiManager::isScanComplete() {
    if (!scanInProgress) {
        return true;
    }
    
    int result = WiFi.scanComplete();
    
    if (result == WIFI_SCAN_RUNNING) {
        return false;
    }
    
    // Scan finished (result >= 0) or failed (result < 0)
    processScanResults();
    return true;
}

void WiFiManager::processScanResults() {
    lastScanResults.clear();
    
    int numNetworks = WiFi.scanComplete();
    
    if (numNetworks > 0) {
        Serial.printf("[WiFi] Scan found %d networks\n", numNetworks);
        
        for (int i = 0; i < numNetworks; i++) {
            String ssid = WiFi.SSID(i);
            
            // Skip hidden networks (empty SSID)
            if (ssid.isEmpty()) {
                continue;
            }
            
            // Check for duplicates (same SSID from multiple APs)
            bool isDuplicate = false;
            for (size_t j = 0; j < lastScanResults.size(); j++) {
                if (lastScanResults[j].ssid == ssid) {
                    // Keep the one with stronger signal
                    if (WiFi.RSSI(i) > lastScanResults[j].rssi) {
                        lastScanResults[j].rssi = WiFi.RSSI(i);
                        lastScanResults[j].encryptionType = WiFi.encryptionType(i);
                        lastScanResults[j].isOpen = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
                    }
                    isDuplicate = true;
                    break;
                }
            }
            
            if (!isDuplicate) {
                lastScanResults.push_back(ScannedNetwork(
                    ssid,
                    WiFi.RSSI(i),
                    WiFi.encryptionType(i)
                ));
            }
        }
        
        // Sort by signal strength (strongest first)
        for (size_t i = 0; i < lastScanResults.size(); i++) {
            for (size_t j = i + 1; j < lastScanResults.size(); j++) {
                if (lastScanResults[j].rssi > lastScanResults[i].rssi) {
                    ScannedNetwork temp = lastScanResults[i];
                    lastScanResults[i] = lastScanResults[j];
                    lastScanResults[j] = temp;
                }
            }
        }
    } else if (numNetworks == 0) {
        Serial.println("[WiFi] Scan found no networks");
    } else {
        Serial.printf("[WiFi] Scan failed with error: %d\n", numNetworks);
    }
    
    // Clean up scan
    WiFi.scanDelete();
    scanInProgress = false;
    
    // Restore previous state
    if (stateBeforeScan == WIFI_STATE_AP_MODE) {
        WiFi.mode(WIFI_AP);
        state = WIFI_STATE_AP_MODE;
    } else if (stateBeforeScan == WIFI_STATE_CONNECTED_STA) {
        state = WIFI_STATE_CONNECTED_STA;
    } else {
        state = WIFI_STATE_DISCONNECTED;
    }
}

std::vector<ScannedNetwork> WiFiManager::getScannedNetworks() {
    return lastScanResults;
}

// ----------------------------------------------------------------------------
// State Queries
// ----------------------------------------------------------------------------

WiFiState WiFiManager::getState() {
    return state;
}

bool WiFiManager::isConnected() {
    return state == WIFI_STATE_CONNECTED_STA || state == WIFI_STATE_AP_MODE;
}

bool WiFiManager::isAccessPoint() {
    return state == WIFI_STATE_AP_MODE;
}

String WiFiManager::getIPAddress() {
    if (state == WIFI_STATE_AP_MODE) {
        return WiFi.softAPIP().toString();
    } else if (state == WIFI_STATE_CONNECTED_STA) {
        return WiFi.localIP().toString();
    }
    return "0.0.0.0";
}

String WiFiManager::getSSID() {
    return currentSSID;
}

int WiFiManager::getRSSI() {
    if (state == WIFI_STATE_CONNECTED_STA) {
        return WiFi.RSSI();
    }
    return 0;
}

String WiFiManager::getAPName() {
    return apName;
}

// ----------------------------------------------------------------------------
// Status String for Display
// ----------------------------------------------------------------------------

String WiFiManager::getStatusString() {
    switch (state) {
        case WIFI_STATE_DISCONNECTED:
            return "WiFi: Disconnected";
        case WIFI_STATE_CONNECTING:
            return "WiFi: Connecting...";
        case WIFI_STATE_CONNECTED_STA:
            return "WiFi: " + getIPAddress();
        case WIFI_STATE_AP_MODE:
            return "AP: " + getIPAddress();
        case WIFI_STATE_SCANNING:
            return "WiFi: Scanning...";
        default:
            return "WiFi: Unknown";
    }
}

// ----------------------------------------------------------------------------
// Update (Call in Loop)
// ----------------------------------------------------------------------------

void WiFiManager::update() {
    // Check if scan completed
    if (scanInProgress) {
        isScanComplete();
    }
    
    // Check if STA connection was lost
    if (state == WIFI_STATE_CONNECTED_STA) {
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("[WiFi] Connection lost, attempting reconnect...");
            state = WIFI_STATE_CONNECTING;
            
            // Try to reconnect
            if (!connectToKnownNetworks()) {
                // Fall back to AP mode
                Serial.println("[WiFi] Reconnect failed, starting AP mode");
                startAccessPoint();
            }
        }
    }
}
