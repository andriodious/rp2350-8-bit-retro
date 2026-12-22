const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME_PATH,headless:true});
 try {
  const page=await browser.newPage();let errors=[],commands=[];
  page.on('pageerror',e=>errors.push(e.message));
  const html=fs.readFileSync(path.join(__dirname,'../../src/common/api/web/index.html'),'utf8');
  let sample={machine:'master',bluetooth:{state:'idle',scan_id:0,devices:[],axes:[0,0,0,0],buttons:[0,0,0,0,0,0,0,0]}};
  await page.route('**/*',route=>{
   const u=new URL(route.request().url());
   if(u.pathname==='/')return route.fulfill({contentType:'text/html',body:html});
   if(u.pathname==='/api/bluetooth'){
    const command=route.request().postData();commands.push(command);
    if(command==='scan')Object.assign(sample.bluetooth,{state:'scanning',scan_id:3,devices:['01:02:03:04:05:06 Nimbus','01:02:03:04:05:07 Nimbus']});
    if(command.startsWith('joystick pick '))Object.assign(sample.bluetooth,{state:'connected',remembered:true,address:command.slice(-17)});
    if(command==='disconnect')Object.assign(sample.bluetooth,{state:'idle',address:''});
    return route.fulfill({contentType:'application/json',body:'{"ok":true}'});
   }
   return route.fulfill({contentType:'application/json',body:JSON.stringify(u.pathname==='/api/status'?sample:{})});
  });
  await page.goto('http://presto.test/');
  assert((await page.title()).includes('RP2350 8-bit Retro'));
  await page.locator('#bluetoothPanel').waitFor({state:'visible'});
  assert.equal(await page.locator('#soundon').getAttribute('title'),"Play BBC Master sound through the speaker");
  assert.equal(await page.locator('#capture').getAttribute('title'),"Send your keyboard input to the selected machine");
  await page.getByRole('button',{name:'Scan for controllers',exact:true}).click();
  await page.locator('#btDevices').selectOption({index:2});
  await page.evaluate(()=>show(status));
  assert((await page.locator('#btDevices option:checked').textContent()).includes('01:02:03:04:05:07'));
  await page.getByRole('button',{name:'Connect',exact:true}).click();
  await page.getByRole('button',{name:'Disconnect',exact:true}).click();
  await page.waitForFunction(()=>!document.querySelector('#btScan').disabled);
  assert.deepStrictEqual(commands,['scan','joystick pick 3 01:02:03:04:05:07','disconnect']);
  await page.locator('#bluetoothPanel summary').click();
  await page.getByRole('button',{name:'Default mappings',exact:true}).click();
  assert.equal(await page.locator('#btPort').inputValue(),'1');
  await page.getByRole('button',{name:'Apply controls',exact:true}).click();
  await page.waitForFunction(()=>document.querySelector('#btError').textContent==='Controls saved for this machine.');
  assert.equal(commands[3],'config 1 1 0 15 0 0 57 41 25 121 -2 -1 -1 -1 -1 -1 -1 -1 -1');
  await page.locator('#btMode').selectOption('2');await page.locator('#btMap4').selectOption('98');
  await page.evaluate(()=>show({...status,machine:'master',bluetooth:{state:'connected',devices:[],config:Array(19).fill(0)}}));
  assert.equal(await page.locator('#btMap4').inputValue(),'98'); // polling preserves unsaved changes
  await page.evaluate(()=>show({...status,machine:'c64',bluetooth:{state:'idle',devices:[]}}));
  assert.equal(await page.locator('#soundon').getAttribute('title'),'Play Commodore 64 sound through the speaker');
  await page.getByRole('button',{name:'Default mappings',exact:true}).click();
  assert.equal(await page.locator('#btPort').inputValue(),'2');assert.equal(await page.locator('#btMap0').inputValue(),'71');
  await page.evaluate(()=>show({...status,machine:'beeb',bluetooth:{state:'idle',devices:[]}}));
  assert(await page.locator('#btMap4 option[value="98"]').count());
  const pending=page.waitForEvent('download');await page.getByRole('button',{name:'Download controller status'}).click();
  const file=await (await pending).path();assert.equal(JSON.parse(fs.readFileSync(file)).bluetooth.state,'idle');
  sample={machine:'c64'};await page.evaluate(()=>show({machine:'c64'}));assert(await page.locator('#bluetoothPanel').isHidden());
  sample={machine:'master',bluetooth:{state:'idle',devices:[],remembered:true,save_error:false,save_pending:false}};
  await page.evaluate(s=>show(s),sample);
  assert((await page.locator('#btStorage').textContent()).includes('Joystick remembered'));
  await page.getByRole('button',{name:'Reconnect',exact:true}).click();
  await page.waitForFunction(()=>document.querySelector('#btError').textContent.includes('One click is enough'));
  await page.evaluate(()=>show({machine:'master',bluetooth:{state:'connecting',devices:[],remembered:true,reconnect_enabled:true}}));
  assert((await page.locator('#btConnection').textContent()).includes('no further clicks needed'));
  await page.evaluate(s=>show(s),sample);
  await page.getByRole('button',{name:'Forget',exact:true}).click();
  await page.waitForFunction(()=>!document.querySelector('#btScan').disabled);
  assert(commands.includes('reconnect')&&commands.includes('forget'));
  await page.evaluate(()=>show({machine:'master',bluetooth:{state:'idle',devices:[],save_error:true}}));
  assert((await page.locator('#btStorage').textContent()).includes('Saving failed'));
  const cleanHtml=html.replace('const WEBDIAG = true;','const WEBDIAG = false;');
  assert.notEqual(cleanHtml,html);
  await page.route('**/*',route=>route.fulfill({contentType:new URL(route.request().url()).pathname==='/'?'text/html':'application/json',body:new URL(route.request().url()).pathname==='/'?cleanHtml:JSON.stringify({machine:'master',bluetooth:{state:'connected',devices:[],remembered:true}})}));
  await page.reload();await page.locator('#bluetoothPanel').waitFor({state:'visible'});
  assert(await page.locator('#btValues').isHidden());assert(await page.locator('#btDownload').isHidden());
  assert(await page.getByRole('button',{name:'Reconnect',exact:true}).isVisible());
  await page.locator('#bluetoothPanel summary').click();assert(await page.locator('#btMode').isVisible());
  assert.deepStrictEqual(errors,[]);console.log('Bluetooth controls, status download and disabled-build visibility passed');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1)});
