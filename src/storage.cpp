#include "storage.h"

// Global instance
StorageManager storage;

// ----------------------------------------------------------------------------
// Constructor
// ----------------------------------------------------------------------------

StorageManager::StorageManager() : initialized(false) {
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void StorageManager::begin() {
    Serial.println("[Storage] Initializing NVS...");
    
    if (prefs.begin(NVS_NAMESPACE, false)) {
        initialized = true;
        Serial.println("[Storage] NVS initialized successfully");
    } else {
        Serial.println("[Storage] Failed to initialize NVS");
    }
}

// ----------------------------------------------------------------------------
// Last Connected VESC
// ----------------------------------------------------------------------------

void StorageManager::saveLastVesc(const String& name, const String& address, bool isRandom) {
    if (!initialized) return;
    
    prefs.putString(NVS_KEY_LAST_VESC, name);
    prefs.putString(NVS_KEY_LAST_VESC_ADDR, address);
    prefs.putBool("last_random", isRandom);
    
    Serial.printf("[Storage] Saved last VESC: %s (%s)\n", name.c_str(), address.c_str());
}

StoredVescInfo StorageManager::getLastVesc() {
    StoredVescInfo info;
    
    if (!initialized) return info;
    
    info.name = prefs.getString(NVS_KEY_LAST_VESC, "");
    info.address = prefs.getString(NVS_KEY_LAST_VESC_ADDR, "");
    info.isRandom = prefs.getBool("last_random", true);
    info.valid = !info.address.isEmpty();
    
    if (info.valid) {
        Serial.printf("[Storage] Retrieved last VESC: %s (%s)\n", 
                      info.name.c_str(), info.address.c_str());
    }
    
    return info;
}

void StorageManager::clearLastVesc() {
    if (!initialized) return;
    
    prefs.remove(NVS_KEY_LAST_VESC);
    prefs.remove(NVS_KEY_LAST_VESC_ADDR);
    prefs.remove("last_random");
    
    Serial.println("[Storage] Cleared last VESC");
}

// ----------------------------------------------------------------------------
// WiFi Credential Storage
// ----------------------------------------------------------------------------

bool StorageManager::saveWifiNetwork(const String& ssid, const String& password) {
    if (!initialized) return false;
    if (ssid.isEmpty()) return false;
    
    // Get current networks to check for duplicates and count
    std::vector<StoredWifiNetwork> networks = getWifiNetworks();
    
    // Check if SSID already exists - update password if so
    for (size_t i = 0; i < networks.size(); i++) {
        if (networks[i].ssid == ssid) {
            // Update existing network password
            char passKey[16];
            snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, (int)i);
            prefs.putString(passKey, password);
            Serial.printf("[Storage] Updated WiFi password for: %s\n", ssid.c_str());
            return true;
        }
    }
    
    // Check if we have room for a new network
    int count = networks.size();
    if (count >= MAX_STORED_WIFI_NETWORKS) {
        Serial.println("[Storage] Max WiFi networks reached, cannot add more");
        return false;
    }
    
    // Add new network
    char ssidKey[16];
    char passKey[16];
    snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, count);
    snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, count);
    
    prefs.putString(ssidKey, ssid);
    prefs.putString(passKey, password);
    prefs.putInt(NVS_KEY_WIFI_COUNT, count + 1);
    
    Serial.printf("[Storage] Saved WiFi network: %s (slot %d)\n", ssid.c_str(), count);
    return true;
}

std::vector<StoredWifiNetwork> StorageManager::getWifiNetworks() {
    std::vector<StoredWifiNetwork> networks;
    
    if (!initialized) return networks;
    
    int count = prefs.getInt(NVS_KEY_WIFI_COUNT, 0);
    
    for (int i = 0; i < count && i < MAX_STORED_WIFI_NETWORKS; i++) {
        char ssidKey[16];
        char passKey[16];
        snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, i);
        snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, i);
        
        String ssid = prefs.getString(ssidKey, "");
        String password = prefs.getString(passKey, "");
        
        if (!ssid.isEmpty()) {
            networks.push_back(StoredWifiNetwork(ssid, password));
        }
    }
    
    return networks;
}

std::vector<String> StorageManager::getWifiSSIDs() {
    std::vector<String> ssids;
    
    if (!initialized) return ssids;
    
    int count = prefs.getInt(NVS_KEY_WIFI_COUNT, 0);
    
    for (int i = 0; i < count && i < MAX_STORED_WIFI_NETWORKS; i++) {
        char ssidKey[16];
        snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, i);
        
        String ssid = prefs.getString(ssidKey, "");
        if (!ssid.isEmpty()) {
            ssids.push_back(ssid);
        }
    }
    
    return ssids;
}

bool StorageManager::removeWifiNetwork(const String& ssid) {
    if (!initialized) return false;
    if (ssid.isEmpty()) return false;
    
    std::vector<StoredWifiNetwork> networks = getWifiNetworks();
    int foundIndex = -1;
    
    // Find the network to remove
    for (size_t i = 0; i < networks.size(); i++) {
        if (networks[i].ssid == ssid) {
            foundIndex = i;
            break;
        }
    }
    
    if (foundIndex < 0) {
        Serial.printf("[Storage] WiFi network not found: %s\n", ssid.c_str());
        return false;
    }
    
    // Remove by shifting all networks after this one
    for (size_t i = foundIndex; i < networks.size() - 1; i++) {
        char ssidKey[16];
        char passKey[16];
        snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, (int)i);
        snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, (int)i);
        
        prefs.putString(ssidKey, networks[i + 1].ssid);
        prefs.putString(passKey, networks[i + 1].password);
    }
    
    // Clear the last slot
    int lastIndex = networks.size() - 1;
    char ssidKey[16];
    char passKey[16];
    snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, lastIndex);
    snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, lastIndex);
    prefs.remove(ssidKey);
    prefs.remove(passKey);
    
    // Update count
    prefs.putInt(NVS_KEY_WIFI_COUNT, networks.size() - 1);
    
    Serial.printf("[Storage] Removed WiFi network: %s\n", ssid.c_str());
    return true;
}

void StorageManager::clearWifiNetworks() {
    if (!initialized) return;
    
    int count = prefs.getInt(NVS_KEY_WIFI_COUNT, 0);
    
    for (int i = 0; i < count && i < MAX_STORED_WIFI_NETWORKS; i++) {
        char ssidKey[16];
        char passKey[16];
        snprintf(ssidKey, sizeof(ssidKey), "%s%d", NVS_KEY_WIFI_SSID, i);
        snprintf(passKey, sizeof(passKey), "%s%d", NVS_KEY_WIFI_PASS, i);
        
        prefs.remove(ssidKey);
        prefs.remove(passKey);
    }
    
    prefs.putInt(NVS_KEY_WIFI_COUNT, 0);
    Serial.println("[Storage] Cleared all WiFi networks");
}

int StorageManager::getWifiNetworkCount() {
    if (!initialized) return 0;
    return prefs.getInt(NVS_KEY_WIFI_COUNT, 0);
}

// ----------------------------------------------------------------------------
// Generic Key-Value Storage
// ----------------------------------------------------------------------------

void StorageManager::putString(const char* key, const String& value) {
    if (!initialized) return;
    prefs.putString(key, value);
}

String StorageManager::getString(const char* key, const String& defaultValue) {
    if (!initialized) return defaultValue;
    return prefs.getString(key, defaultValue);
}

void StorageManager::putInt(const char* key, int32_t value) {
    if (!initialized) return;
    prefs.putInt(key, value);
}

int32_t StorageManager::getInt(const char* key, int32_t defaultValue) {
    if (!initialized) return defaultValue;
    return prefs.getInt(key, defaultValue);
}

void StorageManager::putFloat(const char* key, float value) {
    if (!initialized) return;
    prefs.putFloat(key, value);
}

float StorageManager::getFloat(const char* key, float defaultValue) {
    if (!initialized) return defaultValue;
    return prefs.getFloat(key, defaultValue);
}

void StorageManager::putBool(const char* key, bool value) {
    if (!initialized) return;
    prefs.putBool(key, value);
}

bool StorageManager::getBool(const char* key, bool defaultValue) {
    if (!initialized) return defaultValue;
    return prefs.getBool(key, defaultValue);
}

// ----------------------------------------------------------------------------
// Clear All
// ----------------------------------------------------------------------------

void StorageManager::clearAll() {
    if (!initialized) return;
    
    prefs.clear();
    Serial.println("[Storage] All data cleared");
}
