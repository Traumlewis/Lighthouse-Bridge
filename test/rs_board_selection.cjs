const {chromium}=require('playwright'),fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
(async()=>{const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||'/usr/bin/chromium',headless:true,args:['--no-sandbox']});try{
 for(const lang of ['en','de']) {
 const page=await browser.newPage({viewport:{width:390,height:1000}}),errors=[];let unsafe=false;page.on('pageerror',e=>errors.push(e.message));
 const root=path.resolve('_site');await page.route('https://flasher.test/Lighthouse-Bridge/**',route=>{
 const relative=new URL(route.request().url()).pathname.slice('/Lighthouse-Bridge/'.length),file=path.join(root,relative||'index.html');
 if(!file.startsWith(root+path.sep)||!fs.existsSync(file))return route.fulfill({status:404});
 if(unsafe&&relative==='rs-matter-esp32-key-manifest.json'){const m=JSON.parse(fs.readFileSync(file));m.builds[0].parts[0].offset=0;return route.fulfill({json:m});}
 if(unsafe&&relative==='rs-matter-c3-supermini-manifest.json'){const m=JSON.parse(fs.readFileSync(file));m.builds[0].chipFamily='ESP32';return route.fulfill({json:m});}
 if(unsafe&&relative==='rs-matter-xiao-s3-manifest.json')return route.fulfill({json:JSON.parse(fs.readFileSync(path.join(root,'rs-matter-s3-supermini-manifest.json')))});
 if(unsafe&&relative==='rs-matter-s3-zero-manifest.json')return route.fulfill({json:JSON.parse(fs.readFileSync(path.join(root,'rs-matter-s3-supermini-manifest.json')))});
 if(unsafe&&relative==='rs-matter-c6-zero-manifest.json')return route.fulfill({json:JSON.parse(fs.readFileSync(path.join(root,'rs-matter-c6-supermini-manifest.json')))});
 const type=/\.m?js$/.test(file)?'application/javascript':file.endsWith('.json')?'application/json':file.endsWith('.html')?'text/html':file.endsWith('.css')?'text/css':'application/octet-stream';return route.fulfill({contentType:type,body:fs.readFileSync(file)});
 });
 await page.goto('https://flasher.test/Lighthouse-Bridge/?lang='+lang);
 await page.waitForFunction(()=>!document.querySelector('#matter-download').hidden);
 const version=page.locator('#firmware-version');
 assert.equal(await page.locator('.hero .eyebrow').textContent(),'Matter · ESP32 / C3 / S3 / C6');
 const trademark=page.locator('footer .trademark-notice');
 assert.match(await trademark.textContent(),lang==='en'?/trademarks of Valve Corporation/:/Marken der Valve Corporation/);
 for(const width of [1040,390,320]){
   await page.setViewportSize({width,height:1000});
   const heading=await page.locator('.install-heading').boundingBox();
   const badge=await version.boundingBox();
   assert.equal(badge.x+badge.width,heading.x+heading.width);
   assert.equal(badge.y,heading.y);
   assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);
 }
 await page.setViewportSize({width:390,height:1000});
 const boards=['esp32','esp32-key','weact-c3','c3-supermini','s3-supermini','xiao-c3','xiao-s3','c3-zero','s3-zero','c6-devkitc-1','xiao-c6','c6-zero','waveshare-c6-dev-kit','c6-supermini'];
 assert.deepEqual(await page.locator('#rs-board option').evaluateAll(options=>options.map(option=>option.value)),boards);
 for(const board of boards){
 await page.locator('#rs-board').selectOption(board);await page.waitForFunction(()=>!document.querySelector('#matter-download').hidden);
 const manifest=board==='esp32'?'manifest.json':`rs-matter-${board}-manifest.json`;
 assert.equal(await version.textContent(),'LH-Bridge '+JSON.parse(fs.readFileSync(path.join(root,manifest))).version);
 assert.doesNotMatch(await page.locator('#matter-load').textContent(),/LH-Bridge/);
 assert.equal(await page.locator('#matter-installer').getAttribute('manifest'),manifest);
 assert.match(await page.locator('#matter-download').getAttribute('href'),new RegExp('firmware/rs-matter/'+(board==='esp32'?'':board+'/')));
 assert.equal(await page.locator('#matter-confirm').isChecked(),false);assert.equal(await page.locator('#matter-install').isDisabled(),true);
 await page.locator('#matter-confirm').check();await page.waitForFunction(()=>!document.querySelector('#matter-install').disabled);
 }
 unsafe=true;
 for(const board of ['esp32-key','c3-supermini','xiao-s3','s3-zero','c6-zero']){
  await page.locator('#rs-board').selectOption(board);
  await page.waitForFunction(()=>document.querySelector('#matter-load').classList.contains('error'));
  assert.equal(await version.isHidden(),true);
  assert.equal(await page.locator('#matter-install').isDisabled(),true);
  assert.equal(await page.locator('#matter-ota').isHidden(),true);
 }
 assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth),false);assert.deepEqual(errors,[]);await page.close();
 }console.log('WebFlasher board selection passed: 14 manifests/downloads, consent reset, wrong offset, chip and board rejected, EN/DE mobile.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1);});
