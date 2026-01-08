#ifndef UI_SCREENS_H
#define UI_SCREENS_H

#include <lvgl.h>
#include <vector>
#include "ble_vesc.h"
#include "vesc_protocol.h"
#include "wifi_manager.h"

// ============================================================================
// Screen Manager - Handles all UI screens
// ============================================================================

// ----------------------------------------------------------------------------
// Screen Types
// ----------------------------------------------------------------------------

typedef enum {
    UI_SCREEN_BOOT,
    UI_SCREEN_DEVICE_SELECT,
    UI_SCREEN_CONNECTING,
    UI_SCREEN_DASHBOARD,
    UI_SCREEN_RECONNECTING,
    UI_SCREEN_SETTINGS,
    UI_SCREEN_WIFI_MANAGER
} ui_screen_type_t;

// ----------------------------------------------------------------------------
// Boot Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* logo_label;
    lv_obj_t* status_label;
    lv_obj_t* progress_bar;
    lv_obj_t* version_label;
} ui_boot_screen_t;

// ----------------------------------------------------------------------------
// Device Select Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* subtitle_label;
    lv_obj_t* device_list;
    lv_obj_t* scan_btn;
    lv_obj_t* scanning_spinner;
    lv_obj_t* no_devices_label;
    bool is_scanning;
} ui_device_select_screen_t;

// ----------------------------------------------------------------------------
// Connecting Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* device_label;
    lv_obj_t* spinner;
    lv_obj_t* status_label;
    lv_obj_t* cancel_btn;
} ui_connecting_screen_t;

// ----------------------------------------------------------------------------
// Reconnecting Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* attempt_label;
    lv_obj_t* spinner;
    lv_obj_t* cancel_btn;
} ui_reconnecting_screen_t;

// ----------------------------------------------------------------------------
// Settings Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* wifi_section;
    lv_obj_t* wifi_ip_label;
    lv_obj_t* wifi_ssid_label;
    lv_obj_t* wifi_settings_btn;
    lv_obj_t* display_section;
    lv_obj_t* brightness_slider;
    lv_obj_t* vesc_section;
    lv_obj_t* clear_vesc_btn;
    lv_obj_t* back_btn;
} ui_settings_screen_t;

// ----------------------------------------------------------------------------
// WiFi Manager Screen
// ----------------------------------------------------------------------------

typedef struct {
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* back_btn;
    
    // Status section
    lv_obj_t* status_section;
    lv_obj_t* status_label;
    lv_obj_t* ip_label;
    lv_obj_t* scan_btn;
    lv_obj_t* scan_spinner;
    
    // Saved networks section
    lv_obj_t* saved_section;
    lv_obj_t* saved_title;
    lv_obj_t* saved_list;
    lv_obj_t* no_saved_label;
    
    // Available networks section (scan results)
    lv_obj_t* available_section;
    lv_obj_t* available_title;
    lv_obj_t* available_list;
    lv_obj_t* no_available_label;
    
    // Add network button
    lv_obj_t* add_network_btn;
    
    // Add network modal
    lv_obj_t* modal_overlay;
    lv_obj_t* modal_container;
    lv_obj_t* modal_title;
    lv_obj_t* ssid_label;
    lv_obj_t* ssid_textarea;
    lv_obj_t* password_label;
    lv_obj_t* password_textarea;
    lv_obj_t* keyboard;
    lv_obj_t* modal_cancel_btn;
    lv_obj_t* modal_save_btn;
    
    // State
    bool is_scanning;
    bool modal_visible;
    lv_obj_t* active_textarea;
} ui_wifi_screen_t;

// ----------------------------------------------------------------------------
// Screen Manager Functions
// ----------------------------------------------------------------------------

// Initialize all screens
void ui_screens_init(void);

// Navigate to a screen
void ui_screens_show(ui_screen_type_t screen);

// Get current screen type
ui_screen_type_t ui_screens_get_current(void);

// ----------------------------------------------------------------------------
// Boot Screen Functions
// ----------------------------------------------------------------------------

void ui_boot_set_status(const char* status);
void ui_boot_set_progress(int percent);

// ----------------------------------------------------------------------------
// Device Select Screen Functions
// ----------------------------------------------------------------------------

void ui_device_select_set_scanning(bool scanning);
void ui_device_select_update_devices(const std::vector<BLEDeviceInfo>& devices);
void ui_device_select_clear_devices(void);

// Callbacks
typedef void (*ui_device_select_cb_t)(int index);
typedef void (*ui_scan_btn_cb_t)(void);
void ui_device_select_set_callbacks(ui_device_select_cb_t selectCb, ui_scan_btn_cb_t scanCb);

// ----------------------------------------------------------------------------
// Connecting Screen Functions
// ----------------------------------------------------------------------------

void ui_connecting_set_device(const char* name, const char* address);
void ui_connecting_set_status(const char* status);

typedef void (*ui_cancel_cb_t)(void);
void ui_connecting_set_cancel_callback(ui_cancel_cb_t cb);

// ----------------------------------------------------------------------------
// Reconnecting Screen Functions
// ----------------------------------------------------------------------------

void ui_reconnecting_set_attempt(int current, int max);
void ui_reconnecting_set_cancel_callback(ui_cancel_cb_t cb);

// ----------------------------------------------------------------------------
// Settings Screen Functions
// ----------------------------------------------------------------------------

void ui_settings_update_wifi(const char* ssid, const char* ip, bool isAP);

typedef void (*ui_settings_back_cb_t)(void);
typedef void (*ui_settings_clear_vesc_cb_t)(void);
typedef void (*ui_settings_wifi_cb_t)(void);
void ui_settings_set_callbacks(ui_settings_back_cb_t backCb, ui_settings_clear_vesc_cb_t clearCb);
void ui_settings_set_wifi_callback(ui_settings_wifi_cb_t wifiCb);

// ----------------------------------------------------------------------------
// WiFi Manager Screen Functions
// ----------------------------------------------------------------------------

void ui_wifi_update_status(const char* ssid, const char* ip, bool isAP);
void ui_wifi_update_saved_networks(const std::vector<String>& ssids);
void ui_wifi_update_available_networks(const std::vector<ScannedNetwork>& networks);
void ui_wifi_set_scanning(bool scanning);
void ui_wifi_show_add_modal(const char* prefillSsid);
void ui_wifi_hide_modal(void);

// Callbacks
typedef void (*ui_wifi_back_cb_t)(void);
typedef void (*ui_wifi_scan_cb_t)(void);
typedef void (*ui_wifi_add_network_cb_t)(const char* ssid, const char* password);
typedef void (*ui_wifi_remove_network_cb_t)(const char* ssid);
typedef void (*ui_wifi_select_network_cb_t)(const char* ssid);

void ui_wifi_set_callbacks(
    ui_wifi_back_cb_t backCb,
    ui_wifi_scan_cb_t scanCb,
    ui_wifi_add_network_cb_t addCb,
    ui_wifi_remove_network_cb_t removeCb,
    ui_wifi_select_network_cb_t selectCb
);

#endif // UI_SCREENS_H
