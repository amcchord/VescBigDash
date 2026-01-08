#include "ui_screens.h"
#include "ui_styles.h"
#include "ui_dashboard.h"
#include "storage.h"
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
static ui_wifi_screen_t g_wifi;

static ui_screen_type_t g_current_screen = UI_SCREEN_BOOT;
static ui_screen_type_t g_wifi_return_screen = UI_SCREEN_SETTINGS;  // Screen to return to from WiFi

// Callbacks
static ui_device_select_cb_t g_device_select_cb = NULL;
static ui_scan_btn_cb_t g_scan_btn_cb = NULL;
static ui_cancel_cb_t g_connecting_cancel_cb = NULL;
static ui_cancel_cb_t g_reconnecting_cancel_cb = NULL;
static ui_settings_back_cb_t g_settings_back_cb = NULL;
static ui_settings_clear_vesc_cb_t g_settings_clear_vesc_cb = NULL;
static ui_settings_wifi_cb_t g_settings_wifi_cb = NULL;

// WiFi screen callbacks
static ui_wifi_back_cb_t g_wifi_back_cb = NULL;
static ui_wifi_scan_cb_t g_wifi_scan_cb = NULL;
static ui_wifi_add_network_cb_t g_wifi_add_network_cb = NULL;
static ui_wifi_remove_network_cb_t g_wifi_remove_network_cb = NULL;
static ui_wifi_select_network_cb_t g_wifi_select_network_cb = NULL;

// ============================================================================
// Forward Declarations
// ============================================================================

static void create_boot_screen(void);
static void create_device_select_screen(void);
static void create_connecting_screen(void);
static void create_reconnecting_screen(void);
static void create_settings_screen(void);
static void create_wifi_screen(void);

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

static void settings_wifi_event_cb(lv_event_t* e) {
    if (g_settings_wifi_cb) {
        g_settings_wifi_cb();
    }
}

// ============================================================================
// WiFi Screen Event Handlers
// ============================================================================

static void wifi_back_event_cb(lv_event_t* e) {
    if (g_wifi_back_cb) {
        g_wifi_back_cb();
    }
}

static void wifi_scan_event_cb(lv_event_t* e) {
    if (g_wifi_scan_cb) {
        g_wifi_scan_cb();
    }
}

static void wifi_add_network_event_cb(lv_event_t* e) {
    ui_wifi_show_add_modal(NULL);
}

static void wifi_modal_cancel_event_cb(lv_event_t* e) {
    ui_wifi_hide_modal();
}

static void wifi_modal_save_event_cb(lv_event_t* e) {
    const char* ssid = lv_textarea_get_text(g_wifi.ssid_textarea);
    const char* password = lv_textarea_get_text(g_wifi.password_textarea);
    
    if (ssid && strlen(ssid) > 0) {
        if (g_wifi_add_network_cb) {
            g_wifi_add_network_cb(ssid, password);
        }
        ui_wifi_hide_modal();
    }
}

static void wifi_textarea_event_cb(lv_event_t* e) {
    lv_obj_t* ta = lv_event_get_target(e);
    g_wifi.active_textarea = ta;
    lv_keyboard_set_textarea(g_wifi.keyboard, ta);
}

static void wifi_keyboard_event_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_READY) {
        // Enter pressed - move to next field or save
        if (g_wifi.active_textarea == g_wifi.ssid_textarea) {
            lv_obj_add_state(g_wifi.password_textarea, LV_STATE_FOCUSED);
            g_wifi.active_textarea = g_wifi.password_textarea;
            lv_keyboard_set_textarea(g_wifi.keyboard, g_wifi.password_textarea);
        } else {
            // On password field - trigger save
            wifi_modal_save_event_cb(e);
        }
    } else if (code == LV_EVENT_CANCEL) {
        ui_wifi_hide_modal();
    }
}

static void wifi_saved_delete_event_cb(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);
    const char* ssid = (const char*)lv_obj_get_user_data(btn);
    
    if (ssid && g_wifi_remove_network_cb) {
        g_wifi_remove_network_cb(ssid);
    }
}

static void wifi_available_add_event_cb(lv_event_t* e) {
    lv_obj_t* btn = lv_event_get_target(e);
    const char* ssid = (const char*)lv_obj_get_user_data(btn);
    
    if (ssid) {
        ui_wifi_show_add_modal(ssid);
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
    create_wifi_screen();
    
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
    lv_obj_set_size(g_settings.wifi_section, 700, 120);
    lv_obj_align(g_settings.wifi_section, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_add_style(g_settings.wifi_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_settings.wifi_section, LV_OBJ_FLAG_SCROLLABLE);
    
    lv_obj_t* wifi_title = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(wifi_title, "WiFi");
    lv_obj_add_style(wifi_title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(wifi_title, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_settings.wifi_ssid_label = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(g_settings.wifi_ssid_label, "Network: --");
    lv_obj_add_style(g_settings.wifi_ssid_label, &style_label_value_small, LV_STATE_DEFAULT);
    lv_obj_align(g_settings.wifi_ssid_label, LV_ALIGN_LEFT_MID, 0, 0);
    
    g_settings.wifi_ip_label = lv_label_create(g_settings.wifi_section);
    lv_label_set_text(g_settings.wifi_ip_label, "IP: --");
    lv_obj_add_style(g_settings.wifi_ip_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_settings.wifi_ip_label, LV_ALIGN_LEFT_MID, 0, 20);
    
    // WiFi Settings button
    g_settings.wifi_settings_btn = lv_btn_create(g_settings.wifi_section);
    lv_obj_set_size(g_settings.wifi_settings_btn, 140, 40);
    lv_obj_align(g_settings.wifi_settings_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_add_style(g_settings.wifi_settings_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_settings.wifi_settings_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_settings.wifi_settings_btn, settings_wifi_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* wifi_settings_label = lv_label_create(g_settings.wifi_settings_btn);
    lv_label_set_text(wifi_settings_label, "Configure");
    lv_obj_center(wifi_settings_label);
    
    // VESC Section
    g_settings.vesc_section = lv_obj_create(g_settings.screen);
    lv_obj_set_size(g_settings.vesc_section, 700, 120);
    lv_obj_align(g_settings.vesc_section, LV_ALIGN_TOP_MID, 0, 210);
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

void ui_settings_set_wifi_callback(ui_settings_wifi_cb_t wifiCb) {
    g_settings_wifi_cb = wifiCb;
}

// ============================================================================
// WiFi Manager Screen
// ============================================================================

static void create_wifi_screen(void) {
    g_wifi.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_wifi.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_wifi.screen, LV_OBJ_FLAG_SCROLLABLE);
    g_wifi.is_scanning = false;
    g_wifi.modal_visible = false;
    g_wifi.active_textarea = NULL;
    
    // Title
    g_wifi.title_label = lv_label_create(g_wifi.screen);
    lv_label_set_text(g_wifi.title_label, "WiFi Settings");
    lv_obj_set_style_text_font(g_wifi.title_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(g_wifi.title_label, UI_COLOR_LV_TEXT_PRIMARY, 0);
    lv_obj_align(g_wifi.title_label, LV_ALIGN_TOP_MID, 0, 15);
    
    // Back button (top left)
    g_wifi.back_btn = lv_btn_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.back_btn, 80, 40);
    lv_obj_align(g_wifi.back_btn, LV_ALIGN_TOP_LEFT, 15, 12);
    lv_obj_add_style(g_wifi.back_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_wifi.back_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_wifi.back_btn, wifi_back_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* back_label = lv_label_create(g_wifi.back_btn);
    lv_label_set_text(back_label, "< Back");
    lv_obj_center(back_label);
    
    // Status section
    g_wifi.status_section = lv_obj_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.status_section, 760, 60);
    lv_obj_align(g_wifi.status_section, LV_ALIGN_TOP_MID, 0, 60);
    lv_obj_add_style(g_wifi.status_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_wifi.status_section, LV_OBJ_FLAG_SCROLLABLE);
    
    g_wifi.status_label = lv_label_create(g_wifi.status_section);
    lv_label_set_text(g_wifi.status_label, "Status: Disconnected");
    lv_obj_set_style_text_font(g_wifi.status_label, &lv_font_montserrat_18, 0);
    lv_obj_align(g_wifi.status_label, LV_ALIGN_LEFT_MID, 10, -8);
    
    g_wifi.ip_label = lv_label_create(g_wifi.status_section);
    lv_label_set_text(g_wifi.ip_label, "IP: --");
    lv_obj_add_style(g_wifi.ip_label, &style_label_status, LV_STATE_DEFAULT);
    lv_obj_align(g_wifi.ip_label, LV_ALIGN_LEFT_MID, 10, 12);
    
    // Scan button
    g_wifi.scan_btn = lv_btn_create(g_wifi.status_section);
    lv_obj_set_size(g_wifi.scan_btn, 100, 40);
    lv_obj_align(g_wifi.scan_btn, LV_ALIGN_RIGHT_MID, -10, 0);
    lv_obj_add_style(g_wifi.scan_btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_wifi.scan_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_wifi.scan_btn, wifi_scan_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* scan_label = lv_label_create(g_wifi.scan_btn);
    lv_label_set_text(scan_label, "Scan");
    lv_obj_center(scan_label);
    
    // Scan spinner (hidden by default)
    g_wifi.scan_spinner = lv_spinner_create(g_wifi.status_section, 1000, 60);
    lv_obj_set_size(g_wifi.scan_spinner, 30, 30);
    lv_obj_align(g_wifi.scan_spinner, LV_ALIGN_RIGHT_MID, -55, 0);
    lv_obj_add_flag(g_wifi.scan_spinner, LV_OBJ_FLAG_HIDDEN);
    
    // Saved networks section
    g_wifi.saved_section = lv_obj_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.saved_section, 370, 280);
    lv_obj_align(g_wifi.saved_section, LV_ALIGN_TOP_LEFT, 15, 130);
    lv_obj_add_style(g_wifi.saved_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_wifi.saved_section, LV_OBJ_FLAG_SCROLLABLE);
    
    g_wifi.saved_title = lv_label_create(g_wifi.saved_section);
    lv_label_set_text(g_wifi.saved_title, "Saved Networks");
    lv_obj_add_style(g_wifi.saved_title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(g_wifi.saved_title, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_wifi.saved_list = lv_obj_create(g_wifi.saved_section);
    lv_obj_set_size(g_wifi.saved_list, 340, 210);
    lv_obj_align(g_wifi.saved_list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_opa(g_wifi.saved_list, LV_OPA_0, 0);
    lv_obj_set_style_border_width(g_wifi.saved_list, 0, 0);
    lv_obj_set_style_pad_all(g_wifi.saved_list, 0, 0);
    lv_obj_set_flex_flow(g_wifi.saved_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_wifi.saved_list, 5, 0);
    
    g_wifi.no_saved_label = lv_label_create(g_wifi.saved_list);
    lv_label_set_text(g_wifi.no_saved_label, "No saved networks");
    lv_obj_set_style_text_color(g_wifi.no_saved_label, UI_COLOR_LV_TEXT_SECONDARY, 0);
    
    // Available networks section
    g_wifi.available_section = lv_obj_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.available_section, 370, 280);
    lv_obj_align(g_wifi.available_section, LV_ALIGN_TOP_RIGHT, -15, 130);
    lv_obj_add_style(g_wifi.available_section, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_wifi.available_section, LV_OBJ_FLAG_SCROLLABLE);
    
    g_wifi.available_title = lv_label_create(g_wifi.available_section);
    lv_label_set_text(g_wifi.available_title, "Available Networks");
    lv_obj_add_style(g_wifi.available_title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(g_wifi.available_title, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_wifi.available_list = lv_obj_create(g_wifi.available_section);
    lv_obj_set_size(g_wifi.available_list, 340, 210);
    lv_obj_align(g_wifi.available_list, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_opa(g_wifi.available_list, LV_OPA_0, 0);
    lv_obj_set_style_border_width(g_wifi.available_list, 0, 0);
    lv_obj_set_style_pad_all(g_wifi.available_list, 0, 0);
    lv_obj_set_flex_flow(g_wifi.available_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_wifi.available_list, 5, 0);
    
    g_wifi.no_available_label = lv_label_create(g_wifi.available_list);
    lv_label_set_text(g_wifi.no_available_label, "Tap 'Scan' to find networks");
    lv_obj_set_style_text_color(g_wifi.no_available_label, UI_COLOR_LV_TEXT_SECONDARY, 0);
    
    // Add network manually button
    g_wifi.add_network_btn = lv_btn_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.add_network_btn, 200, 45);
    lv_obj_align(g_wifi.add_network_btn, LV_ALIGN_BOTTOM_MID, 0, -15);
    lv_obj_add_style(g_wifi.add_network_btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_wifi.add_network_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_wifi.add_network_btn, wifi_add_network_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* add_label = lv_label_create(g_wifi.add_network_btn);
    lv_label_set_text(add_label, "+ Add Network");
    lv_obj_center(add_label);
    
    // ========================================================================
    // Modal overlay and container (initially hidden)
    // ========================================================================
    
    g_wifi.modal_overlay = lv_obj_create(g_wifi.screen);
    lv_obj_set_size(g_wifi.modal_overlay, 800, 480);
    lv_obj_align(g_wifi.modal_overlay, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(g_wifi.modal_overlay, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(g_wifi.modal_overlay, LV_OPA_70, 0);
    lv_obj_set_style_border_width(g_wifi.modal_overlay, 0, 0);
    lv_obj_clear_flag(g_wifi.modal_overlay, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(g_wifi.modal_overlay, LV_OBJ_FLAG_HIDDEN);
    
    g_wifi.modal_container = lv_obj_create(g_wifi.modal_overlay);
    lv_obj_set_size(g_wifi.modal_container, 700, 420);
    lv_obj_align(g_wifi.modal_container, LV_ALIGN_CENTER, 0, 0);
    // Light background for modal
    lv_obj_set_style_bg_color(g_wifi.modal_container, lv_color_hex(0xF5F5F5), 0);
    lv_obj_set_style_bg_opa(g_wifi.modal_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(g_wifi.modal_container, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_border_width(g_wifi.modal_container, 2, 0);
    lv_obj_set_style_radius(g_wifi.modal_container, 12, 0);
    lv_obj_clear_flag(g_wifi.modal_container, LV_OBJ_FLAG_SCROLLABLE);
    
    // Modal title (dark text on light background)
    g_wifi.modal_title = lv_label_create(g_wifi.modal_container);
    lv_label_set_text(g_wifi.modal_title, "Add WiFi Network");
    lv_obj_set_style_text_font(g_wifi.modal_title, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(g_wifi.modal_title, lv_color_hex(0x222222), 0);
    lv_obj_align(g_wifi.modal_title, LV_ALIGN_TOP_MID, 0, 5);
    
    // SSID input
    g_wifi.ssid_label = lv_label_create(g_wifi.modal_container);
    lv_label_set_text(g_wifi.ssid_label, "Network Name (SSID):");
    lv_obj_set_style_text_color(g_wifi.ssid_label, lv_color_hex(0x333333), 0);
    lv_obj_align(g_wifi.ssid_label, LV_ALIGN_TOP_LEFT, 15, 40);
    
    g_wifi.ssid_textarea = lv_textarea_create(g_wifi.modal_container);
    lv_obj_set_size(g_wifi.ssid_textarea, 320, 40);
    lv_obj_align(g_wifi.ssid_textarea, LV_ALIGN_TOP_LEFT, 15, 65);
    lv_textarea_set_one_line(g_wifi.ssid_textarea, true);
    lv_textarea_set_placeholder_text(g_wifi.ssid_textarea, "Enter SSID");
    // Style textarea for light theme
    lv_obj_set_style_bg_color(g_wifi.ssid_textarea, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_color(g_wifi.ssid_textarea, lv_color_hex(0x222222), 0);
    lv_obj_set_style_border_color(g_wifi.ssid_textarea, lv_color_hex(0xAAAAAA), 0);
    lv_obj_add_event_cb(g_wifi.ssid_textarea, wifi_textarea_event_cb, LV_EVENT_FOCUSED, NULL);
    
    // Password input
    g_wifi.password_label = lv_label_create(g_wifi.modal_container);
    lv_label_set_text(g_wifi.password_label, "Password:");
    lv_obj_set_style_text_color(g_wifi.password_label, lv_color_hex(0x333333), 0);
    lv_obj_align(g_wifi.password_label, LV_ALIGN_TOP_LEFT, 350, 40);
    
    g_wifi.password_textarea = lv_textarea_create(g_wifi.modal_container);
    lv_obj_set_size(g_wifi.password_textarea, 320, 40);
    lv_obj_align(g_wifi.password_textarea, LV_ALIGN_TOP_LEFT, 350, 65);
    lv_textarea_set_one_line(g_wifi.password_textarea, true);
    lv_textarea_set_placeholder_text(g_wifi.password_textarea, "Enter password");
    lv_textarea_set_password_mode(g_wifi.password_textarea, true);
    // Style textarea for light theme
    lv_obj_set_style_bg_color(g_wifi.password_textarea, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_color(g_wifi.password_textarea, lv_color_hex(0x222222), 0);
    lv_obj_set_style_border_color(g_wifi.password_textarea, lv_color_hex(0xAAAAAA), 0);
    lv_obj_add_event_cb(g_wifi.password_textarea, wifi_textarea_event_cb, LV_EVENT_FOCUSED, NULL);
    
    // Keyboard (light theme)
    g_wifi.keyboard = lv_keyboard_create(g_wifi.modal_container);
    lv_obj_set_size(g_wifi.keyboard, 670, 200);
    lv_obj_align(g_wifi.keyboard, LV_ALIGN_BOTTOM_MID, 0, -50);
    lv_keyboard_set_textarea(g_wifi.keyboard, g_wifi.ssid_textarea);
    // Style keyboard for light theme
    lv_obj_set_style_bg_color(g_wifi.keyboard, lv_color_hex(0xE0E0E0), 0);
    lv_obj_set_style_bg_color(g_wifi.keyboard, lv_color_hex(0xFFFFFF), LV_PART_ITEMS);
    lv_obj_set_style_text_color(g_wifi.keyboard, lv_color_hex(0x222222), LV_PART_ITEMS);
    lv_obj_add_event_cb(g_wifi.keyboard, wifi_keyboard_event_cb, LV_EVENT_ALL, NULL);
    
    // Cancel button
    g_wifi.modal_cancel_btn = lv_btn_create(g_wifi.modal_container);
    lv_obj_set_size(g_wifi.modal_cancel_btn, 120, 40);
    lv_obj_align(g_wifi.modal_cancel_btn, LV_ALIGN_BOTTOM_LEFT, 15, -5);
    lv_obj_add_style(g_wifi.modal_cancel_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_wifi.modal_cancel_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_wifi.modal_cancel_btn, wifi_modal_cancel_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* cancel_lbl = lv_label_create(g_wifi.modal_cancel_btn);
    lv_label_set_text(cancel_lbl, "Cancel");
    lv_obj_center(cancel_lbl);
    
    // Save button
    g_wifi.modal_save_btn = lv_btn_create(g_wifi.modal_container);
    lv_obj_set_size(g_wifi.modal_save_btn, 120, 40);
    lv_obj_align(g_wifi.modal_save_btn, LV_ALIGN_BOTTOM_RIGHT, -15, -5);
    lv_obj_add_style(g_wifi.modal_save_btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_wifi.modal_save_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_wifi.modal_save_btn, wifi_modal_save_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* save_lbl = lv_label_create(g_wifi.modal_save_btn);
    lv_label_set_text(save_lbl, "Save");
    lv_obj_center(save_lbl);
    
    // Set initial textarea focus
    g_wifi.active_textarea = g_wifi.ssid_textarea;
}

// WiFi Screen Functions

void ui_wifi_update_status(const char* ssid, const char* ip, bool isAP) {
    char buf[64];
    
    if (isAP) {
        snprintf(buf, sizeof(buf), "AP Mode: %s", ssid);
    } else if (ssid && strlen(ssid) > 0) {
        snprintf(buf, sizeof(buf), "Connected: %s", ssid);
    } else {
        snprintf(buf, sizeof(buf), "Status: Disconnected");
    }
    lv_label_set_text(g_wifi.status_label, buf);
    
    snprintf(buf, sizeof(buf), "IP: %s", ip);
    lv_label_set_text(g_wifi.ip_label, buf);
}

// Static storage for SSID strings (user data pointers need to persist)
static char g_saved_ssids[MAX_STORED_WIFI_NETWORKS][64];
static char g_available_ssids[20][64];

void ui_wifi_update_saved_networks(const std::vector<String>& ssids) {
    // Clear existing items
    uint32_t childCount = lv_obj_get_child_cnt(g_wifi.saved_list);
    for (int i = childCount - 1; i >= 0; i--) {
        lv_obj_t* child = lv_obj_get_child(g_wifi.saved_list, i);
        if (child != g_wifi.no_saved_label) {
            lv_obj_del(child);
        }
    }
    
    if (ssids.empty()) {
        lv_obj_clear_flag(g_wifi.no_saved_label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    
    lv_obj_add_flag(g_wifi.no_saved_label, LV_OBJ_FLAG_HIDDEN);
    
    for (size_t i = 0; i < ssids.size() && i < MAX_STORED_WIFI_NETWORKS; i++) {
        // Store SSID in persistent storage
        strncpy(g_saved_ssids[i], ssids[i].c_str(), sizeof(g_saved_ssids[i]) - 1);
        g_saved_ssids[i][sizeof(g_saved_ssids[i]) - 1] = '\0';
        
        lv_obj_t* item = lv_obj_create(g_wifi.saved_list);
        lv_obj_set_size(item, 320, 40);
        lv_obj_set_style_bg_color(item, UI_COLOR_LV_HEADER_BG, 0);
        lv_obj_set_style_border_width(item, 0, 0);
        lv_obj_set_style_pad_all(item, 5, 0);
        lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);
        
        lv_obj_t* name = lv_label_create(item);
        lv_label_set_text(name, g_saved_ssids[i]);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_14, 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 5, 0);
        
        // Delete button
        lv_obj_t* del_btn = lv_btn_create(item);
        lv_obj_set_size(del_btn, 40, 30);
        lv_obj_align(del_btn, LV_ALIGN_RIGHT_MID, -5, 0);
        lv_obj_add_style(del_btn, &style_btn_danger, LV_STATE_DEFAULT);
        lv_obj_add_style(del_btn, &style_btn_pressed, LV_STATE_PRESSED);
        lv_obj_set_user_data(del_btn, g_saved_ssids[i]);
        lv_obj_add_event_cb(del_btn, wifi_saved_delete_event_cb, LV_EVENT_CLICKED, NULL);
        
        lv_obj_t* del_lbl = lv_label_create(del_btn);
        lv_label_set_text(del_lbl, "X");
        lv_obj_center(del_lbl);
    }
}

void ui_wifi_update_available_networks(const std::vector<ScannedNetwork>& networks) {
    // Clear existing items
    uint32_t childCount = lv_obj_get_child_cnt(g_wifi.available_list);
    for (int i = childCount - 1; i >= 0; i--) {
        lv_obj_t* child = lv_obj_get_child(g_wifi.available_list, i);
        if (child != g_wifi.no_available_label) {
            lv_obj_del(child);
        }
    }
    
    if (networks.empty()) {
        lv_obj_clear_flag(g_wifi.no_available_label, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(g_wifi.no_available_label, "No networks found");
        return;
    }
    
    lv_obj_add_flag(g_wifi.no_available_label, LV_OBJ_FLAG_HIDDEN);
    
    for (size_t i = 0; i < networks.size() && i < 20; i++) {
        // Store SSID in persistent storage
        strncpy(g_available_ssids[i], networks[i].ssid.c_str(), sizeof(g_available_ssids[i]) - 1);
        g_available_ssids[i][sizeof(g_available_ssids[i]) - 1] = '\0';
        
        lv_obj_t* item = lv_obj_create(g_wifi.available_list);
        lv_obj_set_size(item, 320, 40);
        lv_obj_set_style_bg_color(item, UI_COLOR_LV_HEADER_BG, 0);
        lv_obj_set_style_border_width(item, 0, 0);
        lv_obj_set_style_pad_all(item, 5, 0);
        lv_obj_clear_flag(item, LV_OBJ_FLAG_SCROLLABLE);
        
        // SSID name
        lv_obj_t* name = lv_label_create(item);
        lv_label_set_text(name, g_available_ssids[i]);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_14, 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 5, -8);
        
        // Signal strength
        char rssi_str[16];
        snprintf(rssi_str, sizeof(rssi_str), "%d dBm", networks[i].rssi);
        lv_obj_t* rssi = lv_label_create(item);
        lv_label_set_text(rssi, rssi_str);
        lv_obj_set_style_text_font(rssi, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(rssi, UI_COLOR_LV_TEXT_SECONDARY, 0);
        lv_obj_align(rssi, LV_ALIGN_LEFT_MID, 5, 8);
        
        // Secured indicator
        if (!networks[i].isOpen) {
            lv_obj_t* lock = lv_label_create(item);
            lv_label_set_text(lock, "*");  // Asterisk indicates secured network
            lv_obj_set_style_text_color(lock, UI_COLOR_LV_TEXT_SECONDARY, 0);
            lv_obj_align(lock, LV_ALIGN_LEFT_MID, 80, 8);
        }
        
        // Add button
        lv_obj_t* add_btn = lv_btn_create(item);
        lv_obj_set_size(add_btn, 40, 30);
        lv_obj_align(add_btn, LV_ALIGN_RIGHT_MID, -5, 0);
        lv_obj_add_style(add_btn, &style_btn_primary, LV_STATE_DEFAULT);
        lv_obj_add_style(add_btn, &style_btn_pressed, LV_STATE_PRESSED);
        lv_obj_set_user_data(add_btn, g_available_ssids[i]);
        lv_obj_add_event_cb(add_btn, wifi_available_add_event_cb, LV_EVENT_CLICKED, NULL);
        
        lv_obj_t* add_lbl = lv_label_create(add_btn);
        lv_label_set_text(add_lbl, "+");
        lv_obj_center(add_lbl);
    }
}

void ui_wifi_set_scanning(bool scanning) {
    g_wifi.is_scanning = scanning;
    
    if (scanning) {
        lv_obj_clear_flag(g_wifi.scan_spinner, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_state(g_wifi.scan_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(g_wifi.scan_btn, LV_OPA_50, 0);
    } else {
        lv_obj_add_flag(g_wifi.scan_spinner, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(g_wifi.scan_btn, LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(g_wifi.scan_btn, LV_OPA_COVER, 0);
    }
}

void ui_wifi_show_add_modal(const char* prefillSsid) {
    // Clear textareas
    lv_textarea_set_text(g_wifi.ssid_textarea, prefillSsid ? prefillSsid : "");
    lv_textarea_set_text(g_wifi.password_textarea, "");
    
    // Set focus to appropriate field
    if (prefillSsid && strlen(prefillSsid) > 0) {
        g_wifi.active_textarea = g_wifi.password_textarea;
        lv_keyboard_set_textarea(g_wifi.keyboard, g_wifi.password_textarea);
    } else {
        g_wifi.active_textarea = g_wifi.ssid_textarea;
        lv_keyboard_set_textarea(g_wifi.keyboard, g_wifi.ssid_textarea);
    }
    
    // Show modal
    lv_obj_clear_flag(g_wifi.modal_overlay, LV_OBJ_FLAG_HIDDEN);
    g_wifi.modal_visible = true;
}

void ui_wifi_hide_modal(void) {
    lv_obj_add_flag(g_wifi.modal_overlay, LV_OBJ_FLAG_HIDDEN);
    g_wifi.modal_visible = false;
}

void ui_wifi_set_callbacks(
    ui_wifi_back_cb_t backCb,
    ui_wifi_scan_cb_t scanCb,
    ui_wifi_add_network_cb_t addCb,
    ui_wifi_remove_network_cb_t removeCb,
    ui_wifi_select_network_cb_t selectCb
) {
    g_wifi_back_cb = backCb;
    g_wifi_scan_cb = scanCb;
    g_wifi_add_network_cb = addCb;
    g_wifi_remove_network_cb = removeCb;
    g_wifi_select_network_cb = selectCb;
}

// ============================================================================
// Screen Navigation
// ============================================================================

void ui_screens_show(ui_screen_type_t screen) {
    lv_obj_t* target = NULL;
    
    // Remember current screen for WiFi back navigation
    if (screen == UI_SCREEN_WIFI_MANAGER) {
        g_wifi_return_screen = g_current_screen;
    }
    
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
        case UI_SCREEN_WIFI_MANAGER:
            target = g_wifi.screen;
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
