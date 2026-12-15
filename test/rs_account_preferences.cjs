// Exercise the real rs dashboard: account settings, mobile discovery and OFF choices.
const {chromium}=require('playwright'),fs=require('node:fs'),zlib=require('node:zlib'),assert=require('node:assert/strict');
const header=fs.readFileSync('.pio/rs-matter-sketch/RsMatter/web_ui_gzip.h','utf8');
const html=zlib.gunzipSync(Buffer.from(header.split('{')[1].split('}')[0].split(',').map(Number))).toString();
(async()=>{const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',headless:true,args:['--no-sandbox']});try{
for(const lang of ['en','de']){const context=await browser.newContext({viewport:{width:390,height:1100},isMobile:true,hasTouch:true});const page=await context.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message));
let signed=false,bootstrap=true,enabled=false,remembered=false,bootId='initial',name='',key='111111111111111111111111',password='bootstrap key',failName=false,failKey=false;const calls=[];
const stations=[1,2].map(id=>({id,name:'Alexa name '+id,mac:'02:00:00:00:00:0'+id,configured:true,off_state:'sleep',observed:'sleep',observed_raw:0,observed_ms:89000,reachable:true,command_status:'none'}));
let abortDiscovery=false;
const status={scan_finished_ms:88000,version:'0.1.85',alexa_protocol:'matter',matter_ready:true,matter_paired:true,wifi_connected:true,uptime_ms:90000,stations,discovered:[{name:'Previous result',mac:'02:00:00:00:10:03',rssi:-55}]};
await page.route('http://bridge.test/**',async route=>{const r=route.request(),url=new URL(r.url()),p=url.pathname,body=r.method()==='POST'?r.postDataJSON():null;const discovery=url.searchParams.get('discovery'),details=url.searchParams.get('details');calls.push({p,method:r.method(),body,discovery,details});if(p==='/')return route.fulfill({contentType:'text/html',body:html});
if(p==='/api/login'&&r.method()==='GET')return route.fulfill({json:{username_enabled:!bootstrap&&enabled,password_set:!bootstrap}});
if(p==='/api/login'){if(body.password!==password||(!bootstrap&&enabled&&body.username!==name))return route.fulfill({status:401,json:{error:'LOGIN_FAILED'}});signed=true;return route.fulfill({json:{password_required:bootstrap}});}
if(!signed)return route.fulfill({status:401,json:{error:'LOGIN_REQUIRED'}});
if(p==='/api/account')return route.fulfill({json:{password_required:bootstrap,api_key:bootstrap?undefined:key,alexa_protocol:'matter',matter_ready:true,username_enabled:enabled,username:name,remember_session:remembered,boot_id:bootId}});
if(p==='/api/password'){password=body.password;bootstrap=false;return route.fulfill({json:{saved:true}});}
if(p==='/api/status'&&discovery!=='0'&&abortDiscovery){abortDiscovery=false;return route.abort();}
if(p==='/api/status')return route.fulfill({json:discovery==='0'?{...status,discovered:[]}:status});
if(p==='/api/username'){if(failName)return route.fulfill({status:500,json:{error:'SAVE_FAILED'}});enabled=body.username_enabled;name=enabled?body.username:'';remembered=body.remember_session;return route.fulfill({json:{saved:true}});}
if(p==='/api/maintenance'){bootId='restarted';signed=remembered;return route.fulfill({status:202,json:{restarting:true}});}
if(p==='/api/key'){assert.deepEqual(body,{confirm:true});if(failKey)return route.fulfill({status:500,json:{error:'SAVE_FAILED'}});key='222222222222222222222222';return route.fulfill({json:{api_key:key}});}
if(p==='/api/scan'){status.discovered=[{name:'Discovered A',mac:'02:00:00:00:10:01',rssi:-50},{name:'Discovered B',mac:'02:00:00:00:10:02',rssi:-60}];status.scan_finished_ms=90001;return route.fulfill({status:202,json:{accepted:true}});}
if(p==='/api/config'){body.stations.forEach((s,i)=>Object.assign(stations[i],s));return route.fulfill({json:{saved:true,stations:body.stations}});}
if(p==='/api/logout'){signed=false;remembered=false;return route.fulfill({json:{logged_out:true}});}
if(['/api/refresh','/api/power'].includes(p))return route.fulfill({status:202,json:{accepted:true}});
return route.fulfill({status:404,json:{error:'NOT_FOUND'}});});
await page.goto('http://bridge.test/?lang='+lang);await page.locator('#login-panel').waitFor({state:'visible'});await page.locator('#login-help').waitFor({state:'visible'});assert.match(await page.locator('#login-help').textContent(),lang==='en'?/API key/:/API-Schlüssel/);await page.waitForFunction(()=>!loggedIn);assert.equal(await page.locator('#login-username-label').isHidden(),true);assert.equal((await page.locator('#login-panel').innerText()).includes('admin'),false);
await page.locator('#login-password').fill(password);await page.locator('#login-form button').click();await page.locator('#password-panel').waitFor({state:'visible'});
assert.equal(await page.locator('#language').isHidden(),true);
await page.locator('#new-password').fill('own test password');await page.locator('#confirm-password').fill('own test password');await page.locator('#password-form button[type=submit]').click();await page.waitForFunction(()=>current?.stations?.length===2&&!polling);
assert.equal(calls.find(c=>c.p==='/api/status').details,'0');
assert.equal(await page.locator('#refresh').isHidden(),true);assert.equal(await page.locator('#station-id-1').isHidden(),true);assert.equal(await page.locator('#mac-1').isHidden(),true);assert.equal(await page.locator('#status-1').isHidden(),true);
const readsBeforeDebug=calls.filter(c=>c.p==='/api/refresh').length;const normalHeight=await page.locator('#card-1').evaluate(n=>n.getBoundingClientRect().height);
const debugStatus=page.waitForResponse(r=>{const url=new URL(r.url());return url.pathname==='/api/status'&&!url.searchParams.has('details');});
for(let i=0;i<3;i++)await page.locator('#version-toggle').click();await page.waitForFunction(()=>debugEnabled);
await debugStatus;
assert.equal(await page.locator('#refresh').isVisible(),true);assert.equal(calls.filter(c=>c.p==='/api/refresh').length,readsBeforeDebug,'debug toggling must not queue reads');assert.equal(await page.locator('#station-id-1').isVisible(),true);assert.equal(await page.locator('#mac-1').isVisible(),true);assert.ok(await page.locator('#card-1').evaluate(n=>n.getBoundingClientRect().height)>normalHeight);
assert.equal(await page.locator('#card-1').evaluate(n=>n.querySelector('h2').compareDocumentPosition(n.querySelector('.slot'))&Node.DOCUMENT_POSITION_FOLLOWING),4);
for(let i=0;i<3;i++)await page.locator('#version-toggle').click();await page.waitForFunction(()=>!debugEnabled);assert.equal(await page.locator('#refresh').isHidden(),true);assert.equal(await page.locator('#card-1').evaluate(n=>n.getBoundingClientRect().height),normalHeight);
assert.ok(calls.filter(c=>c.p==='/api/status').every(c=>c.discovery==='0'));
await page.locator('#configuration').evaluate(n=>n.open=true);
await page.waitForFunction(()=>document.querySelector('#edit-discovered-1').options.length===2);
assert.equal(calls.filter(c=>c.p==='/api/scan').length,0);
const discoveryReads=()=>calls.filter(c=>c.p==='/api/status'&&c.discovery!=='0').length;
const poll=async()=>{await page.waitForFunction(()=>!polling);await page.evaluate(()=>refresh());};
await poll();await poll();
assert.equal(discoveryReads(),1);
status.scanning=true;await poll();assert.equal(discoveryReads(),1);
status.scanning=false;status.scan_finished_ms=89000;status.discovered=[];
abortDiscovery=true;await poll();assert.equal(discoveryReads(),2);
assert.equal(await page.evaluate(()=>current.discoveryError==='NETWORK_ERROR'&&$('connection').textContent!==t('offline')),true);
await poll();await poll();assert.equal(discoveryReads(),3);
assert.equal(await page.evaluate(()=>!!current.discoveryError),false);
assert.equal(await page.locator('#edit-discovered-1 option').count(),1);
await page.locator('#scan').tap();await page.waitForFunction(()=>document.querySelector('#edit-discovered-1').options.length===3);
await poll();assert.equal(discoveryReads(),4);
await page.locator('#edit-discovered-1').selectOption('02:00:00:00:10:01');assert.equal(await page.locator('#edit-mac-1').inputValue(),'02:00:00:00:10:01');await page.locator('#edit-off-1').selectOption('standby');
await page.evaluate(value=>setLanguage(value,true),lang==='en'?'de':'en');assert.equal(await page.locator('#edit-off-1').inputValue(),'standby');assert.equal(await page.locator('#edit-mac-1').inputValue(),'02:00:00:00:10:01');await page.evaluate(value=>setLanguage(value,true),lang);
await page.locator('#save').click();await page.waitForFunction(()=>!configSaving&&!statusNeedsReload&&current.stations[0].off_state==='standby');assert.equal(await page.locator('#sleep-1').textContent(),'STANDBY');assert.equal(await page.locator('#sleep-2').textContent(),'SLEEP');assert.equal(await page.locator('#state-1').getAttribute('data-state'),'sleep','OFF preference cannot fabricate a measured STANDBY');
await page.locator('#configuration').evaluate(n=>n.open=false);
await page.waitForFunction(()=>current?.discovered.length===0);
assert.equal(calls.filter(c=>c.p==='/api/status').at(-1).discovery,'0');
for (const [selector,station] of [['#sleep-1',1],['#all-sleep','all']]) {
  const [response]=await Promise.all([
    page.waitForResponse(r=>new URL(r.url()).pathname==='/api/power'),
    page.locator(selector).tap()
  ]);
  assert.deepEqual(response.request().postDataJSON(),{station,state:'off'});
}
await page.locator('#username-form').evaluate(n=>n.closest('details').open=true);await page.locator('#username-enabled').check();await page.locator('#web-username').fill('owner.name');failName=true;await page.locator('#username-form button').click();await page.waitForFunction(()=>!document.querySelector('#username-form button').disabled);assert.equal(enabled,false);failName=false;await page.locator('#username-form button').click();await page.waitForFunction(()=>account?.username_enabled===true);assert.equal(name,'owner.name');
await page.locator('#web-username').fill('new_owner');await page.locator('#username-form button').click();await page.waitForFunction(()=>account?.username==='new_owner');
assert.equal(await page.locator('#username-form').locator('input[type=checkbox]').first().getAttribute('id'),'remember-session');
await page.locator('#remember-session').check();
await page.locator('#username-form button').click();
await page.waitForFunction(()=>account?.remember_session===true);
await page.locator('#danger-settings summary').click();
page.once('dialog',dialog=>dialog.accept());
await Promise.all([page.waitForNavigation(),page.locator('#bridge-restart').click()]);
await page.waitForFunction(()=>loggedIn&&account?.boot_id==='restarted');
assert.equal(await page.locator('#remember-session').isChecked(),true);
await page.locator('#logout').click();await page.locator('#login-username-label').waitFor({state:'visible'});assert.equal(await page.locator('#login-help').isHidden(),true);assert.equal(await page.locator('#web-username').inputValue(),'');await page.locator('#login-username').fill('wrong');await page.locator('#login-password').fill(password);await page.locator('#login-form button').click();assert.equal(signed,false);
await page.locator('#login-username').fill(name);await page.locator('#login-form button').click();await page.waitForFunction(()=>loggedIn&&current);await page.locator('#username-form').evaluate(n=>n.closest('details').open=true);await page.locator('#username-enabled').uncheck();await page.locator('#username-form button').click();await page.waitForFunction(()=>account?.username_enabled===false);assert.equal(name,'');
await page.locator('#rotate-key').evaluate(n=>n.closest('details').open=true);page.once('dialog',d=>d.dismiss());await page.locator('#rotate-key').tap();assert.equal(calls.filter(c=>c.p==='/api/key').length,0);failKey=true;page.once('dialog',d=>d.accept());await page.locator('#rotate-key').tap();await page.waitForFunction(()=>!document.querySelector('#rotate-key').disabled);assert.equal(key,'111111111111111111111111');failKey=false;page.once('dialog',d=>d.accept());await page.locator('#rotate-key').tap();await page.waitForFunction(()=>document.querySelector('#api-key').textContent==='222222222222222222222222');assert.equal(password,'own test password');
const logout=page.getByRole('button',{name:lang==='de'?'Abmelden':'Sign out',exact:true});
const statusBounds=await page.locator('#connection').boundingBox(),logoutBounds=await logout.boundingBox();
assert.ok(logoutBounds.x>statusBounds.x+statusBounds.width);
assert.equal(logoutBounds.y+logoutBounds.height/2,statusBounds.y+statusBounds.height/2);
assert.equal(logoutBounds.height,statusBounds.height);
assert.equal(logoutBounds.width,logoutBounds.height);
assert.equal(await logout.locator('svg title').textContent(),'⎆');
assert.equal(await logout.evaluate(n=>getComputedStyle(n).borderRadius),'50%');
const loginOptions=page.waitForResponse(r=>r.url().endsWith('/api/login')&&r.request().method()==='GET');await page.locator('#logout').click();await loginOptions;await page.waitForFunction(()=>!loggedIn);assert.equal(await page.locator('#device-address').textContent(),'ESP-WROOM-32 / ESP-32S');assert.equal(await page.locator('#language').isVisible(),true);assert.equal(await page.locator('#language').inputValue(),lang);assert.equal(await page.locator('#login-help').isHidden(),true);assert.equal(await page.locator('#api-key').textContent(),'');assert.deepEqual(errors,[]);await context.close();}
console.log('rs account/preferences: EN/DE mobile discovery, adaptive debug cards, OFF persistence, optional username lifecycle and confirmed key rotation passed.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
