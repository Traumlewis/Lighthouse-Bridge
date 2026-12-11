const assert = require('node:assert/strict');
const fs = require('node:fs');
const { chromium } = require('playwright');

const html = fs.readFileSync('.pio/rs-matter-sketch/RsMatter/matter-ui.html','utf8');
const version = html.match(/>LH-Bridge ([0-9.]+)<\/button>/)[1];

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',
    headless:true,args:['--no-sandbox']});
  try {
    const page = await browser.newPage({viewport:{width:390,height:900}});
    const station = {id:1,name:'Original',mac:'02:00:00:00:00:01',configured:true,
      reachable:true,observed:'sleep',observed_raw:0,pending:true,requested:'on'};
    const state = {version,wifi_connected:true,alexa_protocol:'matter',stations:[station],discovered:[]};
    const payloads = [];
    await page.route('http://bridge.test/**',route=>{
      const request=route.request(), path=new URL(request.url()).pathname;
      if (path === '/') return route.fulfill({contentType:'text/html',body:html});
      if (path === '/api/account') return route.fulfill({json:{password_required:false,alexa_protocol:'matter'}});
      if (path === '/api/status') return route.fulfill({json:state});
      if (path === '/api/config') {
        payloads.push(request.postDataJSON().stations);
        if (payloads.length===1) return route.fulfill({status:409,json:{error:'BLE_BUSY'}});
        station.pending=false;
        station.name=payloads.at(-1)[0].name;
        return route.fulfill({json:{saved:true,stations:state.stations}});
      }
      return route.fulfill({json:{accepted:true}});
    });
    await page.goto('http://bridge.test/?lang=de');
    await page.locator('#card-1').waitFor();
    await page.locator('#configuration summary').click();
    const save = page.locator('#save'), name = page.locator('#edit-name-1'), hint = page.locator('#config-save-error');
    await name.fill('Neuer Name');
    assert.equal(await save.isEnabled(),true);
    assert.equal(await page.locator('#wifi').isDisabled(),true);
    await save.click();
    await hint.waitFor();
    assert.match(await hint.textContent(),/Bluetooth ist beschäftigt/);
    assert.equal(await name.inputValue(),'Neuer Name');
    assert.equal(await save.isEnabled(),true);

    // The device is now idle even though the last status still says pending.
    await save.click();
    await page.waitForFunction(()=>!configSaving&&current.stations[0].name==='Neuer Name');
    assert.equal(payloads.length,2);
    assert.deepEqual(payloads[0],payloads[1]);
    assert.equal(payloads[1][0].name,'Neuer Name');
    assert.equal(payloads[1][0].mac,station.mac);
    assert.equal(await hint.isHidden(),true);

    await page.evaluate(()=>render({...current,maintenance:true}));
    assert.equal(await save.isDisabled(),true);
    await page.locator('#config-form').evaluate(form=>form.requestSubmit());
    assert.equal(payloads.length,2);
    console.log('Station rename passed: cached BLE activity, retry after 409, draft preservation and maintenance gate.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});
