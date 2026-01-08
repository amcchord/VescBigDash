#include "web_server.h"
#include "ble_vesc.h"
#include "vesc_config.h"
#include "web_content.h"
#include "storage.h"
#include "wifi_manager.h"

// Global instance
WebServerManager webServer;

// External WiFi manager (defined in main.cpp context, but we use a simpler approach)
extern WiFiManager wifiMgr;

// External CPU load values from main.cpp
extern volatile uint8_t g_cpuLoad0;
extern volatile uint8_t g_cpuLoad1;

// Temporary buffer for POST body handling
static String postBodyBuffer;
static WebServerManager* webServerInstance = nullptr;

// ----------------------------------------------------------------------------
// Constructor / Destructor
// ----------------------------------------------------------------------------

WebServerManager::WebServerManager()
    : server(nullptr)
    , ws(nullptr)
    , vescMgr(nullptr)
    , lastBroadcast(0)
    , isRunning(false)
    , webTaskHandle(nullptr)
    , telemetryMutex(nullptr)
    , hasPendingTelemetry(false)
{
    memset(&pendingTelemetry, 0, sizeof(pendingTelemetry));
}

WebServerManager::~WebServerManager() {
    stop();
}

// ----------------------------------------------------------------------------
// Initialization
// ----------------------------------------------------------------------------

void WebServerManager::begin(BLEVescManager* vescManager) {
    if (isRunning) {
        return;
    }
    
    vescMgr = vescManager;
    webServerInstance = this;
    
    Serial.println("[Web] Starting web server...");
    Serial.printf("[Web] Embedded %d web files\n", WEB_FILES_COUNT);
    
    // Create mutex for telemetry queue
    telemetryMutex = xSemaphoreCreateMutex();
    if (telemetryMutex == nullptr) {
        Serial.println("[Web] ERROR: Failed to create telemetry mutex");
        return;
    }
    
    server = new AsyncWebServer(WEB_SERVER_PORT);
    ws = new AsyncWebSocket("/ws");
    
    // Setup WebSocket handler
    ws->onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client,
                       AwsEventType type, void* arg, uint8_t* data, size_t len) {
        this->onWsEvent(server, client, type, arg, data, len);
    });
    
    server->addHandler(ws);
    
    // Setup routes
    setupRoutes();
    
    server->begin();
    isRunning = true;
    
    // Create web server task on Core 0 (network core)
    BaseType_t result = xTaskCreatePinnedToCore(
        webServerTask,              // Task function
        "web_server",               // Task name
        WEB_SERVER_TASK_STACK_SIZE, // Stack size
        this,                       // Task parameter (this pointer)
        WEB_SERVER_TASK_PRIORITY,   // Priority
        &webTaskHandle,             // Task handle
        WEB_SERVER_TASK_CORE        // Core ID (0 = network core)
    );
    
    if (result != pdPASS) {
        Serial.println("[Web] ERROR: Failed to create web server task");
    } else {
        Serial.printf("[Web] Server started on port %d, task on Core %d\n", 
                      WEB_SERVER_PORT, WEB_SERVER_TASK_CORE);
    }
}

void WebServerManager::stop() {
    if (!isRunning) {
        return;
    }
    
    // Stop the task first
    isRunning = false;
    
    // Wait a bit for task to finish
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // Delete task if it exists
    if (webTaskHandle != nullptr) {
        vTaskDelete(webTaskHandle);
        webTaskHandle = nullptr;
    }
    
    if (ws) {
        ws->closeAll();
        delete ws;
        ws = nullptr;
    }
    
    if (server) {
        server->end();
        delete server;
        server = nullptr;
    }
    
    // Clean up mutex
    if (telemetryMutex != nullptr) {
        vSemaphoreDelete(telemetryMutex);
        telemetryMutex = nullptr;
    }
    
    webServerInstance = nullptr;
    Serial.println("[Web] Server stopped");
}

// ----------------------------------------------------------------------------
// Route Setup
// ----------------------------------------------------------------------------

void WebServerManager::setupRoutes() {
    // Setup API routes first (more specific)
    setupApiRoutes();
    
    // Setup static file serving from embedded PROGMEM
    setupStaticFiles();
    
    // 404 handler
    server->onNotFound([](AsyncWebServerRequest* request) {
        request->send(404, "text/plain", "Not Found");
    });
}

void WebServerManager::setupStaticFiles() {
    // Serve index.html for root
    server->on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        const WebFile* file = findWebFile("/index.html");
        if (file) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, file->mimeType, file->data, file->length);
            response->addHeader("Content-Encoding", "gzip");
            response->addHeader("Cache-Control", "no-cache");
            request->send(response);
        } else {
            request->send(404, "text/plain", "Index not found");
        }
    });
    
    // Serve wifi.html
    server->on("/wifi.html", HTTP_GET, [](AsyncWebServerRequest* request) {
        const WebFile* file = findWebFile("/wifi.html");
        if (file) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, file->mimeType, file->data, file->length);
            response->addHeader("Content-Encoding", "gzip");
            response->addHeader("Cache-Control", "no-cache");
            request->send(response);
        } else {
            request->send(404, "text/plain", "WiFi page not found");
        }
    });
    
    // Serve all embedded files with gzip encoding
    server->on("/css/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        String path = request->url();
        const WebFile* file = findWebFile(path.c_str());
        if (file) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, file->mimeType, file->data, file->length);
            response->addHeader("Content-Encoding", "gzip");
            response->addHeader("Cache-Control", "max-age=86400");
            request->send(response);
        } else {
            request->send(404, "text/plain", "Not Found");
        }
    });
    
    server->on("/js/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        String path = request->url();
        const WebFile* file = findWebFile(path.c_str());
        if (file) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, file->mimeType, file->data, file->length);
            response->addHeader("Content-Encoding", "gzip");
            response->addHeader("Cache-Control", "max-age=86400");
            request->send(response);
        } else {
            request->send(404, "text/plain", "Not Found");
        }
    });
    
    server->on("/lib/*", HTTP_GET, [](AsyncWebServerRequest* request) {
        String path = request->url();
        const WebFile* file = findWebFile(path.c_str());
        if (file) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, file->mimeType, file->data, file->length);
            response->addHeader("Content-Encoding", "gzip");
            response->addHeader("Cache-Control", "max-age=86400");
            request->send(response);
        } else {
            request->send(404, "text/plain", "Not Found");
        }
    });
}

void WebServerManager::setupApiRoutes() {
    // Telemetry API (polling fallback)
    server->on("/api/telemetry", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleGetTelemetry(request);
    });
    
    // Status API
    server->on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleGetStatus(request);
    });
    
    // IMPORTANT: Register more specific routes FIRST before general routes
    // Request config from VESC (must be before /api/config/motor POST)
    server->on("/api/config/motor/read", HTTP_POST, [this](AsyncWebServerRequest* request) {
        Serial.println("[Web] Motor config read request");
        if (vescMgr && vescMgr->isConnected()) {
            vescConfig.requestMotorConfig();
            request->send(200, "application/json", "{\"success\":true,\"message\":\"Config request sent\"}");
        } else {
            request->send(503, "application/json", "{\"success\":false,\"error\":\"VESC not connected\"}");
        }
    });
    
    server->on("/api/config/app/read", HTTP_POST, [this](AsyncWebServerRequest* request) {
        Serial.println("[Web] App config read request");
        if (vescMgr && vescMgr->isConnected()) {
            vescConfig.requestAppConfig();
            request->send(200, "application/json", "{\"success\":true,\"message\":\"Config request sent\"}");
        } else {
            request->send(503, "application/json", "{\"success\":false,\"error\":\"VESC not connected\"}");
        }
    });
    
    // Motor config GET
    server->on("/api/config/motor", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleGetMotorConfig(request);
    });
    
    // Motor config POST - using body handler
    server->on("/api/config/motor", HTTP_POST, 
        // Request handler
        [](AsyncWebServerRequest* request) {
            // This is called after body has been received
            if (postBodyBuffer.length() > 0 && webServerInstance) {
                if (vescConfig.motorConfigFromJson(postBodyBuffer)) {
                    bool success = vescConfig.writeMotorConfig(vescConfig.getMotorConfig());
                    if (success) {
                        request->send(200, "application/json", "{\"success\":true}");
                    } else {
                        request->send(200, "application/json", "{\"success\":false,\"error\":\"Write to VESC not fully implemented\"}");
                    }
                } else {
                    request->send(400, "application/json", "{\"success\":false,\"error\":\"Invalid JSON\"}");
                }
            } else {
                request->send(400, "application/json", "{\"success\":false,\"error\":\"No body received\"}");
            }
            postBodyBuffer = "";
        },
        // Upload handler (not used)
        nullptr,
        // Body handler
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (index == 0) {
                postBodyBuffer = "";
            }
            for (size_t i = 0; i < len; i++) {
                postBodyBuffer += (char)data[i];
            }
        }
    );
    
    // App config GET
    server->on("/api/config/app", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleGetAppConfig(request);
    });
    
    // App config POST - using body handler
    server->on("/api/config/app", HTTP_POST, 
        // Request handler
        [](AsyncWebServerRequest* request) {
            if (postBodyBuffer.length() > 0 && webServerInstance) {
                if (vescConfig.appConfigFromJson(postBodyBuffer)) {
                    bool success = vescConfig.writeAppConfig(vescConfig.getAppConfig());
                    if (success) {
                        request->send(200, "application/json", "{\"success\":true}");
                    } else {
                        request->send(200, "application/json", "{\"success\":false,\"error\":\"Write to VESC not fully implemented\"}");
                    }
                } else {
                    request->send(400, "application/json", "{\"success\":false,\"error\":\"Invalid JSON\"}");
                }
            } else {
                request->send(400, "application/json", "{\"success\":false,\"error\":\"No body received\"}");
            }
            postBodyBuffer = "";
        },
        nullptr,
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (index == 0) {
                postBodyBuffer = "";
            }
            for (size_t i = 0; i < len; i++) {
                postBodyBuffer += (char)data[i];
            }
        }
    );
    
    // VESC reboot
    server->on("/api/vesc/reboot", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleVescReboot(request);
    });
    
    // Health check
    server->on("/health", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "text/plain", "OK");
    });
    
    // ========================================================================
    // WiFi Management API Endpoints
    // ========================================================================
    
    // Get WiFi status
    server->on("/api/wifi/status", HTTP_GET, [](AsyncWebServerRequest* request) {
        JsonDocument doc;
        
        doc["connected"] = wifiMgr.isConnected();
        doc["isAP"] = wifiMgr.isAccessPoint();
        doc["ssid"] = wifiMgr.getSSID();
        doc["ip"] = wifiMgr.getIPAddress();
        doc["rssi"] = wifiMgr.getRSSI();
        doc["apName"] = wifiMgr.getAPName();
        
        String output;
        serializeJson(doc, output);
        request->send(200, "application/json", output);
    });
    
    // Get stored networks (SSIDs only, no passwords for security)
    server->on("/api/wifi/networks", HTTP_GET, [](AsyncWebServerRequest* request) {
        JsonDocument doc;
        JsonArray networks = doc.to<JsonArray>();
        
        std::vector<String> ssids = storage.getWifiSSIDs();
        for (size_t i = 0; i < ssids.size(); i++) {
            networks.add(ssids[i]);
        }
        
        String output;
        serializeJson(doc, output);
        request->send(200, "application/json", output);
    });
    
    // Add a new network - POST with body handler
    server->on("/api/wifi/networks", HTTP_POST,
        // Request handler (called after body is received)
        [](AsyncWebServerRequest* request) {
            if (postBodyBuffer.length() > 0) {
                JsonDocument doc;
                DeserializationError error = deserializeJson(doc, postBodyBuffer);
                
                if (error) {
                    request->send(400, "application/json", "{\"success\":false,\"error\":\"Invalid JSON\"}");
                } else {
                    const char* ssid = doc["ssid"];
                    const char* password = doc["password"];
                    
                    if (!ssid || strlen(ssid) == 0) {
                        request->send(400, "application/json", "{\"success\":false,\"error\":\"SSID required\"}");
                    } else {
                        bool success = storage.saveWifiNetwork(String(ssid), String(password ? password : ""));
                        if (success) {
                            request->send(200, "application/json", "{\"success\":true}");
                        } else {
                            request->send(500, "application/json", "{\"success\":false,\"error\":\"Failed to save network (max 5 networks)\"}");
                        }
                    }
                }
            } else {
                request->send(400, "application/json", "{\"success\":false,\"error\":\"No body received\"}");
            }
            postBodyBuffer = "";
        },
        nullptr,
        // Body handler
        [](AsyncWebServerRequest* request, uint8_t* data, size_t len, size_t index, size_t total) {
            if (index == 0) {
                postBodyBuffer = "";
            }
            for (size_t i = 0; i < len; i++) {
                postBodyBuffer += (char)data[i];
            }
        }
    );
    
    // Delete a network - DELETE with ssid query parameter
    server->on("/api/wifi/networks", HTTP_DELETE, [](AsyncWebServerRequest* request) {
        if (!request->hasParam("ssid")) {
            request->send(400, "application/json", "{\"success\":false,\"error\":\"SSID parameter required\"}");
            return;
        }
        
        String ssid = request->getParam("ssid")->value();
        bool success = storage.removeWifiNetwork(ssid);
        
        if (success) {
            request->send(200, "application/json", "{\"success\":true}");
        } else {
            request->send(404, "application/json", "{\"success\":false,\"error\":\"Network not found\"}");
        }
    });
    
    // Trigger WiFi scan
    server->on("/api/wifi/scan", HTTP_POST, [](AsyncWebServerRequest* request) {
        wifiMgr.startScan();
        request->send(200, "application/json", "{\"success\":true,\"message\":\"Scan started\"}");
    });
    
    // Get scan results
    server->on("/api/wifi/scan", HTTP_GET, [](AsyncWebServerRequest* request) {
        JsonDocument doc;
        
        doc["scanning"] = !wifiMgr.isScanComplete();
        
        JsonArray networks = doc["networks"].to<JsonArray>();
        
        if (wifiMgr.isScanComplete()) {
            std::vector<ScannedNetwork> results = wifiMgr.getScannedNetworks();
            for (size_t i = 0; i < results.size(); i++) {
                JsonObject network = networks.add<JsonObject>();
                network["ssid"] = results[i].ssid;
                network["rssi"] = results[i].rssi;
                network["secure"] = !results[i].isOpen;
            }
        }
        
        String output;
        serializeJson(doc, output);
        request->send(200, "application/json", output);
    });
}

// ----------------------------------------------------------------------------
// API Handlers
// ----------------------------------------------------------------------------

void WebServerManager::handleGetTelemetry(AsyncWebServerRequest* request) {
    if (!vescMgr) {
        request->send(500, "application/json", "{\"error\":\"No VESC manager\"}");
        return;
    }
    
    const VescTelemetry& telem = vescMgr->getTelemetry();
    String json = generateTelemetryJson(telem);
    request->send(200, "application/json", json);
}

void WebServerManager::handleGetStatus(AsyncWebServerRequest* request) {
    String json = generateStatusJson();
    request->send(200, "application/json", json);
}

void WebServerManager::handleGetMotorConfig(AsyncWebServerRequest* request) {
    String json = vescConfig.motorConfigToJson();
    request->send(200, "application/json", json);
}

void WebServerManager::handleGetAppConfig(AsyncWebServerRequest* request) {
    String json = vescConfig.appConfigToJson();
    request->send(200, "application/json", json);
}

void WebServerManager::handleVescReboot(AsyncWebServerRequest* request) {
    if (!vescMgr || !vescMgr->isConnected()) {
        request->send(503, "application/json", "{\"success\":false,\"error\":\"VESC not connected\"}");
        return;
    }
    
    vescMgr->sendCommand(COMM_REBOOT);
    request->send(200, "application/json", "{\"success\":true,\"message\":\"Reboot command sent\"}");
}

// ----------------------------------------------------------------------------
// WebSocket Handlers
// ----------------------------------------------------------------------------

void WebServerManager::onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                                  AwsEventType type, void* arg, uint8_t* data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[Web] WS client #%u connected\n", client->id());
            break;
            
        case WS_EVT_DISCONNECT:
            Serial.printf("[Web] WS client #%u disconnected\n", client->id());
            break;
            
        case WS_EVT_DATA:
            handleWsMessage(client, data, len);
            break;
            
        case WS_EVT_PONG:
            break;
            
        case WS_EVT_ERROR:
            Serial.printf("[Web] WS error on client #%u\n", client->id());
            break;
    }
}

void WebServerManager::handleWsMessage(AsyncWebSocketClient* client, uint8_t* data, size_t len) {
    // Parse incoming WebSocket message
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, data, len);
    
    if (error) {
        return;
    }
    
    const char* type = doc["type"];
    if (!type) return;
    
    if (strcmp(type, "ping") == 0) {
        client->text("{\"type\":\"pong\"}");
    } else if (strcmp(type, "getStatus") == 0) {
        String status = "{\"type\":\"status\",\"data\":" + generateStatusJson() + "}";
        client->text(status);
    }
}

// ----------------------------------------------------------------------------
// Telemetry Broadcasting
// ----------------------------------------------------------------------------

void WebServerManager::broadcastTelemetry(const VescTelemetry& telemetry) {
    if (!ws || ws->count() == 0) {
        return;
    }
    
    String json = "{\"type\":\"telemetry\",\"data\":" + generateTelemetryJson(telemetry) + "}";
    ws->textAll(json);
}

String WebServerManager::generateTelemetryJson(const VescTelemetry& telemetry) {
    JsonDocument doc;
    
    doc["voltage"] = telemetry.voltage;
    doc["currentIn"] = telemetry.currentIn;
    doc["currentMotor"] = telemetry.currentMotor;
    doc["peakCurrent"] = telemetry.peakCurrent;
    doc["rpm"] = telemetry.rpm;
    doc["ampHours"] = telemetry.ampHours;
    doc["ampHoursCharged"] = telemetry.ampHoursCharged;
    doc["wattHours"] = telemetry.wattHours;
    doc["wattHoursCharged"] = telemetry.wattHoursCharged;
    doc["tempFet"] = telemetry.tempFet;
    doc["tempMotor"] = telemetry.tempMotor;
    doc["duty"] = telemetry.dutyNow;
    doc["cellCount"] = telemetry.cellCount;
    doc["cellVoltage"] = telemetry.cellVoltage;
    doc["batteryPercent"] = telemetry.batteryPercent;
    doc["faultCode"] = telemetry.faultCode;
    doc["faultString"] = VescProtocol::faultCodeToString(telemetry.faultCode);
    doc["tachometer"] = telemetry.tachometer;
    doc["tachometerAbs"] = telemetry.tachometerAbs;
    doc["valid"] = telemetry.valid;
    doc["timestamp"] = millis();
    
    // PPM/ADC input values
    doc["ppmValue"] = telemetry.ppmValue;
    doc["adcValue"] = telemetry.adcValue;
    doc["adcValue2"] = telemetry.adcValue2;
    doc["ppmValid"] = telemetry.ppmValid;
    doc["adcValid"] = telemetry.adcValid;
    
    // Calculate power
    doc["power"] = telemetry.voltage * telemetry.currentIn;
    
    // CPU load
    doc["cpuLoad0"] = g_cpuLoad0;
    doc["cpuLoad1"] = g_cpuLoad1;
    
    String output;
    serializeJson(doc, output);
    return output;
}

String WebServerManager::generateStatusJson() {
    JsonDocument doc;
    
    doc["connected"] = (vescMgr && vescMgr->isConnected());
    
    if (vescMgr) {
        const BLEDeviceInfo& device = vescMgr->getConnectedDevice();
        doc["deviceName"] = device.name;
        doc["deviceAddress"] = device.address;
        doc["rssi"] = device.rssi;
        
        BLEState state = vescMgr->getState();
        switch (state) {
            case BLE_STATE_IDLE: doc["state"] = "idle"; break;
            case BLE_STATE_SCANNING: doc["state"] = "scanning"; break;
            case BLE_STATE_SCAN_COMPLETE: doc["state"] = "scan_complete"; break;
            case BLE_STATE_CONNECTING: doc["state"] = "connecting"; break;
            case BLE_STATE_CONNECTED: doc["state"] = "connected"; break;
            case BLE_STATE_DISCONNECTED: doc["state"] = "disconnected"; break;
            case BLE_STATE_RECONNECTING: doc["state"] = "reconnecting"; break;
            default: doc["state"] = "unknown"; break;
        }
    }
    
    doc["wsClients"] = getClientCount();
    doc["uptime"] = millis() / 1000;
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["cpuLoad0"] = g_cpuLoad0;
    doc["cpuLoad1"] = g_cpuLoad1;
    
    String output;
    serializeJson(doc, output);
    return output;
}

// ----------------------------------------------------------------------------
// FreeRTOS Task
// ----------------------------------------------------------------------------

void WebServerManager::webServerTask(void* param) {
    WebServerManager* mgr = static_cast<WebServerManager*>(param);
    
    Serial.printf("[Web] Task started on Core %d\n", xPortGetCoreID());
    
    while (mgr->isRunning) {
        mgr->updateInternal();
        vTaskDelay(pdMS_TO_TICKS(WEB_SERVER_UPDATE_INTERVAL_MS));
    }
    
    Serial.println("[Web] Task ending");
    vTaskDelete(nullptr);
}

// ----------------------------------------------------------------------------
// Update Loop (runs on Core 0)
// ----------------------------------------------------------------------------

void WebServerManager::updateInternal() {
    if (!isRunning || !ws) {
        return;
    }
    
    // Clean up disconnected clients
    ws->cleanupClients();
    
    // Check for pending telemetry to broadcast
    if (hasPendingTelemetry && telemetryMutex != nullptr) {
        if (xSemaphoreTake(telemetryMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            if (hasPendingTelemetry) {
                broadcastTelemetry(pendingTelemetry);
                hasPendingTelemetry = false;
            }
            xSemaphoreGive(telemetryMutex);
        }
    }
}

// ----------------------------------------------------------------------------
// Thread-safe Telemetry Queue
// ----------------------------------------------------------------------------

void WebServerManager::queueTelemetryBroadcast(const VescTelemetry& telemetry) {
    if (!isRunning || telemetryMutex == nullptr) {
        return;
    }
    
    // Try to acquire mutex with short timeout
    if (xSemaphoreTake(telemetryMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        memcpy(&pendingTelemetry, &telemetry, sizeof(VescTelemetry));
        hasPendingTelemetry = true;
        xSemaphoreGive(telemetryMutex);
    }
}

// ----------------------------------------------------------------------------
// Connection Info
// ----------------------------------------------------------------------------

int WebServerManager::getClientCount() {
    if (!ws) return 0;
    return ws->count();
}

bool WebServerManager::hasClients() {
    return getClientCount() > 0;
}
