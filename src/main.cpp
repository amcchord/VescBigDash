// ============================================================================
// VESC Dashboard - ESP32-S3-Touch-LCD-4.3
// Main Application
// 
// Core Architecture (NimBLE):
//   Core 0: App task (BLE via NimBLE, WiFi, state machine) + Web server task
//   Core 1: LVGL display task ONLY (dedicated core for smooth rendering)
//           NimBLE runs on Core 0, allowing LVGL to have exclusive Core 1 access
// ============================================================================

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_display_panel.hpp"
#include "esp_log.h"
#include "lvgl.h"
#include "lvgl_v8_port.h"

static const char* TAG = "App";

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
// Task Configuration
// ============================================================================

#define APP_TASK_STACK_SIZE     (4 * 1024)  // Stack size for app task
#define APP_TASK_PRIORITY       (3)         // Priority
#define APP_TASK_CORE           (0)         // Run on Core 0 (NimBLE runs here too)
#define APP_TASK_UPDATE_MS      (10)        // App task update interval

// ============================================================================
// Thread-safe UI Update Queue
// ============================================================================

// UI update types
enum UIUpdateType {
    UI_UPDATE_NONE,
    UI_UPDATE_TELEMETRY,
    UI_UPDATE_WIFI_STATUS,
    UI_UPDATE_BLE_STATUS,
    UI_UPDATE_CPU_LOAD,
    UI_UPDATE_SCREEN_CHANGE,
    UI_UPDATE_SCANNING,
    UI_UPDATE_DEVICES,
    UI_UPDATE_BOOT_STATUS,
    UI_UPDATE_CONNECTING,
    UI_UPDATE_RECONNECTING,
    UI_UPDATE_FAULT,
    UI_UPDATE_WIFI_SCAN_COMPLETE
};

// UI update data structure
struct UIUpdate {
    UIUpdateType type;
    VescTelemetry telemetry;
    char stringData[64];
    char stringData2[64];
    int intData;
    int intData2;
    bool boolData;
};

static QueueHandle_t uiUpdateQueue = nullptr;
#define UI_UPDATE_QUEUE_SIZE 8  // Allow multiple pending updates

// Queue a UI update (called from app task, processed by LVGL timer)
static void queueUIUpdate(const UIUpdate& update) {
    if (uiUpdateQueue == nullptr) return;
    
    // Non-blocking send - if queue is full, drop the update
    xQueueSend(uiUpdateQueue, &update, 0);
}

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

static volatile AppState appState = STATE_BOOTING;
static BLEVescManager bleVesc;
WiFiManager wifiMgr;  // Non-static so web_server.cpp can access it via extern
static Board* board = nullptr;
static TaskHandle_t appTaskHandle = nullptr;

// Timing (used by app task)
static unsigned long lastTelemetryRequest = 0;
static unsigned long lastWifiStatusUpdate = 0;

// Store last devices for UI callback access
static std::vector<BLEDeviceInfo> lastDiscoveredDevices;
static SemaphoreHandle_t devicesMutex = nullptr;

// WiFi scan state
static volatile bool wifiScanPending = false;
static std::vector<ScannedNetwork> lastWifiScanResults;

// Pending connection info (set by UI callback, processed by app task)
static BLEDeviceInfo pendingConnectionDevice;
static volatile bool hasPendingConnection = false;
static SemaphoreHandle_t connectionMutex = nullptr;

// CPU Load tracking (non-static for external access by web_server.cpp)
volatile uint8_t g_cpuLoad0 = 0;
volatile uint8_t g_cpuLoad1 = 0;
static unsigned long lastCpuLoadUpdate = 0;

// Get CPU load for a specific core using FreeRTOS idle task runtime stats
// Optimized: No memory allocation, uses esp_timer for elapsed time measurement
static void updateCpuLoad() {
    // Track idle task runtime for each core
    static uint32_t prevIdleTime0 = 0;
    static uint32_t prevIdleTime1 = 0;
    static int64_t prevMeasureTime = 0;
    
    TaskHandle_t idleTask0 = xTaskGetIdleTaskHandleForCore(0);
    TaskHandle_t idleTask1 = xTaskGetIdleTaskHandleForCore(1);
    
    if (idleTask0 == nullptr || idleTask1 == nullptr) {
        return;
    }
    
    // Get current measurement time (microseconds)
    int64_t currentTime = esp_timer_get_time();
    
    // Get idle task info (lightweight call, no allocation needed)
    TaskStatus_t taskStatus0;
    TaskStatus_t taskStatus1;
    vTaskGetInfo(idleTask0, &taskStatus0, pdTRUE, eInvalid);
    vTaskGetInfo(idleTask1, &taskStatus1, pdTRUE, eInvalid);
    
    // Calculate delta since last measurement
    int64_t deltaTime = currentTime - prevMeasureTime;
    uint32_t deltaIdle0 = taskStatus0.ulRunTimeCounter - prevIdleTime0;
    uint32_t deltaIdle1 = taskStatus1.ulRunTimeCounter - prevIdleTime1;
    
    if (deltaTime > 0 && prevMeasureTime > 0) {
        // Runtime counter resolution depends on configFREERTOS_RUN_TIME_COUNTER_TYPE
        // On ESP32, it's typically in microseconds when using esp_timer
        // CPU load = 100% - idle_percentage
        
        uint32_t idlePercent0 = (uint32_t)((deltaIdle0 * 100ULL) / deltaTime);
        uint32_t idlePercent1 = (uint32_t)((deltaIdle1 * 100ULL) / deltaTime);
        
        // Clamp idle percentage (can exceed 100% due to measurement timing)
        if (idlePercent0 > 100) idlePercent0 = 100;
        if (idlePercent1 > 100) idlePercent1 = 100;
        
        g_cpuLoad0 = (uint8_t)(100 - idlePercent0);
        g_cpuLoad1 = (uint8_t)(100 - idlePercent1);
    }
    
    prevIdleTime0 = taskStatus0.ulRunTimeCounter;
    prevIdleTime1 = taskStatus1.ulRunTimeCounter;
    prevMeasureTime = currentTime;
}

// ============================================================================
// LVGL Timer Callback - Runs on Core 1 within LVGL context
// ============================================================================

static void lvgl_ui_update_timer_cb(lv_timer_t* timer) {
    if (uiUpdateQueue == nullptr) {
        return;
    }
    
    UIUpdate localUpdate;
    
    // Process ALL pending updates in the queue (non-blocking)
    while (xQueueReceive(uiUpdateQueue, &localUpdate, 0) == pdTRUE) {
        // Process update (already in LVGL context, no lock needed)
        switch (localUpdate.type) {
        case UI_UPDATE_TELEMETRY:
            ui_dashboard_update(&localUpdate.telemetry);
            break;
            
        case UI_UPDATE_WIFI_STATUS:
            ui_dashboard_set_wifi_status(localUpdate.stringData, localUpdate.boolData);
            break;
            
        case UI_UPDATE_BLE_STATUS:
            ui_dashboard_set_ble_status(localUpdate.stringData, localUpdate.boolData);
            break;
            
        case UI_UPDATE_CPU_LOAD:
            ui_dashboard_set_cpu_load(localUpdate.intData, localUpdate.intData2);
            break;
            
        case UI_UPDATE_SCREEN_CHANGE:
            ui_screens_show((ui_screen_type_t)localUpdate.intData);
            break;
            
        case UI_UPDATE_SCANNING:
            ui_device_select_set_scanning(localUpdate.boolData);
            break;
            
        case UI_UPDATE_DEVICES:
            ui_device_select_set_scanning(false);
            if (devicesMutex != nullptr) {
                if (xSemaphoreTake(devicesMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                    ui_device_select_update_devices(lastDiscoveredDevices);
                    xSemaphoreGive(devicesMutex);
                }
            }
            break;
            
        case UI_UPDATE_BOOT_STATUS:
            ui_boot_set_status(localUpdate.stringData);
            ui_boot_set_progress(localUpdate.intData);
            break;
            
        case UI_UPDATE_CONNECTING:
            ui_connecting_set_device(localUpdate.stringData, localUpdate.stringData2);
            if (localUpdate.boolData) {
                ui_connecting_set_status(localUpdate.stringData);
            }
            break;
            
        case UI_UPDATE_RECONNECTING:
            ui_reconnecting_set_attempt(localUpdate.intData, localUpdate.intData2);
            break;
            
        case UI_UPDATE_WIFI_SCAN_COMPLETE:
            ui_wifi_set_scanning(false);
            ui_wifi_update_available_networks(lastWifiScanResults);
            break;
            
        default:
            break;
        }
    }
    
    // Check if WiFi scan completed (poll since scan is async)
    if (wifiScanPending && wifiMgr.isScanComplete()) {
        wifiScanPending = false;
        lastWifiScanResults = wifiMgr.getScannedNetworks();
        
        // Update UI directly since we're in LVGL context
        ui_wifi_set_scanning(false);
        ui_wifi_update_available_networks(lastWifiScanResults);
    }
}

// ============================================================================
// BLE Callbacks (called from app task on Core 1)
// ============================================================================

class AppBLECallbacks : public BLEVescCallbacks {
public:
    void onScanComplete(const std::vector<BLEDeviceInfo>& devices) override {
        Serial.printf("[App] Scan complete, found %d devices\n", devices.size());
        
        // Store devices for UI access
        if (devicesMutex != nullptr) {
            if (xSemaphoreTake(devicesMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                lastDiscoveredDevices = devices;
                xSemaphoreGive(devicesMutex);
            }
        }
        
        // Queue UI update
        UIUpdate update = {};
        update.type = UI_UPDATE_DEVICES;
        queueUIUpdate(update);
        
        if (appState == STATE_BLE_SCANNING) {
            appState = STATE_DEVICE_SELECT;
        }
    }
    
    void onConnected(const BLEDeviceInfo& device) override {
        Serial.printf("[App] Connected to %s\n", device.name.c_str());
        
        // Save this VESC for auto-reconnect
        storage.saveLastVesc(device.name, device.address, device.isRandom);
        
        // Queue screen change
        UIUpdate update = {};
        update.type = UI_UPDATE_SCREEN_CHANGE;
        update.intData = UI_SCREEN_DASHBOARD;
        queueUIUpdate(update);
        
        // Queue BLE status update
        UIUpdate statusUpdate = {};
        statusUpdate.type = UI_UPDATE_BLE_STATUS;
        strncpy(statusUpdate.stringData, device.name.c_str(), sizeof(statusUpdate.stringData) - 1);
        statusUpdate.boolData = true;
        queueUIUpdate(statusUpdate);
        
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
            
            // Queue screen change
            UIUpdate update = {};
            update.type = UI_UPDATE_SCREEN_CHANGE;
            update.intData = UI_SCREEN_RECONNECTING;
            queueUIUpdate(update);
            
            // Queue reconnecting status
            UIUpdate reconnUpdate = {};
            reconnUpdate.type = UI_UPDATE_RECONNECTING;
            reconnUpdate.intData = 1;
            reconnUpdate.intData2 = VESC_MAX_RECONNECT_ATTEMPTS;
            queueUIUpdate(reconnUpdate);
        }
    }
    
    void onTelemetryReceived(const VescTelemetry& telemetry) override {
        if (appState == STATE_DASHBOARD) {
            // Queue telemetry UI update
            UIUpdate update = {};
            update.type = UI_UPDATE_TELEMETRY;
            memcpy(&update.telemetry, &telemetry, sizeof(VescTelemetry));
            queueUIUpdate(update);
            
            // Queue telemetry for web broadcast
            webServer.queueTelemetryBroadcast(telemetry);
        }
    }
};

static AppBLECallbacks bleCallbacks;

// ============================================================================
// UI Callbacks (called from LVGL touch handler on Core 1)
// These need to be thread-safe as they affect app state on Core 0
// ============================================================================

static void onDeviceSelected(int index) {
    ESP_LOGI(TAG, "Device selected: %d (on Core %d)", index, xPortGetCoreID());
    
    // Get device from stored list
    BLEDeviceInfo device;
    bool foundDevice = false;
    
    if (devicesMutex != nullptr) {
        if (xSemaphoreTake(devicesMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (index >= 0 && index < (int)lastDiscoveredDevices.size()) {
                device = lastDiscoveredDevices[index];
                foundDevice = true;
                ESP_LOGI(TAG, "Found device: %s (%s)", device.name.c_str(), device.address.c_str());
            }
            xSemaphoreGive(devicesMutex);
        }
    }
    
    if (foundDevice) {
        // Show connecting screen (we're in LVGL context)
        ui_connecting_set_device(device.name.c_str(), device.address.c_str());
        ui_screens_show(UI_SCREEN_CONNECTING);
        
        // Queue the connection for app task to process on Core 0
        bool queued = false;
        if (connectionMutex != nullptr) {
            if (xSemaphoreTake(connectionMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                pendingConnectionDevice = device;
                hasPendingConnection = true;
                queued = true;
                ESP_LOGI(TAG, "Connection queued for: %s", device.name.c_str());
                xSemaphoreGive(connectionMutex);
            } else {
                ESP_LOGE(TAG, "Failed to acquire connection mutex!");
            }
        } else {
            ESP_LOGE(TAG, "Connection mutex is null!");
        }
        
        if (queued) {
            appState = STATE_CONNECTING;
            ESP_LOGI(TAG, "State changed to STATE_CONNECTING");
        } else {
            ESP_LOGE(TAG, "Failed to queue connection, staying on device select");
            ui_screens_show(UI_SCREEN_DEVICE_SELECT);
        }
    } else {
        ESP_LOGE(TAG, "Device not found in list");
    }
}

static void onScanButtonPressed() {
    Serial.println("[App] Scan button pressed");
    
    if (appState == STATE_DEVICE_SELECT || appState == STATE_BLE_SCANNING) {
        appState = STATE_BLE_SCANNING;
        
        // Update UI (we're in LVGL context)
        ui_device_select_set_scanning(true);
        
        // Scan will be triggered by app task seeing STATE_BLE_SCANNING
    }
}

static void onConnectingCancel() {
    Serial.println("[App] Connecting cancelled");
    
    bleVesc.disconnect();
    appState = STATE_DEVICE_SELECT;
    
    // Update UI (we're in LVGL context)
    ui_screens_show(UI_SCREEN_DEVICE_SELECT);
}

static void onReconnectingCancel() {
    Serial.println("[App] Reconnecting cancelled");
    
    bleVesc.enableAutoReconnect(false);
    bleVesc.disconnect();
    
    appState = STATE_BLE_SCANNING;
    
    // Update UI (we're in LVGL context)
    ui_device_select_clear_devices();
    ui_device_select_set_scanning(true);
    ui_screens_show(UI_SCREEN_DEVICE_SELECT);
}

static void onDashboardDisconnect() {
    Serial.println("[App] Disconnect button pressed");
    
    bleVesc.enableAutoReconnect(false);
    bleVesc.disconnect();
    
    appState = STATE_DEVICE_SELECT;
    
    // Update UI (we're in LVGL context)
    ui_screens_show(UI_SCREEN_DEVICE_SELECT);
}

static void onDashboardSettings() {
    Serial.println("[App] Settings button pressed");
    
    appState = STATE_SETTINGS;
    
    // Update UI (we're in LVGL context)
    ui_settings_update_wifi(
        wifiMgr.getSSID().c_str(),
        wifiMgr.getIPAddress().c_str(),
        wifiMgr.isAccessPoint()
    );
    ui_screens_show(UI_SCREEN_SETTINGS);
}

static void onSettingsBack() {
    Serial.println("[App] Settings back button pressed");
    
    if (bleVesc.isConnected()) {
        appState = STATE_DASHBOARD;
        ui_screens_show(UI_SCREEN_DASHBOARD);
    } else {
        appState = STATE_DEVICE_SELECT;
        ui_screens_show(UI_SCREEN_DEVICE_SELECT);
    }
}

static void onSettingsClearVesc() {
    Serial.println("[App] Clear saved VESC");
    storage.clearLastVesc();
}

static void onSettingsWifi() {
    Serial.println("[App] WiFi settings button pressed");
    
    // Update WiFi screen with current status
    ui_wifi_update_status(
        wifiMgr.getSSID().c_str(),
        wifiMgr.getIPAddress().c_str(),
        wifiMgr.isAccessPoint()
    );
    
    // Update saved networks list
    std::vector<String> ssids = storage.getWifiSSIDs();
    ui_wifi_update_saved_networks(ssids);
    
    ui_screens_show(UI_SCREEN_WIFI_MANAGER);
}

// ============================================================================
// WiFi Screen Callbacks (called from LVGL touch handler)
// ============================================================================

static void onWifiBack() {
    Serial.println("[App] WiFi back button pressed");
    
    // Return to settings screen
    ui_settings_update_wifi(
        wifiMgr.getSSID().c_str(),
        wifiMgr.getIPAddress().c_str(),
        wifiMgr.isAccessPoint()
    );
    ui_screens_show(UI_SCREEN_SETTINGS);
}

static void onWifiScan() {
    Serial.println("[App] WiFi scan button pressed");
    
    ui_wifi_set_scanning(true);
    wifiScanPending = true;
    wifiMgr.startScan();
}

static void onWifiAddNetwork(const char* ssid, const char* password) {
    Serial.printf("[App] Adding WiFi network: %s\n", ssid);
    
    if (storage.saveWifiNetwork(String(ssid), String(password))) {
        Serial.println("[App] WiFi network saved successfully");
        
        // Refresh the saved networks list
        std::vector<String> ssids = storage.getWifiSSIDs();
        ui_wifi_update_saved_networks(ssids);
    } else {
        Serial.println("[App] Failed to save WiFi network");
    }
}

static void onWifiRemoveNetwork(const char* ssid) {
    Serial.printf("[App] Removing WiFi network: %s\n", ssid);
    
    if (storage.removeWifiNetwork(String(ssid))) {
        Serial.println("[App] WiFi network removed successfully");
        
        // Refresh the saved networks list
        std::vector<String> ssids = storage.getWifiSSIDs();
        ui_wifi_update_saved_networks(ssids);
    } else {
        Serial.println("[App] Failed to remove WiFi network");
    }
}

static void onWifiSelectNetwork(const char* ssid) {
    Serial.printf("[App] WiFi network selected: %s\n", ssid);
    // This could be used to show network details or trigger connection
}

// ============================================================================
// Application Task - Runs on Core 0
// ============================================================================

static bool needsInitialScan = false;
static bool needsConnectToSaved = false;
static StoredVescInfo savedVescToConnect;

static void appTask(void* param) {
    Serial.printf("[App] Application task started on Core %d\n", xPortGetCoreID());
    
    // Handle initial connection/scan after boot
    if (needsConnectToSaved) {
        Serial.printf("[App] Connecting to saved VESC: %s\n", savedVescToConnect.name.c_str());
        
        bool connected = bleVesc.connect(savedVescToConnect.address, savedVescToConnect.isRandom);
        
        if (!connected) {
            Serial.println("[App] Failed to connect to saved VESC, starting scan");
            appState = STATE_BLE_SCANNING;
            
            UIUpdate update = {};
            update.type = UI_UPDATE_SCANNING;
            update.boolData = true;
            queueUIUpdate(update);
            
            UIUpdate screenUpdate = {};
            screenUpdate.type = UI_UPDATE_SCREEN_CHANGE;
            screenUpdate.intData = UI_SCREEN_DEVICE_SELECT;
            queueUIUpdate(screenUpdate);
            
            bleVesc.startScan();
        }
        needsConnectToSaved = false;
    } else if (needsInitialScan) {
        Serial.println("[App] Starting initial scan");
        bleVesc.startScan();
        needsInitialScan = false;
    }
    
    // Track if a scan has been started for the current STATE_BLE_SCANNING period
    static bool scanInProgress = false;
    static AppState lastState = STATE_BOOTING;
    
    // Main app loop
    while (true) {
        unsigned long now = millis();
        
        // Update managers
        wifiMgr.update();
        bleVesc.update();
        
        // Reset scan tracking when leaving STATE_BLE_SCANNING
        if (lastState == STATE_BLE_SCANNING && appState != STATE_BLE_SCANNING) {
            scanInProgress = false;
        }
        lastState = appState;
        
        // State machine processing
        switch (appState) {
            case STATE_BLE_SCANNING: {
                // Start scan if not already in progress
                if (!scanInProgress) {
                    Serial.println("[App] Starting BLE scan from state machine");
                    scanInProgress = true;
                    bleVesc.startScan();
                }
                break;
            }
            
            case STATE_CONNECTING: {
                ESP_LOGI(TAG, "STATE_CONNECTING - checking for pending connection...");
                
                // Check for pending connection from UI (with mutex protection)
                if (connectionMutex != nullptr) {
                    BLEDeviceInfo deviceToConnect;
                    bool gotDevice = false;
                    
                    if (xSemaphoreTake(connectionMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                        if (hasPendingConnection) {
                            deviceToConnect = pendingConnectionDevice;
                            hasPendingConnection = false;
                            gotDevice = true;
                            ESP_LOGI(TAG, "Got pending connection from queue");
                        }
                        xSemaphoreGive(connectionMutex);
                    } else {
                        ESP_LOGW(TAG, "Failed to acquire connection mutex");
                    }
                    
                    if (gotDevice) {
                        ESP_LOGI(TAG, "Starting connection to: %s (%s)", 
                                 deviceToConnect.name.c_str(), 
                                 deviceToConnect.address.c_str());
                        
                        bool success = bleVesc.connect(deviceToConnect.address, deviceToConnect.isRandom);
                        
                        ESP_LOGI(TAG, "Connection result: %s", success ? "SUCCESS" : "FAILED");
                        
                        if (!success) {
                            ESP_LOGW(TAG, "Connection failed, returning to device select");
                            appState = STATE_DEVICE_SELECT;
                            
                            UIUpdate update = {};
                            update.type = UI_UPDATE_SCREEN_CHANGE;
                            update.intData = UI_SCREEN_DEVICE_SELECT;
                            queueUIUpdate(update);
                        }
                        // If successful, the onConnected callback will handle state transition
                    } else {
                        ESP_LOGW(TAG, "No pending connection in queue yet");
                    }
                } else {
                    ESP_LOGE(TAG, "connectionMutex is null!");
                }
                break;
            }
            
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
                        }
                        if (requestCounter % 5 == 2) {
                            bleVesc.sendGetDecodedAdc();
                        }
                    }
                }
                
                // Update WiFi status periodically
                if (now - lastWifiStatusUpdate >= 3000) {
                    lastWifiStatusUpdate = now;
                    
                    UIUpdate update = {};
                    update.type = UI_UPDATE_WIFI_STATUS;
                    strncpy(update.stringData, wifiMgr.getIPAddress().c_str(), 
                            sizeof(update.stringData) - 1);
                    update.boolData = wifiMgr.isAccessPoint();
                    queueUIUpdate(update);
                }
                
                // Update CPU load periodically (every second)
                if (now - lastCpuLoadUpdate >= 1000) {
                    lastCpuLoadUpdate = now;
                    updateCpuLoad();
                    
                    UIUpdate cpuUpdate = {};
                    cpuUpdate.type = UI_UPDATE_CPU_LOAD;
                    cpuUpdate.intData = g_cpuLoad0;
                    cpuUpdate.intData2 = g_cpuLoad1;
                    queueUIUpdate(cpuUpdate);
                }
                break;
            }
            
            case STATE_RECONNECTING: {
                BLEState bleState = bleVesc.getState();
                
                if (bleState == BLE_STATE_IDLE) {
                    Serial.println("[App] Reconnection failed, returning to device select");
                    
                    appState = STATE_DEVICE_SELECT;
                    
                    UIUpdate update = {};
                    update.type = UI_UPDATE_SCREEN_CHANGE;
                    update.intData = UI_SCREEN_DEVICE_SELECT;
                    queueUIUpdate(update);
                }
                break;
            }
            
            default:
                break;
        }
        
        vTaskDelay(pdMS_TO_TICKS(APP_TASK_UPDATE_MS));
    }
}

// ============================================================================
// Setup - Runs on Core 1 (Arduino default)
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n\n========================================");
    Serial.println("VESC Dashboard - ESP32-S3-Touch-LCD-4.3");
    Serial.println("========================================\n");
    Serial.printf("[Boot] Setup running on Core %d\n", xPortGetCoreID());
    
    // ========================================================================
    // Initialize Queues and Mutexes
    // ========================================================================
    uiUpdateQueue = xQueueCreate(UI_UPDATE_QUEUE_SIZE, sizeof(UIUpdate));
    devicesMutex = xSemaphoreCreateMutex();
    connectionMutex = xSemaphoreCreateMutex();
    
    if (uiUpdateQueue == nullptr || devicesMutex == nullptr || connectionMutex == nullptr) {
        Serial.println("[Boot] ERROR: Failed to create mutexes");
    }
    
    // ========================================================================
    // Initialize Display
    // ========================================================================
    Serial.println("[Boot] Initializing display...");
    
    board = new Board();
    board->init();
    
    #if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
    #if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB *>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
    #endif
    #endif
    
    if (!board->begin()) {
        Serial.println("[Boot] ERROR: Board initialization failed!");
        while (1) { delay(1000); }
    }
    
    // Initialize LVGL (creates LVGL task on Core 1)
    Serial.println("[Boot] Initializing LVGL...");
    if (!lvgl_port_init(board->getLCD(), board->getTouch())) {
        Serial.println("[Boot] ERROR: LVGL initialization failed!");
        while (1) { delay(1000); }
    }
    
    // Initialize UI screens and create UI update timer
    Serial.println("[Boot] Creating UI screens...");
    if (lvgl_port_lock(-1)) {
        ui_screens_init();
        
        // Create LVGL timer for processing UI updates (runs in LVGL task context)
        // 10 FPS (100ms) for dashboard updates - reduces buffering
        lv_timer_create(lvgl_ui_update_timer_cb, 100, nullptr);  // 10 Hz UI update rate
        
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
    // Initialize Web Server (runs on Core 0)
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
    ui_dashboard_set_disconnect_callback(onDashboardDisconnect);
    ui_dashboard_set_settings_callback(onDashboardSettings);
    ui_settings_set_callbacks(onSettingsBack, onSettingsClearVesc);
    ui_settings_set_wifi_callback(onSettingsWifi);
    ui_wifi_set_callbacks(onWifiBack, onWifiScan, onWifiAddNetwork, onWifiRemoveNetwork, onWifiSelectNetwork);
    
    // ========================================================================
    // Check for saved VESC and prepare for app task
    // ========================================================================
    StoredVescInfo savedVesc = storage.getLastVesc();
    
    if (lvgl_port_lock(100)) {
        ui_boot_set_status("Boot complete!");
        ui_boot_set_progress(100);
        lvgl_port_unlock();
    }
    
    delay(500);
    
    if (savedVesc.valid) {
        Serial.printf("[Boot] Found saved VESC: %s (%s)\n", 
                      savedVesc.name.c_str(), savedVesc.address.c_str());
        
        // Show connecting screen
        if (lvgl_port_lock(100)) {
            ui_connecting_set_device(savedVesc.name.c_str(), savedVesc.address.c_str());
            ui_connecting_set_status("Reconnecting to saved VESC...");
            ui_screens_show(UI_SCREEN_CONNECTING);
            lvgl_port_unlock();
        }
        
        appState = STATE_CONNECTING;
        bleVesc.enableAutoReconnect(true);
        needsConnectToSaved = true;
        savedVescToConnect = savedVesc;
    } else {
        Serial.println("[Boot] No saved VESC, will start scan");
        
        if (lvgl_port_lock(100)) {
            ui_device_select_set_scanning(true);
            ui_screens_show(UI_SCREEN_DEVICE_SELECT);
            lvgl_port_unlock();
        }
        
        appState = STATE_BLE_SCANNING;
        needsInitialScan = true;
    }
    
    // ========================================================================
    // Create Application Task on Core 0
    // ========================================================================
    Serial.println("[Boot] Creating application task on Core 0...");
    
    BaseType_t result = xTaskCreatePinnedToCore(
        appTask,                    // Task function
        "app_task",                 // Task name
        APP_TASK_STACK_SIZE,        // Stack size
        nullptr,                    // Task parameter
        APP_TASK_PRIORITY,          // Priority
        &appTaskHandle,             // Task handle
        APP_TASK_CORE               // Core 0
    );
    
    if (result != pdPASS) {
        Serial.println("[Boot] ERROR: Failed to create app task");
    }
    
    Serial.println("\n[Boot] Setup complete!");
    Serial.printf("[Boot] Core 0: App task, WiFi, BLE, Web Server\n");
    Serial.printf("[Boot] Core 1: LVGL display task only\n\n");
}

// ============================================================================
// Main Loop - Runs on Core 1 (minimal, just yields to LVGL task)
// ============================================================================

void loop() {
    // The Arduino loop runs on Core 1 but all work is done by:
    // - LVGL task (Core 1) - display rendering and UI updates via timer
    // - App task (Core 0) - WiFi, BLE, state machine
    // - Web server task (Core 0) - HTTP and WebSocket handling
    
    // Just yield to other tasks
    vTaskDelay(pdMS_TO_TICKS(100));
}
