/* ============================================================================
   VESC Dashboard - Main Application
   WebSocket handling, data buffering, and UI updates
   ============================================================================ */

// Application State
const App = {
    ws: null,
    wsReconnectTimer: null,
    wsReconnectDelay: 2000,
    isConnected: false,
    isPaused: false,
    
    // Data buffer for charts (stored in browser, not ESP32)
    dataBuffer: {
        timestamps: [],
        erpm: [],
        current: [],
        voltage: [],
        maxSamples: 600  // 60 seconds at 10Hz
    },
    
    // Last telemetry data
    lastTelemetry: null,
    
    // Initialize the application
    init: function() {
        this.setupTabs();
        this.setupWebSocket();
        this.setupEventListeners();
        this.startPollingFallback();
        
        // Initialize charts
        Charts.init();
        
        // Initialize config module
        Config.init();
        
        console.log('[App] Initialized');
    },
    
    // Tab Navigation
    setupTabs: function() {
        const tabs = document.querySelectorAll('.tab');
        tabs.forEach(function(tab) {
            tab.addEventListener('click', function() {
                const tabId = this.dataset.tab;
                
                // Update tab buttons
                tabs.forEach(function(t) {
                    t.classList.remove('active');
                });
                this.classList.add('active');
                
                // Update tab content
                document.querySelectorAll('.tab-content').forEach(function(content) {
                    content.classList.remove('active');
                });
                document.getElementById('tab-' + tabId).classList.add('active');
                
                // Resize charts when switching to dashboard tab
                if (tabId === 'dashboard') {
                    Charts.resize();
                }
            });
        });
    },
    
    // WebSocket Setup
    setupWebSocket: function() {
        const self = this;
        const wsUrl = 'ws://' + window.location.host + '/ws';
        
        try {
            self.ws = new WebSocket(wsUrl);
            
            self.ws.onopen = function() {
                console.log('[WS] Connected');
                self.isConnected = true;
                self.updateConnectionStatus(true);
                self.wsReconnectDelay = 2000;  // Reset reconnect delay
            };
            
            self.ws.onmessage = function(event) {
                try {
                    const message = JSON.parse(event.data);
                    self.handleMessage(message);
                } catch (e) {
                    console.error('[WS] Parse error:', e);
                }
            };
            
            self.ws.onclose = function() {
                console.log('[WS] Disconnected');
                self.isConnected = false;
                self.updateConnectionStatus(false);
                self.scheduleReconnect();
            };
            
            self.ws.onerror = function(error) {
                console.error('[WS] Error:', error);
                self.ws.close();
            };
        } catch (e) {
            console.error('[WS] Failed to create WebSocket:', e);
            self.scheduleReconnect();
        }
    },
    
    scheduleReconnect: function() {
        const self = this;
        if (self.wsReconnectTimer) {
            clearTimeout(self.wsReconnectTimer);
        }
        
        self.wsReconnectTimer = setTimeout(function() {
            console.log('[WS] Reconnecting...');
            self.setupWebSocket();
        }, self.wsReconnectDelay);
        
        // Exponential backoff up to 30 seconds
        self.wsReconnectDelay = Math.min(self.wsReconnectDelay * 1.5, 30000);
    },
    
    // Handle incoming messages
    handleMessage: function(message) {
        if (message.type === 'telemetry') {
            this.processTelemetry(message.data);
        } else if (message.type === 'status') {
            this.processStatus(message.data);
        } else if (message.type === 'pong') {
            // Heartbeat response
        }
    },
    
    // Process telemetry data
    processTelemetry: function(data) {
        this.lastTelemetry = data;
        
        // Update UI
        this.updateDashboard(data);
        
        // Add to buffer if not paused
        if (!this.isPaused) {
            this.addToBuffer(data);
            Charts.update(this.dataBuffer);
        }
    },
    
    // Add data to buffer
    addToBuffer: function(data) {
        const buffer = this.dataBuffer;
        const timestamp = data.timestamp / 1000;  // Convert to seconds
        
        buffer.timestamps.push(timestamp);
        buffer.erpm.push(data.rpm);
        buffer.current.push(data.currentIn);
        buffer.voltage.push(data.voltage);
        
        // Trim to max samples
        while (buffer.timestamps.length > buffer.maxSamples) {
            buffer.timestamps.shift();
            buffer.erpm.shift();
            buffer.current.shift();
            buffer.voltage.shift();
        }
    },
    
    // Update dashboard UI
    updateDashboard: function(data) {
        // Battery
        const batteryEl = document.getElementById('batteryPercent');
        const batteryFill = document.getElementById('batteryFill');
        if (batteryEl && batteryFill) {
            batteryEl.textContent = data.batteryPercent;
            batteryFill.style.width = data.batteryPercent + '%';
            if (data.batteryPercent < 20) {
                batteryFill.classList.add('low');
            } else {
                batteryFill.classList.remove('low');
            }
        }
        
        // Cell info
        const cellInfoEl = document.getElementById('cellInfo');
        if (cellInfoEl) {
            const cellVoltage = (data.voltage / data.cellCount).toFixed(2);
            cellInfoEl.textContent = data.cellCount + 'S @ ' + cellVoltage + 'V/cell';
        }
        
        // Voltage
        this.updateMetric('voltage', data.voltage.toFixed(1));
        
        // Current
        this.updateMetric('currentIn', data.currentIn.toFixed(1));
        
        // Peak current
        const peakEl = document.getElementById('peakCurrent');
        if (peakEl) {
            peakEl.textContent = data.peakCurrent.toFixed(1);
        }
        
        // Power
        const power = data.voltage * data.currentIn;
        this.updateMetric('power', Math.round(power));
        
        // ERPM - format large numbers
        let rpmDisplay = data.rpm;
        if (Math.abs(data.rpm) > 9999) {
            rpmDisplay = (data.rpm / 1000).toFixed(0) + 'k';
        }
        this.updateMetric('rpm', rpmDisplay);
        
        // Duty
        this.updateMetric('duty', (data.duty * 100).toFixed(0));
        
        // Input (PPM/ADC)
        this.updateInputDisplay(data);
        
        // mAh Used
        this.updateMetric('mahUsed', Math.round(data.ampHours * 1000));
        
        // Wh Used
        this.updateMetric('whUsed', data.wattHours.toFixed(1));
        
        // Temperatures (convert C to F)
        const tempFetF = this.celsiusToFahrenheit(data.tempFet);
        const tempMotorF = this.celsiusToFahrenheit(data.tempMotor);
        
        const tempFetEl = document.getElementById('tempFet');
        if (tempFetEl) {
            tempFetEl.textContent = Math.round(tempFetF);
            tempFetEl.className = 'metric-value';
            if (data.tempFet >= 90) {
                tempFetEl.classList.add('accent-red');
            } else if (data.tempFet >= 80) {
                tempFetEl.classList.add('accent-yellow');
            } else {
                tempFetEl.classList.add('accent-green');
            }
        }
        
        const tempMotorEl = document.getElementById('tempMotor');
        if (tempMotorEl) {
            tempMotorEl.textContent = Math.round(tempMotorF);
            tempMotorEl.className = 'metric-value';
            if (data.tempMotor >= 100) {
                tempMotorEl.classList.add('accent-yellow');
            }
        }
        
        // Warnings
        this.updateWarnings(data);
        
        // CPU Load
        this.updateCpuLoad(data.cpuLoad0, data.cpuLoad1);
    },
    
    updateMetric: function(id, value) {
        const el = document.getElementById(id);
        if (el) {
            el.textContent = value;
        }
    },
    
    // Update Input (PPM/ADC) display with throttle bar
    updateInputDisplay: function(data) {
        const labelEl = document.getElementById('inputLabel');
        const valueEl = document.getElementById('inputValue');
        const barFill = document.getElementById('inputBarFill');
        
        if (!labelEl || !valueEl || !barFill) return;
        
        let inputValue = 0;
        let inputType = 'Input';
        let hasValidInput = false;
        
        // Prefer PPM if valid, otherwise use ADC
        if (data.ppmValid) {
            inputValue = data.ppmValue;
            inputType = 'PPM';
            hasValidInput = true;
        } else if (data.adcValid) {
            inputValue = data.adcValue;
            inputType = 'ADC';
            hasValidInput = true;
        }
        
        labelEl.textContent = inputType;
        
        if (hasValidInput) {
            // Show percentage (-100% to +100%)
            const pctValue = Math.round(inputValue * 100);
            valueEl.textContent = pctValue;
            
            // Update bar fill
            // Bar goes from center (50%) outward
            // Positive values: bar extends right from center
            // Negative values: bar extends left from center
            if (inputValue >= 0) {
                // Forward: bar starts at center (50%), width = inputValue * 50%
                const width = inputValue * 50;
                barFill.style.left = '50%';
                barFill.style.width = width + '%';
                barFill.classList.remove('reverse');
            } else {
                // Reverse: bar ends at center, width = |inputValue| * 50%
                const width = Math.abs(inputValue) * 50;
                barFill.style.left = (50 - width) + '%';
                barFill.style.width = width + '%';
                barFill.classList.add('reverse');
            }
        } else {
            valueEl.textContent = '--';
            barFill.style.width = '0%';
        }
    },
    
    celsiusToFahrenheit: function(c) {
        return (c * 9 / 5) + 32;
    },
    
    // Update warning banner
    updateWarnings: function(data) {
        const banner = document.getElementById('warningBanner');
        const text = document.getElementById('warningText');
        
        if (!banner || !text) return;
        
        if (data.faultCode > 0) {
            text.textContent = 'FAULT: ' + data.faultString;
            banner.classList.add('show');
        } else if (data.tempFet >= 90) {
            text.textContent = 'WARNING: FET Temperature Critical!';
            banner.classList.add('show');
        } else if (data.tempFet >= 80) {
            text.textContent = 'WARNING: FET Temperature High';
            banner.classList.add('show');
        } else if (data.batteryPercent < 10) {
            text.textContent = 'WARNING: Battery Low!';
            banner.classList.add('show');
        } else {
            banner.classList.remove('show');
        }
    },
    
    // Update CPU load display
    updateCpuLoad: function(load0, load1) {
        const cpu0El = document.getElementById('cpuLoad0');
        const cpu1El = document.getElementById('cpuLoad1');
        
        if (cpu0El) {
            cpu0El.textContent = (load0 !== undefined && load0 !== null) ? load0 : '--';
            cpu0El.classList.remove('high', 'critical');
            if (load0 > 90) {
                cpu0El.classList.add('critical');
            } else if (load0 > 70) {
                cpu0El.classList.add('high');
            }
        }
        
        if (cpu1El) {
            cpu1El.textContent = (load1 !== undefined && load1 !== null) ? load1 : '--';
            cpu1El.classList.remove('high', 'critical');
            if (load1 > 90) {
                cpu1El.classList.add('critical');
            } else if (load1 > 70) {
                cpu1El.classList.add('high');
            }
        }
    },
    
    // Update connection status indicator
    updateConnectionStatus: function(connected) {
        const dot = document.getElementById('statusDot');
        const text = document.getElementById('statusText');
        
        if (dot && text) {
            if (connected) {
                dot.classList.add('connected');
                dot.classList.remove('connecting');
                text.textContent = 'Connected';
            } else {
                dot.classList.remove('connected');
                dot.classList.add('connecting');
                text.textContent = 'Reconnecting...';
            }
        }
    },
    
    processStatus: function(data) {
        const dot = document.getElementById('statusDot');
        const text = document.getElementById('statusText');
        
        if (dot && text) {
            if (data.connected) {
                dot.classList.add('connected');
                dot.classList.remove('connecting');
                text.textContent = data.deviceName || 'Connected';
            } else {
                dot.classList.remove('connected');
                text.textContent = data.state || 'Disconnected';
            }
        }
    },
    
    // Polling fallback when WebSocket is not available
    pollTimer: null,
    
    startPollingFallback: function() {
        const self = this;
        
        self.pollTimer = setInterval(function() {
            // Only poll if WebSocket is disconnected
            if (!self.isConnected) {
                self.pollTelemetry();
            }
        }, 200);
    },
    
    pollTelemetry: function() {
        const self = this;
        
        fetch('/api/telemetry')
            .then(function(response) {
                return response.json();
            })
            .then(function(data) {
                if (data && data.valid) {
                    self.processTelemetry(data);
                }
            })
            .catch(function(error) {
                // Silently fail - WebSocket will reconnect
            });
    },
    
    // Event Listeners
    setupEventListeners: function() {
        const self = this;
        
        // Chart window selector
        const chartWindowEl = document.getElementById('chartWindow');
        if (chartWindowEl) {
            chartWindowEl.addEventListener('change', function() {
                const seconds = parseInt(this.value);
                self.dataBuffer.maxSamples = seconds * 10;  // 10Hz sample rate
            });
        }
        
        // Pause button
        const pauseBtn = document.getElementById('pauseCharts');
        if (pauseBtn) {
            pauseBtn.addEventListener('click', function() {
                self.isPaused = !self.isPaused;
                const icon = document.getElementById('pauseIcon');
                if (self.isPaused) {
                    icon.textContent = '▶';
                    this.innerHTML = '<span id="pauseIcon">▶</span> Resume';
                } else {
                    icon.textContent = '⏸';
                    this.innerHTML = '<span id="pauseIcon">⏸</span> Pause';
                }
            });
        }
        
        // Export button
        const exportBtn = document.getElementById('exportData');
        if (exportBtn) {
            exportBtn.addEventListener('click', function() {
                self.exportToCSV();
            });
        }
        
        // Window resize
        window.addEventListener('resize', function() {
            Charts.resize();
        });
    },
    
    // Export data to CSV
    exportToCSV: function() {
        const buffer = this.dataBuffer;
        if (buffer.timestamps.length === 0) {
            Toast.show('No data to export', 'warning');
            return;
        }
        
        let csv = 'Timestamp,ERPM,Current (A),Voltage (V)\n';
        
        for (let i = 0; i < buffer.timestamps.length; i++) {
            csv += buffer.timestamps[i].toFixed(3) + ',';
            csv += buffer.erpm[i] + ',';
            csv += buffer.current[i].toFixed(2) + ',';
            csv += buffer.voltage[i].toFixed(2) + '\n';
        }
        
        const blob = new Blob([csv], { type: 'text/csv' });
        const url = window.URL.createObjectURL(blob);
        const a = document.createElement('a');
        a.href = url;
        a.download = 'vesc_data_' + new Date().toISOString().slice(0, 19).replace(/:/g, '-') + '.csv';
        a.click();
        window.URL.revokeObjectURL(url);
        
        Toast.show('Data exported successfully', 'success');
    }
};

// Toast notification system
const Toast = {
    container: null,
    
    init: function() {
        this.container = document.getElementById('toastContainer');
    },
    
    show: function(message, type) {
        if (!this.container) {
            this.init();
        }
        
        type = type || 'info';
        
        const toast = document.createElement('div');
        toast.className = 'toast ' + type;
        toast.textContent = message;
        
        this.container.appendChild(toast);
        
        // Auto remove after 4 seconds
        setTimeout(function() {
            toast.style.opacity = '0';
            toast.style.transform = 'translateX(100%)';
            setTimeout(function() {
                if (toast.parentNode) {
                    toast.parentNode.removeChild(toast);
                }
            }, 300);
        }, 4000);
    }
};

// Modal system
const Modal = {
    show: function(title, message, onConfirm) {
        const modal = document.getElementById('confirmModal');
        const titleEl = document.getElementById('modalTitle');
        const messageEl = document.getElementById('modalMessage');
        const confirmBtn = document.getElementById('modalConfirm');
        const cancelBtn = document.getElementById('modalCancel');
        
        titleEl.textContent = title;
        messageEl.textContent = message;
        modal.classList.add('show');
        
        const cleanup = function() {
            modal.classList.remove('show');
            confirmBtn.onclick = null;
            cancelBtn.onclick = null;
        };
        
        confirmBtn.onclick = function() {
            cleanup();
            if (onConfirm) {
                onConfirm();
            }
        };
        
        cancelBtn.onclick = function() {
            cleanup();
        };
    }
};

// Initialize when DOM is ready
document.addEventListener('DOMContentLoaded', function() {
    App.init();
});
