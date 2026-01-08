#ifndef UI_STYLES_H
#define UI_STYLES_H

#include <lvgl.h>
#include "config.h"

// ============================================================================
// LVGL UI Styles and Color Theme for VESC Dashboard
// ============================================================================

// ----------------------------------------------------------------------------
// Color Definitions (LVGL format)
// ----------------------------------------------------------------------------

#define UI_COLOR_LV_BG              lv_color_hex(UI_COLOR_BG)
#define UI_COLOR_LV_CARD_BG         lv_color_hex(UI_COLOR_CARD_BG)
#define UI_COLOR_LV_HEADER_BG       lv_color_hex(UI_COLOR_HEADER_BG)

#define UI_COLOR_LV_GREEN           lv_color_hex(UI_COLOR_GREEN)
#define UI_COLOR_LV_CYAN            lv_color_hex(UI_COLOR_CYAN)
#define UI_COLOR_LV_YELLOW          lv_color_hex(UI_COLOR_YELLOW)
#define UI_COLOR_LV_RED             lv_color_hex(UI_COLOR_RED)
#define UI_COLOR_LV_ORANGE          lv_color_hex(UI_COLOR_ORANGE)

#define UI_COLOR_LV_TEXT_PRIMARY    lv_color_hex(UI_COLOR_TEXT_PRIMARY)
#define UI_COLOR_LV_TEXT_SECONDARY  lv_color_hex(UI_COLOR_TEXT_SECONDARY)
#define UI_COLOR_LV_TEXT_DIM        lv_color_hex(UI_COLOR_TEXT_DIM)

#define UI_COLOR_LV_GAUGE_BG        lv_color_hex(UI_COLOR_GAUGE_BG)
#define UI_COLOR_LV_GAUGE_ARC       lv_color_hex(UI_COLOR_GAUGE_ARC)

// ----------------------------------------------------------------------------
// Global Style Objects
// ----------------------------------------------------------------------------

extern lv_style_t style_screen;
extern lv_style_t style_card;
extern lv_style_t style_header;
extern lv_style_t style_status_bar;

extern lv_style_t style_label_title;
extern lv_style_t style_label_value_large;
extern lv_style_t style_label_value_medium;
extern lv_style_t style_label_value_small;
extern lv_style_t style_label_unit;
extern lv_style_t style_label_status;

extern lv_style_t style_btn_primary;
extern lv_style_t style_btn_secondary;
extern lv_style_t style_btn_danger;
extern lv_style_t style_btn_pressed;

extern lv_style_t style_arc_gauge;
extern lv_style_t style_arc_indicator;
extern lv_style_t style_arc_green;
extern lv_style_t style_arc_cyan;
extern lv_style_t style_arc_orange;
extern lv_style_t style_arc_red;

extern lv_style_t style_bar;
extern lv_style_t style_bar_indicator;

extern lv_style_t style_list;
extern lv_style_t style_list_btn;
extern lv_style_t style_list_btn_pressed;

// ----------------------------------------------------------------------------
// Custom Fonts (optional - can use built-in)
// ----------------------------------------------------------------------------

// Large digital-style font for main values
LV_FONT_DECLARE(lv_font_montserrat_48);
LV_FONT_DECLARE(lv_font_montserrat_36);
LV_FONT_DECLARE(lv_font_montserrat_28);
LV_FONT_DECLARE(lv_font_montserrat_22);
LV_FONT_DECLARE(lv_font_montserrat_18);
LV_FONT_DECLARE(lv_font_montserrat_14);

// Custom digital fonts for voltage/current (Tomorrow Bold Italic)
LV_FONT_DECLARE(digital_64);
LV_FONT_DECLARE(digital_90);

// ----------------------------------------------------------------------------
// Style Initialization
// ----------------------------------------------------------------------------

void ui_styles_init(void);

// ----------------------------------------------------------------------------
// Helper Functions
// ----------------------------------------------------------------------------

// Get color based on value and thresholds
lv_color_t ui_get_temp_color(float temp, float warning, float critical);
lv_color_t ui_get_voltage_color(float voltage, int cellCount);
lv_color_t ui_get_current_color(float current, float maxCurrent);

// Apply pulsing animation for warnings
void ui_apply_warning_anim(lv_obj_t* obj);
void ui_remove_warning_anim(lv_obj_t* obj);

// Create styled arc gauge
lv_obj_t* ui_create_arc_gauge(lv_obj_t* parent, int size, lv_color_t color);

// Create styled button
lv_obj_t* ui_create_button(lv_obj_t* parent, const char* text, int width, int height);

// Create metric card with title, value, and unit
typedef struct {
    lv_obj_t* card;
    lv_obj_t* title;
    lv_obj_t* value;
    lv_obj_t* unit;
    lv_obj_t* arc;
} ui_metric_card_t;

ui_metric_card_t ui_create_metric_card(lv_obj_t* parent, const char* title, 
                                        const char* unit, lv_color_t color,
                                        bool hasArc, int width, int height);

// Update metric card value
void ui_update_metric_card(ui_metric_card_t* card, const char* value, 
                           int arcValue, int arcMax);

#endif // UI_STYLES_H
