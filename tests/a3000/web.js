// Run the complete generated page without a network dependency.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8'),events={},elements={},actions=[];
const mk=()=>({style:{},dataset:{},children:[],querySelectorAll:()=>machines,parentElement:{},value:'',classList:{toggle(){},contains(){return false},remove(){},add(){}},
 get options(){return this.children},setPointerCapture(){},addEventListener(){},after(){},insertAdjacentElement(){},focus(){},click(){},
 append(...v){this.children.push(...v)},appendChild(x){this.append(x)},add(x){this.append(x);x.remove=()=>this.children.splice(this.children.indexOf(x),1)},replaceChildren(...v){this.children=v}});
const machines=[...page.matchAll(/data-m="(\w+)"/g)].map(m=>({...mk(),dataset:{m:m[1]}}));
const get=id=>elements[id]??=mk();
get('btMode').append(mk(),mk(),mk());
let disc='ELITE.ADF', rejectMount=false;
const plugin={name:'A3000 probe',machine:'a3000',state:'running',from:'slot',version:'0.1'};
const elite=process.argv[3]==='elite';
if(elite)plugin.name='Elite monitor';
const raid=process.argv[3]==='raid';
const finish=process.argv[3]==='finish';
const pilot=finish||raid||process.argv[3]==='pilot';
if(pilot)plugin.name='elite-agent';
const status={app:plugin,disc,machine:'a3000',board:'presto',mhz:250,sound:{on:true,vol:25},speed:95,ntp:true,
 bluetooth:{devices:['01:02:03:04:05:06 Nimbus'],state:'idle'},bluetooth_keyboard:{state:'idle'},keyboard_discovery:true};
const context={document:{getElementById:get,createElement:()=>Object.defineProperty(mk(),"id",{set(id){elements[id]=this}}),addEventListener(){},querySelectorAll:s=>s.includes('button')?machines:[]},
 addEventListener:(name,cb)=>events[name]=cb,AbortController,setInterval(){},setTimeout(){},clearTimeout(){},performance,
 Option:function(name,value){this.value=value;this.textContent=name},fetch:async(path,{body}={})=>{
 if(body!==undefined)actions.push([path,body]);
 if(path==='/api/app')return {ok:true,json:async()=>plugin};
 if(finish&&path==='/api/program'){
   const lines=fs.readFileSync(process.argv[4],'utf8').split('\n');
   return {ok:true,json:async()=>JSON.parse(lines.filter(s=>s.startsWith('{')).at(-1))};
 }
 if(pilot&&path==='/api/program')return {ok:true,json:async()=>JSON.parse(fs.readFileSync(raid?process.argv[4]:'out/career.log','utf8').split('\n').find(s=>s.startsWith('{')))};
 if(path==='/api/program')return {ok:true,json:async()=>JSON.parse(elite?fs.readFileSync('out/elite.log','utf8').split('\n')[4]:fs.readFileSync('out/panel.json','utf8'))};
 if(path==='/api/command')return {ok:true,json:async()=>({reply:'pong'})};
 if(path==='/api/sd'){
   if(rejectMount)return {ok:false,json:async()=>({error:'Mount failed'})};
   disc=body;
 }
 if(path==='/api/status')return {ok:true,json:async()=>({...status,disc})};
 return {ok:true,json:async()=>path==='/api/discs'?{card:true,discs:[{name:'Elite.adf'},{name:'StarFighter3000.adf'}]}:
 path==='/api/keyboard/discovery'?{devices:[{name:'Keyboard',hid_hint:true,address:'01:02:03:04:05:07'}]}:status};
}};
context.window=context;
vm.createContext(context);
const run=s=>vm.runInContext(s,context);
run(page.split('<script>')[1].split('</script>')[0].replace('poll();\n\n// --- the RP2350','// --- the RP2350'));
setImmediate(async()=>{
 run('show('+JSON.stringify(status)+')');await new Promise(resolve=>setImmediate(resolve));await run('keyboardRefresh()');
 await new Promise(resolve=>setImmediate(resolve));
 assert.equal(get('kb').children.filter(b=>b.dataset.code!==undefined).length,103);
 assert.equal(machines.length,5);assert.match(get('stats').innerHTML,/95%/);
 assert.equal(get('keyboardChoice').options[1].value,'01:02:03:04:05:07');
 assert.equal(get('btDevices').options[1].value,'0');
 assert.equal(get('btMap12').disabled,true);
 assert.equal(run("emulatorKeyName('a3000',60)"),'A');
 get('capture').onclick();
 const event={code:'KeyA',target:mk(),preventDefault(){}};
 events.keydown(event);events.keyup(event);
 await new Promise(resolve=>setImmediate(resolve));
 const f12=get('kb').children.find(b=>b.textContent==='F12');f12.onpointerdown(event);f12.onpointerup();
 await new Promise(resolve=>setImmediate(resolve));
 const sel=get('sdsel');
 assert.equal(sel.value,'Elite.adf');
 context.document.activeElement=sel;
 // Front-panel swap followed by reboot to Elite, with the dropdown still focused.
 disc='StarFighter3000.adf';await run('poll()');
 assert.equal(sel.value,disc);
 disc='ELITE.ADF';await run('poll()');
 assert.equal(sel.value,'Elite.adf');
 // Hold an old Elite response until after the new mount has been confirmed.
 const fetchNow=context.fetch;
 let release;
 context.fetch=(path,opts)=>path==='/api/status' ? new Promise(resolve=>{
   const old=fetchNow(path,opts);release=()=>resolve(old);
 }) : fetchNow(path,opts);
 const delayed=run('poll()');
 context.fetch=fetchNow;
 sel.value='StarFighter3000.adf';await sel.onchange();
 release();await delayed;
 assert.equal(sel.value,'StarFighter3000.adf');
 assert.equal(get('dname').textContent,sel.value);
 rejectMount=true;sel.value='Elite.adf';await sel.onchange();
 assert.equal(sel.value,'StarFighter3000.adf');
 assert.equal(sel.disabled,false);
 assert.equal(get('dname').textContent,sel.value);
 disc='';await run('poll()');assert.equal(sel.value,'');
 assert.equal(get('dname').textContent,'Drive 0 empty');
 await run("btCommand('reconnect')");await run("keyboardHostCommand('reconnect')");
 assert.deepEqual(actions,[['/api/keys','d3c'],['/api/keys','u3c'],['/api/keys','dc'],['/api/keys','uc'],['/api/sd','StarFighter3000.adf'],['/api/sd','Elite.adf'],['/api/bluetooth','reconnect'],['/api/bluetooth','keyboard reconnect']]);
 disc='Elite.adf';
 status.sd_save={enabled:true,pending:true};await run('poll()');
 assert.match(get('dnote').textContent,/saving to SD/);
 status.sd_save.error='ADF save failed';await run('poll()');
 assert.equal(get('adfsync').hidden,false);
 status.sd_save={enabled:true,commits:1};await get('adfsync').onclick();
 assert.ok(actions.some(([path])=>path==='/api/sd/sync'));
 assert.equal(get('adfsync').hidden,true);
 assert.equal(get('dnote').textContent,'saved to SD');
 await run('pollProgram()');
 assert.equal(get('app').hidden,false);
 assert.match(get('appinfo').innerHTML,/Acorn A3000/);
 if(pilot){
   assert.equal(get('ptitle').textContent,'Elite Agent');
   if(finish){
     const points=Number(process.argv[5]), panel=get('pfields').innerHTML;
     const field=(label,value)=>assert.ok(panel.includes('<span>'+label+'</span>'+value+'</div>'),label);
     assert.equal(get('pbar').hidden,false);
     assert.equal(get('pprog').max,9800);
     assert.equal(get('pprog').value,Math.min(points,9800));
     field('Combat score',points);
     field('Banked score',points);
     field('State','Docked');
     field('Mission 47','Complete');
     field('Missile AutoLock','Fitted');
     if(points>=9800){
       field('Rating','Elite');
       field('Pilot','Elite achieved');
       assert.ok(!panel.includes('Next rank in'));
     }else{
       field('Rating','Very Deadly');
       field('Next rank in',9800-points);
     }
     console.log('Rank dashboard passed at',points);
     return;
   }
   if(raid){
     const panel=get('pfields').innerHTML;
     for(const field of ['Diso raid','Military','Fast','Diso returns'])assert.ok(panel.includes(field));
     const button=get('pactions').children.find(b=>b.textContent==='Diso raid');
     await button.onclick();
     assert.deepEqual(actions.at(-1),['/api/command','raid']);
     console.log('Diso raid dashboard and command passed');
     return;
   }
   for(const text of ['Rating','Harmless','Combat score','Next rank in','Front laser','Pulse','ECM','Energy unit','Mission 47','Missile AutoLock'])
     assert.ok(get('pfields').innerHTML.includes(text));
   assert.equal(get('pbar').hidden,false);
   assert.equal(get('pprog').max,9800);
   const fields=Object.fromEntries(JSON.parse(fs.readFileSync('out/career.log','utf8').split('\n').find(s=>s.startsWith('{'))).fields);
   assert.equal(get('pprog').value,Number(fields['Banked score']));
   assert.match(get('plabel').textContent,/Elite/);
   const armed=['Active','Armed'].includes(fields.Turbo);
   const turbo=get('pactions').children.find(b=>b.textContent===(armed?'Disable auto turbo':'Enable auto turbo'));
   assert.ok(turbo && get('pfields').innerHTML.includes('Traffic yields'));
   await turbo.onclick();
   assert.deepEqual(actions.at(-1),['/api/command',armed?'pace':'boost']);
   const choices=get('pactions').children.slice(0,19);
   for(const b of choices)await b.onclick();
   assert.deepEqual(actions.slice(-19),['efficient','curious','classic','predict','neural','gunner','guard','hybrid','adaptive','scout','intercept','marksman','pursuit','hunter','wide','lead','lead1','focus',fields.Approach==='Fast'?'standard':'quick'].map(cmd=>['/api/command',cmd]));
   const buttons=get('pactions').children.slice(-3);
   assert.deepEqual(buttons.map(b=>b.textContent),['Start','Save','Stop']);
   for(const b of buttons)await b.onclick();
   assert.deepEqual(actions.slice(-3),['start','save','stop'].map(cmd=>['/api/command',cmd]));
   console.log('Career dashboard, progress bar and twenty-three command routes passed');
   return;
 }
 if(elite){
   assert.equal(get('ptitle').textContent,'Elite monitor');
   for(const field of ['Jameson','LEESTI','96.0 CR','3.2 LY','In flight'])
     assert.ok(get('pfields').innerHTML.includes(field));
   assert.equal(get('pactions').children.length,0);
   console.log('Read-only Elite panel passed');
   return;
 }
 assert.equal(get('ptitle').textContent,'A3000 probe');
 assert.match(get('pfields').innerHTML,/OK/);
 const ping=get('pactions').children.at(-1);
 assert.equal(ping.textContent,'Ping');
 await ping.onclick();
 assert.ok(actions.some(([path,body])=>path==='/api/command'&&body==='ping'));
 console.log('Plugin panel, frame and Ping passed');
 console.log('A3000 shared status, keyboard, SD, mappings and Bluetooth commands passed');
});
