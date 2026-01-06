#include "ui_screens.h"
#include "ui_styles.h"
#include "ui_dashboard.h"
#include "config.h"
#include <stdio.h>

// ============================================================================
// Global Screen Instances
// ============================================================================

static ui_boot_screen_t g_boot;
static ui_device_select_screen_t g_device_select;
static ui_connecting_screen_t g_connecting;
static ui_reconnecting_screen_t g_reconnecting;
static ui_settings_screen_t g_settings;

static ui_screen_type_t g_current_screen = UI_SCREEN_BOOT;

// Callbacks
static ui_device_select_cb_t g_device_select_cb = NULL;
static ui_scan_btn_cb_t g_scan_btn_cb = NULL;
static ui_cancel_cb_t g_connecting_cancel_cb = NULL;
static ui_cancel_cb_t g_reconnecting_cancel_cb = NULL;
static ui_settings_back_cb_t g_settings_back_cb = NULL;
static ui_settings_clear_vesc_cb_t g_settings_clear_vesc_cb = NULL;

// ============================================================================
// Forward Declarations
// ============================================================================

static void create_boot_screen(void);
static void create_device_select_screen(void);
static void create_connecting_screen(void);
static void create_reconnecting_screen(void);
static void create_settings_screen(void);

// ============================================================================
// Event Handlers
// ============================================================================

static void scan_btn_event_cb(lv_event_t* e) {
    if (g_scan_btn_cb) {
        g_scan_btn_cb();
    }
}

static void device_list_event_cb(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);
    int index = (int)(intptr_t)lv_obj_get_user_data(btn);
    
    if (g_device_select_cb) {
        g_device_select_cb(index);
    }
}

static void connecting_cancel_event_cb(lv_event_t* e) {
    if (g_connecting_cancel_cb) {
        g_connecting_cancel_cb();
    }
}

static void reconnecting_cancel_event_cb(lv_event_t* e) {
    if (g_reconnecting_cancel_cb) {
        g_reconnecting_cancel_cb();
    }
}

static void settings_back_event_cb(lv_event_t* e) {
    if (g_settings_back_cb) {
        g_settings_back_cb();
    }
}

static void settings_clear_vesc_event_cb(lv_event_t* e) {
    if (g_settings_clear_vesc_cb) {
        g_settings_clear_vesc_cb();
    }
}

// ============================================================================
// Screen Initialization
// ============================================================================

void ui_screens_init(void) {
    // Initialize styles first
    ui_styles_init();
    
    // Create all screens
    create_boot_screen();
    create_device_select_screen();
    create_connecting_screen();
    create_reconnecting_screen();
    create_settings_screen();
    
    // Create dashboard (in ui_dashboard.cpp)
    ui_dashboard_create();
}

// ============================================================================
// Boot Screen
// ============================================================================

static void create_boot_screen(void) {
    g_boot.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_boot.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_boot.screen, LV_OBJ_FLAG_SCROLLABLE);
    
    // Logo/Title
    g_boot.logo_label = lv_label_create(g_boot.screen);
    lv_label_set_text(g_boot.logo_label, "VESC Dashboard");
    lv_obj_set_style_text_font(g_boot.logo_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(g_boot.logo_label, UI_COLOR_LV_CYAN, 0);
    lv_obj_align(g_boot.logo_label, LV_ALIGN_CENTER, 0, -80);
    
    // Status label
    g_boot.status_label = lv_label_create(g_boot.screen);
    lv_label_set_text(g_boot.status_label, "Initializing...");
    lv_obj_add_style(g_boot.status_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_boot.status_label, LV_ALIGN_CENTER, 0, 0);
    
    // Progress bar
    g_boot.progress_bar = lv_bar_create(g_boot.screen);
    lv_obj_set_size(g_boot.progress_bar, 400, 12);
    lv_obj_align(g_boot.progress_bar, LV_ALIGN_CENTER, 0, 50);
    lv_obj_add_style(g_boot.progress_bar, &style_bar, LV_PART_MAIN);
    lv_obj_add_style(g_boot.progress_bar, &style_bar_indicator, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_boot.progress_bar, UI_COLOR_LV_CYAN, LV_PART_INDICATOR);
    lv_bar_set_range(g_boot.progress_bar, 0, 100);
    lv_bar_set_value(g_boot.progress_bar, 0, LV_ANIM_OFF);
    
    // Version label
    g_boot.version_label = lv_label_create(g_boot.screen);
    lv_label_set_text(g_boot.version_label, "v2.0 - ESP32-S3 LCD 4.3\"");
    lv_obj_set_style_text_color(g_boot.version_label, UI_COLOR_LV_TEXT_DIM, 0);
    lv_obj_set_style_text_font(g_boot.version_label, &lv_font_montserrat_14, 0);
    lv_obj_align(g_boot.version_label, LV_ALIGN_BOTTOM_MID, 0, -20);
}

void ui_boot_set_status(const char* status) {
    lv_label_set_text(g_boot.status_label, status);
}

void ui_boot_set_progress(int percent) {
    lv_bar_set_value(g_boot.progress_bar, percent, LV_ANIM_ON);
}

// ============================================================================
// Device Select Screen
// ============================================================================

static void create_device_select_screen(void) {
    g_device_select.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_device_select.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_device_select.screen, LV_OBJ_FLAG_SCROLLABLE);
    g_device_select.is_scanning = false;
    
    // Title
    g_device_select.title_label = lv_label_create(g_device_select.screen);
    lv_label_set_text(g_device_select.title_label, "Select VESC Device");
    lv_obj_set_style_text_font(g_device_select.title_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_device_select.title_label, UI_COLOR_LV_TEXT_PRIMARY, 0);
    lv_obj_align(g_device_select.title_label, LV_ALIGN_TOP_MID, 0, 30);
    
    // Subtitle
    g_device_select.subtitle_label = lv_label_create(g_device_select.screen);
    lv_label_set_text(g_device_select.subtitle_label, "Tap a device to connect");
    lv_obj_add_style(g_device_select.subtitle_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_device_select.subtitle_label, LV_ALIGN_TOP_MID, 0, 70);
    
    // Device list container
    g_device_select.device_list = lv_obj_create(g_device_select.screen);
    lv_obj_set_size(g_device_select.device_list, 600, 280);
    lv_obj_align(g_device_select.device_list, LV_ALIGN_CENTER, 0, 10);
    lv_obj_add_style(g_device_select.device_list, &style_list, LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(g_device_select.device_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_device_select.device_list, LV_FLEX_ALIGN_START, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(g_device_select.device_list, 8, 0);
    
    // No devices label (initially shown)
    g_device_select.no_devices_label = lv_label_create(g_device_select.device_list);
    lv_label_set_text(g_device_select.no_devices_label, "No devices found.\nTap 'Scan' to search for VESC devices.");
    lv_obj_set_style_text_align(g_device_select.no_devices_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(g_device_select.no_devices_label, UI_COLOR_LV_TEXT_SECONDARY, 0);
    
    // Scanning spinner (initially hidden)
    g_device_select.scanning_spinner = lv_spinner_create(g_device_select.device_list, 1000, 60);
    lv_obj_set_size(g_device_select.scanning_spinner, 50, 50);
    lv_obj_add_flag(g_device_select.scanning_spinner, LV_OBJ_FLAG_HIDDEN);
    
    // Scan button
    g_device_select.scan_btn = lv_btn_create(g_device_select.screen);
    lv_obj_set_size(g_device_select.scan_btn, 200, 50);
    lv_obj_align(g_device_select.scan_btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_add_style(g_device_select.scan_btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_device_select.scan_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_device_select.scan_btn, scan_btn_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* scan_label = lv_label_create(g_device_select.scan_btn);
    lv_label_set_text(scan_label, "Scan");
    lv_obj_center(scan_label);
}

void ui_device_select_set_scanning(bool scanning) {
    g_device_select.is_scanning = scanning;
    
    if (scanning) {
        lv_obj_clear_flag(g_device_select.scanning_spinner, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_device_select.no_devices_label, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_device_select.subtitle_label, "Scanning for VESC devices...");
        
        // Disable scan button
        lv_obj_add_state(g_device_select.scan_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(g_device_select.scan_btn, LV_OPA_50, 0);
    } else {
        lv_obj_add_flag(g_device_select.scanning_spinner, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_device_select.subtitle_label, "Tap a device to connect");
        
        // Enable scan button
        lv_obj_clear_state(g_device_select.scan_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(g_device_select.scan_btn, LV_OPA_COVER, 0);
    }
}

void ui_device_select_update_devices(const std::vector<BLEDeviceInfo>& devices) {
    // Clear existing device buttons (but not spinner or no_devices label)
    uint32_t childCount = lv_obj_get_child_cnt(g_device_select.device_list);
    for (int i = childCount - 1; i >= 0; i--) {
        lv_obj_t* child = lv_obj_get_child(g_device_select.device_list, i);
        if (child != g_device_select.no_devices_label && 
            child != g_device_select.scanning_spinner) {
            lv_obj_del(child);
        }
    }
    
    if (devices.empty()) {
        lv_obj_clear_flag(g_device_select.no_devices_label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    
    lv_obj_add_flag(g_device_select.no_devices_label, LV_OBJ_FLAG_HIDDEN);
    
    // Create button for each device
    for (size_t i = 0; i < devices.size(); i++) {
        const BLEDeviceInfo& device = devices[i];
        
        lv_obj_t* btn = lv_btn_create(g_device_select.device_list);
        lv_obj_set_size(btn, 560, 60);
        lv_obj_add_style(btn, &style_list_btn, LV_STATE_DEFAULT);
        lv_obj_add_style(btn, &style_list_btn_pressed, LV_STATE_PRESSED);
        lv_obj_set_user_data(btn, (void*)(intptr_t)i);
        lv_obj_add_event_cb(btn, device_list_event_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
        
        // Device name
        lv_obj_t* name_label = lv_label_create(btn);
        lv_label_set_text(name_label, device.name.c_str());
        lv_obj_set_style_text_font(name_label, &lv_font_montserrat_18, 0);
        lv_obj_align(name_label, LV_ALIGN_LEFT_MID, 10, -10);
        
        // Device address and RSSI
        char detail[64];
        snprintf(detail, sizeof(detail), "%s | RSSI: %d dBm", 
                 device.address.c_str(), device.rssi);
        
        lv_obj_t* detail_label = lv_label_create(btn);
        lv_label_set_text(detail_label, detail);
        lv_obj_set_style_text_font(detail_label, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(detail_label, UI_COLOR_LV_TEXT_SECONDARY, 0);
        lv_obj_align(detail_label, LV_ALIGN_LEFT_MID, 10, 10);
        
        // RSSI indicator
        lv_obj_t* rssi_bar = lv_bar_create(btn);
        lv_obj_set_size(rssi_bar, 60, 8);
        lv_obj_align(rssi_bar, LV_ALIGN_RIGHT_MID, -10, 0);
        lv_obj_add_style(rssi_bar, &style_bar, LV_PART_MAIN);
        lv_bar_set_range(rssi_bar, -100, -30);
        lv_bar_set_value(rssi_bar, device.rssi, LV_ANIM_OFF);
        
        // Color based on signal strength
        if (device.rssi > -60) {
            lv_obj_set_style_bg_color(rssi_bar, UI_COLOR_LV_GREEN, LV_PART_INDICATOR);
        } else if (device.rssi > -80) {
            lv_obj_set_style_bg_color(rssi_bar, UI_COLOR_LV_YELLOW, LV_PART_INDICATOR);
        } else {
            lv_obj_set_style_bg_color(rssi_bar, UI_COLOR_LV_RED, LV_PART_INDICATOR);
        }
    }
}

void ui_device_select_clear_devices(void) {
    std::vector<BLEDeviceInfo> empty;
    ui_device_select_update_devices(empty);
}

void ui_device_select_set_callbacks(ui_device_select_cb_t selectCb, ui_scan_btn_cb_t scanCb) {
    g_device_select_cb = selectCb;
    g_scan_btn_cb = scanCb;
}

// ============================================================================
// Connecting Screen
// ============================================================================

static void create_connecting_screen(void) {
    g_connecting.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_connecting.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_connecting.screen, LV_OBJ_FLAG_SCROLLABLE);
    
    // Title
    g_connecting.title_label = lv_label_create(g_connecting.screen);
    lv_label_set_text(g_connecting.title_label, "Connecting...");
    lv_obj_set_style_text_font(g_connecting.title_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_connecting.title_label, UI_COLOR_LV_TEXT_PRIMARY, 0);
    lv_obj_align(g_connecting.title_label, LV_ALIGN_CENTER, 0, -80);
    
    // Spinner
    g_connecting.spinner = lv_spinner_create(g_connecting.screen, 1000, 60);
    lv_obj_set_size(g_connecting.spinner, 80, 80);
    lv_obj_align(g_connecting.spinner, LV_ALIGN_CENTER, 0, 0);
    
    // Device name
    g_connecting.device_label = lv_label_create(g_connecting.screen);
    lv_label_set_text(g_connecting.device_label, "VESC Device");
    lv_obj_set_style_text_font(g_connecting.device_label, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(g_connecting.device_label, UI_COLOR_LV_CYAN, 0);
    lv_obj_align(g_connecting.device_label, LV_ALIGN_CENTER, 0, 70);
    
    // Status
    g_connecting.status_label = lv_label_create(g_connecting.screen);
    lv_label_set_text(g_connecting.status_label, "Establishing connection...");
    lv_obj_add_style(g_connecting.status_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_connecting.status_label, LV_ALIGN_CENTER, 0, 100);
    
    // Cancel button
    g_connecting.cancel_btn = lv_btn_create(g_connecting.screen);
    lv_obj_set_size(g_connecting.cancel_btn, 150, 45);
    lv_obj_align(g_connecting.cancel_btn, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_add_style(g_connecting.cancel_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_connecting.cancel_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_connecting.cancel_btn, connecting_cancel_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* cancel_label = lv_label_create(g_connecting.cancel_btn);
    lv_label_set_text(cancel_label, "Cancel");
    lv_obj_center(cancel_label);
}

void ui_connecting_set_device(const char* name, const char* address) {
    char buf[80];
    snprintf(buf, sizeof(buf), "%s\n%s", name, address);
    lv_label_set_text(g_connecting.device_label, buf);
    lv_obj_set_style_text_align(g_connecting.device_label, LV_TEXT_ALIGN_CENTER, 0);
}

void ui_connecting_set_status(const char* status) {
    lv_label_set_text(g_connecting.status_label, status);
}

void ui_connecting_set_cancel_callback(ui_cancel_cb_t cb) {
    g_connecting_cancel_cb = cb;
}

// ============================================================================
// Reconnecting Screen
// ============================================================================

static void create_reconnecting_screen(void) {
    g_reconnecting.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_reconnecting.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_reconnecting.screen, LV_OBJ_FLAG_SCROLLABLE);
    
    // Title
    g_reconnecting.title_label = lv_label_create(g_reconnecting.screen);
    lv_label_set_text(g_reconnecting.title_label, "Connection Lost");
    lv_obj_set_style_text_font(g_reconnecting.title_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_reconnecting.title_label, UI_COLOR_LV_YELLOW, 0);
    lv_obj_align(g_reconnecting.title_label, LV_ALIGN_CENTER, 0, -80);
    
    // Spinner
    g_reconnecting.spinner = lv_spinner_create(g_reconnecting.screen, 1000, 60);
    lv_obj_set_size(g_reconnecting.spinner, 80, 80);
    lv_obj_align(g_reconnecting.spinner, LV_ALIGN_CENTER, 0, 0);
    
    // Attempt counter
    g_reconnecting.attempt_label = lv_label_create(g_reconnecting.screen);
    lv_label_set_text(g_reconnecting.attempt_label, "Reconnecting... Attempt 1/3");
    lv_obj_add_style(g_reconnecting.attempt_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_reconnecting.attempt_label, LV_ALIGN_CENTER, 0, 80);
    
    // Cancel button
    g_reconnecting.cancel_btn = lv_btn_create(g_reconnecting.screen);
    lv_obj_set_size(g_reconnecting.cancel_btn, 180, 45);
    lv_obj_align(g_reconnecting.cancel_btn, LV_ALIGN_BOTTOM_MID, 0, -40);
    lv_obj_add_style(g_reconnecting.cancel_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_reconnecting.cancel_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_reconnecting.cancel_btn, reconnecting_cancel_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* cancel_label = lv_label_create(g_reconnecting.cancel_btn);
    lv_label_set_text(cancel_label, "Stop & Scan");
    lv_obj_center(cancel_label);
}

void ui_reconnecting_set_attempt(int current, int max) {
    char buf[48];
    snprintf(buf, sizeof(buf), "Reconnecting... Attempt %d/%d", current, max);
    lv_label_set_text(g_reconnecting.attempt_label, buf);
}

void ui_reconnecting_set_cancel_callback(ui_cancel_cb_t cb) {
    g_reconnecting_cancel_cb = cb;
}

// ============================================================================
// Settings Screen
// ============================================================================

static void create_settings_screen(void) {
    g_settings.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_settings.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_settings.screen, LV_OBJ_FLAG_SCROLLABLE);
    
    // Title
    g_settings.title_label = lv_label_create(g_settings.screen);
    lv_label_set_text(g_settings.title_label, "Settings");
    lv_obj_set_style_text_font(g_settings.title_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_settings.title_label, UI_COLOR_LV_TEXT_PRIMARY, 0);
    lv_obj_align(g_settings.title_label, LV_ALIGN_TOP_MID, 0, 20);
    
    // WiFi Section
    g_settings.wifi_section = lv_obj_create(g_settings.screen);
    lv_obj_set_size(g_settings.wifi_section, 700, 100);
    lv_obj_align(g_settings.wifi_section, LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_add_style(g_settings.wifi_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_settings.wifi_section, LV_OBJ_FLAG_SCROLLABLE);
    
    lv_obj_t* wifi_title = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(wifi_title, "WiFi Status");
    lv_obj_add_style(wifi_title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(wifi_title, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_settings.wifi_ssid_label = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(g_settings.wifi_ssid_label, "Network: --");
    lv_obj_add_style(g_settings.wifi_ssid_label, &style_label_value_small, LV_STATE_DEFAULT);
    lv_obj_align(g_settings.wifi_ssid_label, LV_ALIGN_LEFT_MID, 0, 5);
    
    g_settings.wifi_ip_label = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(g_settings.wifi_ip_label, "IP: --");
    lv_obj_add_style(g_settings.wifi_ip_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_settings.wifi_ip_label, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    
    // VESC Section
    g_settings.vesc_section = lv_obj_create(g_settings.screen);
    lv_obj_set_size(g_settings.vesc_section, 700, 120);
    lv_obj_align(g_settings.vesc_section, LV_ALIGN_TOP_MID, 0, 200);
    lv_obj_add_style(g_settings.vesc_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_settings.vesc_section, LV_OBJ_FLAG_SCROLLABLE);
    
    lv_obj_t* vesc_title = lv_label_create(g_settings.vesc_section);
    lv_label_set_text(vesc_title, "VESC Connection");
    lv_obj_add_style(vesc_title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(vesc_title, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_settings.clear_vesc_btn = lv_btn_create(g_settings.vesc_section);
    lv_obj_set_size(g_settings.clear_vesc_btn, 250, 45);
    lv_obj_align(g_settings.clear_vesc_btn, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_style(g_settings.clear_vesc_btn, &style_btn_danger, LV_STATE_DEFAULT);
    lv_obj_add_style(g_settings.clear_vesc_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_settings.clear_vesc_btn, settings_clear_vesc_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* clear_label = lv_label_create(g_settings.clear_vesc_btn);
    lv_label_set_text(clear_label, "Clear Saved VESC");
    lv_obj_center(clear_label);
    
    // Back button
    g_settings.back_btn = lv_btn_create(g_settings.screen);
    lv_obj_set_size(g_settings.back_btn, 150, 50);
    lv_obj_align(g_settings.back_btn, LV_ALIGN_BOTTOM_MID, 0, -30);
    lv_obj_add_style(g_settings.back_btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_settings.back_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_settings.back_btn, settings_back_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* back_label = lv_label_create(g_settings.back_btn);
    lv_label_set_text(back_label, "Back");
    lv_obj_center(back_label);
}

void ui_settings_update_wifi(const char* ssid, const char* ip, bool isAP) {
    char buf[64];
    
    if (isAP) {
        snprintf(buf, sizeof(buf), "Network: %s (AP Mode)", ssid);
    } else {
        snprintf(buf, sizeof(buf), "Network: %s", ssid);
    }
    lv_label_set_text(g_settings.wifi_ssid_label, buf);
    
    snprintf(buf, sizeof(buf), "IP: %s", ip);
    lv_label_set_text(g_settings.wifi_ip_label, buf);
}

void ui_settings_set_callbacks(ui_settings_back_cb_t backCb, ui_settings_clear_vesc_cb_t clearCb) {
    g_settings_back_cb = backCb;
    g_settings_clear_vesc_cb = clearCb;
}

// ============================================================================
// Screen Navigation
// ============================================================================

void ui_screens_show(ui_screen_type_t screen) {
    lv_obj_t* target = NULL;
    
    switch (screen) {
        case UI_SCREEN_BOOT:
            target = g_boot.screen;
            break;
        case UI_SCREEN_DEVICE_SELECT:
            target = g_device_select.screen;
            break;
        case UI_SCREEN_CONNECTING:
            target = g_connecting.screen;
            break;
        case UI_SCREEN_DASHBOARD:
            target = ui_dashboard_get_screen();
            break;
        case UI_SCREEN_RECONNECTING:
            target = g_reconnecting.screen;
            break;
        case UI_SCREEN_SETTINGS:
            target = g_settings.screen;
            break;
    }
    
    if (target) {
        lv_scr_load_anim(target, LV_SCR_LOAD_ANIM_FADE_ON, 200, 0, false);
        g_current_screen = screen;
    }
}

ui_screen_type_t ui_screens_get_current(void) {
    return g_current_screen;
}
