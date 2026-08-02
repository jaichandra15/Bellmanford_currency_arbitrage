// Dashboard JavaScript for real-time updates

const API_BASE = window.location.origin;
const UPDATE_INTERVAL = 2000; // 2 seconds

let updateIntervalId = null;

// Initialize dashboard
document.addEventListener('DOMContentLoaded', () => {
    console.log('Dashboard initialized');
    updateStatus('connected');
    startUpdates();
});

function updateStatus(status) {
    const statusDot = document.getElementById('statusDot');
    const statusText = document.getElementById('statusText');
    
    statusDot.className = 'status-dot ' + status;
    statusText.textContent = status === 'connected' ? 'Connected' : 'Disconnected';
}

async function fetchAPI(endpoint) {
    try {
        const response = await fetch(`${API_BASE}/api${endpoint}`);
        if (!response.ok) {
            throw new Error(`HTTP error! status: ${response.status}`);
        }
        return await response.json();
    } catch (error) {
        console.error(`Error fetching ${endpoint}:`, error);
        updateStatus('disconnected');
        return null;
    }
}

async function updateDashboard() {
    try {
        // Update status
        updateStatus('connected');
        
        // Fetch graph state
        const graphData = await fetchAPI('/graph');
        if (graphData && !graphData.error) {
            console.log('Graph data received:', graphData);
            updateGraphStats(graphData);
            updateMarketTable(graphData);
            updateCurrenciesList(graphData);
        } else {
            console.warn('Graph data error:', graphData);
        }
        
        // Fetch arbitrage state
        const arbitrageData = await fetchAPI('/arbitrage');
        if (arbitrageData && !arbitrageData.error) {
            console.log('Arbitrage data received:', arbitrageData);
            updateArbitrageDisplay(arbitrageData);
        }
        
        // Update timestamp
        document.getElementById('lastUpdate').textContent = new Date().toLocaleTimeString();
    } catch (error) {
        console.error('Error updating dashboard:', error);
        updateStatus('disconnected');
    }
}

function updateGraphStats(data) {
    document.getElementById('nodeCount').textContent = data.nodes || 0;
    document.getElementById('edgeCount').textContent = data.edges ? data.edges.length : 0;
    document.getElementById('currencyCount').textContent = data.currencies ? data.currencies.length : 0;
}

function updateMarketTable(data) {
    const tbody = document.getElementById('marketTableBody');
    tbody.innerHTML = '';
    
    if (!data.edges || !Array.isArray(data.edges)) {
        return;
    }
    
    // Show first 20 edges
    const edgesToShow = data.edges.slice(0, 20);
    
    edgesToShow.forEach(edge => {
        const row = document.createElement('tr');
        row.innerHTML = `
            <td><strong>${edge.pair || 'N/A'}</strong></td>
            <td>${edge.rate ? edge.rate.toFixed(6) : 'N/A'}</td>
            <td>${edge.from || 'N/A'}</td>
            <td>${edge.to || 'N/A'}</td>
        `;
        tbody.appendChild(row);
    });
}

function updateCurrenciesList(data) {
    const list = document.getElementById('currenciesList');
    list.innerHTML = '';
    
    if (!data.currencies || !Array.isArray(data.currencies)) {
        return;
    }
    
    data.currencies.forEach(currency => {
        const badge = document.createElement('span');
        badge.className = 'currency-badge';
        badge.textContent = currency;
        list.appendChild(badge);
    });
    
    // Update graph info
    const graphInfo = document.getElementById('graphInfo');
    graphInfo.textContent = `Graph: ${data.nodes} nodes, ${data.edges ? data.edges.length : 0} edges`;
}

function updateArbitrageDisplay(data) {
    const card = document.getElementById('arbitrageCard');
    
    if (data.has_arbitrage && data.profit_percent) {
        card.style.display = 'block';
        document.getElementById('profitValue').textContent = 
            `${data.profit_percent.toFixed(4)}%`;
        document.getElementById('cycleDisplay').textContent = 
            data.cycle_str || 'Cycle detected';
        
        if (data.timestamp) {
            const date = new Date(data.timestamp);
            document.getElementById('arbitrageTimestamp').textContent = 
                `Detected at: ${date.toLocaleString()}`;
        }
    } else {
        card.style.display = 'none';
    }
}

function startUpdates() {
    // Initial update
    updateDashboard();
    
    // Set up periodic updates
    updateIntervalId = setInterval(updateDashboard, UPDATE_INTERVAL);
}

function stopUpdates() {
    if (updateIntervalId) {
        clearInterval(updateIntervalId);
        updateIntervalId = null;
    }
}

// Cleanup on page unload
window.addEventListener('beforeunload', () => {
    stopUpdates();
});

