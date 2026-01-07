#include "ui_styles.h"

// ============================================================================
// Global Style Objects
// ============================================================================

lv_style_t style_screen;
lv_style_t style_card;
lv_style_t style_header;
lv_style_t style_status_bar;

lv_style_t style_label_title;
lv_style_t style_label_value_large;
lv_style_t style_label_value_medium;
lv_style_t style_label_value_small;
lv_style_t style_label_unit;
lv_style_t style_label_status;

lv_style_t style_btn_primary;
lv_style_t style_btn_secondary;
lv_style_t style_btn_danger;
lv_style_t style_btn_pressed;

lv_style_t style_arc_gauge;
lv_style_t style_arc_indicator;
lv_style_t style_arc_green;
lv_style_t style_arc_cyan;
lv_style_t style_arc_orange;
lv_style_t style_arc_red;

lv_style_t style_bar;
lv_style_t style_bar_indicator;

lv_style_t style_list;
lv_style_t style_list_btn;
lv_style_t style_list_btn_pressed;

// ============================================================================
// Style Initialization
// ============================================================================

void ui_styles_init(void) {
    // ------------------------------------------------------------------------
    // Screen Style (Dark background)
    // ------------------------------------------------------------------------
    lv_style_init(&style_screen);
    lv_style_set_bg_color(&style_screen, UI_COLOR_LV_BG);
    lv_style_set_bg_opa(&style_screen, LV_OPA_COVER);
    lv_style_set_pad_all(&style_screen, 0);
    
    // ------------------------------------------------------------------------
    // Card Style (Rounded containers)
    // ------------------------------------------------------------------------
    lv_style_init(&style_card);
    lv_style_set_bg_color(&style_card, UI_COLOR_LV_CARD_BG);
    lv_style_set_bg_opa(&style_card, LV_OPA_COVER);
    lv_style_set_radius(&style_card, 12);
    lv_style_set_pad_all(&style_card, 10);
    lv_style_set_border_width(&style_card, 0);
    
    // ------------------------------------------------------------------------
    // Header Style
    // ------------------------------------------------------------------------
    lv_style_init(&style_header);
    lv_style_set_bg_color(&style_header, UI_COLOR_LV_HEADER_BG);
    lv_style_set_bg_opa(&style_header, LV_OPA_COVER);
    lv_style_set_radius(&style_header, 0);
    lv_style_set_pad_hor(&style_header, 16);
    lv_style_set_pad_ver(&style_header, 8);
    lv_style_set_border_width(&style_header, 0);
    
    // ------------------------------------------------------------------------
    // Status Bar Style
    // ------------------------------------------------------------------------
    lv_style_init(&style_status_bar);
    lv_style_set_bg_color(&style_status_bar, lv_color_hex(0x0A0A1A));
    lv_style_set_bg_opa(&style_status_bar, LV_OPA_COVER);
    lv_style_set_pad_hor(&style_status_bar, 16);
    lv_style_set_pad_ver(&style_status_bar, 6);
    lv_style_set_border_width(&style_status_bar, 0);
    
    // ------------------------------------------------------------------------
    // Label Styles
    // ------------------------------------------------------------------------
    
    // Title labels (metric names)
    lv_style_init(&style_label_title);
    lv_style_set_text_color(&style_label_title, UI_COLOR_LV_TEXT_SECONDARY);
    lv_style_set_text_font(&style_label_title, &lv_font_montserrat_14);
    
    // Large value labels (main metrics)
    lv_style_init(&style_label_value_large);
    lv_style_set_text_color(&style_label_value_large, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_label_value_large, &lv_font_montserrat_48);
    
    // Medium value labels
    lv_style_init(&style_label_value_medium);
    lv_style_set_text_color(&style_label_value_medium, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_label_value_medium, &lv_font_montserrat_28);
    
    // Small value labels
    lv_style_init(&style_label_value_small);
    lv_style_set_text_color(&style_label_value_small, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_label_value_small, &lv_font_montserrat_18);
    
    // Unit labels
    lv_style_init(&style_label_unit);
    lv_style_set_text_color(&style_label_unit, UI_COLOR_LV_TEXT_DIM);
    lv_style_set_text_font(&style_label_unit, &lv_font_montserrat_14);
    
    // Status labels
    lv_style_init(&style_label_status);
    lv_style_set_text_color(&style_label_status, UI_COLOR_LV_TEXT_SECONDARY);
    lv_style_set_text_font(&style_label_status, &lv_font_montserrat_14);
    
    // ------------------------------------------------------------------------
    // Button Styles
    // ------------------------------------------------------------------------
    
    // Primary button (action)
    lv_style_init(&style_btn_primary);
    lv_style_set_bg_color(&style_btn_primary, UI_COLOR_LV_CYAN);
    lv_style_set_bg_opa(&style_btn_primary, LV_OPA_COVER);
    lv_style_set_radius(&style_btn_primary, 8);
    lv_style_set_pad_hor(&style_btn_primary, 24);
    lv_style_set_pad_ver(&style_btn_primary, 12);
    lv_style_set_text_color(&style_btn_primary, lv_color_hex(0x000000));
    lv_style_set_text_font(&style_btn_primary, &lv_font_montserrat_18);
    lv_style_set_border_width(&style_btn_primary, 0);
    lv_style_set_shadow_width(&style_btn_primary, 0);
    
    // Secondary button
    lv_style_init(&style_btn_secondary);
    lv_style_set_bg_color(&style_btn_secondary, UI_COLOR_LV_GAUGE_BG);
    lv_style_set_bg_opa(&style_btn_secondary, LV_OPA_COVER);
    lv_style_set_radius(&style_btn_secondary, 8);
    lv_style_set_pad_hor(&style_btn_secondary, 24);
    lv_style_set_pad_ver(&style_btn_secondary, 12);
    lv_style_set_text_color(&style_btn_secondary, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_btn_secondary, &lv_font_montserrat_18);
    lv_style_set_border_width(&style_btn_secondary, 2);
    lv_style_set_border_color(&style_btn_secondary, UI_COLOR_LV_TEXT_DIM);
    
    // Danger button
    lv_style_init(&style_btn_danger);
    lv_style_set_bg_color(&style_btn_danger, UI_COLOR_LV_RED);
    lv_style_set_bg_opa(&style_btn_danger, LV_OPA_COVER);
    lv_style_set_radius(&style_btn_danger, 8);
    lv_style_set_pad_hor(&style_btn_danger, 24);
    lv_style_set_pad_ver(&style_btn_danger, 12);
    lv_style_set_text_color(&style_btn_danger, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_btn_danger, &lv_font_montserrat_18);
    lv_style_set_border_width(&style_btn_danger, 0);
    
    // Button pressed state
    lv_style_init(&style_btn_pressed);
    lv_style_set_bg_opa(&style_btn_pressed, LV_OPA_70);
    lv_style_set_transform_width(&style_btn_pressed, -2);
    lv_style_set_transform_height(&style_btn_pressed, -2);
    
    // ------------------------------------------------------------------------
    // Arc Gauge Styles
    // ------------------------------------------------------------------------
    
    // Arc background
    lv_style_init(&style_arc_gauge);
    lv_style_set_arc_color(&style_arc_gauge, UI_COLOR_LV_GAUGE_ARC);
    lv_style_set_arc_width(&style_arc_gauge, 12);
    lv_style_set_arc_rounded(&style_arc_gauge, true);
    
    // Arc indicator (default)
    lv_style_init(&style_arc_indicator);
    lv_style_set_arc_color(&style_arc_indicator, UI_COLOR_LV_CYAN);
    lv_style_set_arc_width(&style_arc_indicator, 12);
    lv_style_set_arc_rounded(&style_arc_indicator, true);
    
    // Green arc (voltage)
    lv_style_init(&style_arc_green);
    lv_style_set_arc_color(&style_arc_green, UI_COLOR_LV_GREEN);
    lv_style_set_arc_width(&style_arc_green, 12);
    lv_style_set_arc_rounded(&style_arc_green, true);
    
    // Cyan arc (current)
    lv_style_init(&style_arc_cyan);
    lv_style_set_arc_color(&style_arc_cyan, UI_COLOR_LV_CYAN);
    lv_style_set_arc_width(&style_arc_cyan, 12);
    lv_style_set_arc_rounded(&style_arc_cyan, true);
    
    // Orange arc (power)
    lv_style_init(&style_arc_orange);
    lv_style_set_arc_color(&style_arc_orange, UI_COLOR_LV_ORANGE);
    lv_style_set_arc_width(&style_arc_orange, 12);
    lv_style_set_arc_rounded(&style_arc_orange, true);
    
    // Red arc (temperature/warning)
    lv_style_init(&style_arc_red);
    lv_style_set_arc_color(&style_arc_red, UI_COLOR_LV_RED);
    lv_style_set_arc_width(&style_arc_red, 12);
    lv_style_set_arc_rounded(&style_arc_red, true);
    
    // ------------------------------------------------------------------------
    // Bar Styles
    // ------------------------------------------------------------------------
    
    lv_style_init(&style_bar);
    lv_style_set_bg_color(&style_bar, UI_COLOR_LV_GAUGE_ARC);
    lv_style_set_bg_opa(&style_bar, LV_OPA_COVER);
    lv_style_set_radius(&style_bar, 6);
    
    lv_style_init(&style_bar_indicator);
    lv_style_set_bg_color(&style_bar_indicator, UI_COLOR_LV_GREEN);
    lv_style_set_bg_opa(&style_bar_indicator, LV_OPA_COVER);
    lv_style_set_radius(&style_bar_indicator, 6);
    
    // ------------------------------------------------------------------------
    // List Styles
    // ------------------------------------------------------------------------
    
    lv_style_init(&style_list);
    lv_style_set_bg_color(&style_list, UI_COLOR_LV_CARD_BG);
    lv_style_set_bg_opa(&style_list, LV_OPA_COVER);
    lv_style_set_radius(&style_list, 12);
    lv_style_set_pad_all(&style_list, 8);
    lv_style_set_pad_row(&style_list, 4);
    
    lv_style_init(&style_list_btn);
    lv_style_set_bg_color(&style_list_btn, UI_COLOR_LV_GAUGE_BG);
    lv_style_set_bg_opa(&style_list_btn, LV_OPA_COVER);
    lv_style_set_radius(&style_list_btn, 8);
    lv_style_set_pad_all(&style_list_btn, 16);
    lv_style_set_text_color(&style_list_btn, UI_COLOR_LV_TEXT_PRIMARY);
    lv_style_set_text_font(&style_list_btn, &lv_font_montserrat_18);
    
    lv_style_init(&style_list_btn_pressed);
    lv_style_set_bg_color(&style_list_btn_pressed, UI_COLOR_LV_CYAN);
    lv_style_set_bg_opa(&style_list_btn_pressed, LV_OPA_50);
}

// ============================================================================
// Helper Functions
// ============================================================================

lv_color_t ui_get_temp_color(float temp, float warning, float critical) {
    if (temp >= critical) {
        return UI_COLOR_LV_RED;
    }
    if (temp >= warning) {
        return UI_COLOR_LV_YELLOW;
    }
    return UI_COLOR_LV_GREEN;
}

lv_color_t ui_get_voltage_color(float voltage, int cellCount) {
    if (cellCount <= 0) {
        return UI_COLOR_LV_TEXT_DIM;
    }
    
    float cellVoltage = voltage / cellCount;
    
    if (cellVoltage < 3.2f) {
        return UI_COLOR_LV_RED;
    }
    if (cellVoltage < 3.5f) {
        return UI_COLOR_LV_YELLOW;
    }
    return UI_COLOR_LV_GREEN;
}

lv_color_t ui_get_current_color(float current, float maxCurrent) {
    float absCurrent = (current < 0) ? -current : current;
    float ratio = absCurrent / maxCurrent;
    
    if (ratio >= 0.9f) {
        return UI_COLOR_LV_RED;
    }
    if (ratio >= 0.7f) {
        return UI_COLOR_LV_YELLOW;
    }
    return UI_COLOR_LV_CYAN;
}

// ============================================================================
// Animation Functions
// ============================================================================

static void warning_anim_cb(void* obj, int32_t v) {
    lv_obj_set_style_bg_opa((lv_obj_t*)obj, (lv_opa_t)v, 0);
}

void ui_apply_warning_anim(lv_obj_t* obj) {
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_values(&anim, LV_OPA_50, LV_OPA_COVER);
    lv_anim_set_time(&anim, 500);
    lv_anim_set_playback_time(&anim, 500);
    lv_anim_set_repeat_count(&anim, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_exec_cb(&anim, warning_anim_cb);
    lv_anim_start(&anim);
}

void ui_remove_warning_anim(lv_obj_t* obj) {
    lv_anim_del(obj, warning_anim_cb);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
}

// ============================================================================
// Widget Creation Helpers
// ============================================================================

lv_obj_t* ui_create_arc_gauge(lv_obj_t* parent, int size, lv_color_t color) {
    lv_obj_t* arc = lv_arc_create(parent);
    lv_obj_set_size(arc, size, size);
    
    // Remove the knob
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    
    // Apply background style
    lv_obj_add_style(arc, &style_arc_gauge, LV_PART_MAIN);
    
    // Set indicator color
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    
    // Set arc range
    lv_arc_set_bg_angles(arc, 135, 45);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, 0);
    
    return arc;
}

lv_obj_t* ui_create_button(lv_obj_t* parent, const char* text, int width, int height) {
    lv_obj_t* btn = lv_btn_create(parent);
    lv_obj_set_size(btn, width, height);
    lv_obj_add_style(btn, &style_btn_primary, LV_STATE_DEFAULT);
    lv_obj_add_style(btn, &style_btn_pressed, LV_STATE_PRESSED);
    
    lv_obj_t* label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    
    return btn;
}

ui_metric_card_t ui_create_metric_card(lv_obj_t* parent, const char* title, 
                                        const char* unit, lv_color_t color,
                                        bool hasArc, int width, int height) {
    ui_metric_card_t card;
    
    // Create card container
    card.card = lv_obj_create(parent);
    lv_obj_set_size(card.card, width, height);
    lv_obj_add_style(card.card, &style_card, LV_STATE_DEFAULT);
    lv_obj_clear_flag(card.card, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    
    // Create title label
    card.title = lv_label_create(card.card);
    lv_label_set_text(card.title, title);
    lv_obj_add_style(card.title, &style_label_title, LV_STATE_DEFAULT);
    lv_obj_align(card.title, LV_ALIGN_TOP_MID, 0, 0);
    
    if (hasArc) {
        // Create arc gauge
        int arcSize = (height < width) ? (height - 50) : (width - 50);
        if (arcSize < 80) arcSize = 80;
        
        card.arc = ui_create_arc_gauge(card.card, arcSize, color);
        lv_obj_align(card.arc, LV_ALIGN_CENTER, 0, 10);
        
        // Create value label (centered in arc)
        card.value = lv_label_create(card.card);
        lv_label_set_text(card.value, "--");
        lv_obj_add_style(card.value, &style_label_value_medium, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(card.value, color, 0);
        lv_obj_align(card.value, LV_ALIGN_CENTER, 0, 0);
        
        // Create unit label (below value)
        card.unit = lv_label_create(card.card);
        lv_label_set_text(card.unit, unit);
        lv_obj_add_style(card.unit, &style_label_unit, LV_STATE_DEFAULT);
        lv_obj_align(card.unit, LV_ALIGN_CENTER, 0, 20);
    } else {
        card.arc = NULL;
        
        // Create value label (larger, centered)
        card.value = lv_label_create(card.card);
        lv_label_set_text(card.value, "--");
        lv_obj_add_style(card.value, &style_label_value_large, LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(card.value, color, 0);
        lv_obj_align(card.value, LV_ALIGN_CENTER, 0, 5);
        
        // Create unit label (below value)
        card.unit = lv_label_create(card.card);
        lv_label_set_text(card.unit, unit);
        lv_obj_add_style(card.unit, &style_label_unit, LV_STATE_DEFAULT);
        lv_obj_align(card.unit, LV_ALIGN_BOTTOM_MID, 0, -5);
    }
    
    return card;
}

void ui_update_metric_card(ui_metric_card_t* card, const char* value, 
                           int arcValue, int arcMax) {
    if (card->value) {
        lv_label_set_text(card->value, value);
    }
    
    if (card->arc && arcMax > 0) {
        lv_arc_set_range(card->arc, 0, arcMax);
        lv_arc_set_value(card->arc, arcValue);
    }
}
