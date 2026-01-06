#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "config.h"
#include "vesc_protocol.h"

// Forward declaration
class BLEVescManager;

// ----------------------------------------------------------------------------
// Web Server Task Configuration
// ----------------------------------------------------------------------------

#define WEB_SERVER_TASK_STACK_SIZE  (4 * 1024)  // Stack size for web server task (reduced from 8KB)
#define WEB_SERVER_TASK_PRIORITY    (2)         // Priority (lower than LVGL)
#define WEB_SERVER_TASK_CORE        (0)         // Run on Core 0 (network core)
#define WEB_SERVER_UPDATE_INTERVAL_MS (50)      // Update interval in ms

// ----------------------------------------------------------------------------
// Web Server Manager Class
// ----------------------------------------------------------------------------

class WebServerManager {
public:
    WebServerManager();
    ~WebServerManager();
    
    // Initialization
    void begin(BLEVescManager* vescManager);
    void stop();
    
    // Telemetry broadcasting (thread-safe)
    void broadcastTelemetry(const VescTelemetry& telemetry);
    
    // Queue telemetry for broadcast from any core
    void queueTelemetryBroadcast(const VescTelemetry& telemetry);
    
    // Connection info
    int getClientCount();
    bool hasClients();
    
private:
    AsyncWebServer* server;
    AsyncWebSocket* ws;
    BLEVescManager* vescMgr;
    
    unsigned long lastBroadcast;
    bool isRunning;
    
    // FreeRTOS task handle
    TaskHandle_t webTaskHandle;
    
    // Telemetry queue for cross-core communication
    SemaphoreHandle_t telemetryMutex;
    VescTelemetry pendingTelemetry;
    volatile bool hasPendingTelemetry;
    
    // Route setup
    void setupRoutes();
    void setupStaticFiles();
    void setupApiRoutes();
    
    // API handlers
    void handleGetTelemetry(AsyncWebServerRequest* request);
    void handleGetStatus(AsyncWebServerRequest* request);
    void handleGetMotorConfig(AsyncWebServerRequest* request);
    void handleGetAppConfig(AsyncWebServerRequest* request);
    void handleVescReboot(AsyncWebServerRequest* request);
    
    // WebSocket handlers
    void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                   AwsEventType type, void* arg, uint8_t* data, size_t len);
    void handleWsMessage(AsyncWebSocketClient* client, uint8_t* data, size_t len);
    
    // JSON generation
    String generateTelemetryJson(const VescTelemetry& telemetry);
    String generateStatusJson();
    
    // Internal update (called by task)
    void updateInternal();
    
    // Static task function
    static void webServerTask(void* param);
};

// Global instance
extern WebServerManager webServer;

#endif // WEB_SERVER_H
