// ============================================================================
// WiFi Management JavaScript
// ============================================================================

// State
let isScanning = false;
let scanPollInterval = null;

// DOM Elements
const statusDot = document.getElementById('statusDot');
const statusText = document.getElementById('statusText');
const scanBtn = document.getElementById('scanBtn');
const scanBtnText = document.getElementById('scanBtnText');
const scanSpinner = document.getElementById('scanSpinner');
const wifiMode = document.getElementById('wifiMode');
const wifiSSID = document.getElementById('wifiSSID');
const wifiIP = document.getElementById('wifiIP');
const wifiRSSI = document.getElementById('wifiRSSI');
const savedNetworks = document.getElementById('savedNetworks');
const availableNetworks = document.getElementById('availableNetworks');
const savedCount = document.getElementById('savedCount');
const availableCount = document.getElementById('availableCount');
const addNetworkBtn = document.getElementById('addNetworkBtn');
const addNetworkModal = document.getElementById('addNetworkModal');
const addNetworkForm = document.getElementById('addNetworkForm');
const modalCancel = document.getElementById('modalCancel');
const ssidInput = document.getElementById('ssidInput');
const passwordInput = document.getElementById('passwordInput');
const toastContainer = document.getElementById('toastContainer');

// ============================================================================
// Toast Notifications
// ============================================================================

function showToast(message, type = 'info') {
    const toast = document.createElement('div');
    toast.className = `toast toast-${type}`;
    toast.textContent = message;
    toastContainer.appendChild(toast);
    
    // Trigger animation
    setTimeout(() => toast.classList.add('show'), 10);
    
    // Remove after 3 seconds
    setTimeout(() => {
        toast.classList.remove('show');
        setTimeout(() => toast.remove(), 300);
    }, 3000);
}

// ============================================================================
// API Functions
// ============================================================================

async function fetchWifiStatus() {
    try {
        const response = await fetch('/api/wifi/status');
        const data = await response.json();
        updateStatusDisplay(data);
    } catch (error) {
        console.error('Failed to fetch WiFi status:', error);
        statusDot.className = 'status-dot disconnected';
        statusText.textContent = 'Error';
    }
}

async function fetchSavedNetworks() {
    try {
        const response = await fetch('/api/wifi/networks');
        const networks = await response.json();
        updateSavedNetworksList(networks);
    } catch (error) {
        console.error('Failed to fetch saved networks:', error);
    }
}

async function startScan() {
    if (isScanning) return;
    
    isScanning = true;
    updateScanButton(true);
    
    try {
        await fetch('/api/wifi/scan', { method: 'POST' });
        
        // Poll for results
        scanPollInterval = setInterval(async () => {
            const response = await fetch('/api/wifi/scan');
            const data = await response.json();
            
            if (!data.scanning) {
                clearInterval(scanPollInterval);
                scanPollInterval = null;
                isScanning = false;
                updateScanButton(false);
                updateAvailableNetworksList(data.networks);
            }
        }, 500);
        
        // Timeout after 15 seconds
        setTimeout(() => {
            if (scanPollInterval) {
                clearInterval(scanPollInterval);
                scanPollInterval = null;
                isScanning = false;
                updateScanButton(false);
                fetchScanResults();
            }
        }, 15000);
        
    } catch (error) {
        console.error('Failed to start scan:', error);
        isScanning = false;
        updateScanButton(false);
        showToast('Failed to start scan', 'error');
    }
}

async function fetchScanResults() {
    try {
        const response = await fetch('/api/wifi/scan');
        const data = await response.json();
        updateAvailableNetworksList(data.networks);
    } catch (error) {
        console.error('Failed to fetch scan results:', error);
    }
}

async function addNetwork(ssid, password) {
    try {
        const response = await fetch('/api/wifi/networks', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ ssid, password })
        });
        
        const result = await response.json();
        
        if (result.success) {
            showToast(`Network "${ssid}" saved`, 'success');
            fetchSavedNetworks();
            hideModal();
        } else {
            showToast(result.error || 'Failed to save network', 'error');
        }
    } catch (error) {
        console.error('Failed to add network:', error);
        showToast('Failed to save network', 'error');
    }
}

async function removeNetwork(ssid) {
    if (!confirm(`Remove "${ssid}" from saved networks?`)) return;
    
    try {
        const response = await fetch(`/api/wifi/networks?ssid=${encodeURIComponent(ssid)}`, {
            method: 'DELETE'
        });
        
        const result = await response.json();
        
        if (result.success) {
            showToast(`Network "${ssid}" removed`, 'success');
            fetchSavedNetworks();
        } else {
            showToast(result.error || 'Failed to remove network', 'error');
        }
    } catch (error) {
        console.error('Failed to remove network:', error);
        showToast('Failed to remove network', 'error');
    }
}

// ============================================================================
// UI Update Functions
// ============================================================================

function updateStatusDisplay(data) {
    if (data.isAP) {
        wifiMode.textContent = 'Access Point';
        statusDot.className = 'status-dot ap-mode';
        statusText.textContent = 'AP Mode';
    } else if (data.connected) {
        wifiMode.textContent = 'Station';
        statusDot.className = 'status-dot connected';
        statusText.textContent = 'Connected';
    } else {
        wifiMode.textContent = 'Disconnected';
        statusDot.className = 'status-dot disconnected';
        statusText.textContent = 'Disconnected';
    }
    
    wifiSSID.textContent = data.ssid || '--';
    wifiIP.textContent = data.ip || '--';
    
    if (data.rssi && data.rssi !== 0) {
        wifiRSSI.textContent = `${data.rssi} dBm`;
    } else {
        wifiRSSI.textContent = '--';
    }
}

function updateScanButton(scanning) {
    if (scanning) {
        scanBtnText.textContent = 'Scanning...';
        scanSpinner.classList.remove('hidden');
        scanBtn.disabled = true;
    } else {
        scanBtnText.textContent = 'Scan Networks';
        scanSpinner.classList.add('hidden');
        scanBtn.disabled = false;
    }
}

function updateSavedNetworksList(networks) {
    savedCount.textContent = networks.length;
    
    if (networks.length === 0) {
        savedNetworks.innerHTML = '<div class="empty-state">No saved networks</div>';
        return;
    }
    
    savedNetworks.innerHTML = networks.map(ssid => `
        <div class="network-item">
            <div class="network-info">
                <span class="network-name">${escapeHtml(ssid)}</span>
                <span class="network-saved">Saved</span>
            </div>
            <button class="btn btn-danger btn-small" onclick="removeNetwork('${escapeHtml(ssid)}')">
                Remove
            </button>
        </div>
    `).join('');
}

function updateAvailableNetworksList(networks) {
    availableCount.textContent = networks.length;
    
    if (networks.length === 0) {
        availableNetworks.innerHTML = '<div class="empty-state">No networks found</div>';
        return;
    }
    
    // Sort by signal strength
    networks.sort((a, b) => b.rssi - a.rssi);
    
    availableNetworks.innerHTML = networks.map(network => {
        const signalClass = getSignalClass(network.rssi);
        const lockIcon = network.secure ? '🔒' : '';
        
        return `
            <div class="network-item">
                <div class="network-info">
                    <span class="network-name">${escapeHtml(network.ssid)} ${lockIcon}</span>
                    <span class="network-signal ${signalClass}">${network.rssi} dBm</span>
                </div>
                <button class="btn btn-primary btn-small" onclick="showAddModal('${escapeHtml(network.ssid)}')">
                    Add
                </button>
            </div>
        `;
    }).join('');
}

function getSignalClass(rssi) {
    if (rssi > -50) return 'signal-excellent';
    if (rssi > -60) return 'signal-good';
    if (rssi > -70) return 'signal-fair';
    return 'signal-weak';
}

function escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
}

// ============================================================================
// Modal Functions
// ============================================================================

function showAddModal(prefillSsid = '') {
    ssidInput.value = prefillSsid;
    passwordInput.value = '';
    addNetworkModal.classList.add('show');
    
    if (prefillSsid) {
        passwordInput.focus();
    } else {
        ssidInput.focus();
    }
}

function hideModal() {
    addNetworkModal.classList.remove('show');
    addNetworkForm.reset();
}

// ============================================================================
// Event Listeners
// ============================================================================

scanBtn.addEventListener('click', startScan);

addNetworkBtn.addEventListener('click', () => showAddModal());

modalCancel.addEventListener('click', hideModal);

addNetworkModal.addEventListener('click', (e) => {
    if (e.target === addNetworkModal) {
        hideModal();
    }
});

addNetworkForm.addEventListener('submit', (e) => {
    e.preventDefault();
    const ssid = ssidInput.value.trim();
    const password = passwordInput.value;
    
    if (ssid) {
        addNetwork(ssid, password);
    }
});

// Close modal on Escape key
document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && addNetworkModal.classList.contains('show')) {
        hideModal();
    }
});

// ============================================================================
// Initialization
// ============================================================================

function init() {
    fetchWifiStatus();
    fetchSavedNetworks();
    
    // Refresh status every 5 seconds
    setInterval(fetchWifiStatus, 5000);
}

// Start when DOM is ready
document.addEventListener('DOMContentLoaded', init);
