const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const site = path.resolve('_site');
const origin = 'https://flasher.test';
const base = origin + '/Lighthouse-Bridge/';
const types = {'.css':'text/css', '.html':'text/html', '.js':'text/javascript',
  '.mjs':'text/javascript', '.json':'application/json'};

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',
    headless:true,args:['--no-sandbox']});
  try {
    for (const [lang, width] of [['en', 1040], ['de', 390], ['de', 320]]) {
      const page = await browser.newPage({viewport:{width,height:900}});
      const errors = [], backendRequests = [];
      page.on('pageerror', error => errors.push(error.message));
      await page.route('**/*', route => {
        const url = new URL(route.request().url());
        if (!url.href.startsWith(base) || url.pathname.includes('/api/')) {
          backendRequests.push(url.pathname);
          return route.abort();
        }
        let file = path.join(site, url.pathname.slice('/Lighthouse-Bridge/'.length));
        if (fs.existsSync(file) && fs.statSync(file).isDirectory()) file = path.join(file, 'index.html');
        return fs.existsSync(file) ? route.fulfill({path:file,contentType:types[path.extname(file)]}) :
          route.fulfill({status:404});
      });
      const waitState = (id, state) => page.waitForFunction(
        ([station, observed]) => document.getElementById('state-' + station)?.dataset.state === observed,
        [id, state]);
      await page.goto(base+'?lang='+lang);
      assert.equal(await page.locator('.mark img').evaluate(image => image.complete && image.naturalWidth > 0),true);
      await page.locator('#dashboard-demo').click();
      assert.equal(page.url(),base+'demo/?lang='+lang);
      await waitState(1, 'on');
      assert.equal(await page.locator('.mark svg').getAttribute('viewBox'),'0 0 47 47');
      await waitState(2, 'sleep');
      await waitState(3, 'booting');
      await waitState(4, 'unknown');
      assert.equal(await page.locator('#stations .card').count(),4);
      assert.equal(await page.locator('#login-panel').isVisible(),false);
      for (const id of ['configuration', 'gpio-settings', 'network-settings', 'ota-settings', 'danger-settings']) {
        assert.equal(await page.locator('#'+id+' summary').isVisible(),true);
      }
      assert.equal(await page.locator('[data-t="security"]').isVisible(),true);

      await page.locator('#all-sleep').click();
      await waitState(1, 'sleep');
      await waitState(3, 'standby');
      await page.locator('#all-on').click();
      await waitState(2, 'booting');
      await waitState(2, 'on');
      await waitState(4, 'unknown');
      await page.locator('#sleep-2').click();
      await waitState(2, 'sleep');
      await waitState(1, 'on');

      await page.locator('#demo-debug').click();
      await page.locator('#station-info-1').click();
      await page.waitForFunction(() => document.getElementById('station-info-data').textContent.includes('LHB-DEMO-01'));
      await page.locator('#station-info-dialog button').click();
      await page.locator('#configuration summary').click();
      await page.locator('#scan').click();
      await page.locator('#scan-results li').first().waitFor();
      assert.equal(await page.locator('#scan-results li').count(),3);
      await page.locator('#edit-name-1').fill('Demo Station 1');
      await page.locator('#save').click();
      await page.waitForFunction(() => document.getElementById('name-1').textContent === 'Demo Station 1');
      await page.locator('#gpio-settings summary').click();
      await page.locator('#gpio-pin-0').selectOption('27');
      await page.locator('#gpio-form button').click();
      await page.locator('#network-settings summary').click();
      assert.match(await page.locator('#api-key').textContent(),/^0{23}1$/);
      await page.locator('#ota-settings summary').click();
      await page.locator('#ota-update').click();
      await page.waitForFunction(() => document.getElementById('ota-progress').value === 100);
      await page.locator('#danger-settings summary').click();
      await page.locator('#factory-reset').click();
      await page.locator('#reset-key').waitFor();
      await page.locator('#reset-cancel').click();
      assert.equal(await page.locator('#reset-preview').isVisible(),false);
      await page.locator('#matter-settings summary').click();
      await page.locator('#matter-open').click();
      await page.locator('#matter-code').waitFor();
      assert.equal(await page.locator('#matter-code').textContent(),'0000-000-0000');
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth > innerWidth),false);
      assert.equal(await page.evaluate(async () => (await fetch('/api/ota')).status),404);
      // The CSP also blocks browser networking that does not go through the mock fetch.
      assert.equal(await page.evaluate(() => new Promise(resolve => {
        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/api/firmware');
        xhr.onerror = () => resolve(false);
        xhr.onload = () => resolve(true);
        xhr.send();
      })),false);
      assert.deepEqual(backendRequests,[]);
      assert.deepEqual(errors,[]);
      await page.locator('#logout').click();
      await page.locator('#login-password').fill('demo');
      await page.locator('#login-form button').click();
      await page.locator('#dashboard').waitFor();
      await page.locator('#demo-back').click();
      assert.equal(page.url(),base+'?lang='+lang);
      await page.close();
    }
    console.log('Dashboard demo passed EN/DE desktop and mobile, power, debug, Matter, station settings, GPIO, OTA, maintenance, login and network isolation.');
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exit(1); });
