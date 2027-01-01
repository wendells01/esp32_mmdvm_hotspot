// Run from the repository root with Playwright installed. Uses the actual firmware
// fragments and synthetic API responses. Does not connect to a radio or a master.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const { chromium } = require('playwright');
const read = name => fs.readFileSync('src/web/' + name, 'utf8');
const cppStrings = source => source.split('\n')
  .filter(l => l.trim().startsWith('html += "') || l.trim().startsWith('css += "'))
  .flatMap(l => l.match(/"(?:[^"\\]|\\.)*"/g) || []).map(s => JSON.parse(s)).join('');
const styles = read('include/styles.h');
const css = cppStrings(styles.slice(styles.indexOf('css += "<style>'), styles.indexOf('css += "</style>'))) + '</style>';
const dmr = read('pages/mode_dmr.h');
const [br, card, js] = Array.from(dmr.matchAll(/R"BM\(([\s\S]*?)\)BM"/g), m => m[1]);
const home = read('pages/main.h');
const modeJS = home.match(/R"JS\((\s*var MODE_GROUPS=[\s\S]*?)\)JS"/)[1];
const listsJS = cppStrings(home.slice(home.indexOf('// Service status polling'), home.indexOf('// Modes grouped by')));
const select = cppStrings(dmr.split('\n').filter(l => l.includes("id='tg-g'")).join('\n'));
const html = '<!doctype html><meta charset=utf-8>' + css +
  '<div class="container"><div class="admin-grid">' + card + '</div><input id="tg-q">' + select + br +
  '<select id="active-mode"></select><div id="mode-status-active"></div><div id="mode-status-list"></div>' +
  '<div id="service-status-list"></div></div><script>function tgSearch(){window.region=document.querySelector("#tg-g").value;}' +
  js + modeJS + listsJS + 'pollModeStatus();pollModeCore();</script>';

async function check(browser, width) {
  let adaptive = false, failSave = false;
  const errors = [];
  const page = await browser.newPage({viewport: {width, height: 820}});
  page.on('pageerror', e => errors.push(e.message));
  await page.route('**/*', async r => {
    const path = new URL(r.request().url()).pathname;
    if (path === '/') return r.fulfill({contentType: 'text/html', body: html});
    if (path === '/api/mode-core') return r.fulfill({json: {active:'dmr', modes:[{key:'dmr',name:'DMR',implemented:true}]}});
    if (path === '/api/mode-status') return r.fulfill({json: [{id:'dmr',label:'DMR',enabled:true,connected:true}]});
    if (path === '/api/service-status') return r.fulfill({json: [{id:'telegram',label:'Telegram',enabled:true}]});
    if (path !== '/api/bm-quality') { errors.push(path); return r.abort(); }
    if (r.request().method() === 'POST') {
      if (failSave) return r.fulfill({status:500});
      adaptive = r.request().postData() === 'adaptive=1';
    }
    return r.fulfill({json: {rtt:77,sessions:2,ignored:0,gaps:4,fills:1,drops:0,prefill:360,adaptive,
                             events:[{reason:'Wi-Fi desconectado',age:35}]}});
  });
  await page.goto('http://test.local/');
  await page.waitForFunction(() => document.querySelector('#bm-link').textContent.includes('77 ms'), null, {timeout:8000});
  await page.waitForFunction(() => document.querySelector('#mode-status-active').textContent.includes('CONNECTED'));
  assert.deepEqual(await page.locator('#active-mode option').allTextContents(), ['DMR', 'Off']);
  assert.match(await page.locator('#bm-events').textContent(), /Wi-Fi desconectado/);
  assert.match(await page.locator('#service-status-list').textContent(), /Telegram/);
  const box = page.locator('#bm-adaptive');
  await box.click();
  await page.waitForFunction(() => !document.querySelector('#bm-adaptive').disabled);
  assert(adaptive && await box.isChecked());
  failSave = true;
  await box.click();
  await page.waitForFunction(() => !document.querySelector('#bm-adaptive').disabled);
  assert(await box.isChecked());
  await page.getByText('Brasil · 724').click();
  assert.equal(await page.evaluate(() => window.region), '724');
  assert.deepEqual(errors, []);
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth - innerWidth), 0);
  console.log(width, 'passed');
  await page.close();
}
(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH || undefined});
  try { for (const width of [360, 1280]) await check(browser, width); }
  finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
