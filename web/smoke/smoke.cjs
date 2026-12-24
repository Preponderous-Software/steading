// Smoke test for the browser build in headless Chromium (Playwright).
//
//   node web/smoke/smoke.cjs <url> <out-dir> [--phone]
//
// Checks: the page starts with no page errors; the wasm rules give the pinned
// determinism fingerprint (tests/test_determinism.cpp); the canvas draws a
// colony (not one flat colour); a mouse drag designates tiles (desktop) or a
// tap with the Hut tool plans a hut (phone profile, touch). Writes PNGs to
// <out-dir>.
'use strict';
const path = require('path');
// The harness around these checks (the command line, Chromium, fail, status,
// until, colourCount and the loading shell's checks) is the Strata web kit's
// smoke/, vendored in web/strata-kit/smoke/ (web/strata-kit/SOURCES). Opening
// the page and the last line stay Steading's own: the page is opened with
// ?seed=42 and is ready once window.steading.status exists, and the last line
// gives the tick and the settlers.
const { startSmoke } = require('../strata-kit/smoke/service.cjs');

const FINGERPRINT = '09826a6da618223a';  // seed 42, 64x64, 30 settlers, 1000 ticks

(async () => {
  const smoke = await startSmoke({ playwright: require('playwright'), game: 'steading', untilMs: 15000 });
  const { page, url, outDir, phone, errors, browser, fail, status, until, colourCount } = smoke;

  // The main loop keeps the load event from ever firing: wait for commit only.
  await page.goto(url + (url.includes('?') ? '&' : '?') + 'seed=42', { waitUntil: 'commit' });
  try {
    await page.waitForFunction(() => window.steading && window.steading.status, null, { timeout: 60000 });
  } catch (e) {
    await fail('the game never became ready: ' + errors.join(' | '));
  }

  const fp = await page.evaluate(() => window.steading.fingerprint(42, 1000));
  console.log('wasm fingerprint (seed 42, 1000 ticks): ' + fp);
  if (fp !== FINGERPRINT) await fail(`fingerprint ${fp}, expected ${FINGERPRINT}`);

  // A first visit opens with the goal card, and the colony waits behind it; Start puts it away and sets it going.
  if (!(await page.locator('#help.first').isVisible())) await fail('the goal card did not show on a first visit');
  const waiting = await status();
  await page.waitForTimeout(1500);
  if (!waiting.paused || (await status()).tick !== waiting.tick) await fail('the colony did not wait behind the goal card');
  await page.locator('#helpClose').click();
  if (await page.locator('#help').isVisible()) await fail('Start did not close the goal card');
  if ((await until((st) => !st.paused)).paused) await fail('Start did not set the colony going');

  let s = await status();
  if (s.seed !== 42) await fail('seed from the URL was not used: ' + s.seed);
  await page.waitForTimeout(1500);
  const t0 = (await status()).tick;
  if (t0 <= waiting.tick) await fail('the colony does not tick in real time');

  await page.evaluate(() => window.steading.advance(300));
  await page.waitForTimeout(800);
  const shot = await page.screenshot({ path: path.join(outDir, 'steading.png'), timeout: 180000 });
  const colours = colourCount(shot);
  console.log(`screenshot: ${colours} distinct colours`);
  if (colours < 12) await fail('the canvas looks blank (' + colours + ' colours)');

  const box = await page.locator('#canvas').boundingBox();
  const cx = box.x + box.width / 2, cy = box.y + box.height / 2;
  if (phone) {
    // Touch: pick the Hut tool and tap the map.
    await page.locator('[data-tool="2"]').tap();
    await page.touchscreen.tap(cx + 30, cy + 30);
    s = await until((st) => !/new colony|^playing/.test(st.message));
    console.log('after a tap with the Hut tool: ' + s.message);
    if (!/hut|wood|water|occupied|tile|bounds|stand|place/i.test(s.message) || /new colony|^playing/.test(s.message))
      await fail('a tap did not reach the game: ' + s.message);
  } else {
    await page.mouse.move(cx - 120, cy - 80);
    await page.mouse.down();
    await page.mouse.move(cx + 120, cy + 80, { steps: 8 });
    await page.mouse.up();
    s = await until((st) => /^designated/.test(st.message));
    console.log('after a drag: ' + s.message);
    if (!/^designated [1-9]\d* tile/.test(s.message)) await fail('a drag did not designate tiles: ' + s.message);
    await page.keyboard.press('Tab');
    await page.keyboard.down('KeyW');
    await page.waitForTimeout(600);
    await page.keyboard.up('KeyW');
    s = await until((st) => st.flying);
    if (!s.flying) await fail('Tab did not switch to the free-fly camera');
    await page.screenshot({ path: path.join(outDir, 'steading-fly.png'), timeout: 180000 });
  }
  await page.locator('#pause').click();
  if (!(await until((st) => st.paused)).paused) await fail('the Pause button did not pause');

  // The loading shell finished; and without WebGL 2 it shows the trailer (or
  // its still) and says why, and the engine never downloads (a started
  // .wasm request is cancelled).
  await smoke.loaderChecks();

  if (errors.length) await fail('page errors: ' + errors.join(' | '));
  console.log(`OK (${phone ? 'phone' : 'desktop'}): tick ${s.tick}, ${s.settlers} settlers`);
  await browser.close();
})().catch((e) => {
  console.error(e);
  process.exit(1);
});
