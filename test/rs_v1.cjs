const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');

const html = fs.readFileSync('.pio/rs-matter-sketch/RsMatter/matter-ui.html','utf8');
const version = html.match(/>LH-Bridge ([0-9.]+)<\/button>/)[1];
const index = {id:1,name:'Index',mac:'02:00:00:00:00:01',off_state:'standby',
  configured:true,reachable:true,observed:'on',observed_raw:11};
const vive = {id:2,name:'Vive',mac:'02:00:00:00:00:02',bsid:'0012ABCD',address_type:0,
  configured:true,reachable:true,observed:'unknown',observed_raw:-1,last_command:'off'};
const discovery = {name:'HTC BS 23CDEF',mac:'02:00:00:00:00:03',address_type:1,rssi:-52};

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',
    headless:true,args:['--no-sandbox']});
  try {
    for (const [lang, width, offText] of [['en',1040,'OFF'],['de',320,'AUS']]) {
      const page = await browser.newPage({viewport:{width,height:900}});
      const errors = [];
      let submitted, power;
      page.on('pageerror',error=>errors.push(error.message));
      await page.route('http://bridge.test/**', route => {
        const request=route.request(), uri=new URL(request.url()).pathname;
        if (uri==='/') return route.fulfill({contentType:'text/html',body:html});
        if (uri==='/api/account') return route.fulfill({json:{password_required:false,alexa_protocol:'matter'}});
        if (uri==='/api/status') return route.fulfill({json:{version,wifi_connected:true,
          uptime_ms:10000,alexa_protocol:'matter',stations:[index,vive],discovered:[discovery]}});
        if (uri==='/api/power') power=request.postDataJSON();
        if (uri==='/api/config') {
          submitted=request.postDataJSON().stations;
          return route.fulfill({json:{saved:true,restarting:true,stations:submitted}});
        }
        return route.fulfill({json:{accepted:true}});
      });
      await page.goto('http://bridge.test/?lang='+lang);
      await page.locator('#card-2').waitFor();
      assert.equal(await page.locator('#state-2').textContent(),offText);
      assert.match(await page.locator('#status-text-2').textContent(),lang==='en'?/Last received command/:/Letzter empfangener Befehl/);
      assert.equal(await page.locator('#sleep-1').textContent(),'STANDBY');
      await Promise.all([page.waitForResponse('**/api/power'),page.locator('#sleep-2').click()]);
      assert.deepEqual(power,{station:2,state:'off'});
      await Promise.all([page.waitForResponse('**/api/power'),page.locator('#all-on').click()]);
      assert.deepEqual(power,{station:'all',state:'on'});

      await page.locator('#configuration summary').click();
      assert.equal(await page.locator('[data-identify="2"]').isVisible(),false);
      assert.equal(await page.locator('#edit-off-2').isVisible(),false);
      assert.equal(await page.locator('#edit-bsid-2').inputValue(),vive.bsid);
      await page.locator('#add-station').click();
      await page.locator('#edit-discovered-new-1').selectOption(discovery.mac);
      assert.equal(await page.locator('#edit-type-new-1').inputValue(),'v1');
      assert.equal(await page.locator('#edit-bsid-new-1').evaluate(input=>input.required),true);
      await page.locator('#edit-bsid-new-1').fill('0012CDEF');
      assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
      await page.locator('#save').click();
      await page.waitForFunction(()=>!configSaving);
      assert.equal(submitted[0].off_state,'standby');
      assert.equal(Object.hasOwn(submitted[0],'bsid'),false);
      assert.equal(submitted[1].bsid,vive.bsid);
      assert.equal(submitted[2].bsid,'0012CDEF');
      assert.equal(submitted[2].address_type,1);
      assert.deepEqual(errors,[]);
      await page.close();
    }
    console.log('Mixed V1/V2 dashboard, BSID, discovery, power and settings passed in EN and DE.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});
