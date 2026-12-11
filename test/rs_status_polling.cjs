const assert = require('node:assert/strict');
const fs = require('node:fs');
const { chromium } = require('playwright');

const html = fs.readFileSync('.pio/rs-matter-sketch/RsMatter/matter-ui.html','utf8');
const version = html.match(/>LH-Bridge ([0-9.]+)<\/button>/)[1];

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',
    headless:true,args:['--no-sandbox']});
  try {
    const page = await browser.newPage();
    const errors = [];
    let requests = 0, powerRequests = 0;
    page.on('pageerror',error=>errors.push(error.message));
    await page.addInitScript(()=>{
      window.fixtureHidden = false;
      Object.defineProperty(document,'hidden',{get:()=>window.fixtureHidden});
    });
    const date = new Date('2026-01-01T12:00:00Z');
    await page.clock.install({time:date});
    await page.clock.pauseAt(new Date(date.getTime()+1000));
    await page.route('http://bridge.test/**', route=>{
      const path = new URL(route.request().url()).pathname;
      if (path === '/') return route.fulfill({contentType:'text/html',body:html});
      if (path === '/api/account') return route.fulfill({json:{password_required:false,alexa_protocol:'matter'}});
      if (path === '/api/status') {
        requests++;
        return route.fulfill({json:{version,wifi_connected:true,uptime_ms:30000,
          stations:[{id:1,name:'Test',mac:'02:00:00:00:00:01',configured:true,reachable:true,
            observed:'sleep',observed_raw:0},
          {id:2,name:'Offline',mac:'02:00:00:00:00:02',configured:true,reachable:false,
            observed:'booting',observed_raw:1}],discovered:[]}});
      }
      if (path === '/api/power') powerRequests++;
      return route.fulfill({json:{accepted:true}});
    });
    const response = () => page.waitForResponse('**/api/status?*');
    // Network completions run independently of the paused browser clock.
    async function idle() {
      for (let i=0; i<100; i++) {
        if (await page.evaluate(()=>!polling)) return;
        await new Promise(resolve=>setTimeout(resolve,10));
      }
      throw new Error('Status request did not settle');
    }
    await Promise.all([response(),page.goto('http://bridge.test/')]);
    await page.locator('#card-1').waitFor();
    assert.equal(requests,1);
    await page.clock.runFor(4999);
    assert.equal(requests,1);
    await Promise.all([response(),page.clock.runFor(1)]);
    await idle();
    assert.equal(requests,2);

    const visibility = hidden => page.evaluate(value=>{
      window.fixtureHidden = value;
      document.dispatchEvent(new Event('visibilitychange'));
    }, hidden);
    await visibility(true);
    await page.clock.runFor(12000);
    assert.equal(requests,2);
    await Promise.all([response(),visibility(false)]);
    await idle();
    assert.equal(requests,3);

    await Promise.all([response(),page.locator('#all-on').click()]);
    await idle();
    assert.equal(powerRequests,1);
    assert.equal(requests,4);
    await page.clock.runFor(2499);
    assert.equal(requests,4);
    await Promise.all([response(),page.clock.runFor(1)]);
    await idle();
    assert.equal(requests,5);

    await page.evaluate(()=>{matterQuietUntil=Date.now()+10000;});
    await page.clock.runFor(9999);
    assert.equal(requests,5);
    await Promise.all([response(),page.clock.runFor(1)]);
    await idle();
    assert.equal(requests,6);
    await page.evaluate(()=>stopStatusPolling());
    await visibility(true);
    await visibility(false);
    await page.clock.runFor(12000);
    assert.equal(requests,6);
    assert.deepEqual(errors,[]);
    console.log('Status polling passed: 5 s idle, hidden pause, immediate return and power refresh, 2.5 s active, Matter quiet window and stopped state.');
  }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});
