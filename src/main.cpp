/**
 * @file main.cpp
 * @brief Hello World Example for ESP32-S3-Touch-LCD-4.3
 * 
 * This example demonstrates:
 * - Initializing the 800x480 LCD display with LVGL
 * - Connecting to WiFi
 * - Displaying "Hello World" and IP address on screen
 * - Running a simple web server
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include "lvgl_v8_port.h"

using namespace esp_panel::drivers;
using namespace esp_panel::board;

// WiFi credentials
const char* WIFI_SSID = "SvensHaus";
const char* WIFI_PASSWORD = "montreal19";

// Web server on port 80
WebServer server(80);

// LVGL labels (global so we can update them)
lv_obj_t *label_hello = NULL;
lv_obj_t *label_ip = NULL;
lv_obj_t *label_status = NULL;

// Function prototypes
void setupDisplay();
void setupWiFi();
void setupWebServer();
void createUI();
void updateIPLabel(const char* ip);
void updateStatusLabel(const char* status);
void handleRoot();

void setup()
{
    Serial.begin(115200);
    Serial.println("ESP32-S3-Touch-LCD-4.3 Hello World Example");
    
    // Initialize display first
    setupDisplay();
    
    // Create the UI
    createUI();
    
    // Connect to WiFi
    setupWiFi();
    
    // Start web server
    setupWebServer();
    
    Serial.println("Setup complete!");
}

void loop()
{
    // Handle web server requests
    server.handleClient();
    
    // Small delay to prevent watchdog issues
    delay(5);
}

void setupDisplay()
{
    Serial.println("Initializing display board...");
    
    // Create and initialize the board
    Board *board = new Board();
    board->init();
    
    // Configure frame buffers for anti-tearing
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
    
    // Begin the board (initializes LCD and touch)
    bool board_ok = board->begin();
    if (!board_ok) {
        Serial.println("ERROR: Board initialization failed!");
        return;
    }
    
    Serial.println("Initializing LVGL...");
    bool lvgl_ok = lvgl_port_init(board->getLCD(), board->getTouch());
    if (!lvgl_ok) {
        Serial.println("ERROR: LVGL initialization failed!");
        return;
    }
    
    Serial.println("Display initialized successfully!");
}

void createUI()
{
    Serial.println("Creating UI...");
    
    // Lock LVGL mutex before accessing LVGL APIs
    lvgl_port_lock(-1);
    
    // Set background color to a nice dark blue
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(0x1a1a2e), 0);
    
    // Create "Hello World" label - large and centered
    label_hello = lv_label_create(lv_scr_act());
    lv_label_set_text(label_hello, "Hello World!");
    lv_obj_set_style_text_font(label_hello, &lv_font_montserrat_30, 0);
    lv_obj_set_style_text_color(label_hello, lv_color_hex(0x00ff88), 0);
    lv_obj_align(label_hello, LV_ALIGN_CENTER, 0, -60);
    
    // Create status label
    label_status = lv_label_create(lv_scr_act());
    lv_label_set_text(label_status, "Connecting to WiFi...");
    lv_obj_set_style_text_font(label_status, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(label_status, lv_color_hex(0xffffff), 0);
    lv_obj_align(label_status, LV_ALIGN_CENTER, 0, 0);
    
    // Create IP address label
    label_ip = lv_label_create(lv_scr_act());
    lv_label_set_text(label_ip, "IP: ---.---.---.---");
    lv_obj_set_style_text_font(label_ip, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(label_ip, lv_color_hex(0x88ccff), 0);
    lv_obj_align(label_ip, LV_ALIGN_CENTER, 0, 40);
    
    // Create web server info label
    lv_obj_t *label_info = lv_label_create(lv_scr_act());
    lv_label_set_text(label_info, "Web server running on port 80");
    lv_obj_set_style_text_font(label_info, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label_info, lv_color_hex(0x888888), 0);
    lv_obj_align(label_info, LV_ALIGN_CENTER, 0, 80);
    
    // Release LVGL mutex
    lvgl_port_unlock();
    
    Serial.println("UI created!");
}

void updateIPLabel(const char* ip)
{
    lvgl_port_lock(-1);
    
    char buf[64];
    snprintf(buf, sizeof(buf), "IP: %s", ip);
    lv_label_set_text(label_ip, buf);
    
    lvgl_port_unlock();
}

void updateStatusLabel(const char* status)
{
    lvgl_port_lock(-1);
    lv_label_set_text(label_status, status);
    lvgl_port_unlock();
}

void setupWiFi()
{
    Serial.println("Connecting to WiFi...");
    Serial.print("SSID: ");
    Serial.println(WIFI_SSID);
    
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    int attempts = 0;
    const int max_attempts = 30;
    
    while (WiFi.status() != WL_CONNECTED && attempts < max_attempts) {
        delay(500);
        Serial.print(".");
        attempts++;
        
        // Update status on display every few attempts
        if (attempts % 4 == 0) {
            char buf[32];
            snprintf(buf, sizeof(buf), "Connecting... (%d)", attempts);
            updateStatusLabel(buf);
        }
    }
    
    Serial.println();
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("WiFi connected!");
        Serial.print("IP address: ");
        Serial.println(WiFi.localIP());
        
        // Update display with IP
        updateStatusLabel("WiFi Connected!");
        updateIPLabel(WiFi.localIP().toString().c_str());
    } else {
        Serial.println("WiFi connection failed!");
        updateStatusLabel("WiFi Failed!");
        updateIPLabel("Not connected");
    }
}

void setupWebServer()
{
    Serial.println("Starting web server...");
    
    // Handle root path
    server.on("/", HTTP_GET, handleRoot);
    
    // Start the server
    server.begin();
    
    Serial.println("Web server started on port 80");
}

void handleRoot()
{
    const char* html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32 Hello World</title>
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }
        body {
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            background: linear-gradient(135deg, #1a1a2e 0%, #16213e 50%, #0f3460 100%);
            min-height: 100vh;
            display: flex;
            justify-content: center;
            align-items: center;
        }
        .container {
            text-align: center;
            padding: 40px;
            background: rgba(255, 255, 255, 0.05);
            border-radius: 20px;
            backdrop-filter: blur(10px);
            box-shadow: 0 8px 32px rgba(0, 0, 0, 0.3);
        }
        h1 {
            font-size: 4rem;
            color: #00ff88;
            text-shadow: 0 0 20px rgba(0, 255, 136, 0.5);
            margin-bottom: 20px;
        }
        p {
            color: #88ccff;
            font-size: 1.2rem;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>Hello World</h1>
        <p>Served from ESP32-S3-Touch-LCD-4.3</p>
    </div>
</body>
</html>
)rawliteral";
    
    server.send(200, "text/html", html);
}
