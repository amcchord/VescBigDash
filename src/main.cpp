// ============================================================================
// VESC Dashboard - ESP32-S3-Touch-LCD-4.3
// Main Application
// ============================================================================

#include <Arduino.h>
#include "esp_display_panel.hpp"
#include "lvgl.h"
#include "lvgl_v8_port.h"

// Application modules
#include "config.h"
#include "storage.h"
#include "wifi_manager.h"
#include "ble_vesc.h"
#include "vesc_config.h"
#include "web_server.h"

// UI modules
#include "ui_styles.h"
#include "ui_screens.h"
#include "ui_dashboard.h"

using namespace esp_panel::board;
using namespace esp_panel::drivers;

// ============================================================================
// Application State Machine
// ============================================================================

enum AppState {
    STATE_BOOTING,
    STATE_WIFI_CONNECTING,
    STATE_BLE_SCANNING,
    STATE_DEVICE_SELECT,
    STATE_CONNECTING,
    STATE_DASHBOARD,
    STATE_RECONNECTING,
    STATE_SETTINGS
};

// ============================================================================
// Global Variables
// ============================================================================

static AppState appState = STATE_BOOTING;
static BLEVescManager bleVesc;
static WiFiManager wifiMgr;
static Board* board = nullptr;

// Timing
static unsigned long lastTelemetryRequest = 0;
static unsigned long lastUIUpdate = 0;
static unsigned long bootStartTime = 0;

// ============================================================================
// BLE Callbacks
// ============================================================================

class AppBLECallbacks : public BLEVescCallbacks {
public:
    void onScanComplete(const std::vector<BLEDeviceInfo>& devices) override {
        Serial.printf("[App] Scan complete, found %d devices\n", devices.size());
        
        // Update UI
        if (lvgl_port_lock(100)) {
            ui_device_select_set_scanning(false);
            ui_device_select_update_devices(devices);
            lvgl_port_unlock();
        }
        
        if (appState == STATE_BLE_SCANNING) {
            appState = STATE_DEVICE_SELECT;
        }
    }
    
    void onConnected(const BLEDeviceInfo& device) override {
        Serial.printf("[App] Connected to %s\n", device.name.c_str());
        
        // Save this VESC for auto-reconnect
        storage.saveLastVesc(device.name, device.address, device.isRandom);
        
        // Update UI and transition to dashboard
        if (lvgl_port_lock(100)) {
            ui_screens_show(UI_SCREEN_DASHBOARD);
            ui_dashboard_set_ble_status(device.name.c_str(), true);
            lvgl_port_unlock();
        }
        
        appState = STATE_DASHBOARD;
        
        // Reset peak current on new connection
        bleVesc.resetPeakCurrent();
    }
    
    void onDisconnected() override {
        Serial.println("[App] Disconnected from VESC");
        
        if (appState == STATE_DASHBOARD) {
            // Start reconnection attempt
            appState = STATE_RECONNECTING;
            bleVesc.enableAutoReconnect(true);
            
            if (lvgl_port_lock(100)) {
                ui_screens_show(UI_SCREEN_RECONNECTING);
                ui_reconnecting_set_attempt(1, VESC_MAX_RECONNECT_ATTEMPTS);
                lvgl_port_unlock();
            }
        }
    }
    
    void onTelemetryReceived(const VescTelemetry& telemetry) override {
        // Update dashboard UI
        if (appState == STATE_DASHBOARD) {
            if (lvgl_port_lock(10)) {
                ui_dashboard_update(&telemetry);
                lvgl_port_unlock();
            }
            
            // Broadcast to web clients
            webServer.broadcastTelemetry(telemetry);
        }
    }
};

static AppBLECallbacks bleCallbacks;

// ============================================================================
// UI Callbacks
// ============================================================================

static void onDeviceSelected(int index) {
    Serial.printf("[App] Device selected: %d\n", index);
    
    const std::vector<BLEDeviceInfo>& devices = bleVesc.getDiscoveredDevices();
    if (index >= 0 && index < (int)devices.size()) {
        const BLEDeviceInfo& device = devices[index];
        
        // Show connecting screen
        if (lvgl_port_lock(100)) {
            ui_connecting_set_device(device.name.c_str(), device.address.c_str());
            ui_screens_show(UI_SCREEN_CONNECTING);
            lvgl_port_unlock();
        }
        
        appState = STATE_CONNECTING;
        
        // Attempt connection (blocking)
        bool success = bleVesc.connect(index);
        
        if (!success) {
            // Connection failed, go back to device select
            if (lvgl_port_lock(100)) {
                ui_screens_show(UI_SCREEN_DEVICE_SELECT);
                lvgl_port_unlock();
            }
            appState = STATE_DEVICE_SELECT;
        }
    }
}

static void onScanButtonPressed() {
    Serial.println("[App] Scan button pressed");
    
    if (appState == STATE_DEVICE_SELECT || appState == STATE_BLE_SCANNING) {
        appState = STATE_BLE_SCANNING;
        
        if (lvgl_port_lock(100)) {
            ui_device_select_set_scanning(true);
            lvgl_port_unlock();
        }
        
        // Start scan (blocking)
        bleVesc.startScan();
    }
}

static void onConnectingCancel() {
    Serial.println("[App] Connecting cancelled");
    
    bleVesc.disconnect();
    
    if (lvgl_port_lock(100)) {
        ui_screens_show(UI_SCREEN_DEVICE_SELECT);
        lvgl_port_unlock();
    }
    
    appState = STATE_DEVICE_SELECT;
}

static void onReconnectingCancel() {
    Serial.println("[App] Reconnecting cancelled");
    
    bleVesc.enableAutoReconnect(false);
    bleVesc.disconnect();
    
    // Start a new scan
    appState = STATE_BLE_SCANNING;
    
    if (lvgl_port_lock(100)) {
        ui_device_select_clear_devices();
        ui_device_select_set_scanning(true);
        ui_screens_show(UI_SCREEN_DEVICE_SELECT);
        lvgl_port_unlock();
    }
    
    bleVesc.startScan();
}

static void onDashboardMenu() {
    Serial.println("[App] Menu button pressed");
    // Could implement a menu screen here
}

static void onDashboardDisconnect() {
    Serial.println("[App] Disconnect button pressed");
    
    bleVesc.enableAutoReconnect(false);
    bleVesc.disconnect();
    
    // Go back to device select
    appState = STATE_DEVICE_SELECT;
    
    if (lvgl_port_lock(100)) {
        ui_screens_show(UI_SCREEN_DEVICE_SELECT);
        lvgl_port_unlock();
    }
}

static void onDashboardSettings() {
    Serial.println("[App] Settings button pressed");
    
    appState = STATE_SETTINGS;
    
    if (lvgl_port_lock(100)) {
        ui_settings_update_wifi(
            wifiMgr.getSSID().c_str(),
            wifiMgr.getIPAddress().c_str(),
            wifiMgr.isAccessPoint()
        );
        ui_screens_show(UI_SCREEN_SETTINGS);
        lvgl_port_unlock();
    }
}

static void onSettingsBack() {
    Serial.println("[App] Settings back button pressed");
    
    // Return to previous screen
    if (bleVesc.isConnected()) {
        appState = STATE_DASHBOARD;
        if (lvgl_port_lock(100)) {
            ui_screens_show(UI_SCREEN_DASHBOARD);
            lvgl_port_unlock();
        }
    } else {
        appState = STATE_DEVICE_SELECT;
        if (lvgl_port_lock(100)) {
            ui_screens_show(UI_SCREEN_DEVICE_SELECT);
            lvgl_port_unlock();
        }
    }
}

static void onSettingsClearVesc() {
    Serial.println("[App] Clear saved VESC");
    storage.clearLastVesc();
}

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n\n========================================");
    Serial.println("VESC Dashboard - ESP32-S3-Touch-LCD-4.3");
    Serial.println("========================================\n");
    
    bootStartTime = millis();
    
    // ========================================================================
    // Initialize Display
    // ========================================================================
    Serial.println("[Boot] Initializing display...");
    
    board = new Board();
    board->init();
    
    #if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    // When avoid tearing function is enabled, the frame buffer number should be set in the board driver
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
    #if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    /**
     * As the anti-tearing feature typically consumes more PSRAM bandwidth, for the ESP32-S3, we need to utilize the
     * "bounce buffer" functionality to enhance the RGB data bandwidth.
     */
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
    #endif
    #endif
    
    if (!board->begin()) {
        Serial.println("[Boot] ERROR: Board initialization failed!");
        while (1) {
            delay(1000);
        }
    }
    
    // Initialize LVGL
    Serial.println("[Boot] Initializing LVGL...");
    if (!lvgl_port_init(board->getLCD(), board->getTouch())) {
        Serial.println("[Boot] ERROR: LVGL initialization failed!");
        while (1) {
            delay(1000);
        }
    }
    
    // Initialize UI screens
    Serial.println("[Boot] Creating UI screens...");
    if (lvgl_port_lock(-1)) {
        ui_screens_init();
        
        // Show boot screen
        ui_screens_show(UI_SCREEN_BOOT);
        ui_boot_set_status("Initializing...");
        ui_boot_set_progress(10);
        
        lvgl_port_unlock();
    }
    
    // ========================================================================
    // Initialize Storage
    // ========================================================================
    Serial.println("[Boot] Initializing storage...");
    storage.begin();
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Storage initialized");
        ui_boot_set_progress(25);
        lvgl_port_unlock();
    }
    
    // ========================================================================
    // Initialize WiFi
    // ========================================================================
    Serial.println("[Boot] Initializing WiFi...");
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Connecting to WiFi...");
        ui_boot_set_progress(40);
        lvgl_port_unlock();
    }
    
    wifiMgr.begin();
    
    // Try to connect to known networks
    if (!wifiMgr.connectToKnownNetworks()) {
        Serial.println("[Boot] No known network found, starting AP mode");
        wifiMgr.startAccessPoint();
    }
    
    if (lvgl_port_lock(100)) {
        String status = "WiFi: " + wifiMgr.getIPAddress();
        ui_boot_set_status(status.c_str());
        ui_boot_set_progress(60);
        lvgl_port_unlock();
    }
    
    // ========================================================================
    // Initialize BLE
    // ========================================================================
    Serial.println("[Boot] Initializing BLE...");
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Initializing Bluetooth...");
        ui_boot_set_progress(75);
        lvgl_port_unlock();
    }
    
    bleVesc.begin();
    bleVesc.setCallbacks(&bleCallbacks);
    vescConfig.setBleManager(&bleVesc);
    
    // ========================================================================
    // Initialize Web Server
    // ========================================================================
    Serial.println("[Boot] Starting web server...");
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Starting web server...");
        ui_boot_set_progress(90);
        lvgl_port_unlock();
    }
    
    webServer.begin(&bleVesc);
    
    // ========================================================================
    // Setup UI Callbacks
    // ========================================================================
    ui_device_select_set_callbacks(onDeviceSelected, onScanButtonPressed);
    ui_connecting_set_cancel_callback(onConnectingCancel);
    ui_reconnecting_set_cancel_callback(onReconnectingCancel);
    ui_dashboard_set_menu_callback(onDashboardMenu);
    ui_dashboard_set_disconnect_callback(onDashboardDisconnect);
    ui_dashboard_set_settings_callback(onDashboardSettings);
    ui_settings_set_callbacks(onSettingsBack, onSettingsClearVesc);
    
    // ========================================================================
    // Check for saved VESC
    // ========================================================================
    StoredVescInfo savedVesc = storage.getLastVesc();
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Boot complete!");
        ui_boot_set_progress(100);
        lvgl_port_unlock();
    }
    
    delay(500);  // Brief pause to show complete status
    
    if (savedVesc.valid) {
        Serial.printf("[Boot] Found saved VESC: %s (%s)\n", 
                      savedVesc.name.c_str(), savedVesc.address.c_str());
        
        // Auto-connect to saved VESC
        if (lvgl_port_lock(100)) {
            ui_connecting_set_device(savedVesc.name.c_str(), savedVesc.address.c_str());
            ui_connecting_set_status("Reconnecting to saved VESC...");
            ui_screens_show(UI_SCREEN_CONNECTING);
            lvgl_port_unlock();
        }
        
        appState = STATE_CONNECTING;
        bleVesc.enableAutoReconnect(true);
        
        bool connected = bleVesc.connect(savedVesc.address, savedVesc.isRandom);
        
        if (!connected) {
            Serial.println("[Boot] Failed to connect to saved VESC, starting scan");
            
            // Fall back to device selection
            appState = STATE_BLE_SCANNING;
            
            if (lvgl_port_lock(100)) {
                ui_device_select_set_scanning(true);
                ui_screens_show(UI_SCREEN_DEVICE_SELECT);
                lvgl_port_unlock();
            }
            
            bleVesc.startScan();
        }
    } else {
        // No saved VESC, start scanning
        Serial.println("[Boot] No saved VESC, starting scan");
        
        appState = STATE_BLE_SCANNING;
        
        if (lvgl_port_lock(100)) {
            ui_device_select_set_scanning(true);
            ui_screens_show(UI_SCREEN_DEVICE_SELECT);
            lvgl_port_unlock();
        }
        
        bleVesc.startScan();
    }
    
    Serial.println("\n[Boot] Setup complete!\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    unsigned long now = millis();
    
    // Update managers
    wifiMgr.update();
    bleVesc.update();
    webServer.update();
    
    // ========================================================================
    // State Machine Processing
    // ========================================================================
    switch (appState) {
        case STATE_DASHBOARD: {
            // Request telemetry periodically
            if (now - lastTelemetryRequest >= VESC_DATA_REFRESH_MS) {
                lastTelemetryRequest = now;
                
                if (bleVesc.isConnected()) {
                    bleVesc.sendGetValues();
                    
                    // Also request PPM/ADC data occasionally
                    static int requestCounter = 0;
                    requestCounter++;
                    if (requestCounter % 5 == 0) {
                        bleVesc.sendGetDecodedPpm();
                    } else if (requestCounter % 5 == 2) {
                        bleVesc.sendGetDecodedAdc();
                    }
                }
            }
            
            // Update WiFi status in dashboard
            if (now - lastUIUpdate >= 1000) {
                lastUIUpdate = now;
                
                if (lvgl_port_lock(10)) {
                    ui_dashboard_set_wifi_status(
                        wifiMgr.getIPAddress().c_str(),
                        wifiMgr.isAccessPoint()
                    );
                    lvgl_port_unlock();
                }
            }
            break;
        }
        
        case STATE_RECONNECTING: {
            // Check reconnection status
            BLEState bleState = bleVesc.getState();
            
            if (bleState == BLE_STATE_IDLE) {
                // Max reconnect attempts reached
                Serial.println("[App] Reconnection failed, returning to device select");
                
                appState = STATE_DEVICE_SELECT;
                
                if (lvgl_port_lock(100)) {
                    ui_screens_show(UI_SCREEN_DEVICE_SELECT);
                    lvgl_port_unlock();
                }
            } else if (bleState == BLE_STATE_RECONNECTING) {
                // Update attempt counter in UI
                // (This would require tracking the attempt count)
            }
            break;
        }
        
        default:
            break;
    }
    
    // Small delay to prevent watchdog issues
    delay(5);
}
