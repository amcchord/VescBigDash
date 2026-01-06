/* ============================================================================
   VESC Dashboard - Charts Module
   uPlot time-series charts for ERPM, Current, and Voltage
   ============================================================================ */

const Charts = {
    charts: {
        erpm: null,
        current: null,
        voltage: null
    },
    
    // Chart color configuration
    colors: {
        erpm: '#00ddff',      // Cyan
        current: '#00ff88',   // Green
        voltage: '#ffcc00',   // Yellow
        grid: '#2a2a3a',
        text: '#a0a0b0',
        axis: '#606070'
    },
    
    // Initialize all charts
    init: function() {
        this.createErpmChart();
        this.createCurrentChart();
        this.createVoltageChart();
    },
    
    // Common chart options
    getBaseOpts: function(container, title, color, yRange) {
        const self = this;
        const el = document.getElementById(container);
        if (!el) return null;
        
        const width = el.clientWidth;
        const height = el.clientHeight;
        
        return {
            width: width,
            height: height,
            cursor: {
                show: true,
                drag: {
                    x: false,
                    y: false
                }
            },
            scales: {
                x: {
                    time: false
                },
                y: {
                    auto: yRange ? false : true,
                    range: yRange || null
                }
            },
            axes: [
                {
                    stroke: self.colors.axis,
                    grid: {
                        stroke: self.colors.grid,
                        width: 1
                    },
                    ticks: {
                        stroke: self.colors.grid,
                        width: 1
                    },
                    values: function(u, vals) {
                        return vals.map(function(v) {
                            return v.toFixed(0) + 's';
                        });
                    }
                },
                {
                    stroke: self.colors.axis,
                    grid: {
                        stroke: self.colors.grid,
                        width: 1
                    },
                    ticks: {
                        stroke: self.colors.grid,
                        width: 1
                    },
                    size: 50
                }
            ],
            series: [
                {},
                {
                    stroke: color,
                    width: 2,
                    fill: self.hexToRgba(color, 0.1)
                }
            ]
        };
    },
    
    // Create ERPM chart
    createErpmChart: function() {
        const opts = this.getBaseOpts('chartErpm', 'ERPM', this.colors.erpm);
        if (!opts) return;
        
        // Custom y-axis formatter for ERPM
        opts.axes[1].values = function(u, vals) {
            return vals.map(function(v) {
                if (Math.abs(v) >= 1000) {
                    return (v / 1000).toFixed(0) + 'k';
                }
                return v.toFixed(0);
            });
        };
        
        const data = [[], []];
        this.charts.erpm = new uPlot(opts, data, document.getElementById('chartErpm'));
    },
    
    // Create Current chart
    createCurrentChart: function() {
        const opts = this.getBaseOpts('chartCurrent', 'Current', this.colors.current);
        if (!opts) return;
        
        opts.axes[1].values = function(u, vals) {
            return vals.map(function(v) {
                return v.toFixed(1) + 'A';
            });
        };
        
        const data = [[], []];
        this.charts.current = new uPlot(opts, data, document.getElementById('chartCurrent'));
    },
    
    // Create Voltage chart
    createVoltageChart: function() {
        const opts = this.getBaseOpts('chartVoltage', 'Voltage', this.colors.voltage);
        if (!opts) return;
        
        opts.axes[1].values = function(u, vals) {
            return vals.map(function(v) {
                return v.toFixed(1) + 'V';
            });
        };
        
        const data = [[], []];
        this.charts.voltage = new uPlot(opts, data, document.getElementById('chartVoltage'));
    },
    
    // Update all charts with new data
    update: function(buffer) {
        if (buffer.timestamps.length < 2) return;
        
        // Normalize timestamps to be relative (seconds from start)
        const startTime = buffer.timestamps[0];
        const relativeTimestamps = buffer.timestamps.map(function(t) {
            return t - startTime;
        });
        
        // Update ERPM chart
        if (this.charts.erpm) {
            this.charts.erpm.setData([relativeTimestamps, buffer.erpm]);
        }
        
        // Update Current chart
        if (this.charts.current) {
            this.charts.current.setData([relativeTimestamps, buffer.current]);
        }
        
        // Update Voltage chart
        if (this.charts.voltage) {
            this.charts.voltage.setData([relativeTimestamps, buffer.voltage]);
        }
    },
    
    // Resize all charts
    resize: function() {
        const self = this;
        
        Object.keys(this.charts).forEach(function(key) {
            const chart = self.charts[key];
            if (!chart) return;
            
            const containerId = 'chart' + key.charAt(0).toUpperCase() + key.slice(1);
            const container = document.getElementById(containerId);
            if (!container) return;
            
            const width = container.clientWidth;
            const height = container.clientHeight;
            
            if (width > 0 && height > 0) {
                chart.setSize({ width: width, height: height });
            }
        });
    },
    
    // Clear all chart data
    clear: function() {
        const self = this;
        const emptyData = [[], []];
        
        Object.keys(this.charts).forEach(function(key) {
            if (self.charts[key]) {
                self.charts[key].setData(emptyData);
            }
        });
    },
    
    // Utility: Convert hex to rgba
    hexToRgba: function(hex, alpha) {
        const r = parseInt(hex.slice(1, 3), 16);
        const g = parseInt(hex.slice(3, 5), 16);
        const b = parseInt(hex.slice(5, 7), 16);
        return 'rgba(' + r + ', ' + g + ', ' + b + ', ' + alpha + ')';
    }
};
