#include "vesc_config.h"
#include "ble_vesc.h"
#include "vesc_protocol.h"

// Global instance
VescConfigManager vescConfig;

// ----------------------------------------------------------------------------
// Constructor
// ----------------------------------------------------------------------------

VescConfigManager::VescConfigManager() : bleMgr(nullptr) {
}

// ----------------------------------------------------------------------------
// BLE Manager Reference
// ----------------------------------------------------------------------------

void VescConfigManager::setBleManager(BLEVescManager* mgr) {
    bleMgr = mgr;
}

// ----------------------------------------------------------------------------
// Request Configuration
// ----------------------------------------------------------------------------

void VescConfigManager::requestMotorConfig() {
    if (!bleMgr || !bleMgr->isConnected()) {
        Serial.println("[Config] Cannot request motor config - not connected");
        return;
    }
    
    Serial.println("[Config] Requesting motor configuration...");
    bleMgr->sendCommand(COMM_GET_MCCONF);
}

void VescConfigManager::requestAppConfig() {
    if (!bleMgr || !bleMgr->isConnected()) {
        Serial.println("[Config] Cannot request app config - not connected");
        return;
    }
    
    Serial.println("[Config] Requesting app configuration...");
    bleMgr->sendCommand(COMM_GET_APPCONF);
}

// ----------------------------------------------------------------------------
// Parse Configuration Data
// Note: VESC config packets are complex and version-dependent.
// This is a simplified implementation that handles common parameters.
// ----------------------------------------------------------------------------

bool VescConfigManager::parseMotorConfig(const uint8_t* data, size_t length) {
    // MCCONF packet structure varies by firmware version
    // This is a simplified parser for common parameters
    
    if (length < 100) {
        Serial.printf("[Config] Motor config packet too short: %d bytes\n", length);
        return false;
    }
    
    Serial.printf("[Config] Parsing motor config: %d bytes\n", length);
    
    // The actual parsing would depend on the VESC firmware version
    // For now, we'll mark it as valid if we received data
    // A full implementation would need to handle multiple firmware versions
    
    motorConfig.valid = true;
    
    // In a full implementation, we would parse byte-by-byte based on the
    // VESC firmware's datatypes.h structure definition
    
    Serial.println("[Config] Motor config parsed (placeholder)");
    return true;
}

bool VescConfigManager::parseAppConfig(const uint8_t* data, size_t length) {
    if (length < 50) {
        Serial.printf("[Config] App config packet too short: %d bytes\n", length);
        return false;
    }
    
    Serial.printf("[Config] Parsing app config: %d bytes\n", length);
    
    appConfig.valid = true;
    
    Serial.println("[Config] App config parsed (placeholder)");
    return true;
}

// ----------------------------------------------------------------------------
// Write Configuration
// Note: Writing configuration requires building the complete config packet
// which is firmware-version dependent. This is a placeholder implementation.
// ----------------------------------------------------------------------------

bool VescConfigManager::writeMotorConfig(const VescMotorConfig& config) {
    if (!bleMgr || !bleMgr->isConnected()) {
        Serial.println("[Config] Cannot write motor config - not connected");
        return false;
    }
    
    Serial.println("[Config] Writing motor configuration...");
    
    // Building a complete MCCONF packet requires knowledge of the exact
    // firmware version and all parameters. This would be a large packet
    // (typically 200-400 bytes depending on version).
    
    // For safety, we would typically:
    // 1. Read the current config
    // 2. Modify only the changed parameters
    // 3. Write the complete config back
    
    // Placeholder - actual implementation would build the full packet
    Serial.println("[Config] Motor config write not fully implemented");
    
    return false;
}

bool VescConfigManager::writeAppConfig(const VescAppConfig& config) {
    if (!bleMgr || !bleMgr->isConnected()) {
        Serial.println("[Config] Cannot write app config - not connected");
        return false;
    }
    
    Serial.println("[Config] Writing app configuration...");
    
    // Similar to motor config - requires building complete packet
    Serial.println("[Config] App config write not fully implemented");
    
    return false;
}

// ----------------------------------------------------------------------------
// Get Configurations
// ----------------------------------------------------------------------------

const VescMotorConfig& VescConfigManager::getMotorConfig() {
    return motorConfig;
}

const VescAppConfig& VescConfigManager::getAppConfig() {
    return appConfig;
}

bool VescConfigManager::hasMotorConfig() {
    return motorConfig.valid;
}

bool VescConfigManager::hasAppConfig() {
    return appConfig.valid;
}

// ----------------------------------------------------------------------------
// JSON Serialization
// ----------------------------------------------------------------------------

String VescConfigManager::motorConfigToJson() {
    JsonDocument doc;
    
    doc["valid"] = motorConfig.valid;
    
    // Current limits
    JsonObject current = doc["current"].to<JsonObject>();
    current["max"] = motorConfig.l_current_max;
    current["min"] = motorConfig.l_current_min;
    current["in_max"] = motorConfig.l_in_current_max;
    current["in_min"] = motorConfig.l_in_current_min;
    current["abs_max"] = motorConfig.l_abs_current_max;
    
    // Voltage limits
    JsonObject voltage = doc["voltage"].to<JsonObject>();
    voltage["max"] = motorConfig.l_max_vin;
    voltage["min"] = motorConfig.l_min_vin;
    voltage["cut_start"] = motorConfig.l_battery_cut_start;
    voltage["cut_end"] = motorConfig.l_battery_cut_end;
    
    // RPM limits
    JsonObject rpm = doc["rpm"].to<JsonObject>();
    rpm["max"] = motorConfig.l_max_erpm;
    rpm["min"] = motorConfig.l_min_erpm;
    
    // Temperature limits
    JsonObject temp = doc["temperature"].to<JsonObject>();
    temp["fet_start"] = motorConfig.l_temp_fet_start;
    temp["fet_end"] = motorConfig.l_temp_fet_end;
    temp["motor_start"] = motorConfig.l_temp_motor_start;
    temp["motor_end"] = motorConfig.l_temp_motor_end;
    
    // FOC parameters
    JsonObject foc = doc["foc"].to<JsonObject>();
    foc["motor_r"] = motorConfig.foc_motor_r;
    foc["motor_l"] = motorConfig.foc_motor_l;
    foc["flux_linkage"] = motorConfig.foc_motor_flux_linkage;
    foc["current_kp"] = motorConfig.foc_current_kp;
    foc["current_ki"] = motorConfig.foc_current_ki;
    
    // Motor parameters
    doc["motor_poles"] = motorConfig.motor_poles;
    
    String output;
    serializeJson(doc, output);
    return output;
}

String VescConfigManager::appConfigToJson() {
    JsonDocument doc;
    
    doc["valid"] = appConfig.valid;
    
    // ADC settings
    JsonObject adc = doc["adc"].to<JsonObject>();
    adc["ctrl_type"] = appConfig.app_adc_ctrl_type;
    adc["hyst"] = appConfig.app_adc_hyst;
    adc["voltage_start"] = appConfig.app_adc_voltage_start;
    adc["voltage_end"] = appConfig.app_adc_voltage_end;
    adc["voltage_center"] = appConfig.app_adc_voltage_center;
    adc["inverted"] = appConfig.app_adc_voltage_inverted;
    
    // PPM settings
    JsonObject ppm = doc["ppm"].to<JsonObject>();
    ppm["ctrl_type"] = appConfig.app_ppm_ctrl_type;
    ppm["hyst"] = appConfig.app_ppm_hyst;
    ppm["pulse_start"] = appConfig.app_ppm_pulse_start;
    ppm["pulse_end"] = appConfig.app_ppm_pulse_end;
    ppm["pulse_center"] = appConfig.app_ppm_pulse_center;
    
    // Timeout
    JsonObject timeout = doc["timeout"].to<JsonObject>();
    timeout["msec"] = appConfig.timeout_msec;
    timeout["brake_current"] = appConfig.timeout_brake_current;
    
    String output;
    serializeJson(doc, output);
    return output;
}

// ----------------------------------------------------------------------------
// JSON Deserialization
// ----------------------------------------------------------------------------

bool VescConfigManager::motorConfigFromJson(const String& json) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, json);
    
    if (error) {
        Serial.printf("[Config] JSON parse error: %s\n", error.c_str());
        return false;
    }
    
    // Current limits
    if (doc["current"].is<JsonObject>()) {
        JsonObject current = doc["current"];
        if (current["max"].is<float>()) motorConfig.l_current_max = current["max"];
        if (current["min"].is<float>()) motorConfig.l_current_min = current["min"];
        if (current["in_max"].is<float>()) motorConfig.l_in_current_max = current["in_max"];
        if (current["in_min"].is<float>()) motorConfig.l_in_current_min = current["in_min"];
        if (current["abs_max"].is<float>()) motorConfig.l_abs_current_max = current["abs_max"];
    }
    
    // Voltage limits
    if (doc["voltage"].is<JsonObject>()) {
        JsonObject voltage = doc["voltage"];
        if (voltage["max"].is<float>()) motorConfig.l_max_vin = voltage["max"];
        if (voltage["min"].is<float>()) motorConfig.l_min_vin = voltage["min"];
        if (voltage["cut_start"].is<float>()) motorConfig.l_battery_cut_start = voltage["cut_start"];
        if (voltage["cut_end"].is<float>()) motorConfig.l_battery_cut_end = voltage["cut_end"];
    }
    
    // RPM limits
    if (doc["rpm"].is<JsonObject>()) {
        JsonObject rpm = doc["rpm"];
        if (rpm["max"].is<float>()) motorConfig.l_max_erpm = rpm["max"];
        if (rpm["min"].is<float>()) motorConfig.l_min_erpm = rpm["min"];
    }
    
    // Temperature limits
    if (doc["temperature"].is<JsonObject>()) {
        JsonObject temp = doc["temperature"];
        if (temp["fet_start"].is<float>()) motorConfig.l_temp_fet_start = temp["fet_start"];
        if (temp["fet_end"].is<float>()) motorConfig.l_temp_fet_end = temp["fet_end"];
        if (temp["motor_start"].is<float>()) motorConfig.l_temp_motor_start = temp["motor_start"];
        if (temp["motor_end"].is<float>()) motorConfig.l_temp_motor_end = temp["motor_end"];
    }
    
    // FOC parameters
    if (doc["foc"].is<JsonObject>()) {
        JsonObject foc = doc["foc"];
        if (foc["motor_r"].is<float>()) motorConfig.foc_motor_r = foc["motor_r"];
        if (foc["motor_l"].is<float>()) motorConfig.foc_motor_l = foc["motor_l"];
        if (foc["flux_linkage"].is<float>()) motorConfig.foc_motor_flux_linkage = foc["flux_linkage"];
        if (foc["current_kp"].is<float>()) motorConfig.foc_current_kp = foc["current_kp"];
        if (foc["current_ki"].is<float>()) motorConfig.foc_current_ki = foc["current_ki"];
    }
    
    // Motor parameters
    if (doc["motor_poles"].is<int>()) motorConfig.motor_poles = doc["motor_poles"];
    
    Serial.println("[Config] Motor config updated from JSON");
    return true;
}

bool VescConfigManager::appConfigFromJson(const String& json) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, json);
    
    if (error) {
        Serial.printf("[Config] JSON parse error: %s\n", error.c_str());
        return false;
    }
    
    // ADC settings
    if (doc["adc"].is<JsonObject>()) {
        JsonObject adc = doc["adc"];
        if (adc["ctrl_type"].is<int>()) appConfig.app_adc_ctrl_type = adc["ctrl_type"];
        if (adc["hyst"].is<float>()) appConfig.app_adc_hyst = adc["hyst"];
        if (adc["voltage_start"].is<float>()) appConfig.app_adc_voltage_start = adc["voltage_start"];
        if (adc["voltage_end"].is<float>()) appConfig.app_adc_voltage_end = adc["voltage_end"];
        if (adc["voltage_center"].is<float>()) appConfig.app_adc_voltage_center = adc["voltage_center"];
        if (adc["inverted"].is<bool>()) appConfig.app_adc_voltage_inverted = adc["inverted"];
    }
    
    // PPM settings
    if (doc["ppm"].is<JsonObject>()) {
        JsonObject ppm = doc["ppm"];
        if (ppm["ctrl_type"].is<int>()) appConfig.app_ppm_ctrl_type = ppm["ctrl_type"];
        if (ppm["hyst"].is<float>()) appConfig.app_ppm_hyst = ppm["hyst"];
        if (ppm["pulse_start"].is<float>()) appConfig.app_ppm_pulse_start = ppm["pulse_start"];
        if (ppm["pulse_end"].is<float>()) appConfig.app_ppm_pulse_end = ppm["pulse_end"];
        if (ppm["pulse_center"].is<float>()) appConfig.app_ppm_pulse_center = ppm["pulse_center"];
    }
    
    // Timeout
    if (doc["timeout"].is<JsonObject>()) {
        JsonObject timeout = doc["timeout"];
        if (timeout["msec"].is<float>()) appConfig.timeout_msec = timeout["msec"];
        if (timeout["brake_current"].is<float>()) appConfig.timeout_brake_current = timeout["brake_current"];
    }
    
    Serial.println("[Config] App config updated from JSON");
    return true;
}

// ----------------------------------------------------------------------------
// Build Config Packet Helper
// ----------------------------------------------------------------------------

void VescConfigManager::buildConfigPacket(uint8_t* buffer, size_t* length, 
                                           uint8_t command,
                                           const uint8_t* payload, 
                                           size_t payloadLen) {
    // Use VescProtocol's packet builder
    size_t idx = 0;
    size_t totalPayloadLen = 1 + payloadLen;  // command + payload
    
    if (totalPayloadLen <= 255) {
        buffer[idx++] = VESC_PACKET_START_SHORT;
        buffer[idx++] = (uint8_t)totalPayloadLen;
    } else {
        buffer[idx++] = VESC_PACKET_START_LONG;
        buffer[idx++] = (totalPayloadLen >> 8) & 0xFF;
        buffer[idx++] = totalPayloadLen & 0xFF;
    }
    
    buffer[idx++] = command;
    
    if (payload && payloadLen > 0) {
        memcpy(&buffer[idx], payload, payloadLen);
        idx += payloadLen;
    }
    
    size_t crcStartIdx = (totalPayloadLen <= 255) ? 2 : 3;
    uint16_t checksum = VescProtocol::crc16(&buffer[crcStartIdx], totalPayloadLen);
    buffer[idx++] = (checksum >> 8) & 0xFF;
    buffer[idx++] = checksum & 0xFF;
    buffer[idx++] = VESC_PACKET_STOP;
    
    *length = idx;
}
