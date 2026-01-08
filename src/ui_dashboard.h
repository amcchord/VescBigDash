#ifndef UI_DASHBOARD_H
#define UI_DASHBOARD_H

#include <lvgl.h>
#include "vesc_protocol.h"
#include "ui_styles.h"

// ============================================================================
// Dashboard Screen - Main Telemetry Display
// ============================================================================

// Dashboard layout for 800x480 screen:
// +--------------------------------------------------+
// |  [Status Bar: WiFi IP | BLE Status | Time]       | 30px
// +--------------------------------------------------+
// |                                                  |
// |  +------------------+   +------------------+     |
// |  | VOLTAGE          |   | CURRENT          |     | Top displays
// |  |      48.2 V      |   |      32.5 A      |     | 180px
// |  |                  |   |    Max 5m: 65.2A |     |
// |  +------------------+   +------------------+     |
// |                                                  |
// |  +-------------------+  +-------------------+    |
// |  | BATTERY   [====]  |  | THROTTLE  [=====]|    | Status bars
// |  | 78% | 12S @ 4.01V |  | PPM: 45%         |    | 80px
// |  +-------------------+  +-------------------+    |
// |                                                  |
// |  +------+  +------+  +------+  +------+          |
// |  | ERPM |  | FET  |  | MTR  |  | mAh  |          | Bottom metrics
// |  | 45k  |  | 135F |  | 158F |  | 1250 |          | 100px
// |  +------+  +------+  +------+  +------+          |
// |                                                  |
// +--------------------------------------------------+
// |                [Disconnect]          [Settings]  | 50px
// +--------------------------------------------------+

// ----------------------------------------------------------------------------
// Dashboard Screen Structure
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    
    // Status bar elements
    lv_obj_t* status_bar;
    lv_obj_t* wifi_label;
    lv_obj_t* ble_label;
    lv_obj_t* cpu_label;
    lv_obj_t* time_label;
    
    // Main gauge cards
    ui_metric_card_t voltage_card;
    ui_metric_card_t current_card;
    lv_obj_t* current_max_label;  // Shows max current over last 5 minutes
    
    // Battery status section
    lv_obj_t* battery_container;
    lv_obj_t* battery_label;
    lv_obj_t* battery_bar;
    lv_obj_t* battery_detail;
    
    // Throttle status section
    lv_obj_t* throttle_container;
    lv_obj_t* throttle_label;
    lv_obj_t* throttle_bar;
    lv_obj_t* throttle_detail;
    
    // Bottom metric cards
    ui_metric_card_t erpm_card;
    ui_metric_card_t fet_temp_card;
    ui_metric_card_t motor_temp_card;
    ui_metric_card_t mah_card;
    
    // Bottom button bar
    lv_obj_t* button_bar;
    lv_obj_t* disconnect_btn;
    lv_obj_t* settings_btn;
    
    // Fault display
    lv_obj_t* fault_banner;
    lv_obj_t* fault_label;
    
} ui_dashboard_t;

// Global dashboard instance
extern ui_dashboard_t g_dashboard;

// ----------------------------------------------------------------------------
// Dashboard Functions
// ----------------------------------------------------------------------------

// Create and initialize the dashboard screen
void ui_dashboard_create(void);

// Update dashboard with telemetry data
void ui_dashboard_update(const VescTelemetry* telemetry);

// Update status bar information
void ui_dashboard_set_wifi_status(const char* ip, bool isAP);
void ui_dashboard_set_ble_status(const char* deviceName, bool connected);
void ui_dashboard_set_cpu_load(uint8_t core0_load, uint8_t core1_load);

// Show/hide fault banner
void ui_dashboard_show_fault(const char* faultText);
void ui_dashboard_hide_fault(void);

// Get dashboard screen object
lv_obj_t* ui_dashboard_get_screen(void);

// Button callbacks (set by main app)
typedef void (*ui_dashboard_btn_cb_t)(void);
void ui_dashboard_set_disconnect_callback(ui_dashboard_btn_cb_t cb);
void ui_dashboard_set_settings_callback(ui_dashboard_btn_cb_t cb);

#endif // UI_DASHBOARD_H
