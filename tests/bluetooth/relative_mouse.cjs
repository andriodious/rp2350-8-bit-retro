const vm=require('node:vm'),fs=require('node:fs'),assert=require('node:assert/strict');
async function check(file){
 const html=fs.readFileSync(file,'utf8');
 const start=html.indexOf('// Relative pointer transport'),end=html.indexOf('let profileLines=',start);
 assert(start>=0&&end>start);
 const elements={},events={},sent=[];
 let pump,ms=0;
 const $=id=>elements[id]??={};
 const addEventListener=(k,f)=>events[k]=f;
 const document={addEventListener,pointerLockElement:null,exitPointerLock(){this.pointerLockElement=null;}};
 const context={$,document,addEventListener,machineEpoch:1,switchingTo:false,performance:{now:()=>ms},
  setInterval(f){pump=f},async api(path,body){assert.equal(path,'/api/mouse');sent.push(body);}};
 vm.runInNewContext(html.slice(start,end),context);
 const pad=$('mouseSurface'),click=buttons=>({preventDefault(){},buttons});
 await $('mouseLock').onclick();assert.match($('mouseHelp').textContent,/unavailable/);
 pad.onmousemove({movementX:8,movementY:-5,buttons:0});
 pad.onmousemove({movementX:-1,movementY:1,buttons:0});
 pad.onmousedown(click(1));pad.onmouseup(click(0));
 for(let i=0;i<3;i++)await pump();
 assert.deepEqual(sent,['7 -4 0','0 0 1','0 0 0']);
 $('mouseSpeed').value='50';$('mouseInvert').checked=true;$('mouseInvert').onchange();await pump();
 assert.equal(sent.at(-1),'scale 50 1');
 pad.requestPointerLock=()=>{document.pointerLockElement=pad;events.pointerlockchange();};
 await $('mouseLock').onclick();
 pad.onmousedown(click(2));await pump();ms+=250;await pump();
 assert.deepEqual(sent.slice(-2),['0 0 2','0 0 2']);
 document.exitPointerLock();events.pointerlockchange();await pump();
 assert.equal(sent.at(-1),'release');
 pad.onmousedown(click(1));events.blur();await pump();assert.equal(sent.at(-1),'release');
 const n=sent.length;pad.onmousedown(click(1));context.machineEpoch++;await pump();assert.equal(sent.length,n);
 console.log('PASS web capture, fallback, coalescing, click order, scale, lease, blur, epoch',file);
}
(async()=>{for(const f of process.argv.slice(2))await check(f)})().catch(e=>{console.error(e);process.exitCode=1});
