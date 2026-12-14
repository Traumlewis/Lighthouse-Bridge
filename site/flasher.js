import { translations } from './translations.js?v=webflasher-11';
import { boardFamilies, validRsMatterParts } from './flash-layout.mjs?v=c6';
import { watchDeviceInfo, parseDeviceInfo } from './serial-info.mjs?v=local-mode-0.1.15';
import { parseMatterInfo } from './matter-info.mjs?v=0.1.29';

const $ = id => document.getElementById(id);
let selectedBoard='esp32',checkEpoch=0;
const boardManifest=()=>selectedBoard==='esp32'?'manifest.json':`rs-matter-${selectedBoard}-manifest.json`;
const supported = value => value === 'en' || value === 'de';
const languageKey = 'lighthouse-bridge.language';
let language = 'en', ready = false, version = '', loadState = 'checking';
let connection = null, starting = false, info = null, deviceInfo = null, usbState = 'usb_idle', timeout;
let detectedFamily='', detectState='', boardChosen=false;
const boardPrompt=new Option('', '');
boardPrompt.disabled=true;
boardPrompt.hidden=true;
const text = key => translations[language][key];

function render() {
  $('firmware-version').hidden = !version;
  $('firmware-version').textContent = version ? 'LH-Bridge ' + version : '';
  $('matter-load').textContent = text(loadState);
  $('matter-load').classList.toggle('error', loadState === 'unavailable');
  const wrongFamily=detectedFamily&&detectedFamily!==boardFamilies[selectedBoard];
  $('matter-install').disabled = !ready || !$('matter-confirm').checked || Boolean(connection) || starting || Boolean(wrongFamily);
  $('detect-esp').disabled = !navigator.serial || !window.isSecureContext || Boolean(connection) || starting;
  $('detect-status').hidden=!detectState;
  $('detect-status').textContent=detectState ? text(detectState).replace('{chip}',detectedFamily) : '';
  boardPrompt.textContent=text(detectState==='detect_unsupported'?'detect_unsupported':'detect_board_prompt').replace('{chip}',detectedFamily);
  $('rs-board').disabled=Boolean(connection)||starting||detectState==='detect_unsupported';
  $('matter-read').disabled = Boolean(connection) || starting;
  $('matter-stop').hidden = !connection;
  const usbText = {usb_idle:'matter_usb_idle',usb_wait:'matter_usb_wait',usb_timeout:'matter_usb_timeout'};
  $('matter-usb-status').textContent = text(usbText[usbState] || usbState);
  $('matter-access').hidden = !deviceInfo;
  $('matter-key').textContent = deviceInfo?.api_key || '';
  $('matter-ssid').textContent = deviceInfo?.setup_ssid || '';
  $('matter-url').hidden = !deviceInfo?.url;
  $('matter-url').href = deviceInfo?.url || '#';
  $('matter-url').textContent = deviceInfo?.url || '';
  $('matter-device').hidden = !info;
  if (!info) return;
  const stations = info.stations || (info.station_id ? [{id:info.station_id,name:info.station_name,
    reachable:info.reachable,observed_raw:info.observed_raw}] : []);
  $('matter-station').textContent = String(stations.length);
  $('matter-bridge').textContent = info.bridge_name || 'Lighthouse-Bridge';
  const list = $('matter-stations'); list.replaceChildren();
  for (const station of stations) {
    const item = document.createElement('li');
    item.textContent = `${station.id} · ${station.name} — ` + measurement(station);
    list.append(item);
  }
  $('matter-code').textContent = info.pairing_code || '—';
  $('matter-code').disabled = !info.pairing_code;
  const errors = {WAITING_WIFI:'matter_wait_wifi',LOCAL_MODE:'matter_local_mode'};
  $('matter-pair-state').textContent = info.error ? text(errors[info.error] || 'matter_device_error') + ' (' + info.error + ')' :
    text(info.paired ? 'matter_paired' : 'matter_enter_code');
  $('matter-measurement').textContent = stations.length ? '' : text('matter_no_station');
}
function measurement(station) {
  return text(!station.reachable ? 'matter_unavailable' : [1,8,9].includes(station.observed_raw) ? 'matter_starting' :
    station.observed_raw === 11 ? 'matter_on' : station.observed_raw === 0 ? 'matter_sleep' : station.observed_raw === 2 ? 'matter_standby' : 'matter_other');
}
function setLanguage(value, remember = false) {
  language = supported(value) ? value : 'en'; document.documentElement.lang = language; $('language').value = language;
  document.title = text('rs_matter_page_title');
  $('dashboard-demo').href = `demo/?lang=${language}`;
  document.querySelector('meta[name="description"]').content = text('rs_matter_description');
  document.querySelectorAll('[data-i18n]').forEach(node => { node.innerHTML = text(node.dataset.i18n); });
  document.querySelectorAll('[data-i18n-aria-label]').forEach(node => node.setAttribute('aria-label',text(node.dataset.i18nAriaLabel)));
  if (remember) {
    try { localStorage.setItem(languageKey, language); } catch (_) {}
    const url = new URL(location.href); url.searchParams.set('lang',language); history.replaceState(null,'',url);
  }
  render();
}
let saved;
try { saved = localStorage.getItem(languageKey); } catch (_) {}
const requested = new URL(location.href).searchParams.get('lang');
setLanguage(supported(requested) ? requested : saved);
$('language').addEventListener('change',() => setLanguage($('language').value,true));
$('matter-confirm').addEventListener('change',render);

async function check() {
  const epoch=++checkEpoch,board=selectedBoard;ready=false;version='';loadState='checking';$('matter-download').hidden=true;$('matter-ota').hidden=true;render();
  if(!board){loadState=detectState==='detect_unsupported'?'detect_empty':'detect_choose';render();return;}
  try {
    const response = await fetch(boardManifest(),{cache:'no-store'});
    if (!response.ok) throw new Error();
    const manifest = await response.json(), parts = manifest.builds?.[0]?.parts;
    if (manifest.builds?.length !== 1 || manifest.builds[0].chipFamily !== boardFamilies[board] ||
        !/^\d+\.\d+\.\d+$/.test(manifest.version) || !validRsMatterParts(parts,board)) throw new Error();
    await Promise.all(parts.map(async part => {
      const result = await fetch(new URL(part.path,response.url),{method:'HEAD',cache:'no-store'});
      if (!result.ok) throw new Error();
    }));
    if(epoch!==checkEpoch)return;
    $('matter-installer').setAttribute('manifest',boardManifest());
    const directory=board!=='esp32'?board+'/':'';
    version = manifest.version; ready = true; loadState = 'ready';
    $('matter-download').href = `firmware/rs-matter/${directory}lighthouse-bridge-${version}.zip`;
    $('matter-download').hidden = false;
    $('matter-ota').href = `firmware/rs-matter/${directory}lighthouse-bridge-${version}.lhota`;
    $('matter-ota').hidden = false;
  } catch (_) { if(epoch!==checkEpoch)return;loadState = 'unavailable'; }
  render();
}
import('./vendor/install-button.js').then(() => customElements.whenDefined('esp-web-install-button')).then(() => {
  $('matter-installer').hidden = false;
}).catch(() => { $('matter-module-error').hidden = false; });
$('rs-board').addEventListener('change',()=>{selectedBoard=$('rs-board').value;boardChosen=true;$('matter-confirm').checked=false;check();});
check();

function selectDetectedFamily(){
  const picker=$('rs-board');
  const candidates=Object.keys(boardFamilies).filter(board=>boardFamilies[board]===detectedFamily);
  detectState=candidates.length ? 'detect_found' : 'detect_unsupported';
  if(!boardChosen||!candidates.includes(selectedBoard)){
    selectedBoard=candidates.length===1 ? candidates[0] : '';
    boardChosen=false;
  }
  if(!boardPrompt.parentNode)picker.prepend(boardPrompt);
  for(const option of picker.options){
    if(option===boardPrompt)continue;
    option.disabled=option.hidden=!candidates.includes(option.value);
  }
  picker.value=selectedBoard;
  $('matter-confirm').checked=false;
  check();
}

$('detect-esp').addEventListener('click',async()=>{
  if(starting||connection||document.querySelector('ewt-install-dialog'))return;
  const previousState=detectState;
  starting=true;detectState='detect_wait';render();
  let transport,loader,port;
  try{
    port=await navigator.serial.requestPort();
    const {ESPLoader,Transport,resetDevice}=await import('./vendor/install-dialog-im156JnI.js');
    transport=new Transport(port);
    loader=new ESPLoader({transport,baudrate:115200,enableTracing:false});
    try{
      await loader.connect(undefined,3);
    }finally{
      if(port.readable){
        try{await resetDevice(transport,loader);}
        finally{await transport.disconnect();}
      }
    }
    detectedFamily=loader.chip.CHIP_NAME;
    selectDetectedFamily();
  }catch(error){
    detectState=error.name==='NotFoundError' ? previousState : 'detect_failed';
  }finally{starting=false;render();}
});

async function readInfo(knownPort) {
  if (connection || starting) return;
  if (!navigator.serial) { usbState = 'usb_unsupported'; render(); return; }
  starting = true; info = null; deviceInfo = null; usbState = 'usb_wait'; render();
  let ended = false;
  try {
    const port = knownPort || await navigator.serial.requestPort();
    const watcher = await watchDeviceInfo(port, value => {
      clearTimeout(timeout); if(value.kind==='access')deviceInfo=value.data;else info=value.data; usbState = 'usb_ready'; render();
    }, () => {
      ended = true; clearTimeout(timeout); connection = null; starting = false;
      if (usbState !== 'usb_timeout') usbState = info ? 'usb_disconnected' : 'usb_failed'; render();
    }, {parse:line=>{const access=parseDeviceInfo(line);if(access)return {kind:'access',data:access};const matter=parseMatterInfo(line);return matter?{kind:'matter',data:matter}:null;},query:'LH_INFO\nLH_MATTER_INFO\n'});
    if (!ended) connection = watcher;
    if (!info && !ended) timeout = setTimeout(() => { usbState = 'usb_timeout'; render(); connection?.stop(); },45000);
  } catch (error) { usbState = error.name === 'NotFoundError' ? 'usb_idle' : 'usb_failed'; }
  finally { starting = false; render(); }
}
$('matter-read').addEventListener('click',() => readInfo());
$('matter-stop').addEventListener('click',() => connection?.stop());
document.addEventListener('closed',event => {
  const dialog = event.target;
  if (dialog.localName === 'ewt-install-dialog' && dialog.port) {
    setTimeout(() => { if (!dialog.isConnected) readInfo(dialog.port); },700);
  }
});
$('matter-code').addEventListener('click',async () => {
  if (!info?.pairing_code) return;
  try {
    let copied = false;
    try { if (navigator.clipboard && window.isSecureContext) { await navigator.clipboard.writeText(info.pairing_code); copied = true; } } catch (_) {}
    if (!copied) {
      const field = document.createElement('textarea'); field.value = info.pairing_code;
      field.style.position = 'fixed'; field.style.opacity = '0'; document.body.append(field); field.select();
      const ok = document.execCommand('copy'); field.remove(); if (!ok) throw new Error();
    }
    $('matter-copy-status').textContent = text('matter_copied');
  } catch (_) { $('matter-copy-status').textContent = text('matter_copy_failed'); }
});

$('matter-key').addEventListener('click',async()=>{
 if(!deviceInfo?.api_key)return;
 try {
  let copied=false;
  try{if(navigator.clipboard&&window.isSecureContext){await navigator.clipboard.writeText(deviceInfo.api_key);copied=true;}}catch(_){}
  if(!copied){const input=document.createElement('textarea');input.value=deviceInfo.api_key;input.style.position='fixed';input.style.opacity='0';document.body.append(input);input.select();const ok=document.execCommand('copy');input.remove();if(!ok)throw new Error();}
  $('matter-copy-status').textContent=text('copied');
 }catch(_){$('matter-copy-status').textContent=text('matter_copy_failed');}
});
