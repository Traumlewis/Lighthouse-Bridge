(() => {
  const started = Date.now();
  const version = () => document.getElementById('version-toggle').textContent.trim().split(' ').at(-1);
  const stationStates = { on: 11, sleep: 0, standby: 2, booting: 1, unknown: -1 };
  const names = ['Lighthouse 1', 'Lighthouse 2', 'Lighthouse 3', 'Lighthouse 4'];
  const stations = ['on', 'sleep', 'booting', 'unknown'].map((observed, index) => ({
    id: index + 1,
    name: names[index],
    mac: '02:00:00:00:00:0' + (index + 1),
    configured: true,
    reachable: observed !== 'unknown',
    observed,
    requested: null,
    off_state: index === 2 ? 'standby' : 'sleep',
    command_status: 'none',
    transitionAt: observed === 'booting' ? started + 7000 : 0,
  }));
  const network = {
    hostname: 'lighthouse-demo', ip: '192.0.2.1', network_mode: 'home',
    wifi_connected: true, alexa_protocol: 'matter', matter_ready: true,
  };
  let roomName = 'VR Demo';
  let scanAt = 0;
  let pairingUntil = 0;
  let stationInfoId = 0;

  const response = (data, status = 200) =>
    new Response(JSON.stringify(data), {status, headers: {'Content-Type': 'application/json'}});

  function status() {
    const now = Date.now();
    const uptime = now - started + 10000;
    const scanning = scanAt > now;
    return {
      ...network, version: version(), uptime_ms: uptime, scanning,
      scan_finished_ms: scanAt && !scanning ? scanAt - started + 10000 : 0,
      discovered: scanAt && !scanning ? stations.filter(station => station.reachable)
        .map(({name, mac, id}) => ({name, mac, rssi: -49 - id * 4})) : [],
      stations: stations.map(station => {
        if (station.transitionAt && now >= station.transitionAt) {
          station.observed = 'on';
          station.transitionAt = 0;
          if (station.requested === 'on') station.command_status = 'confirmed';
        }
        const {transitionAt, ...record} = station;
        return {...record, observed_raw: stationStates[record.observed],
          observed_ms: record.reachable ? uptime - 500 : 0,
          error: record.reachable ? '' : 'BLE_CONNECT_FAILED'};
      }),
    };
  }

  function power(data) {
    const targets = stations.filter(station => data.station === 'all' || station.id === data.station);
    if (!targets.length || !['on', 'off'].includes(data.state)) {
      return response({error: 'STATE_INVALID'}, 400);
    }
    for (const station of targets) {
      station.requested = data.state === 'on' ? 'on' : station.off_state;
      if (!station.reachable) {
        station.command_status = 'failed';
      } else if (data.state === 'on' && station.observed !== 'on') {
        station.observed = 'booting';
        station.transitionAt = Date.now() + 3000;
        station.command_status = 'verifying';
      } else {
        station.observed = station.requested;
        station.transitionAt = 0;
        station.command_status = 'confirmed';
      }
    }
    return response({accepted: true}, 202);
  }

  // This document has no backend. Unimplemented routes fail locally.
  window.fetch = async (input, options = {}) => {
    const url = new URL(input, location.href);
    const method = options.method ?? 'GET';
    if (url.origin !== location.origin) return response({error: 'NOT_FOUND'}, 404);

    if (method === 'GET') {
      switch (url.pathname) {
        case '/api/account':
          return response({...network, room_name: roomName, password_required: false});
        case '/api/status':
          return response(status());
        case '/api/matter': {
          const open = Date.now() < pairingUntil;
          return response({ready: true, paired: false, bridge_name: 'Lighthouse Bridge Demo',
            commissioning_open: open, pairing_code: open ? '0000-000-0000' : null});
        }
        case '/api/station-info':
          return response({job: stationInfoId, pending: false, info: {
            type: 'Lighthouse V2', name: 'LHB-DEMO-0' + stationInfoId, firmware: 'Demo',
            channel: stationInfoId, model: 'Demo', serial: 'DEMO-0' + stationInfoId,
          }});
      }
    }

    if (method === 'POST') {
      const data = JSON.parse(options.body ?? '{}');
      switch (url.pathname) {
        case '/api/refresh':
          return response({accepted: true}, 202);
        case '/api/power':
          return power(data);
        case '/api/scan':
          scanAt = Date.now() + 1500;
          return response({accepted: true}, 202);
        case '/api/matter/commissioning':
          pairingUntil = Date.now() + 15 * 60 * 1000;
          return response({accepted: true}, 202);
        case '/api/station-info':
          stationInfoId = data.id;
          return response({job: stationInfoId}, 202);
        case '/api/room':
          roomName = data.name;
          return response({name: roomName});
      }
    }
    return response({error: 'NOT_FOUND'}, 404);
  };

  document.addEventListener('DOMContentLoaded', () => {
    Object.assign(T.en, {
      demoLabel: 'Demo · Simulated devices', demoDebug: 'Debug details', demoBack: 'Back to WebFlasher',
      online: 'Simulated network', configuration: 'Bluetooth discovery',
      configHelp: 'Find the simulated stations.', scanHelp: 'Start a simulated Bluetooth scan.',
      note: 'Power, discovery and readings are simulated. The unavailable station stays offline.',
      matterHelp: 'Open a simulated pairing window to see how the dashboard displays a setup code.',
      matterOpen: 'Show example setup code',
      matterRestart: 'The example code cannot pair a device.',
      matterWindowOpen: 'Simulated pairing window is open.',
      matterWindowClosed: 'No example setup code is currently displayed.',
    });
    Object.assign(T.de, {
      demoLabel: 'Demo · Simulierte Geräte', demoDebug: 'Debug-Details', demoBack: 'Zum WebFlasher',
      online: 'Simuliertes Netzwerk', configuration: 'Bluetooth-Suche',
      configHelp: 'Suche nach simulierten Basisstationen.', scanHelp: 'Starte eine simulierte Bluetooth-Suche.',
      note: 'Schaltvorgänge, Suche und Messwerte sind simuliert. Die nicht erreichbare Station bleibt offline.',
      matterHelp: 'Öffne ein simuliertes Kopplungsfenster, um die Anzeige des Einrichtungscodes zu sehen.',
      matterOpen: 'Beispiel-Einrichtungscode anzeigen',
      matterRestart: 'Mit dem Beispielcode lässt sich kein Gerät koppeln.',
      matterWindowOpen: 'Das simulierte Kopplungsfenster ist geöffnet.',
      matterWindowClosed: 'Aktuell wird kein Beispiel-Einrichtungscode angezeigt.',
    });
    document.title = 'Lighthouse Bridge · Demo';
    document.getElementById('demo-back').href = `../?lang=${language}`;
    const debug = document.getElementById('demo-debug');
    debug.addEventListener('click', () => {
      // Reuse the dashboard's debug toggle and rendering.
      const toggle = document.getElementById('version-toggle');
      for (let click = 0; click < 3; click++) toggle.click();
    });
    const toggle = document.getElementById('version-toggle');
    new MutationObserver(() => debug.setAttribute('aria-pressed', toggle.getAttribute('aria-pressed')))
      .observe(toggle, {attributeFilter: ['aria-pressed']});
    setLanguage(language);
  });
})();
