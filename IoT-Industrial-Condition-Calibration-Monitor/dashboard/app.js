// ICCM live dashboard. Requires a Mosquitto listener with WebSockets enabled,
// e.g. in /etc/mosquitto/conf.d/iccm.conf:
//   listener 9001
//   protocol websockets
// Loads the Eclipse Paho MQTT-over-WebSockets client from a CDN.

const params = new URLSearchParams(window.location.search);
const BROKER_HOST = params.get('host') || window.location.hostname || 'localhost';
const BROKER_WS_PORT = parseInt(params.get('wsport') || '9001', 10);
const DEVICE_ID = params.get('device') || 'bbb-iccm-01';

const el = (id) => document.getElementById(id);

function appendLog(line) {
  const log = el('log');
  const ts = new Date().toLocaleTimeString();
  log.innerHTML += `[${ts}] ${line}\n`;
  log.scrollTop = log.scrollHeight;
}

function setBanner(text, cls) {
  const banner = el('status-banner');
  banner.textContent = text;
  banner.className = cls;
}

function updateTelemetry(t) {
  el('vib').textContent = t.vibration_peak_g.toFixed(2) + ' g';
  el('volt').textContent = t.voltage_v.toFixed(2) + ' V';
  el('temp').textContent = t.temperature_c.toFixed(1) + ' C';
  el('humidity').textContent = t.humidity_percent.toFixed(0) + ' %';
  el('lastupdate').textContent = t.timestamp_iso || new Date(t.timestamp * 1000).toLocaleTimeString();

  if (t.alarm) {
    setBanner('ALARM: ' + t.alarm_type, 'status-alarm');
  } else {
    setBanner('SYSTEM OPERATIONAL', 'status-normal');
  }
}

function connect() {
  const clientId = 'iccm-dashboard-' + Math.random().toString(16).slice(2);
  const client = new Paho.Client(BROKER_HOST, BROKER_WS_PORT, clientId);

  client.onConnectionLost = (resp) => {
    setBanner('MQTT DISCONNECTED', 'status-offline');
    appendLog('Connection lost: ' + resp.errorMessage);
    setTimeout(connect, 3000);
  };

  client.onMessageArrived = (msg) => {
    const topic = msg.destinationName;
    try {
      const payload = JSON.parse(msg.payloadString);
      if (topic.endsWith('/telemetry')) {
        updateTelemetry(payload);
      } else if (topic.endsWith('/alarm')) {
        appendLog(`ALARM EVENT: ${payload.type} value=${payload.value} threshold=${payload.threshold}`);
      } else if (topic.endsWith('/status')) {
        appendLog(`Device status: ${msg.payloadString}`);
        if (msg.payloadString === 'offline') setBanner('DEVICE OFFLINE', 'status-offline');
      }
    } catch (e) {
      appendLog('Bad payload on ' + topic);
    }
  };

  client.connect({
    onSuccess: () => {
      appendLog('Connected to broker ' + BROKER_HOST + ':' + BROKER_WS_PORT);
      client.subscribe(`iccm/${DEVICE_ID}/#`);
    },
    onFailure: (e) => {
      appendLog('Connect failed: ' + e.errorMessage);
      setTimeout(connect, 3000);
    },
    useSSL: false
  });
}

window.addEventListener('load', () => {
  el('device-id').textContent = DEVICE_ID;
  connect();
});
