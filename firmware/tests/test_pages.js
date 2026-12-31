// Opens the dashboard and the status page in a real browser with a pretend dongle.
// Needs playwright.  node firmware/tests/test_pages.js [folder for screenshots]
const fs = require('fs'), path = require('path'), assert = require('assert');
const {chromium} = require('playwright');
const app = f => fs.readFileSync(path.join(__dirname, '../../app', f), 'utf8');
(async () => {
  const b = await chromium.launch(), p = await b.newPage({viewport: {width: 390, height: 844}});
  const errs = []; p.on('pageerror', e => errs.push(String(e)));
  let sock, status = {code: 'silent', title: 'Nothing is heard from the car', help: 'Turn the ignition on.', state: 'listening', kbps: 500, frames: 0, frames_s: 0,
    heard_at: '500 kbps: 0, 250: 0, 125: 0', errors_at: '500 kbps: 0, 250: 0, 125: 0', bus_errors: 0, replies: 0, timeouts: 0, refused: 0, rx_alive: true, self_test: 'FAILED', up_s: 12, build: '2'};
  await p.route('http://192.168.4.1/**', r => {
    const u = new URL(r.request().url()).pathname;
    if (u === '/status.json') return r.fulfill({json: status});
    return r.fulfill({contentType: 'text/html', body: app(u === '/status' ? 'status.html' : 'dashboard.html')});
  });
  await p.routeWebSocket(/\/ws$/, ws => { sock = ws; });
  await p.goto('http://192.168.4.1/');
  while (!sock) await p.waitForTimeout(50);
  assert(await p.locator('#why').isHidden());
  sock.send(JSON.stringify({status: {code: status.code, title: status.title}}));
  await p.waitForSelector('#why:visible');
  assert.strictEqual(await p.locator('#why').textContent(), 'Nothing is heard from the car. Tap for details.');
  for (let i = 0; i < 6; i++) { assert.strictEqual(await p.locator('.w.hot').count(), 0); await p.waitForTimeout(80); }
  if (process.argv[2]) await p.screenshot({path: path.join(process.argv[2], 'dashboard.png')});
  sock.send(JSON.stringify({t: 1, v: {rpm: 6500, speed: 42}})); sock.send(JSON.stringify({status: {code: 'ok', title: 'x'}}));
  await p.waitForSelector('#why', {state: 'hidden'});
  await p.waitForSelector('.w.hot');
  sock.send(JSON.stringify({status: {code: 'silent', title: status.title}}));
  await p.click('#why');
  await p.waitForSelector('td');
  assert.strictEqual(await p.locator('h1').textContent(), status.title);
  assert((await p.locator('#rows').innerText()).includes('500 kbps'));
  assert(/self-test\s+FAILED/.test(await p.locator('#rows').innerText()));
  if (process.argv[2]) await p.screenshot({path: path.join(process.argv[2], 'status.png')});
  assert.deepStrictEqual(errs, []);
  await b.close();
  console.log('dashboard and status page work in the browser');
})().catch(e => { console.error(e); process.exit(1); });
