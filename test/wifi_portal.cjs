// Render the setup pages with the actual firmware assets and a synthetic scan.
const {chromium}=require('playwright'),fs=require('fs'),assert=require('node:assert/strict');
const {createServer}=require('node:http');

(async()=>{


 const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',headless:true,args:['--no-sandbox']});
 const http=createServer();
 try {
  const rsSource=fs.readFileSync('include/rs_wifi_portal.h','utf8');
  const logo=fs.readFileSync('site/lhb-logo.svg','utf8').trim();
  const rsHead=rsSource.match(/R"LHHEAD\(([\s\S]*?)\)LHHEAD"/)[1];
  const rsRoot=rsSource.match(/R"LHPAGE\(([\s\S]*?)\)LHPAGE"/)[1].replace('%PORTAL_HEAD%',rsHead).replace('%PORTAL_LOGO%',logo).replace('%SSID%','Lighthouse-Setup-EXAMPLE');
  const localSource=fs.readFileSync('include/local_wifi_page.h','utf8');
  const confirm=localSource.match(/R"LHLOCAL\(([\s\S]*?)\)LHLOCAL"/)[1].replace('%PORTAL_HEAD%',rsHead).replace('%TOKEN%','synthetic-token');
  const saved=localSource.match(/R"LHSAVED\(([\s\S]*?)\)LHSAVED"/)[1].replace('%PORTAL_HEAD%',rsHead).replace('%PORTAL_LOGO%',logo);
  const context=await browser.newContext();const portal=await context.newPage(),errors=[],requests=[];
  portal.on('pageerror',e=>errors.push(e.message));
  await portal.addInitScript(()=>{const original=setTimeout;window.setTimeout=(fn,ms,...args)=>ms===5000?0:original(fn,ms,...args);});
  const generated=fs.readFileSync('.pio/idf-esp32/generated/wifi_portal_gzip.h','utf8');
  const assets={
   '/wifi-portal.css': ['text/css; charset=utf-8','WIFI_PORTAL_CSS_GZIP'],
   '/wifi-portal.js': ['text/javascript; charset=utf-8','WIFI_PORTAL_JS_GZIP'],
  };
  for(const [path,[type,symbol]] of Object.entries(assets)){
   assets[path]=[type,Buffer.from(generated.split(symbol+'[] PROGMEM = {')[1].split('}')[0].split(',').map(Number))];
  }
  let emptyScans=0;
  http.on('request',(request,response)=>{
   const p=new URL(request.url,'http://127.0.0.1').pathname;
   requests.push({method:request.method,p});
   if(assets[p]){
    const [type,body]=assets[p];
    response.writeHead(200,{'Content-Type':type,'Content-Encoding':'gzip','Content-Length':body.length,'X-Content-Type-Options':'nosniff'});
    response.end(body);
    return;
   }
   response.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});
   const form=rsSource.match(/R"LHFORM\(([\s\S]*?)\)LHFORM"/)[1].replace('%TOKEN%','synthetic-token').replace('%NETWORKS%',p==='/wifi' && emptyScans>0 && emptyScans-- ? '' : '<option value="Example network"></option>');
   response.end(p==='/local'?confirm:p==='/saved'?saved:p==='/wifi'?'<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">'+rsHead+'</head><body><main class="wrap">'+form+'</main></body></html>':p==='/info'||p==='/exit'?'<p>Navigation target</p>':rsRoot);
  });
  await new Promise(resolve=>http.listen(0,'127.0.0.1',resolve));
  const setupURL='http://127.0.0.1:'+http.address().port;

  for(const lang of ['en','de'])for(const width of [1280,390,320]){
   await portal.setViewportSize({width,height:1000});await portal.goto(setupURL+'/');await portal.locator('#portal-language').selectOption(lang);
   assert.equal(await portal.locator('html').getAttribute('lang'),lang);assert.equal(await portal.locator('#setup-ssid').textContent(),'Lighthouse-Setup-EXAMPLE');
   assert.equal(await portal.locator('.portal-mark svg').getAttribute('viewBox'),'0 0 47 47');
   assert.equal(await portal.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
   const gaps=await portal.locator('.mode-card').evaluateAll(nodes=>nodes[1].getBoundingClientRect().top-nodes[0].getBoundingClientRect().bottom);
   assert.ok(gaps>=12,'mode cards must have a visible gap');
   const secondary=await portal.locator('.portal-secondary button').evaluateAll(nodes=>nodes.map(n=>({x:n.getBoundingClientRect().x,right:n.getBoundingClientRect().right,top:n.getBoundingClientRect().top,height:n.getBoundingClientRect().height})));
   assert.ok(secondary[1].x-secondary[0].right>=12);assert.equal(secondary[0].top,secondary[1].top);assert.ok(secondary.every(n=>n.height>=44));
   const labels=await portal.locator('.mode-description').allTextContents();assert.ok(labels.every(s=>s.length>15));assert.equal((await portal.locator('body').textContent()).includes('Not connected'),false);
   if(width===390||width===1280)await portal.screenshot({path:'.pio/rs-0117-portal-'+lang+'-'+(width===390?'mobile':'desktop')+'.png',fullPage:true});
   await portal.locator('form[action="/local"] button').click();assert.equal(new URL(portal.url()).pathname,'/local');assert.equal(await portal.locator('html').getAttribute('lang'),lang,'confirmation preserves selected language');assert.equal(await portal.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
   await portal.goto(setupURL+'/saved');assert.equal(await portal.locator('html').getAttribute('lang'),lang);assert.equal(await portal.locator('#saved-open').getAttribute('href'),'http://192.168.4.1/');assert.equal(await portal.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
   await portal.goto(setupURL+'/wifi');
   assert.equal(await portal.locator('h1').textContent(),lang==='de'?'Heim-WLAN':'Home Wi-Fi');
   assert.equal(await portal.locator('form[action="/wifisave"]').getAttribute('method'),'post');
   assert.equal(await portal.locator('input[name=token]').inputValue(),'synthetic-token');
   assert.equal(await portal.locator('#networks option').last().textContent(),'Example network');
   assert.equal(await portal.locator('#networks').getAttribute('aria-label'),lang==='de'?'Verfügbare Netzwerke':'Available networks');
   assert.ok(await portal.evaluate(()=>{
    const input=document.querySelector('#ssid').getBoundingClientRect();
    const picker=document.querySelector('#networks').getBoundingClientRect();
    return picker.right===input.right && picker.top===input.top && picker.height===input.height &&
      document.elementFromPoint(input.right-20,input.top+20).id==='networks' &&
      document.elementFromPoint(input.left+20,input.top+20).id==='ssid';
   }));
   await portal.selectOption('#networks','Example network');
   assert.equal(await portal.inputValue('input[name=s]'),'Example network');
   if(width===390) await portal.locator('main').screenshot({path:'.pio/wifi-field-'+lang+'.png'});
   await portal.fill('#ssid','Manual');
   await portal.selectOption('#networks','Example network');
   assert.equal(await portal.inputValue('#ssid'),'Example network');
   assert.ok(await portal.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  }
  emptyScans=2;
  await portal.goto(setupURL+'/wifi');
  await portal.fill('input[name=s]','Hidden');
  await portal.fill('input[name=p]','synthetic');
  await portal.waitForSelector('#networks:enabled option:nth-child(2)',{state:'attached',timeout:9000});
  assert.equal(await portal.inputValue('input[name=s]'),'Hidden');
  assert.equal(await portal.inputValue('input[name=p]'),'synthetic');
  await portal.click('a[href="/wifi"]');
  await portal.waitForSelector('#networks:enabled');
  assert.equal(await portal.inputValue('input[name=s]'),'Hidden');
  assert.equal(await portal.inputValue('input[name=p]'),'synthetic');
  for(const route of ['/wifi','/info','/exit']){await portal.goto(setupURL+'/');await portal.locator('form[action="'+route+'"] button').click();assert.equal(new URL(portal.url()).pathname,route);}
  for(const path of Object.keys(assets))assert.ok(requests.some(r=>r.p===path));
  assert.equal(requests.some(r=>r.method!=='GET'),false,'presentation and navigation do not change mode');assert.deepEqual(errors,[]);await context.close();
  console.log('Wi-Fi portal passed: EN/DE layouts at 1280/390/320, separated actions, language continuity, local navigation and synthetic previews.');
 }finally{await browser.close();http.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
