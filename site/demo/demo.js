(() => {
  const started = Date.now();
  const version = () => document.getElementById('version-toggle').textContent.trim().split(' ').at(-1);
  const stationStates = { on: 11, sleep: 0, standby: 2, booting: 1, unknown: -1 };
  const names = ['Lighthouse 1', 'Lighthouse 2', 'Lighthouse 3', 'Lighthouse 4'];
  const devices = ['on', 'sleep', 'booting', 'unknown'].map((observed, index) => ({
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
  let stations = devices.map(device => ({...device}));
  const network = {
    hostname: 'lighthouse-demo', ip: '192.0.2.1', network_mode: 'home',
    wifi_connected: true, alexa_protocol: 'matter', matter_ready: true,
  };
  let roomName = 'VR Demo';
  let scanAt = 0;
  let pairingUntil = 0;
  let stationInfoId = 0;
  let identifyId = 0;
  let signedIn = true;
  let username = '';
  let rememberSession = false;
  let apiKey = '000000000000000000000001';
  const resetKey = '000000000000000000000099';
  const pins = [25, 26, 27, 32, 33];
  let buttons = [{pin:25, action:'all_on'}, {pin:26, action:'all_off'}];
  const setupSsid = () => network.hostname + '-setup';

  const response = (data, status = 200) =>
    new Response(JSON.stringify(data), {status, headers: {'Content-Type': 'application/json'}});

  function status() {
    const now = Date.now();
    const uptime = now - started + 10000;
    const scanning = scanAt > now;
    return {
      ...network, version: version(), uptime_ms: uptime, scanning,
      scan_finished_ms: scanAt && !scanning ? scanAt - started + 10000 : 0,
      discovered: scanAt && !scanning ? devices.filter(station => station.reachable)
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
          error: record.configured && !record.reachable ? 'BLE_CONNECT_FAILED' : ''};
      }),
    };
  }

  function power(data) {
    const targets = stations.filter(station => station.configured &&
      (data.station === 'all' || station.id === data.station));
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

  function saveStations(entries) {
    const used = new Set(entries.map(entry => entry.id).filter(Boolean));
    stations = entries.map(entry => {
      let id = entry.id;
      if (!id) {
        id = 1;
        while (used.has(id)) id++;
        used.add(id);
      }
      const previous = stations.find(station => station.id === id && station.mac === entry.mac);
      const device = previous || devices.find(device => device.mac === entry.mac);
      return {
        ...device, ...entry, id, configured: Boolean(entry.mac),
        reachable: Boolean(device?.reachable), observed: device?.observed ?? 'unknown',
        transitionAt: device?.transitionAt ?? 0,
      };
    }).sort((a, b) => a.id - b.id);
    return response({stations: status().stations});
  }

  // This document has no backend. Unimplemented routes fail locally.
  window.fetch = async (input, options = {}) => {
    const url = new URL(input, location.href);
    const method = options.method ?? 'GET';
    if (url.origin !== location.origin) return response({error: 'NOT_FOUND'}, 404);
    if (url.pathname === '/api/login') {
      if (method === 'GET') return response({version:version(), password_set:false, username_enabled:Boolean(username)});
      signedIn = true;
      return response({password_required:false});
    }
    if (!signedIn) return response({error:'LOGIN_REQUIRED'}, 401);

    if (method === 'GET') {
      switch (url.pathname) {
        case '/api/account':
          return response({...network, room_name:roomName, password_required:false,
            username, username_enabled:Boolean(username), remember_session:rememberSession,
            api_key:apiKey, setup_ssid:setupSsid()});
        case '/api/status': {
          const data = status();
          if (url.searchParams.get('discovery') === '0') data.discovered = [];
          return response(data);
        }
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
        case '/api/buttons':
          return response({buttons, pins, wake_pins:pins});
        case '/api/identify':
          return response({job:identifyId, pending:false, error:''});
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
        case '/api/config':
          return saveStations(data.stations);
        case '/api/identify':
          identifyId++;
          return response({job:identifyId}, 202);
        case '/api/buttons':
          buttons = data.buttons;
          return response({saved:true});
        case '/api/device':
          network.hostname = data.name;
          return response({setup_ssid:setupSsid(), url:'http://' + network.hostname + '.local/'});
        case '/api/key':
          apiKey = (BigInt('0x' + apiKey) + 1n).toString(16).padStart(24, '0');
          return response({api_key:apiKey});
        case '/api/username':
          username = data.username_enabled ? data.username : '';
          rememberSession = Boolean(data.remember_session);
          return response({saved:true});
        case '/api/logout':
          signedIn = false;
          rememberSession = false;
          pairingUntil = 0;
          return response({ok:true});
        case '/api/password':
        case '/api/remote':
        case '/api/wifi':
          return response({ok:true});
        case '/api/maintenance':
          return response(data.action === 'factory_preview' ? {reset_key:resetKey} : {accepted:true});
      }
    }
    return response({error: 'NOT_FOUND'}, 404);
  };

  document.addEventListener('DOMContentLoaded', () => {
    Object.assign(T.en, {
      demoLabel: 'Demo · Simulated devices', demoDebug: 'Debug details', demoBack: 'Back to WebFlasher',
      online: 'Simulated network',
      note: 'Power, discovery and readings are simulated. The unavailable station stays offline.',
      matterHelp: 'Open a simulated pairing window to see how the dashboard displays a setup code.',
      matterOpen: 'Show example setup code',
      matterRestart: 'The example code cannot pair a device.',
      matterWindowOpen: 'Simulated pairing window is open.',
      matterWindowClosed: 'No example setup code is currently displayed.',
      matterSaved: 'Demo station assignments saved.',
      otaHelp: 'Try a simulated update. You can leave the file selection empty.',
      demoOtaDone: 'Simulated update complete.',
      demoRestart: 'Simulated restart complete.',
      demoWifi: 'Simulated Wi-Fi setup opened.',
      demoRemote: 'Remote Mode activation simulated.',
      demoReset: 'Restoring the example configuration…',
      loginTitle: 'Sign in to the demo',
      loginHelp: 'Use any example password to continue.',
      passwordHelp: 'Use an example password to try this form.',
    });
    Object.assign(T.de, {
      demoLabel: 'Demo · Simulierte Geräte', demoDebug: 'Debug-Details', demoBack: 'Zum WebFlasher',
      online: 'Simuliertes Netzwerk',
      note: 'Schaltvorgänge, Suche und Messwerte sind simuliert. Die nicht erreichbare Station bleibt offline.',
      matterHelp: 'Öffne ein simuliertes Kopplungsfenster, um die Anzeige des Einrichtungscodes zu sehen.',
      matterOpen: 'Beispiel-Einrichtungscode anzeigen',
      matterRestart: 'Mit dem Beispielcode lässt sich kein Gerät koppeln.',
      matterWindowOpen: 'Das simulierte Kopplungsfenster ist geöffnet.',
      matterWindowClosed: 'Aktuell wird kein Beispiel-Einrichtungscode angezeigt.',
      matterSaved: 'Demo-Zuweisungen gespeichert.',
      otaHelp: 'Probiere ein simuliertes Update aus. Die Dateiauswahl ist optional.',
      demoOtaDone: 'Simuliertes Update abgeschlossen.',
      demoRestart: 'Simulierter Neustart abgeschlossen.',
      demoWifi: 'Simulierte WLAN-Einrichtung geöffnet.',
      demoRemote: 'Aktivierung des Remote-Modus simuliert.',
      demoReset: 'Die Beispielkonfiguration wird wiederhergestellt …',
      loginTitle: 'Bei der Demo anmelden',
      loginHelp: 'Verwende ein beliebiges Beispielpasswort.',
      passwordHelp: 'Verwende ein Beispielpasswort, um das Formular auszuprobieren.',
    });
    document.title = 'Lighthouse Bridge · Demo';
    const updateBackLink = () => { document.getElementById('demo-back').href = `../?lang=${language}`; };
    updateBackLink();
    document.getElementById('language').addEventListener('change', updateBackLink);
    const restartMessages = {
      wifiStarted:'demoWifi', remoteAccepted:'demoRemote',
      restartAccepted:'demoRestart', resetAccepted:'demoReset',
    };
    holdNetworkRestart = key => {
      message(() => t(restartMessages[key]));
      if (key === 'resetAccepted') setTimeout(() => location.reload(), 700);
    };
    waitForBridgeRestart = async () => {};
    document.getElementById('login-password').placeholder = 'demo';
    document.getElementById('login-form').autocomplete = 'off';
    document.getElementById('login-password').autocomplete = 'off';
    document.getElementById('ota-file').required = false;
    document.getElementById('ota-form').addEventListener('submit', event => {
      event.preventDefault();
      event.stopImmediatePropagation();
      if (!current || otaBusy) return;
      const progress = document.getElementById('ota-progress');
      const status = document.getElementById('ota-status');
      otaBusy = true;
      render(current);
      progress.value = 0;
      progress.hidden = false;
      status.textContent = t('otaUploading');
      const timer = setInterval(() => {
        progress.value += 25;
        if (progress.value < 100) return;
        clearInterval(timer);
        otaBusy = false;
        status.textContent = t('demoOtaDone');
        if (current) render(current);
      }, 250);
    }, {capture:true});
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
