// Real generated rs-matter HTML: measured colors/layout and post-OTA reconnect.
const {chromium}=require('playwright');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),zlib=require('node:zlib');
const root=path.resolve(__dirname,'..');
const header=fs.readFileSync(path.join(root,'.pio/rs-matter-sketch/RsMatter/web_ui_gzip.h'),'utf8');
const html=zlib.gunzipSync(Buffer.from(header.split('{')[1].split('}')[0].split(',').map(Number))).toString();
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',headless:true,args:['--no-sandbox']});
 try{
  const page=await browser.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message));
  let signedIn=false,installed=false,invalid=true,rootReads=0,reconnects=0,uploads=0,mutations=[];
  let servedVersion='0.1.85';
  let notesReads=0,slotReads=0,slotWrites=0,notesVersion='0.1.100';
  await page.route('https://traumlewis.github.io/Lighthouse-Bridge/releases/0.1.100.json',route=>{
   notesReads++;
   assert.equal(route.request().headers().cookie,undefined);
   assert.equal(route.request().headers().referer,undefined);
   const entries=['new','change','fix','remove'].map(tag=>({tag,en:'English',de:'Deutsch <b>Text</b>'}));
   return route.fulfill({headers:{'access-control-allow-origin':'*'},json:{version:notesVersion,entries}});
  });
  let versionReads=0,packageReads=0,packageAvailable=false,latest={version:'0.1.100'};
  await page.route('https://traumlewis.github.io/Lighthouse-Bridge/manifest.json',route=>{
   versionReads++;
   const request=route.request();
   assert.equal(request.method(),'GET');
   assert.equal(request.headers().cookie,undefined);
   assert.equal(request.headers().referer,undefined);
   return latest?route.fulfill({headers:{'access-control-allow-origin':'*'},json:latest}):route.abort();
  });
  await page.route('https://traumlewis.github.io/Lighthouse-Bridge/firmware/rs-matter/lighthouse-bridge-0.1.100.lhota',route=>{
   packageReads++;
   const request=route.request();
   assert.equal(request.headers().cookie,undefined);
   assert.equal(request.headers().referer,undefined);
   return packageAvailable?route.fulfill({headers:{'access-control-allow-origin':'*'},body:file}):route.abort();
  });
  const stations=['on','unknown','sleep','standby'].map((observed,i)=>({id:i+1,name:'Station '+(i+1),mac:'02:00:00:00:00:0'+(i+1),configured:true,
   observed,observed_raw:[11,-1,0,2][i],reachable:i!==1,observed_ms:89000,command_status:'none',requested:null,pending:false,busy:false}));
  const status={version:'0.1.85',alexa_protocol:'matter',matter_ready:true,matter_paired:true,wifi_connected:true,alexa_started:true,
   ip:'192.0.2.1',hostname:'lighthouse-bridge-a1b2c3',uptime_ms:90000,stations,discovered:[]};
  const account={setup_ssid:'Lighthouse-Bridge-Setup-A1B2C3',password_required:false,api_key:'1234567890abcdef12345678',hostname:'lighthouse-bridge-a1b2c3',alexa_protocol:'matter',matter_ready:true};
  await page.route('http://bridge.test/**',async route=>{
   const r=route.request(),uri=new URL(r.url()).pathname;
   if(uri==='/'){rootReads++;return route.fulfill({contentType:'text/html',body:html.replaceAll('0.1.85',servedVersion)});}
   if(r.method()==='POST')mutations.push(uri);
   if(uri==='/api/login'&&r.method()==='GET')return route.fulfill({json:{username_enabled:false,version:servedVersion}});
    if(uri==='/api/login'){signedIn=true;return route.fulfill({json:{password_required:false}});}
   if(uri==='/api/logout'){signedIn=false;return route.fulfill({json:{logged_out:true}});}
   if(installed&&uri==='/api/account'){
    reconnects++;
    if(reconnects===1)return route.fulfill({json:account}); // old process still alive
    if(reconnects===2)return route.abort('connectionfailed'); // board rebooting
    signedIn=false;
   }
   if(!signedIn)return route.fulfill({status:401,json:{error:'LOGIN_REQUIRED'}});
   if(uri==='/api/account')return route.fulfill({json:account});
   if(uri==='/api/status')return route.fulfill({json:status});
   if(uri==='/api/refresh')return route.fulfill({status:202,json:{accepted:true}});
   if(uri==='/api/matter')return route.fulfill({json:{ready:true,paired:true,bridge_name:'Lighthouse-Bridge',commissioning_open:false,pairing_code:null}});
   if(uri==='/api/station-info'){
    if(r.method()==='POST'){
     assert.deepEqual(r.postDataJSON(),{id:3,mac:stations[2].mac});
     return route.fulfill({status:202,json:{job:7}});
    }
    return route.fulfill({json:{job:7,pending:false,info:{type:'Lighthouse V2',name:'LHB-12345678',firmware:'R: 1.2.3\nM: 4.5.6\nB: 7.8.9',channel:1,manufacturer:'Example <b>Vendor</b>',model:112233,serial:'FB0012345678'}}});
   }
   if(uri==='/api/ota/slot'){
    if(r.method()==='GET'){slotReads++;return route.fulfill({json:{previous:'0.1.68'}});}
    slotWrites++;
    assert.equal(r.headers()['x-ota-token'],'synthetic-token');
    assert.deepEqual(r.postDataJSON(),{version:'0.1.68'});
    if(slotWrites===1)return route.fulfill({status:409,json:{error:'OTA_UNAVAILABLE'}});
    installed=true;reconnects=0;
    servedVersion=status.version='0.1.68';
    return route.fulfill({json:{restarting:true}});
   }
   if(uri==='/api/ota/prepare')return route.fulfill({status:202,json:{token:'synthetic-token',ready:true,max_bytes:0x1e0000,...(invalid?{}:{raw_upload:true})}});
   if(uri==='/api/ota/cancel')return route.fulfill({json:{cancelled:true}});
   if(uri==='/api/ota'&&r.method()==='POST'){
    uploads++;assert.equal(r.headers()['x-ota-token'],'synthetic-token');
    if(invalid){
     assert.match(r.headers()['content-type'],/^multipart\/form-data; boundary=/);
     assert.ok(r.postDataBuffer().includes(file));
    }else{
     assert.equal(r.headers()['content-type'],'application/octet-stream');
     assert.deepEqual(r.postDataBuffer(),file);
    }
    if(invalid)return route.fulfill({status:400,json:{error:'OTA_INVALID'}});
    installed=true;return route.fulfill({json:{installed:true,restarting:true}});
   }
   return route.fulfill({status:404,json:{error:'NOT_FOUND'}});
  });
  await page.goto('http://bridge.test/');
  assert.equal(await page.locator('#device-address').textContent(),'ESP-WROOM-32 / ESP-32S');
  assert.equal(await page.locator('footer').getByText('Valve Lighthouse V2').count(),0);
  for(const width of [1280,390,320]){
   await page.setViewportSize({width,height:1100});
   const signIn=await page.locator('#connection').boundingBox();
   const picker=await page.getByRole('combobox',{name:'Language'}).boundingBox();
   const header=await page.locator('header').boundingBox();
   assert.ok(picker.x>signIn.x+signIn.width);
   assert.equal(picker.y,signIn.y);
   assert.equal(picker.height,signIn.height);
   assert.equal(picker.x+picker.width,header.x+header.width);
   const password=await page.locator('#login-password').boundingBox();
   const submit=page.getByRole('button',{name:'Sign in',exact:true});
   const submitBox=await submit.boundingBox();
   assert.ok(submitBox.x>password.x+password.width);
   assert.equal(submitBox.y,password.y);
   assert.equal(submitBox.height,password.height);
   assert.equal(await submit.locator('[aria-hidden=true]').textContent(),'➜');
   assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
  }
  const languagePicker=page.locator('#language');
  await languagePicker.hover();
  assert.equal(await languagePicker.evaluate(n=>getComputedStyle(n).color),'rgb(237, 245, 239)');
  await languagePicker.press('Tab');
  await page.keyboard.press('Shift+Tab');
  assert.deepEqual(await languagePicker.evaluate(n=>{
   const style=getComputedStyle(n);
   return [n.matches(':focus-visible'),style.outlineStyle,style.color];
  }),[true,'none','rgb(237, 245, 239)']);
  await languagePicker.selectOption('de');
  assert.equal(await page.locator('html').getAttribute('lang'),'de');
  await page.locator('#language').selectOption('en');
  await page.locator('#login-password').fill('synthetic password');await page.locator('#login-form button').click();
  await page.waitForFunction(()=>document.getElementById('state-1')?.textContent==='ON');
  assert.equal(await page.locator('#device-address').textContent(),'192.0.2.1 · lighthouse-bridge-a1b2c3.local');
  assert.equal(await page.locator('#language').isHidden(),true);
  const expected={on:['rgb(194, 247, 140)','rgb(44, 59, 53)'],unknown:['rgb(198, 205, 212)','rgb(52, 60, 67)'],
   sleep:['rgb(141, 210, 255)','rgb(22, 57, 81)'],standby:['rgb(255, 190, 120)','rgb(73, 51, 30)']};
  for(const width of [1280,390,320])for(const language of ['en','de']){
   await page.setViewportSize({width,height:1100});await page.evaluate(value=>setLanguage(value,true),language);
   const layout=await page.evaluate(()=>{
    const badge=document.getElementById('connection').getBoundingClientRect();
    const brand=document.querySelector('.brand').getBoundingClientRect();
    const header=document.querySelector('header').getBoundingClientRect();
    const logout=document.getElementById('logout').getBoundingClientRect();
    return {left:badge.left,brandRight:brand.right,top:badge.top,brandBottom:brand.bottom,logoutRight:logout.right,headerRight:header.right,overflow:document.documentElement.scrollWidth>innerWidth};
   });
   assert.ok(layout.left>=layout.brandRight,'connection status must be right of Lighthouse Bridge at '+width+' / '+language+' '+JSON.stringify(layout));
   assert.ok(layout.top<layout.brandBottom,'status and brand must share a header row');
   assert.equal(layout.logoutRight,layout.headerRight,'logout must align to the right of the header');
   assert.equal(layout.overflow,false);
   for(let i=0;i<4;i++){
    const measured=await page.locator('#state-'+(i+1)).evaluate(n=>({state:n.dataset.state,fg:getComputedStyle(n).color,bg:getComputedStyle(n).backgroundColor,
     height:n.getBoundingClientRect().height}));
    assert.equal(measured.state,stations[i].observed);assert.deepEqual([measured.fg,measured.bg],expected[stations[i].observed]);
    const lum=c=>{const p=c.match(/[\d.]+/g).slice(0,3).map(Number).map(v=>{v/=255;return v<=.04045?v/12.92:((v+.055)/1.055)**2.4;});return .2126*p[0]+.7152*p[1]+.0722*p[2];};
    assert.ok((lum(measured.fg)+.05)/(lum(measured.bg)+.05)>=4.5,'badge text must remain readable');
   }
  }
  const oldHeight=await page.locator('#card-3').evaluate(n=>n.getBoundingClientRect().height);
  stations[2].requested='on';stations[2].pending=true;await page.evaluate(()=>refresh());
  assert.equal(await page.locator('#state-3').getAttribute('data-state'),'sleep','requested ON cannot color a measured SLEEP as ON');
  assert.ok(await page.locator('#card-3').evaluate(n=>n.getBoundingClientRect().height)>=oldHeight);
  stations[2].reachable=false;await page.evaluate(()=>refresh());
  await page.waitForFunction(()=>document.getElementById('state-3').dataset.state==='unknown');
  assert.equal(await page.locator('#state-3').getAttribute('data-state'),'unknown','unreachable cached SLEEP must use Unknown gray');
  stations[2].reachable=true;stations[2].pending=false;stations[2].requested=null;await page.evaluate(()=>refresh());
  await page.locator('#network-settings summary').click();
  assert.equal(await page.locator('#setup-ssid').textContent(),account.setup_ssid);
  assert.equal(await page.locator('#device-name').inputValue(),account.hostname);
  await page.locator('#network-settings summary').click();
  assert.equal(await page.locator('#station-info-3').isVisible(),false);
  await page.locator('#version-toggle').click({clickCount:3});
  await page.locator('#station-info-3').click();
  const info=page.locator('#station-info-data');
  await page.waitForFunction(()=>document.getElementById('station-info-data').textContent.includes('LHB-12345678'));
  for(const value of ['Lighthouse V2','Firmware-Version: R: 1.2.3\nM: 4.5.6\nB: 7.8.9','Kanal: 1','Example <b>Vendor</b>','Modellnummer: 112233','Seriennummer: FB0012345678','Hardware-Revision: Nicht verfügbar']){
   assert.ok((await info.textContent()).includes(value),value);
  }
  assert.equal(await info.locator('b').count(),0);
  const bounds=await page.locator('#station-info-dialog').boundingBox();
  assert.ok(bounds.x>=0&&bounds.x+bounds.width<=320);
  await page.keyboard.press('Escape');
  await page.waitForFunction(()=>!document.getElementById('station-info-dialog').open&&document.getElementById('station-info-data').textContent==='');
  await page.locator('#version-toggle').click({clickCount:3});
  assert.equal(await page.locator('#station-info-3').isVisible(),false);
  assert.equal(mutations.filter(p=>p==='/api/station-info').length,1);
  await page.locator('#matter-settings summary').click();
  await page.waitForFunction(()=>document.getElementById('matter-name').textContent==='Lighthouse-Bridge');
  assert.equal(await page.locator('#matter-name').textContent(),'Lighthouse-Bridge');
  assert.equal((await page.locator('body').innerText()).includes('Lighthouse-Bridge Matter Test'),false);
  await page.locator('#matter-settings summary').click();
  await page.waitForFunction(()=>matterInfo===null);
  await page.setViewportSize({width:390,height:1100});
  await page.screenshot({path:path.join(root,'.pio/rs-0111-mobile.png'),fullPage:true});
  assert.equal(versionReads,0);assert.equal(slotReads,0);
  const ota=page.locator('#ota-settings');
  const summary=ota.locator('summary');
  await summary.click();
  await page.waitForFunction(()=>document.querySelector('#ota-version-state').textContent==='Update verfügbar.');
  assert.equal(await page.locator('#ota-latest').textContent(),'0.1.100');
  assert.equal(versionReads,1);
  const online=page.locator('#ota-online');
  assert.equal(await online.isVisible(),true);
  assert.equal(packageReads,0);
  const back=page.locator('#slot-back');
  await back.waitFor();
  assert.equal(await back.textContent(),'Zurück zu 0.1.68');
  assert.ok((await back.boundingBox()).y>(await page.locator('#ota-update').boundingBox()).y);
  await back.click();
  assert.equal(slotWrites,0);
  assert.equal(notesReads,0);
  await online.click();
  await page.locator('#release-list li').first().waitFor();
  assert.deepEqual(await page.locator('#release-list b').allTextContents(),['Neu','Geändert','Behoben','Entfernt']);
  assert.ok((await page.locator('#release-list').textContent()).includes('Deutsch <b>Text</b>'));
  await page.locator('#release-cancel').click();
  assert.equal(packageReads,0);
  notesVersion='0.1.99';
  await online.click();
  await page.waitForFunction(()=>!document.querySelector('#release-install').disabled);
  assert.equal(await page.locator('#release-list').textContent(),'Versionshinweise nicht verfügbar.');
  await page.locator('#release-install').click();
  await page.waitForFunction(()=>!otaBusy&&document.getElementById('ota-status').textContent.includes('konnte nicht geladen'));
  assert.equal(packageReads,1);
  assert.ok(!mutations.includes('/api/ota/prepare'));
  page.once('dialog',dialog=>dialog.accept());
  await back.click();
  await page.waitForFunction(()=>!otaBusy&&document.querySelector('#ota-status').textContent.includes('Slot'));
  assert.equal(slotWrites,1);
  assert.ok(mutations.includes('/api/ota/cancel'));
  for(const [reply,message] of [
   [{version:'0.1.85'},'Auf dem neuesten Stand.'],
   [{version:'0.1.65'},'Die installierte Version ist neuer.'],
   [{version:'invalid'},'Versionsprüfung nicht verfügbar.'],
   [null,'Versionsprüfung nicht verfügbar.'],
  ]){
   await summary.click();
   const previousReads=versionReads;
   await page.waitForTimeout(100);
   assert.equal(versionReads,previousReads);
   latest=reply;
   const request=page.waitForRequest('https://traumlewis.github.io/Lighthouse-Bridge/manifest.json');
   await summary.click();
   await request;
   await page.waitForFunction(target=>document.querySelector('#ota-version-state').textContent===target,message);
   assert.equal(versionReads,previousReads+1);
   assert.equal(await online.isHidden(),true);
  }
  assert.equal(await page.locator('#ota-settings a[data-t=otaDownload]').getAttribute('href'),'https://traumlewis.github.io/Lighthouse-Bridge/');
  assert.equal(await page.locator('#ota-file-empty').textContent(),'Keine Datei ausgewählt');
  const chooser=page.waitForEvent('filechooser');
  await page.locator('.ota-picker-action').click();
  const file=Buffer.alloc(68);file.write('LHBRIDGE-ESP32-OTA1');file.writeUInt32LE(4,24);
  const filename='lighthouse-bridge-c3-supermini-test-update.lhota';
  await (await chooser).setFiles({name:filename,mimeType:'application/octet-stream',buffer:file});
  assert.equal(await page.locator('#ota-file-name').textContent(),filename);
  assert.equal(await page.locator('#ota-file-empty').isHidden(),true);
  await page.evaluate(value=>setLanguage(value,true),'en');
  assert.equal(await page.locator('.ota-picker-action').textContent(),'Choose file');
  assert.equal(await page.locator('#ota-file-name').textContent(),filename);
  await page.evaluate(value=>setLanguage(value,true),'de');
  await page.setViewportSize({width:320,height:1100});
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
  assert.equal(uploads,0);
  await page.locator('#ota-update').click();
  await page.waitForFunction(()=>!otaBusy&&document.getElementById('ota-status').textContent.includes('beschädigt'));
  await page.waitForTimeout(2200);assert.equal(rootReads,1,'a rejected image must not reload the page');assert.equal(uploads,1);
  invalid=false;
  packageAvailable=true;
  latest={version:'0.1.100'};
  await summary.click();
  await summary.click();
  await online.waitFor();
  const stillOld=page.waitForResponse(r=>r.url().endsWith('/api/account')&&r.status()===200);
  notesVersion='0.1.100';
  await online.click();await page.locator('#release-install').click();await stillOld;
  assert.equal(packageReads,2);
  assert.equal(rootReads,1,'the old authenticated server must not trigger a premature reload');
  await page.locator('#login-panel').waitFor({state:'visible',timeout:20000});
  assert.equal(rootReads,2,'successful update reloads exactly once when the rebooted login endpoint is reachable');
  assert.ok(reconnects>=3);assert.equal(uploads,2,'reconnect polling must never repeat the upload');
  assert.equal(new URL(page.url()).searchParams.get('lang'),'de','reload retains selected language');
  // An update initiated outside this tab also invalidates its old session and
  // must replace the stale HTML; an ordinary expiry must only show login.
  installed=false;
  const signIn=async()=>{
   await page.locator('#login-password').fill('synthetic password');
   await page.locator('#login-form button').click();
   await page.locator('#dashboard').waitFor({state:'visible'});
   await page.waitForFunction(()=>loggedIn&&current?.version===pageFirmwareVersion&&!polling);
  };
  await signIn();servedVersion='99.0.1';status.version=servedVersion;signedIn=false;
  await page.evaluate(()=>{refresh();});
  await page.waitForFunction(()=>document.getElementById('version-toggle').textContent==='LH-Bridge 99.0.1');
  assert.equal(rootReads,3,'external update probes the login options then reloads the new HTML once');
  await page.locator('#login-panel').waitFor({state:'visible'});
  await signIn();signedIn=false;
  const unchangedPage=page.waitForResponse(r=>new URL(r.url()).pathname==='/api/login'&&r.request().method()==='GET');
  await page.evaluate(()=>refresh());await unchangedPage;
  await page.waitForTimeout(150);
  assert.equal(rootReads,3,'ordinary session expiry checks the version without transferring the dashboard');
  await signIn();servedVersion='99.0.2';status.version=servedVersion;
  await page.evaluate(()=>{refresh();});
  await page.waitForFunction(()=>document.getElementById('version-toggle').textContent==='LH-Bridge 99.0.2');
  assert.equal(rootReads,4,'a version mismatch on an authenticated status also reloads the page');
  assert.equal(uploads,2,'external firmware detection never writes another image');

  await page.waitForFunction(()=>loggedIn&&current?.version===pageFirmwareVersion&&!polling);
  await page.evaluate(()=>setLanguage('en',true));
  latest={version:'100.0.0'};
  await summary.click();
  await back.waitFor();
  assert.equal(await back.textContent(),'Back to 0.1.68');
  page.once('dialog',dialog=>dialog.accept());
  await back.click();
  await page.waitForFunction(()=>document.getElementById('version-toggle').textContent==='LH-Bridge 0.1.68');
  assert.equal(slotWrites,2);
  assert.equal(uploads,2,'switching must not upload a file');
  assert.equal(rootReads,5,'switching reloads once');
  assert.equal(mutations.some(p=>['/api/power','/api/config','/api/matter/commissioning'].includes(p)),false);
  assert.deepEqual(errors,[]);await page.close();
  console.log('rs-matter preferences passed: EN/DE desktop/mobile status placement, measured badge colors/contrast, branding, failed-OTA no reload and successful-OTA reconnect/reload without re-upload.');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
