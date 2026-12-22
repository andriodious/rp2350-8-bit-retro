// Run the complete generated page without a network dependency.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8'),events={},elements={},actions=[];
const mk=tag=>({tagName:tag?.toUpperCase(),style:{},dataset:{},children:[],querySelectorAll:()=>machines,parentElement:{},value:'',classList:{toggle(){},contains(){return false},remove(){},add(){}},
 get options(){return this.children},setPointerCapture(){},setAttribute(name,value){this[name]=value},addEventListener(){},after(){},insertAdjacentElement(){},focus(){},click(){},
 append(...v){this.children.push(...v)},appendChild(x){this.append(x);x.row=this},
 replaceWith(b){const r=this.row;r.children[r.children.indexOf(this)]=b;b.row=r},
 get lastElementChild(){return this.children.at(-1)},
 remove(){this.row.children.splice(this.row.children.indexOf(this),1)},add(x){this.appendChild(x)},replaceChildren(...v){this.children=v}});
const machines=[...page.matchAll(/data-m="(\w+)"/g)].map(m=>({...mk(),dataset:{m:m[1]}}));
const get=id=>elements[id]??=mk();
get('btMode').append(mk(),mk(),mk());
const disc='blank.adf',plugin={state:'none'};
const tank='C1:02:03:04:05:08',classic='01:02:03:04:05:07',other='01:02:03:04:05:09';
const devices=[
 {name:'Mouse',transport:'Classic',address_type:0,class:1408,hid_hint:true,address:classic},
 {name:'Tank Mouse',transport:'BLE',address_type:1,class:0,hid_hint:true,address:tank},
 {name:'<b>Mouse</b>',transport:'BLE',address_type:0,class:0,hid_hint:true,address:other}
];
let discovery={state:'idle',devices:[]},postFailure,postGate,getGate;
function deferred(){
 let resolve;
 const promise=new Promise(done=>{resolve=done;});
 return {promise,resolve};
}
const mouseScan=(scan_id,phase,results=devices)=>({
 state:phase?'classic_scan':'finished',mouse_scan:true,scan_id,phase,devices:results
});
const status={app:plugin,disc,machine:'a3000',board:'presto',mhz:250,sound:{on:true,vol:25},speed:95,ntp:true,
 bluetooth:{devices:['01:02:03:04:05:06 Nimbus'],state:'idle'},bluetooth_keyboard:{state:'idle',transport:'Classic',address:'00:00:00:00:00:00',remembered:false,reconnect:true},bluetooth_mouse:{state:'idle',remembered:false},keyboard_discovery:true};
const context={document:{getElementById:get,createElementNS:(_,tag)=>mk(tag),createElement:tag=>Object.defineProperty(mk(tag),"id",{set(id){elements[id]=this}}),addEventListener(){},querySelectorAll:s=>s.includes('button')?machines:[]},
 addEventListener:(name,cb)=>events[name]=cb,AbortController,setInterval(){},setTimeout(){},clearTimeout(){},performance,
 Option:function(name,value){return Object.assign(mk('option'),{value,textContent:name})},fetch:async(path,{body}={})=>{
 if(body!==undefined)actions.push([path,body]);
 if(path==='/api/bluetooth'){
  if(postGate)await postGate.promise;
  if(typeof postFailure==='number')return {ok:false,status:postFailure,json:async()=>({ok:false})};
  if(postFailure)throw postFailure;
  return {ok:true,json:async()=>({ok:true})};
 }
 if(path==='/api/keyboard/discovery'){
  const reply=structuredClone(discovery);
  if(getGate)await getGate.promise;
  return {ok:true,json:async()=>reply};
 }
 if(path==='/api/app')return {ok:true,json:async()=>plugin};
 if(path==='/api/status')return {ok:true,json:async()=>({...status,disc})};
 return {ok:true,json:async()=>path==='/api/discs'?{card:true,discs:[{name:'Elite.adf'},{name:'StarFighter3000.adf'}]}:status};
}};
context.window=context;
vm.createContext(context);
const run=s=>vm.runInContext(s,context);
run(page.split('<script>')[1].split('</script>')[0].replace('poll();\n\n// --- the RP2350','// --- the RP2350'));

const tick=()=>new Promise(resolve=>setImmediate(resolve));
async function show(){
 run('show('+JSON.stringify(status)+')');await tick();
}
async function refresh(result){
 discovery=result;await run('keyboardRefresh()');await tick();
}
const panels={
 joystick:{menu:'btDevices',prefix:'bt',scan:'scan',stop:'stop-scan'},
 keyboard:{menu:'keyboardChoice',prefix:'keyboard',scan:'keyboard-scan',stop:'keyboard-stop'},
 mouse:{menu:'mouseChoice',prefix:'mouse',scan:'mouse scan',stop:'keyboard-stop'}
};
const menu=kind=>get(panels[kind].menu);
const button=(kind,name)=>get(panels[kind].prefix+name);
const options=kind=>menu(kind).options.slice(1);
const selected=kind=>options(kind).find(o=>o.value===menu(kind).value);
const event=(id,type)=>run(page.split('id="'+id+'"')[1].split('>')[0].split(type+'="')[1].split('"')[0]);
function click(kind,name){
 const b=button(kind,name);
 assert(!b.disabled&&!b.hidden,kind+' '+name+' unavailable');
 return event(panels[kind].prefix+name,'onclick');
}
function choose(kind,option){
 assert(option&&!option.disabled&&!menu(kind).disabled&&options(kind).includes(option));
 menu(kind).value=option.value;
 event(panels[kind].menu,'onchange');
 assert.equal(selected(kind),option);
}
function checkChoice(kind,device){
 const option=selected(kind);
 assert(option,'Missing '+kind+' '+device.address);
 assert(option.textContent.includes(device.name||'Unnamed '+kind));
 assert(option.textContent.includes(device.transport));
 assert(option.textContent.includes(device.address));
 assert(!option.innerHTML&&!menu(kind).disabled&&!button(kind,'Connect').disabled);
 return option;
}
async function expectPost(action,body){
 const n=actions.length;
 await action();await tick();
 assert.deepEqual(actions.slice(n),[['/api/bluetooth',body]]);
}
async function stale(kind,old){
 const n=actions.length;
 await run('pairingCommand("'+kind+'","pick",'+JSON.stringify(old.value)+')');await tick();
 assert.equal(actions.length,n,'stale '+kind+' issued a command');
}
const press=(kind,name,body)=>expectPost(()=>click(kind,name),body);
const scan=kind=>press(kind,'Scan',panels[kind].scan);
const idle={state:'idle',devices:[]};
const idleMouse={state:'idle',remembered:false};
const classicAddress='01:02:03:04:05:06';
setImmediate(async()=>{
 if(process.argv[3]==='--shared'){
  delete status.bluetooth_mouse;
  for(const machine of ['master','beeb','c64','spectrum']){
   status.machine=machine;
   status.bluetooth={state:'idle',devices:[],scan_id:0};
   discovery=idle;
   await show();assert(get('classicMousePanel').hidden);
   await scan('joystick');
   status.bluetooth={state:'scanning',scan_id:27,devices:[classicAddress+' Nimbus',other+' Nimbus']};
   await show();choose('joystick',options('joystick')[1]);
   get('btMap4').value='98';
   await show();assert.equal(get('btMap4').value,'98');
   await press('joystick','Connect','joystick pick 27 '+other);
   status.bluetooth={state:'connected',remembered:true,address:other,devices:[]};
   await show();assert(get('btIdentity').textContent.includes(other));
   discovery={state:'classic_scan',scan_id:28,devices:[devices[0]]};
   await scan('keyboard');checkChoice('keyboard',devices[0]);
   await press('keyboard','Connect','keyboard pick 28 '+classic);
   discovery=idle;status.bluetooth_keyboard={state:'connected',remembered:true,transport:'Classic',address:classic};
   await show();assert(get('keyboardIdentity').textContent.includes(classic));
   await expectPost(()=>run('keyboardMappingStart()'),'keyboard capture');
   await expectPost(()=>run('keyboardMappingCancel()'),'keyboard capture-cancel');
   await press('keyboard','Disconnect','keyboard disconnect');
   await press('joystick','Disconnect','disconnect');
   status.bluetooth_keyboard={state:'idle',remembered:false};
  }
  console.log('Master, Beeb, C64 and Spectrum shared selectors, mappings and keyboard capture passed');
  return;
 }
 await show();assert(!get('classicMousePanel').hidden);
 assert(get('keyboardIdentity').hidden);
 assert(!menu('keyboard').options[0].textContent.includes('00:00:00:00:00:00'));
 if(['--keyboard-discovery','--joystick-discovery'].includes(process.argv[3])){
  const kind=process.argv[3].slice(2,-10);
  const result=JSON.parse(fs.readFileSync(0,'utf8'));
  if(kind==='keyboard')discovery=result;
  await scan(kind);
  if(kind==='joystick'){
   status.bluetooth=result.bluetooth||result;
   await show();
  }
  if(process.argv[4])choose(kind,options(kind).find(o=>o.peerAddress===process.argv[4]));
  assert(selected(kind)?.textContent.includes(selected(kind).peerAddress));
  await click(kind,'Connect');
  assert.equal(actions.length,2);
  assert.equal(actions[1][0],'/api/bluetooth');
  process.stdout.write(actions[1][1]);
  return;
 }
 if(process.argv[3]==='--discovery'){
  discovery=JSON.parse(fs.readFileSync(0,'utf8'));
  await scan('mouse');
  assert(!get('mouseStopScan').hidden);
  checkChoice('mouse',{name:'Tank Mouse',transport:'BLE',address:'06:05:04:03:02:01'});
  await click('mouse','Connect');
  assert.equal(actions.length,2);
  assert.equal(actions[1][0],'/api/bluetooth');
  process.stdout.write(actions[1][1]);
  return;
 }
 for(const [kind,p] of Object.entries(panels)){
  const section=page.split('id="'+p.prefix+'Scan"')[1].split('</div>')[0];
  const expected=[p.prefix+'StopScan',p.menu,...['Connect','Disconnect','Reconnect','Forget'].map(name=>p.prefix+name)];
  assert.deepEqual([...section.matchAll(/id="([^"]+)"/g)].slice(0,6).map(m=>m[1]),expected,kind+' controls order');
 }
 assert.doesNotMatch(page,/Pair BLE mice again after a restart/);
 // A poll from before Scan must not clear the new list when it arrives late.
 const delayed=getGate=deferred();
 const oldPoll=run('keyboardRefresh()');
 getGate=null;
 const unnamed={...devices[1],name:'',hid_hint:false};
 discovery=mouseScan(11,'ble',[unnamed]);
 await scan('mouse');delayed.resolve();await oldPoll;
 assert(!get('mouseStopScan').hidden);assert(get('keyboardStopScan').hidden);
 assert(get('keyboardChoice').disabled);assert.match(get('mouseStatus').textContent,/BLE/);
 const first=checkChoice('mouse',unnamed);
 const duplicate={...devices[1],address:'D1:02:03:04:05:08'};
 await refresh(mouseScan(11,'ble',[duplicate,devices[1],devices[2]]));
 assert.equal(checkChoice('mouse',devices[1]),first,'poll replaced the selected option');
 assert.equal(options('mouse').length,3);
 const second=options('mouse').find(o=>o.textContent.includes(duplicate.address));
 choose('mouse',second);
 await refresh(mouseScan(11,'classic',[devices[2],devices[1],duplicate]));
 assert.match(get('mouseStatus').textContent,/Classic/i);
 assert.equal(checkChoice('mouse',duplicate),second,'scan phase changed selection');
 assert.equal(actions.length,1,'automatically connected on a result');
 choose('mouse',first);
 postGate=deferred();
 const n=actions.length;
 const taps=[click('mouse','Connect'),run("pairingCommand('mouse','pick',$('mouseChoice').value)")];
 await tick();postGate.resolve();postGate=null;
 discovery=idle;
 const ble={transport:'BLE',address:tank,state:'connected',established:true,remembered:false};
 status.bluetooth_mouse=ble;
 await Promise.all(taps);await show();
 assert.deepEqual(actions.slice(n),[['/api/bluetooth','mouse pick 11 1 '+tank]]);
 assert(get('mouseIdentity').textContent.includes(tank));
 assert.match(get('mouseStatus').textContent,/session/i);assert.doesNotMatch(get('mouseStatus').textContent,/remembered/i);
 await press('mouse','Disconnect','mouse disconnect');
 status.bluetooth_mouse={...ble,state:'idle',reconnect:false};
 await show();assert(!get('mouseReconnect').disabled);
 await refresh(mouseScan(12,null,[devices[0]]));choose('mouse',options('mouse')[0]);
 assert(get('mouseIdentity').textContent.includes(devices[0].address));
 assert(!get('mouseIdentity').textContent.includes(tank));
 assert(get('mouseConnect').disabled);await stale('mouse',selected('mouse'));
 await refresh(idle);
 await press('mouse','Reconnect','mouse reconnect');await show();
 for(const [error,message] of [[254,'Unsupported'],[255,'timed out']]){
  status.bluetooth_mouse.error=error;await show();assert(get('mouseStatus').textContent.includes(message));
 }
 await press('mouse','Forget','mouse forget');
 status.bluetooth_mouse=idleMouse;await show();

 // A second scan may offer its first result again. Subsequent changes
 // cannot silently redirect Connect, including reusing a prior address.
 discovery=mouseScan(12,'ble');await scan('mouse');
 const old=checkChoice('mouse',devices[0]);
 await refresh(mouseScan(12,'ble',[devices[1]]));await stale('mouse',old);
 assert(!selected('mouse')&&get('mouseConnect').disabled);
 await show();assert(!selected('mouse')&&get('mouseConnect').disabled);
 choose('mouse',options('mouse')[0]);const same=selected('mouse');
 await refresh(mouseScan(13));await stale('mouse',same);
 assert(!selected('mouse')&&get('mouseConnect').disabled);
 choose('mouse',options('mouse')[0]);const expired=selected('mouse');
 await refresh(idle);await stale('mouse',expired);
 assert.equal(options('mouse').length,0);

 await refresh({});assert.match(get('mouseStatus').textContent,/retry/i);
 await refresh(mouseScan(undefined));assert.match(get('mouseStatus').textContent,/reload/i);
 await refresh({...mouseScan(14,null,[
  {...devices[1],address_type:2},{...devices[2],address:'invalid'}
 ]),output_truncated:true});
 assert.equal(options('mouse').length,0);
 assert.match(get('mouseStatus').textContent,/omitted/i);

 // The keyboard and mouse share the discovery endpoint, never their selections.
 await refresh(mouseScan(14));assert(get('keyboardChoice').disabled);
 choose('mouse',options('mouse')[0]);const beforeKeyboard=selected('mouse');
 await refresh({state:'classic_scan',devices});await stale('mouse',beforeKeyboard);
 assert.equal(options('mouse').length,0);
 assert(!options('keyboard').some(x=>x.value===tank));
 assert(options('keyboard').some(x=>x.value===classic));
 assert(!get('keyboardStopScan').hidden);assert(get('mouseStopScan').hidden);
 assert(get('keyboardConnect').disabled); // legacy firmware requires Stop first
 await refresh(idle);

 discovery=mouseScan(15,'ble',[devices[2]]);
 await scan('mouse');
 checkChoice('mouse',devices[2]); // Name contains literal markup.
 postFailure=new Error('Network disconnected');
 await press('mouse','Connect','mouse pick 15 0 '+other);
 assert.match(get('mouseError').textContent,/confirmation/i);
 for(const [code,message] of [[404,/scan again/i],[409,/busy/i],[503,/starting/i]]){
  postFailure=code;
  await press('mouse','Connect','mouse pick 15 0 '+other);
  assert.match(get('mouseError').textContent,message);
 }
 postFailure=null;await show();
 await press('mouse','Connect','mouse pick 15 0 '+other);
 discovery=idle;await show();

 discovery=mouseScan(16,'classic');await scan('mouse');
 discovery=mouseScan(16);
 await press('mouse','StopScan','keyboard-stop');await show();
 await press('mouse','Connect','mouse pick 16 2 '+classic);
 status.bluetooth_mouse={transport:'Classic',address:classic,state:'connected',remembered:true};
 await show();assert(get('mouseIdentity').textContent.includes(classic));
 assert.match(get('mouseStatus').textContent,/remembered/i);

 // Persistence is advertised only after a verified save. Reconnect and
 // Forget are distinct, and missing keys cannot trigger fresh pairing.
 discovery=idle;
 const saved={...ble,remembered:true,reconnect:true};
 status.bluetooth_mouse={...saved,saving:true};await show();
 assert.match(get('mouseStorage').textContent,/saving/i);assert(get('mouseForget').disabled);
 assert.doesNotMatch(get('mouseStatus').textContent,/remembered/i);
 status.bluetooth_mouse={...saved,save_error:true};await show();
 assert.match(get('mouseStorage').textContent,/flash/i);
 assert.doesNotMatch(get('mouseStatus').textContent,/remembered/i);
 status.bluetooth_mouse=saved;await show();assert.match(get('mouseStatus').textContent,/remembered/i);
 assert.match(get('mouseStorage').textContent,/automatically/i);
 status.bluetooth_mouse={...saved,state:'idle',error:255};await show();
 assert.match(get('mouseStatus').textContent,/wake/i);
 await press('mouse','Disconnect','mouse disconnect');
 status.bluetooth_mouse={...saved,state:'idle',reconnect:false};await show();
 assert.match(get('mouseStatus').textContent,/disconnected/i);
 await press('mouse','Reconnect','mouse reconnect');
 status.bluetooth_mouse={...saved,state:'idle',reconnect:false,error:253};await show();
 assert.match(get('mouseStatus').textContent,/forget/i);assert(get('mouseReconnect').disabled);
 await refresh(mouseScan(17,null,[devices[1]]));choose('mouse',options('mouse')[0]);
 assert(get('mouseConnect').disabled);await stale('mouse',selected('mouse'));
 await press('mouse','Forget','mouse forget');
 status.bluetooth_mouse={...idleMouse,saving:true};discovery=idle;await show();
 assert.match(get('mouseStorage').textContent,/removing/i);
 status.bluetooth_mouse={...idleMouse,address:'',transport:'Classic',save_error:true};await show();
 assert.match(get('mouseStorage').textContent,/flash.*Forget/i);
 await press('mouse','Forget','mouse forget');
 status.bluetooth_mouse=idleMouse;await show();
 assert(get('mouseStorage').hidden);assert(get('mouseIdentity').hidden);

 // Same names, unnamed Classic peers, late polls, replacing a scan
 // while paused on a result, and direct picks for keyboard and joystick.
 const peers=[{name:'Nimbus',address:classicAddress,transport:'Classic'},
  {name:'Nimbus',address:classic,transport:'Classic'}, {name:'',address:other,transport:'Classic',hid_hint:false}];
 for(const kind of ['keyboard','joystick']){
  const isJoy=kind==='joystick';
  const update=async(id,items,active=true)=>{
   if(isJoy){
    status.bluetooth={state:active?'scanning':'idle',scan_id:id,truncated:true,devices:items.map(d=>d.address+' '+d.name)};
    await show();
   }else await refresh({state:active?'classic_scan':'finished',scan_id:id,truncated:true,devices:items});
  };
  await scan(kind);
  await update(19,peers.concat({address:'00:00:00:00:00:00',name:'',transport:'Classic'}));
  assert(!button(kind,'StopScan').hidden);assert.match(button(kind,'ScanStatus').textContent,/omitted/i);
  assert.equal(options(kind).length,3);checkChoice(kind,peers[0]);
  const sameName=options(kind)[1];choose(kind,sameName);
  assert(button(kind,'Identity').textContent.includes(peers[1].address));
  await update(19,[...peers].reverse());
  assert.equal(checkChoice(kind,peers[1]),sameName);
  await update(19,[peers[0],peers[2]]);
  assert(button(kind,'Connect').disabled&&!selected(kind));await stale(kind,sameName);
  choose(kind,options(kind)[1]);const prior=checkChoice(kind,peers[2]);
  await update(20,peers);assert(!selected(kind));await stale(kind,prior);
  choose(kind,options(kind)[2]);
  const pick=kind+' pick 20 '+other;
  postFailure=409;await press(kind,'Connect',pick);postFailure=null;
  assert.match(get(isJoy?'btError':'keyboardHostError').textContent,/busy/i);
  const count=actions.length;
  const key=selected(kind).value;
  await Promise.all([click(kind,'Connect'),run('pairingCommand("'+kind+'","pick","'+key+'")')]);
  assert.deepEqual(actions.slice(count),[['/api/bluetooth',pick]]);
  status.bluetooth={state:'idle',devices:[]};discovery=idle;await show();
  await scan(kind);await update(21,peers);
  if(!isJoy)discovery={state:'finished',scan_id:21,devices:peers};
  await press(kind,'StopScan',panels[kind].stop);
  await update(21,peers,false);checkChoice(kind,peers[0]);
  await press(kind,'Connect',kind+' pick 21 '+classicAddress);
  status.bluetooth={state:'idle',devices:[]};discovery=idle;await show();
  await update(undefined,peers,false);choose(kind,options(kind)[1]);
  await press(kind,'Connect',isJoy?'connect 1':'keyboard connect '+classic);
  status.bluetooth={state:'idle',devices:[]};discovery=idle;await show();
 }
 delete status.bluetooth_mouse;await show();assert(get('classicMousePanel').hidden);
 assert(!get('classicKeyboardPanel').hidden);
 console.log('Mouse, keyboard and joystick selectors, atomic picks, stale results, expiry, retries, saved BLE and legacy controls passed');
});
