#include "ui_dashboard.h"
#include "config.h"
#include <stdio.h>

// Global dashboard instance
ui_dashboard_t g_dashboard;

// ============================================================================
// Max Current Tracking (5-minute rolling window)
// ============================================================================
#define MAX_CURRENT_SAMPLES 60  // Sample every 5 seconds = 60 samples for 5 minutes
#define MAX_CURRENT_SAMPLE_INTERVAL_MS 5000  // 5 seconds between samples

static float g_current_samples[MAX_CURRENT_SAMPLES];
static int g_current_sample_index = 0;
static unsigned long g_last_sample_time = 0;
static float g_max_current_5min = 0.0f;
static bool g_samples_initialized = false;

static void update_max_current_tracking(float absCurrent) {
    unsigned long now = millis();
    
    // Initialize samples array on first call
    if (!g_samples_initialized) {
        for (int i = 0; i < MAX_CURRENT_SAMPLES; i++) {
            g_current_samples[i] = 0.0f;
        }
        g_samples_initialized = true;
        g_last_sample_time = now;
    }
    
    // Store sample at regular intervals
    if (now - g_last_sample_time >= MAX_CURRENT_SAMPLE_INTERVAL_MS) {
        g_current_samples[g_current_sample_index] = absCurrent;
        g_current_sample_index = (g_current_sample_index + 1) % MAX_CURRENT_SAMPLES;
        g_last_sample_time = now;
    }
    
    // Also update if current sample is higher than what we'd store
    // This ensures we capture peak values even between sample intervals
    int prevIndex = (g_current_sample_index == 0) ? (MAX_CURRENT_SAMPLES - 1) : (g_current_sample_index - 1);
    if (absCurrent > g_current_samples[prevIndex]) {
        g_current_samples[prevIndex] = absCurrent;
    }
    
    // Calculate max from all samples
    g_max_current_5min = 0.0f;
    for (int i = 0; i < MAX_CURRENT_SAMPLES; i++) {
        if (g_current_samples[i] > g_max_current_5min) {
            g_max_current_5min = g_current_samples[i];
        }
    }
}

// Button callbacks
static ui_dashboard_btn_cb_t g_disconnect_cb = NULL;
static ui_dashboard_btn_cb_t g_settings_cb = NULL;

// ============================================================================
// Internal Button Event Handlers
// ============================================================================

static void disconnect_btn_event_cb(lv_event_t* e) {
    if (g_disconnect_cb) {
        g_disconnect_cb();
    }
}

static void settings_btn_event_cb(lv_event_t* e) {
    if (g_settings_cb) {
        g_settings_cb();
    }
}

// ============================================================================
// Dashboard Creation
// ============================================================================

void ui_dashboard_create(void) {
    // Create screen (no scrolling, no touch on screen itself)
    g_dashboard.screen = lv_obj_create(NULL);
    lv_obj_add_style(g_dashboard.screen, &style_screen, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_dashboard.screen, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    
    // ========================================================================
    // Status Bar (Top - 30px)
    // ========================================================================
    g_dashboard.status_bar = lv_obj_create(g_dashboard.screen);
    lv_obj_set_size(g_dashboard.status_bar, 800, 30);
    lv_obj_align(g_dashboard.status_bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_style(g_dashboard.status_bar, &style_status_bar, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_dashboard.status_bar, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(g_dashboard.status_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_dashboard.status_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // WiFi status
    g_dashboard.wifi_label = lv_label_create(g_dashboard.status_bar);
    lv_label_set_text(g_dashboard.wifi_label, "WiFi: --");
    lv_obj_add_style(g_dashboard.wifi_label, &style_label_status, LV_STATE_DEFAULT);
    
    // BLE status
    g_dashboard.ble_label = lv_label_create(g_dashboard.status_bar);
    lv_label_set_text(g_dashboard.ble_label, "BLE: --");
    lv_obj_add_style(g_dashboard.ble_label, &style_label_status, LV_STATE_DEFAULT);
    
    // CPU load display
    g_dashboard.cpu_label = lv_label_create(g_dashboard.status_bar);
    lv_label_set_text(g_dashboard.cpu_label, "CPU: --% | --%");
    lv_obj_add_style(g_dashboard.cpu_label, &style_label_status, LV_STATE_DEFAULT);
    
    // Time/uptime
    g_dashboard.time_label = lv_label_create(g_dashboard.status_bar);
    lv_label_set_text(g_dashboard.time_label, "00:00:00");
    lv_obj_add_style(g_dashboard.time_label, &style_label_status, LV_STATE_DEFAULT);
    
    // ========================================================================
    // Main Content Area
    // ========================================================================
    lv_obj_t* content = lv_obj_create(g_dashboard.screen);
    lv_obj_set_size(content, 800, 400);
    lv_obj_align(content, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 10, 0);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    
    // ========================================================================
    // Top Display Row (Voltage, Current)
    // ========================================================================
    lv_obj_t* gauges_row = lv_obj_create(content);
    lv_obj_set_size(gauges_row, 780, 180);
    lv_obj_align(gauges_row, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(gauges_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(gauges_row, 0, 0);
    lv_obj_set_style_pad_all(gauges_row, 0, 0);
    lv_obj_clear_flag(gauges_row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(gauges_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(gauges_row, LV_FLEX_ALIGN_SPACE_EVENLY, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // Voltage display (large digital font)
    g_dashboard.voltage_card = ui_create_metric_card(gauges_row, "VOLTAGE", "V",
                                                      UI_COLOR_LV_GREEN, false, 
                                                      380, 170);
    // Use custom 90px digital font for voltage value
    lv_obj_set_style_text_font(g_dashboard.voltage_card.value, &digital_90, 0);
    lv_obj_align(g_dashboard.voltage_card.value, LV_ALIGN_CENTER, 0, 5);
    
    // Current display (large digital font)
    g_dashboard.current_card = ui_create_metric_card(gauges_row, "CURRENT", "A",
                                                      UI_COLOR_LV_CYAN, false, 
                                                      380, 170);
    // Use custom 64px digital font for current value
    lv_obj_set_style_text_font(g_dashboard.current_card.value, &digital_64, 0);
    lv_obj_align(g_dashboard.current_card.value, LV_ALIGN_CENTER, 0, -5);
    lv_obj_align(g_dashboard.current_card.unit, LV_ALIGN_CENTER, 0, 35);
    
    // Add small max current label to current card
    g_dashboard.current_max_label = lv_label_create(g_dashboard.current_card.card);
    lv_label_set_text(g_dashboard.current_max_label, "Max 5m: --A");
    lv_obj_set_style_text_font(g_dashboard.current_max_label, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(g_dashboard.current_max_label, UI_COLOR_LV_TEXT_SECONDARY, 0);
    lv_obj_align(g_dashboard.current_max_label, LV_ALIGN_BOTTOM_MID, 0, -5);
    
    // ========================================================================
    // Middle Row (Battery and Throttle bars)
    // ========================================================================
    lv_obj_t* bars_row = lv_obj_create(content);
    lv_obj_set_size(bars_row, 780, 80);
    lv_obj_align(bars_row, LV_ALIGN_TOP_MID, 0, 185);
    lv_obj_set_style_bg_opa(bars_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bars_row, 0, 0);
    lv_obj_set_style_pad_all(bars_row, 0, 0);
    lv_obj_clear_flag(bars_row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(bars_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bars_row, LV_FLEX_ALIGN_SPACE_EVENLY, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // Battery container
    g_dashboard.battery_container = lv_obj_create(bars_row);
    lv_obj_set_size(g_dashboard.battery_container, 370, 70);
    lv_obj_add_style(g_dashboard.battery_container, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_dashboard.battery_container, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    
    g_dashboard.battery_label = lv_label_create(g_dashboard.battery_container);
    lv_label_set_text(g_dashboard.battery_label, "BATTERY");
    lv_obj_add_style(g_dashboard.battery_label, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(g_dashboard.battery_label, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_dashboard.battery_bar = lv_bar_create(g_dashboard.battery_container);
    lv_obj_set_size(g_dashboard.battery_bar, 200, 16);
    lv_obj_align(g_dashboard.battery_bar, LV_ALIGN_TOP_RIGHT, 0, 2);
    lv_obj_add_style(g_dashboard.battery_bar, &style_bar, LV_PART_MAIN);
    lv_obj_add_style(g_dashboard.battery_bar, &style_bar_indicator, LV_PART_INDICATOR);
    lv_bar_set_range(g_dashboard.battery_bar, 0, 100);
    lv_bar_set_value(g_dashboard.battery_bar, 0, LV_ANIM_OFF);
    
    g_dashboard.battery_detail = lv_label_create(g_dashboard.battery_container);
    lv_label_set_text(g_dashboard.battery_detail, "--% | --S @ --V");
    lv_obj_add_style(g_dashboard.battery_detail, &style_label_value_small, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(g_dashboard.battery_detail, UI_COLOR_LV_GREEN, 0);
    lv_obj_align(g_dashboard.battery_detail, LV_ALIGN_BOTTOM_MID, 0, 0);
    
    // Throttle container
    g_dashboard.throttle_container = lv_obj_create(bars_row);
    lv_obj_set_size(g_dashboard.throttle_container, 370, 70);
    lv_obj_add_style(g_dashboard.throttle_container, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_dashboard.throttle_container, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    
    g_dashboard.throttle_label = lv_label_create(g_dashboard.throttle_container);
    lv_label_set_text(g_dashboard.throttle_label, "THROTTLE");
    lv_obj_add_style(g_dashboard.throttle_label, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(g_dashboard.throttle_label, LV_ALIGN_TOP_LEFT, 0, 0);
    
    g_dashboard.throttle_bar = lv_bar_create(g_dashboard.throttle_container);
    lv_obj_set_size(g_dashboard.throttle_bar, 200, 16);
    lv_obj_align(g_dashboard.throttle_bar, LV_ALIGN_TOP_RIGHT, 0, 2);
    lv_obj_add_style(g_dashboard.throttle_bar, &style_bar, LV_PART_MAIN);
    lv_obj_add_style(g_dashboard.throttle_bar, &style_bar_indicator, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(g_dashboard.throttle_bar, UI_COLOR_LV_CYAN, LV_PART_INDICATOR);
    lv_bar_set_range(g_dashboard.throttle_bar, 0, 100);
    lv_bar_set_value(g_dashboard.throttle_bar, 0, LV_ANIM_OFF);
    
    g_dashboard.throttle_detail = lv_label_create(g_dashboard.throttle_container);
    lv_label_set_text(g_dashboard.throttle_detail, "PPM: --%");
    lv_obj_add_style(g_dashboard.throttle_detail, &style_label_value_small, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(g_dashboard.throttle_detail, UI_COLOR_LV_CYAN, 0);
    lv_obj_align(g_dashboard.throttle_detail, LV_ALIGN_BOTTOM_MID, 0, 0);
    
    // ========================================================================
    // Bottom Metrics Row (ERPM, FET Temp, Motor Temp, mAh)
    // ========================================================================
    lv_obj_t* metrics_row = lv_obj_create(content);
    lv_obj_set_size(metrics_row, 780, 110);
    lv_obj_align(metrics_row, LV_ALIGN_TOP_MID, 0, 270);
    lv_obj_set_style_bg_opa(metrics_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(metrics_row, 0, 0);
    lv_obj_set_style_pad_all(metrics_row, 0, 0);
    lv_obj_clear_flag(metrics_row, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(metrics_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(metrics_row, LV_FLEX_ALIGN_SPACE_EVENLY, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // ERPM card
    g_dashboard.erpm_card = ui_create_metric_card(metrics_row, "ERPM", "rpm",
                                                   UI_COLOR_LV_TEXT_PRIMARY, false, 
                                                   180, 100);
    lv_obj_align(g_dashboard.erpm_card.unit, LV_ALIGN_BOTTOM_MID, 0, -1);
    
    // FET Temperature card (Fahrenheit)
    g_dashboard.fet_temp_card = ui_create_metric_card(metrics_row, "VESC TEMP", "°F",
                                                       UI_COLOR_LV_YELLOW, false, 
                                                       180, 100);
    lv_obj_align(g_dashboard.fet_temp_card.unit, LV_ALIGN_BOTTOM_MID, 0, -1);
    
    // Motor Temperature card (Fahrenheit)
    g_dashboard.motor_temp_card = ui_create_metric_card(metrics_row, "MOTOR TEMP", "°F",
                                                         UI_COLOR_LV_YELLOW, false, 
                                                         180, 100);
    lv_obj_align(g_dashboard.motor_temp_card.unit, LV_ALIGN_BOTTOM_MID, 0, -1);
    
    // mAh consumed card
    g_dashboard.mah_card = ui_create_metric_card(metrics_row, "CONSUMED", "mAh",
                                                  UI_COLOR_LV_TEXT_SECONDARY, false, 
                                                  180, 100);
    lv_obj_align(g_dashboard.mah_card.unit, LV_ALIGN_BOTTOM_MID, 0, -1);
    
    // ========================================================================
    // Bottom Button Bar
    // ========================================================================
    g_dashboard.button_bar = lv_obj_create(g_dashboard.screen);
    lv_obj_set_size(g_dashboard.button_bar, 800, 50);
    lv_obj_align(g_dashboard.button_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_style(g_dashboard.button_bar, &style_header, LV_STATE_DEFAULT);
    lv_obj_clear_flag(g_dashboard.button_bar, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(g_dashboard.button_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_dashboard.button_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, 
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    
    // Disconnect button
    g_dashboard.disconnect_btn = lv_btn_create(g_dashboard.button_bar);
    lv_obj_set_size(g_dashboard.disconnect_btn, 140, 36);
    lv_obj_add_style(g_dashboard.disconnect_btn, &style_btn_danger, LV_STATE_DEFAULT);
    lv_obj_add_style(g_dashboard.disconnect_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_dashboard.disconnect_btn, disconnect_btn_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* disconnect_label = lv_label_create(g_dashboard.disconnect_btn);
    lv_label_set_text(disconnect_label, "Disconnect");
    lv_obj_center(disconnect_label);
    
    // Settings button
    g_dashboard.settings_btn = lv_btn_create(g_dashboard.button_bar);
    lv_obj_set_size(g_dashboard.settings_btn, 120, 36);
    lv_obj_add_style(g_dashboard.settings_btn, &style_btn_secondary, LV_STATE_DEFAULT);
    lv_obj_add_style(g_dashboard.settings_btn, &style_btn_pressed, LV_STATE_PRESSED);
    lv_obj_add_event_cb(g_dashboard.settings_btn, settings_btn_event_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* settings_label = lv_label_create(g_dashboard.settings_btn);
    lv_label_set_text(settings_label, "Settings");
    lv_obj_center(settings_label);
    
    // ========================================================================
    // Fault Banner (initially hidden)
    // ========================================================================
    g_dashboard.fault_banner = lv_obj_create(g_dashboard.screen);
    lv_obj_set_size(g_dashboard.fault_banner, 600, 40);
    lv_obj_align(g_dashboard.fault_banner, LV_ALIGN_TOP_MID, 0, 35);
    lv_obj_set_style_bg_color(g_dashboard.fault_banner, UI_COLOR_LV_RED, 0);
    lv_obj_set_style_bg_opa(g_dashboard.fault_banner, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(g_dashboard.fault_banner, 8, 0);
    lv_obj_set_style_border_width(g_dashboard.fault_banner, 0, 0);
    lv_obj_clear_flag(g_dashboard.fault_banner, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g_dashboard.fault_banner, LV_OBJ_FLAG_HIDDEN);
    
    g_dashboard.fault_label = lv_label_create(g_dashboard.fault_banner);
    lv_label_set_text(g_dashboard.fault_label, "FAULT: None");
    lv_obj_set_style_text_color(g_dashboard.fault_label, UI_COLOR_LV_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(g_dashboard.fault_label, &lv_font_montserrat_18, 0);
    lv_obj_center(g_dashboard.fault_label);
}

// ============================================================================
// Dashboard Update with Change Detection (reduces CPU by avoiding redundant redraws)
// ============================================================================

// Cache previous displayed values to avoid unnecessary label updates
static struct {
    char voltage[16];
    char current[16];
    char currentMax[32];
    char batteryDetail[32];
    char throttleDetail[32];
    char erpm[16];
    char fetTemp[16];
    char motorTemp[16];
    char mah[16];
    char uptime[16];
    int batteryPercent;
    int throttlePercent;
} g_prev_values = {};

// Helper to update label only if text changed
static bool update_label_if_changed(lv_obj_t* label, const char* new_text, char* cache, size_t cache_size) {
    if (strcmp(cache, new_text) != 0) {
        strncpy(cache, new_text, cache_size - 1);
        cache[cache_size - 1] = '\0';
        lv_label_set_text(label, new_text);
        return true;
    }
    return false;
}

void ui_dashboard_update(const VescTelemetry* telemetry) {
    if (!telemetry) return;
    
    char buf[32];
    
    // ========================================================================
    // Update Voltage (only if changed)
    // ========================================================================
    snprintf(buf, sizeof(buf), "%.1f", telemetry->voltage);
    if (update_label_if_changed(g_dashboard.voltage_card.value, buf, g_prev_values.voltage, sizeof(g_prev_values.voltage))) {
        // Only update color when text changes
        lv_color_t voltColor = ui_get_voltage_color(telemetry->voltage, telemetry->cellCount);
        lv_obj_set_style_text_color(g_dashboard.voltage_card.value, voltColor, 0);
    }
    
    // ========================================================================
    // Update Current (only if changed)
    // ========================================================================
    snprintf(buf, sizeof(buf), "%.1f", telemetry->currentIn);
    if (update_label_if_changed(g_dashboard.current_card.value, buf, g_prev_values.current, sizeof(g_prev_values.current))) {
        // Only update color when text changes
        lv_color_t currColor = ui_get_current_color(telemetry->currentIn, 100.0f);
        lv_obj_set_style_text_color(g_dashboard.current_card.value, currColor, 0);
    }
    
    // Track and display max current over 5 minutes
    float absCurrent = (telemetry->currentIn < 0) ? -telemetry->currentIn : telemetry->currentIn;
    update_max_current_tracking(absCurrent);
    snprintf(buf, sizeof(buf), "Max 5m: %.1fA", g_max_current_5min);
    update_label_if_changed(g_dashboard.current_max_label, buf, g_prev_values.currentMax, sizeof(g_prev_values.currentMax));
    
    // ========================================================================
    // Update Battery Bar (only if changed)
    // ========================================================================
    if (g_prev_values.batteryPercent != telemetry->batteryPercent) {
        g_prev_values.batteryPercent = telemetry->batteryPercent;
        lv_bar_set_value(g_dashboard.battery_bar, telemetry->batteryPercent, LV_ANIM_OFF);
        
        // Update bar color based on percentage
        if (telemetry->batteryPercent < 20) {
            lv_obj_set_style_bg_color(g_dashboard.battery_bar, UI_COLOR_LV_RED, LV_PART_INDICATOR);
        } else if (telemetry->batteryPercent < 40) {
            lv_obj_set_style_bg_color(g_dashboard.battery_bar, UI_COLOR_LV_YELLOW, LV_PART_INDICATOR);
        } else {
            lv_obj_set_style_bg_color(g_dashboard.battery_bar, UI_COLOR_LV_GREEN, LV_PART_INDICATOR);
        }
    }
    
    snprintf(buf, sizeof(buf), "%d%% | %dS @ %.2fV", 
             telemetry->batteryPercent, 
             telemetry->cellCount,
             telemetry->cellVoltage);
    update_label_if_changed(g_dashboard.battery_detail, buf, g_prev_values.batteryDetail, sizeof(g_prev_values.batteryDetail));
    
    // ========================================================================
    // Update Throttle Bar (only if changed)
    // ========================================================================
    int throttlePercent = 0;
    if (telemetry->ppmValid) {
        // PPM ranges from -1.0 to 1.0, convert to 0-100%
        throttlePercent = (int)((telemetry->ppmValue + 1.0f) * 50.0f);
    } else if (telemetry->adcValid) {
        throttlePercent = (int)(telemetry->adcValue * 100.0f);
    }
    
    // Clamp value
    if (throttlePercent < 0) throttlePercent = 0;
    if (throttlePercent > 100) throttlePercent = 100;
    
    if (g_prev_values.throttlePercent != throttlePercent) {
        g_prev_values.throttlePercent = throttlePercent;
        lv_bar_set_value(g_dashboard.throttle_bar, throttlePercent, LV_ANIM_OFF);
    }
    
    if (telemetry->ppmValid) {
        snprintf(buf, sizeof(buf), "PPM: %d%%", throttlePercent);
    } else if (telemetry->adcValid) {
        snprintf(buf, sizeof(buf), "ADC: %d%%", throttlePercent);
    } else {
        snprintf(buf, sizeof(buf), "No Input");
    }
    update_label_if_changed(g_dashboard.throttle_detail, buf, g_prev_values.throttleDetail, sizeof(g_prev_values.throttleDetail));
    
    // ========================================================================
    // Update ERPM (only if changed)
    // ========================================================================
    int32_t erpm = (telemetry->rpm < 0) ? -telemetry->rpm : telemetry->rpm;
    if (erpm >= 1000) {
        snprintf(buf, sizeof(buf), "%dk", (int)(erpm / 1000));
    } else {
        snprintf(buf, sizeof(buf), "%d", (int)erpm);
    }
    update_label_if_changed(g_dashboard.erpm_card.value, buf, g_prev_values.erpm, sizeof(g_prev_values.erpm));
    
    // ========================================================================
    // Update FET Temperature (convert to Fahrenheit, only if changed)
    // ========================================================================
    float fetTempF = telemetry->tempFet * 9.0f / 5.0f + 32.0f;
    snprintf(buf, sizeof(buf), "%.0f", fetTempF);
    if (update_label_if_changed(g_dashboard.fet_temp_card.value, buf, g_prev_values.fetTemp, sizeof(g_prev_values.fetTemp))) {
        // Update color based on temperature (still using Celsius for thresholds)
        lv_color_t fetColor = ui_get_temp_color(telemetry->tempFet, FET_TEMP_WARNING_C, FET_TEMP_CRITICAL_C);
        lv_obj_set_style_text_color(g_dashboard.fet_temp_card.value, fetColor, 0);
    }
    
    // ========================================================================
    // Update Motor Temperature (convert to Fahrenheit, only if changed)
    // Show "--" if temp is below -40C (sensor not connected or invalid)
    // ========================================================================
    if (telemetry->tempMotor < -40.0f) {
        if (update_label_if_changed(g_dashboard.motor_temp_card.value, "--", g_prev_values.motorTemp, sizeof(g_prev_values.motorTemp))) {
            lv_obj_set_style_text_color(g_dashboard.motor_temp_card.value, UI_COLOR_LV_TEXT_DIM, 0);
        }
    } else {
        float motorTempF = telemetry->tempMotor * 9.0f / 5.0f + 32.0f;
        snprintf(buf, sizeof(buf), "%.0f", motorTempF);
        if (update_label_if_changed(g_dashboard.motor_temp_card.value, buf, g_prev_values.motorTemp, sizeof(g_prev_values.motorTemp))) {
            // Update color (still using Celsius for thresholds)
            lv_color_t motorColor = ui_get_temp_color(telemetry->tempMotor, MOTOR_TEMP_WARNING_C, 120.0f);
            lv_obj_set_style_text_color(g_dashboard.motor_temp_card.value, motorColor, 0);
        }
    }
    
    // ========================================================================
    // Update mAh Consumed (only if changed)
    // ========================================================================
    int mah = (int)(telemetry->ampHours * 1000.0f);
    snprintf(buf, sizeof(buf), "%d", mah);
    update_label_if_changed(g_dashboard.mah_card.value, buf, g_prev_values.mah, sizeof(g_prev_values.mah));
    
    // ========================================================================
    // Update Uptime (only if changed - changes every second)
    // ========================================================================
    unsigned long uptime = millis() / 1000;
    int hours = uptime / 3600;
    int mins = (uptime % 3600) / 60;
    int secs = uptime % 60;
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hours, mins, secs);
    update_label_if_changed(g_dashboard.time_label, buf, g_prev_values.uptime, sizeof(g_prev_values.uptime));
    
    // ========================================================================
    // Handle Fault Display
    // ========================================================================
    if (telemetry->faultCode != 0) {
        ui_dashboard_show_fault(VescProtocol::faultCodeToString(telemetry->faultCode));
    } else {
        ui_dashboard_hide_fault();
    }
}

// ============================================================================
// Status Bar Updates
// ============================================================================

void ui_dashboard_set_wifi_status(const char* ip, bool isAP) {
    char buf[48];
    if (isAP) {
        snprintf(buf, sizeof(buf), "AP: %s", ip);
    } else {
        snprintf(buf, sizeof(buf), "WiFi: %s", ip);
    }
    lv_label_set_text(g_dashboard.wifi_label, buf);
}

void ui_dashboard_set_ble_status(const char* deviceName, bool connected) {
    char buf[48];
    if (connected && deviceName) {
        snprintf(buf, sizeof(buf), "BLE: %s", deviceName);
        lv_obj_set_style_text_color(g_dashboard.ble_label, UI_COLOR_LV_GREEN, 0);
    } else {
        snprintf(buf, sizeof(buf), "BLE: Disconnected");
        lv_obj_set_style_text_color(g_dashboard.ble_label, UI_COLOR_LV_RED, 0);
    }
    lv_label_set_text(g_dashboard.ble_label, buf);
}

void ui_dashboard_set_cpu_load(uint8_t core0_load, uint8_t core1_load) {
    char buf[32];
    snprintf(buf, sizeof(buf), "CPU: %d%% | %d%%", core0_load, core1_load);
    lv_label_set_text(g_dashboard.cpu_label, buf);
    
    // Color based on max load of either core
    uint8_t maxLoad = (core0_load > core1_load) ? core0_load : core1_load;
    if (maxLoad > 90) {
        lv_obj_set_style_text_color(g_dashboard.cpu_label, UI_COLOR_LV_RED, 0);
    } else if (maxLoad > 70) {
        lv_obj_set_style_text_color(g_dashboard.cpu_label, UI_COLOR_LV_YELLOW, 0);
    } else {
        lv_obj_set_style_text_color(g_dashboard.cpu_label, UI_COLOR_LV_GREEN, 0);
    }
}

// ============================================================================
// Fault Banner
// ============================================================================

void ui_dashboard_show_fault(const char* faultText) {
    char buf[64];
    snprintf(buf, sizeof(buf), "FAULT: %s", faultText);
    lv_label_set_text(g_dashboard.fault_label, buf);
    lv_obj_clear_flag(g_dashboard.fault_banner, LV_OBJ_FLAG_HIDDEN);
    ui_apply_warning_anim(g_dashboard.fault_banner);
}

void ui_dashboard_hide_fault(void) {
    lv_obj_add_flag(g_dashboard.fault_banner, LV_OBJ_FLAG_HIDDEN);
    ui_remove_warning_anim(g_dashboard.fault_banner);
}

// ============================================================================
// Screen Access
// ============================================================================

lv_obj_t* ui_dashboard_get_screen(void) {
    return g_dashboard.screen;
}

// ============================================================================
// Callback Registration
// ============================================================================

void ui_dashboard_set_disconnect_callback(ui_dashboard_btn_cb_t cb) {
    g_disconnect_cb = cb;
}

void ui_dashboard_set_settings_callback(ui_dashboard_btn_cb_t cb) {
    g_settings_cb = cb;
}
