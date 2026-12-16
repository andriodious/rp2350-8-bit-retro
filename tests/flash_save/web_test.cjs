// Run with Playwright and CHROME_PATH set to a local Chromium browser if needed.
const {chromium} = require('playwright');
const assert = require('node:assert/strict');
const html = require('node:fs').readFileSync(require('node:path').join(__dirname,
  '../../src/common/api/web/index.html'), 'utf8');

(async () => {
  const browser = await chromium.launch({executablePath:process.env.CHROME_PATH, headless:true});
  try {
    const errors = [], saves = [];
    const page = await browser.newPage({viewport:{width:375, height:812}});
    page.on('pageerror', e => errors.push(e.message));
    const sample = {machine:'master', board:'presto', builtin:'Test title', disc:null,
      system:{machines:['master','beeb','c64','spectrum']}, flash_save:'idle',
      app:{state:'none'}, core0:15, core1:25, mhz:250, temp:35};
    await page.route('**/*', async route => {
      const req = route.request(), path = new URL(req.url()).pathname;
      if (path === '/') return route.fulfill({contentType:'text/html', body:html});
      if (path === '/api/flash-save/flush') {
        assert.equal(req.method(),'POST');
        saves.push(route);
        return;
      }
      return route.fulfill({json:path === '/api/status' ? sample : {}});
    });
    await page.goto('http://presto.test/');
    const button = page.getByRole('button', {name:'Save to flash now'});
    const note = page.locator('#flashState');
    await button.waitFor({timeout:5000});
    // Step the real status renderer synchronously for deterministic race tests.
    await page.evaluate(() => { clearTimeout(pollTimer); pollSoon = () => {}; });
    const show = (state, machine='master', disc=null) =>
      page.evaluate(s => show(s), {...sample, machine, disc, flash_save:state});
    assert(await button.isDisabled());
    await show('busy');
    assert(await button.isDisabled());
    assert.match(await note.textContent(), /Waiting/);
    await show('pending');
    assert(await button.isEnabled());
    const click = async () => {
      const count = saves.length;
      await button.click({timeout:3000});
      for (let i=0; i<100 && saves.length===count; ++i) await new Promise(r=>setTimeout(r,10));
      assert.equal(saves.length,count+1);
    };
    await click();
    await show('pending');
    assert(await button.isDisabled());
    assert.equal(saves.length,1);
    await saves[0].fulfill({json:{saved:true}});
    await page.waitForFunction(() => !flashSaving);
    await show('idle');
    assert.match(await note.textContent(), /saved to flash/);
    for (const [index, code] of [[1,409],[2,500]]) {
      await show('pending','beeb');
      await click();
      await page.waitForFunction(() => flashSaving);
      assert.equal(saves.length,index+1);
      await saves[index].fulfill({status:code,json:{error:'Please retry'}});
      await page.waitForFunction(() => !flashSaving);
      assert.match(await note.textContent(), /retry/);
    }
    await show('failed','beeb');
    assert(await button.isEnabled());
    await click();
    await show('pending','beeb','other.ssd');
    assert(await button.isHidden());
    await saves[3].fulfill({json:{saved:true}});
    for (const machine of ['c64','spectrum']) {
      await show('pending',machine);
      assert(await button.isHidden());
    }
    await show('unavailable');
    assert(await button.isHidden());
    await show('idle');
    assert.doesNotMatch(await note.textContent(), /saved to flash/);
    assert.deepEqual(errors,[]);
    console.log('PASS web control on both BBC machines, busy, manual save, retry, media change and hidden states');
  } finally {
    await browser.close();
  }
})().catch(e => { console.error(e); process.exitCode = 1; });
