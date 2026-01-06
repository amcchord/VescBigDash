#ifndef VESC_CONFIG_H
#define VESC_CONFIG_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "config.h"

// Forward declaration
class BLEVescManager;

// ----------------------------------------------------------------------------
// VESC Motor Configuration Structure (subset of key parameters)
// ----------------------------------------------------------------------------

struct VescMotorConfig {
    // Current limits
    float l_current_max;            // Max motor current
    float l_current_min;            // Min motor current (braking)
    float l_in_current_max;         // Max battery current
    float l_in_current_min;         // Min battery current (regen)
    float l_abs_current_max;        // Absolute max current
    
    // Voltage limits
    float l_max_vin;                // Max input voltage
    float l_min_vin;                // Min input voltage
    float l_battery_cut_start;      // Battery cutoff start voltage
    float l_battery_cut_end;        // Battery cutoff end voltage
    
    // RPM limits
    float l_max_erpm;               // Max ERPM
    float l_min_erpm;               // Min ERPM
    
    // Temperature limits
    float l_temp_fet_start;         // FET temp throttle start
    float l_temp_fet_end;           // FET temp throttle end
    float l_temp_motor_start;       // Motor temp throttle start
    float l_temp_motor_end;         // Motor temp throttle end
    
    // FOC parameters
    float foc_motor_r;              // Motor resistance
    float foc_motor_l;              // Motor inductance
    float foc_motor_flux_linkage;   // Flux linkage
    float foc_current_kp;           // Current controller P gain
    float foc_current_ki;           // Current controller I gain
    
    // Motor parameters
    int motor_poles;                // Number of motor poles
    
    bool valid;
    
    VescMotorConfig() : valid(false) {
        // Initialize with safe defaults
        l_current_max = 60.0f;
        l_current_min = -60.0f;
        l_in_current_max = 60.0f;
        l_in_current_min = -20.0f;
        l_abs_current_max = 150.0f;
        l_max_vin = 60.0f;
        l_min_vin = 8.0f;
        l_battery_cut_start = 34.0f;
        l_battery_cut_end = 30.0f;
        l_max_erpm = 100000.0f;
        l_min_erpm = -100000.0f;
        l_temp_fet_start = 80.0f;
        l_temp_fet_end = 100.0f;
        l_temp_motor_start = 80.0f;
        l_temp_motor_end = 100.0f;
        foc_motor_r = 0.01f;
        foc_motor_l = 0.00001f;
        foc_motor_flux_linkage = 0.01f;
        foc_current_kp = 0.03f;
        foc_current_ki = 50.0f;
        motor_poles = 14;
    }
};

// ----------------------------------------------------------------------------
// VESC App Configuration Structure (subset of key parameters)
// ----------------------------------------------------------------------------

struct VescAppConfig {
    // ADC app settings
    uint8_t app_adc_ctrl_type;      // Control type (0=current, 1=duty, etc)
    float app_adc_hyst;             // Hysteresis
    float app_adc_voltage_start;    // Start voltage
    float app_adc_voltage_end;      // End voltage
    float app_adc_voltage_center;   // Center voltage (for bidirectional)
    bool app_adc_voltage_inverted;  // Invert throttle
    
    // PPM app settings
    uint8_t app_ppm_ctrl_type;      // Control type
    float app_ppm_hyst;             // Hysteresis
    float app_ppm_pulse_start;      // Min pulse width
    float app_ppm_pulse_end;        // Max pulse width
    float app_ppm_pulse_center;     // Center pulse width
    
    // Timeout
    float timeout_msec;             // Timeout in ms
    float timeout_brake_current;    // Brake current on timeout
    
    bool valid;
    
    VescAppConfig() : valid(false) {
        app_adc_ctrl_type = 0;
        app_adc_hyst = 0.15f;
        app_adc_voltage_start = 0.9f;
        app_adc_voltage_end = 3.0f;
        app_adc_voltage_center = 2.0f;
        app_adc_voltage_inverted = false;
        app_ppm_ctrl_type = 0;
        app_ppm_hyst = 0.15f;
        app_ppm_pulse_start = 1.0f;
        app_ppm_pulse_end = 2.0f;
        app_ppm_pulse_center = 1.5f;
        timeout_msec = 1000.0f;
        timeout_brake_current = 0.0f;
    }
};

// ----------------------------------------------------------------------------
// Config Manager Class
// ----------------------------------------------------------------------------

class VescConfigManager {
public:
    VescConfigManager();
    
    // Set BLE manager reference
    void setBleManager(BLEVescManager* mgr);
    
    // Read configuration from VESC
    void requestMotorConfig();
    void requestAppConfig();
    
    // Parse received config data
    bool parseMotorConfig(const uint8_t* data, size_t length);
    bool parseAppConfig(const uint8_t* data, size_t length);
    
    // Write configuration to VESC
    bool writeMotorConfig(const VescMotorConfig& config);
    bool writeAppConfig(const VescAppConfig& config);
    
    // Get current configs
    const VescMotorConfig& getMotorConfig();
    const VescAppConfig& getAppConfig();
    
    // JSON serialization for web interface
    String motorConfigToJson();
    String appConfigToJson();
    
    // JSON deserialization for web interface
    bool motorConfigFromJson(const String& json);
    bool appConfigFromJson(const String& json);
    
    // Check if configs are loaded
    bool hasMotorConfig();
    bool hasAppConfig();
    
private:
    BLEVescManager* bleMgr;
    VescMotorConfig motorConfig;
    VescAppConfig appConfig;
    
    // Helper for building config packets
    void buildConfigPacket(uint8_t* buffer, size_t* length, uint8_t command,
                           const uint8_t* payload, size_t payloadLen);
};

// Global instance
extern VescConfigManager vescConfig;

#endif // VESC_CONFIG_H
