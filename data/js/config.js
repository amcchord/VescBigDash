/* ============================================================================
   VESC Dashboard - Configuration Module
   Form handling, validation, and VESC communication
   ============================================================================ */

const Config = {
    // Original values for change detection
    originalMotorConfig: null,
    originalAppConfig: null,
    
    // Field mappings for motor config
    motorFields: {
        'l_current_max': { path: ['current', 'max'], min: 0, max: 500 },
        'l_current_min': { path: ['current', 'min'], min: -500, max: 0 },
        'l_in_current_max': { path: ['current', 'in_max'], min: 0, max: 500 },
        'l_in_current_min': { path: ['current', 'in_min'], min: -500, max: 0 },
        'l_abs_current_max': { path: ['current', 'abs_max'], min: 0, max: 1000 },
        'l_max_vin': { path: ['voltage', 'max'], min: 0, max: 100 },
        'l_min_vin': { path: ['voltage', 'min'], min: 0, max: 100 },
        'l_battery_cut_start': { path: ['voltage', 'cut_start'], min: 0, max: 100 },
        'l_battery_cut_end': { path: ['voltage', 'cut_end'], min: 0, max: 100 },
        'l_max_erpm': { path: ['rpm', 'max'], min: 0, max: 500000 },
        'l_min_erpm': { path: ['rpm', 'min'], min: -500000, max: 0 },
        'l_temp_fet_start': { path: ['temperature', 'fet_start'], min: 0, max: 150 },
        'l_temp_fet_end': { path: ['temperature', 'fet_end'], min: 0, max: 150 },
        'l_temp_motor_start': { path: ['temperature', 'motor_start'], min: 0, max: 200 },
        'l_temp_motor_end': { path: ['temperature', 'motor_end'], min: 0, max: 200 },
        'motor_poles': { path: ['motor_poles'], min: 2, max: 100 },
        'foc_motor_r': { path: ['foc', 'motor_r'], min: 0, max: 10 },
        'foc_motor_l': { path: ['foc', 'motor_l'], min: 0, max: 1 },
        'foc_motor_flux_linkage': { path: ['foc', 'flux_linkage'], min: 0, max: 10 },
        'foc_current_kp': { path: ['foc', 'current_kp'], min: 0, max: 10 },
        'foc_current_ki': { path: ['foc', 'current_ki'], min: 0, max: 10000 }
    },
    
    // Field mappings for app config
    appFields: {
        'app_adc_ctrl_type': { path: ['adc', 'ctrl_type'], min: 0, max: 10 },
        'app_adc_hyst': { path: ['adc', 'hyst'], min: 0, max: 1 },
        'app_adc_voltage_start': { path: ['adc', 'voltage_start'], min: 0, max: 5 },
        'app_adc_voltage_end': { path: ['adc', 'voltage_end'], min: 0, max: 5 },
        'app_adc_voltage_center': { path: ['adc', 'voltage_center'], min: 0, max: 5 },
        'app_adc_voltage_inverted': { path: ['adc', 'inverted'], type: 'boolean' },
        'app_ppm_ctrl_type': { path: ['ppm', 'ctrl_type'], min: 0, max: 10 },
        'app_ppm_hyst': { path: ['ppm', 'hyst'], min: 0, max: 1 },
        'app_ppm_pulse_start': { path: ['ppm', 'pulse_start'], min: 0.5, max: 3 },
        'app_ppm_pulse_end': { path: ['ppm', 'pulse_end'], min: 0.5, max: 3 },
        'app_ppm_pulse_center': { path: ['ppm', 'pulse_center'], min: 0.5, max: 3 },
        'timeout_msec': { path: ['timeout', 'msec'], min: 0, max: 60000 },
        'timeout_brake_current': { path: ['timeout', 'brake_current'], min: 0, max: 100 }
    },
    
    // Initialize configuration module
    init: function() {
        this.setupEventListeners();
        this.setupInputChangeTracking();
    },
    
    // Setup event listeners
    setupEventListeners: function() {
        const self = this;
        
        // Read motor config button
        const readMotorBtn = document.getElementById('readMotorConfig');
        if (readMotorBtn) {
            readMotorBtn.addEventListener('click', function() {
                self.readMotorConfig();
            });
        }
        
        // Read app config button
        const readAppBtn = document.getElementById('readAppConfig');
        if (readAppBtn) {
            readAppBtn.addEventListener('click', function() {
                self.readAppConfig();
            });
        }
        
        // Write motor config button
        const writeMotorBtn = document.getElementById('writeMotorConfig');
        if (writeMotorBtn) {
            writeMotorBtn.addEventListener('click', function() {
                self.writeMotorConfig();
            });
        }
        
        // Write app config button
        const writeAppBtn = document.getElementById('writeAppConfig');
        if (writeAppBtn) {
            writeAppBtn.addEventListener('click', function() {
                self.writeAppConfig();
            });
        }
        
        // Reboot VESC button
        const rebootBtn = document.getElementById('rebootVesc');
        if (rebootBtn) {
            rebootBtn.addEventListener('click', function() {
                Modal.show(
                    'Reboot VESC?',
                    'This will restart the VESC controller. Are you sure?',
                    function() {
                        self.rebootVesc();
                    }
                );
            });
        }
    },
    
    // Track input changes
    setupInputChangeTracking: function() {
        const self = this;
        
        // Motor config inputs
        Object.keys(this.motorFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (input) {
                input.addEventListener('input', function() {
                    self.markFieldChanged(this, 'motor', fieldId);
                });
            }
        });
        
        // App config inputs
        Object.keys(this.appFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (input) {
                input.addEventListener('input', function() {
                    self.markFieldChanged(this, 'app', fieldId);
                });
                input.addEventListener('change', function() {
                    self.markFieldChanged(this, 'app', fieldId);
                });
            }
        });
    },
    
    // Mark field as changed
    markFieldChanged: function(input, configType, fieldId) {
        const original = (configType === 'motor') ? this.originalMotorConfig : this.originalAppConfig;
        
        if (!original) {
            input.classList.remove('changed');
            return;
        }
        
        const fieldDef = (configType === 'motor') ? this.motorFields[fieldId] : this.appFields[fieldId];
        const originalValue = this.getNestedValue(original, fieldDef.path);
        
        let currentValue;
        if (input.type === 'checkbox') {
            currentValue = input.checked;
        } else {
            currentValue = parseFloat(input.value);
        }
        
        if (currentValue !== originalValue) {
            input.classList.add('changed');
        } else {
            input.classList.remove('changed');
        }
    },
    
    // Read motor config from VESC
    readMotorConfig: function() {
        const self = this;
        
        Toast.show('Requesting motor configuration...', 'info');
        
        // First request the config from VESC
        fetch('/api/config/motor/read', { method: 'POST' })
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data.success) {
                    // Wait a moment for VESC to respond, then fetch the config
                    setTimeout(function() {
                        self.fetchMotorConfig();
                    }, 500);
                } else {
                    Toast.show('Failed to request config: ' + (data.error || 'Unknown error'), 'error');
                }
            })
            .catch(function(error) {
                Toast.show('Error requesting config: ' + error.message, 'error');
            });
    },
    
    // Fetch motor config from server
    fetchMotorConfig: function() {
        const self = this;
        
        fetch('/api/config/motor')
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                self.originalMotorConfig = data;
                self.populateMotorConfigForm(data);
                
                // Hide config notice
                const notice = document.getElementById('configNotice');
                if (notice) {
                    notice.classList.add('hidden');
                }
                
                Toast.show('Motor configuration loaded', 'success');
            })
            .catch(function(error) {
                Toast.show('Error fetching config: ' + error.message, 'error');
            });
    },
    
    // Populate motor config form
    populateMotorConfigForm: function(config) {
        const self = this;
        
        Object.keys(this.motorFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.motorFields[fieldId];
            const value = self.getNestedValue(config, fieldDef.path);
            
            if (value !== undefined) {
                input.value = value;
                input.classList.remove('changed');
            }
        });
    },
    
    // Read app config from VESC
    readAppConfig: function() {
        const self = this;
        
        Toast.show('Requesting app configuration...', 'info');
        
        fetch('/api/config/app/read', { method: 'POST' })
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data.success) {
                    setTimeout(function() {
                        self.fetchAppConfig();
                    }, 500);
                } else {
                    Toast.show('Failed to request config: ' + (data.error || 'Unknown error'), 'error');
                }
            })
            .catch(function(error) {
                Toast.show('Error requesting config: ' + error.message, 'error');
            });
    },
    
    // Fetch app config from server
    fetchAppConfig: function() {
        const self = this;
        
        fetch('/api/config/app')
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                self.originalAppConfig = data;
                self.populateAppConfigForm(data);
                Toast.show('App configuration loaded', 'success');
            })
            .catch(function(error) {
                Toast.show('Error fetching config: ' + error.message, 'error');
            });
    },
    
    // Populate app config form
    populateAppConfigForm: function(config) {
        const self = this;
        
        Object.keys(this.appFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.appFields[fieldId];
            const value = self.getNestedValue(config, fieldDef.path);
            
            if (value !== undefined) {
                if (input.type === 'checkbox') {
                    input.checked = value;
                } else {
                    input.value = value;
                }
                input.classList.remove('changed');
            }
        });
    },
    
    // Write motor config to VESC
    writeMotorConfig: function() {
        const self = this;
        
        // Validate inputs
        if (!this.validateMotorConfig()) {
            return;
        }
        
        // Build config object
        const config = this.buildMotorConfigObject();
        
        Modal.show(
            'Write Motor Configuration?',
            'This will update the motor configuration on the VESC. Make sure the values are correct.',
            function() {
                self.sendMotorConfig(config);
            }
        );
    },
    
    // Validate motor config
    validateMotorConfig: function() {
        const self = this;
        let valid = true;
        
        Object.keys(this.motorFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.motorFields[fieldId];
            const value = parseFloat(input.value);
            
            if (isNaN(value)) {
                valid = false;
                Toast.show('Invalid value for ' + fieldId, 'error');
            } else if (value < fieldDef.min || value > fieldDef.max) {
                valid = false;
                Toast.show(fieldId + ' must be between ' + fieldDef.min + ' and ' + fieldDef.max, 'error');
            }
        });
        
        return valid;
    },
    
    // Build motor config object from form
    buildMotorConfigObject: function() {
        const self = this;
        const config = {
            current: {},
            voltage: {},
            rpm: {},
            temperature: {},
            foc: {}
        };
        
        Object.keys(this.motorFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.motorFields[fieldId];
            const value = parseFloat(input.value);
            
            self.setNestedValue(config, fieldDef.path, value);
        });
        
        return config;
    },
    
    // Send motor config to server
    sendMotorConfig: function(config) {
        const self = this;
        
        Toast.show('Writing motor configuration...', 'info');
        
        fetch('/api/config/motor', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify(config)
        })
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data.success) {
                    Toast.show('Motor configuration written successfully', 'success');
                    self.originalMotorConfig = config;
                    self.clearChangedMarkers('motor');
                } else {
                    Toast.show('Write failed: ' + (data.error || 'Unknown error'), 'warning');
                }
            })
            .catch(function(error) {
                Toast.show('Error writing config: ' + error.message, 'error');
            });
    },
    
    // Write app config to VESC
    writeAppConfig: function() {
        const self = this;
        
        if (!this.validateAppConfig()) {
            return;
        }
        
        const config = this.buildAppConfigObject();
        
        Modal.show(
            'Write App Configuration?',
            'This will update the app configuration on the VESC.',
            function() {
                self.sendAppConfig(config);
            }
        );
    },
    
    // Validate app config
    validateAppConfig: function() {
        const self = this;
        let valid = true;
        
        Object.keys(this.appFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.appFields[fieldId];
            
            if (fieldDef.type === 'boolean') return;
            
            const value = parseFloat(input.value);
            
            if (isNaN(value)) {
                valid = false;
                Toast.show('Invalid value for ' + fieldId, 'error');
            } else if (value < fieldDef.min || value > fieldDef.max) {
                valid = false;
                Toast.show(fieldId + ' must be between ' + fieldDef.min + ' and ' + fieldDef.max, 'error');
            }
        });
        
        return valid;
    },
    
    // Build app config object from form
    buildAppConfigObject: function() {
        const self = this;
        const config = {
            adc: {},
            ppm: {},
            timeout: {}
        };
        
        Object.keys(this.appFields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (!input) return;
            
            const fieldDef = self.appFields[fieldId];
            let value;
            
            if (input.type === 'checkbox') {
                value = input.checked;
            } else {
                value = parseFloat(input.value);
            }
            
            self.setNestedValue(config, fieldDef.path, value);
        });
        
        return config;
    },
    
    // Send app config to server
    sendAppConfig: function(config) {
        const self = this;
        
        Toast.show('Writing app configuration...', 'info');
        
        fetch('/api/config/app', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify(config)
        })
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data.success) {
                    Toast.show('App configuration written successfully', 'success');
                    self.originalAppConfig = config;
                    self.clearChangedMarkers('app');
                } else {
                    Toast.show('Write failed: ' + (data.error || 'Unknown error'), 'warning');
                }
            })
            .catch(function(error) {
                Toast.show('Error writing config: ' + error.message, 'error');
            });
    },
    
    // Reboot VESC
    rebootVesc: function() {
        Toast.show('Rebooting VESC...', 'info');
        
        fetch('/api/vesc/reboot', { method: 'POST' })
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data.success) {
                    Toast.show('Reboot command sent', 'success');
                } else {
                    Toast.show('Reboot failed: ' + (data.error || 'Unknown error'), 'error');
                }
            })
            .catch(function(error) {
                Toast.show('Error sending reboot: ' + error.message, 'error');
            });
    },
    
    // Clear changed markers
    clearChangedMarkers: function(configType) {
        const fields = (configType === 'motor') ? this.motorFields : this.appFields;
        
        Object.keys(fields).forEach(function(fieldId) {
            const input = document.getElementById(fieldId);
            if (input) {
                input.classList.remove('changed');
            }
        });
    },
    
    // Utility: Get nested value from object
    getNestedValue: function(obj, path) {
        let current = obj;
        for (let i = 0; i < path.length; i++) {
            if (current === undefined || current === null) {
                return undefined;
            }
            current = current[path[i]];
        }
        return current;
    },
    
    // Utility: Set nested value in object
    setNestedValue: function(obj, path, value) {
        let current = obj;
        for (let i = 0; i < path.length - 1; i++) {
            if (current[path[i]] === undefined) {
                current[path[i]] = {};
            }
            current = current[path[i]];
        }
        current[path[path.length - 1]] = value;
    }
};
