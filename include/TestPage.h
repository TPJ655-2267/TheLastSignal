#pragma once

// Served locally by the ESP32. Local test controls.
static const char testPage[] = R"HTML(<!doctype html>
<html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>The Last Signal | Operator</title>
<style>
*{box-sizing:border-box}body{background:#0c1518;color:#ebf4ec;font:16px system-ui;margin:0}
main{max-width:840px;margin:auto;padding:24px 16px}
header,article,section{display:flex;justify-content:space-between;align-items:center;gap:10px}
header,small,h2{font:600 12px monospace;letter-spacing:1px;text-transform:uppercase;color:#94b3b5}
header{padding-bottom:18px;border-bottom:1px solid #345055}h1{font-size:clamp(24px,5vw,40px);margin:6px 0}
section{margin:26px 0 16px}b,time{color:#ffbf69;font:600 21px monospace}
h2{margin:26px 0 10px}#grid,#steps{display:grid;grid-template-columns:repeat(2,1fr);gap:7px}
article{background:#16272c;padding:14px;border-radius:6px;flex-wrap:wrap}article span{color:#bad0d0;font-size:14px}
#steps article{padding:9px 12px;border-left:3px solid #34484b;font:14px monospace}
#steps .now{border-color:#ffbf69;background:#382e20}#steps .done{border-color:#70e7be}
#link,.done span{color:#70e7be}#link.off{color:#ff966f}p{color:#a7bfc0;font-size:14px}
@media(max-width:530px){#grid article{flex-direction:column;align-items:start}b{font-size:17px}#steps article{font-size:12px}header{font-size:10px}}
button{background:#203a40;color:white;padding:13px;margin:3px;border:1px solid #548682;border-radius:9px;font:600 15px system-ui;min-height:46px}button:disabled{opacity:.4}.dock{position:sticky;top:0;background:#0c1518;padding:8px 0;z-index:2}#stop{background:#ab3332}#result{padding:6px;color:#ffda91}button[data-key=P]{background:#165a49}
</style>
<main><header>TX–04 / The Last Signal <span id="link" class="off">Connecting</span></header>
<section><div><small id="mode">Operator monitor</small><h1 id="stage">Waiting for ESP32</h1></div><time id="clock"></time></section>
<div id="steps"></div><p id="hint"></p>
<div class="dock"><button id="stop">STOP &amp; LOCK</button><div id="result" role="status">Waiting for radio</div></div>
<div id="controls"></div>
<p>Keep the door clear. Audio starts at 30/30. Use the physical red button to stop if Wi-Fi drops.</p>
<h2>Physical inputs</h2><div id="grid"></div>
<h2>Output commands</h2><p id="outputs"></p>
<p> Output commands do not confirm movement or playback.</p></main>
<script>
const el=id=>document.getElementById(id);
const labels=['A · Carrier','B · Filters','C · Cable'];
function clock(n){return Math.floor(n/60)+':'+String(n%60).padStart(2,'0')}
let live=false,busy=false,armed=false,holding=false;
const groups=[
 ['RGB light',{C:'Cycle RGB'}],
 ['Cassette door & vibration',{'1':'Servo 30°','2':'Servo 60°',H:'Open 30 s',M:'Vibrate 0.3 s'}],
 ['Speaker',{A:'Track 1',B:'Previous',N:'Next','-':'Volume −','+':'Volume +'}],
 ['Diagnostics',{K:'Reset LCD',I:'Retry MCP'}]
];
function add(key,label){
 const b=document.createElement('button');
 b.textContent=label;b.dataset.key=key;b.onclick=()=>send(key);
 el('controls').append(b);
}
add('P','Enable outputs · 60 s');
for(const [title,items] of groups){
 const h=document.createElement('h2');h.textContent=title;el('controls').append(h);
 for(const [key,label] of Object.entries(items))add(key,label);
}
function updateButtons(){
 for(const b of document.querySelectorAll('[data-key]')){
  const key=b.dataset.key;
  b.disabled=!live||busy||holding||('ABCNMH12'.includes(key)&&!armed);
 }
}
el('stop').onclick=()=>send('0');
let seq=0;
async function send(key){
 if(key==='P'&&!confirm('Power verified, ears away from speaker and door clear? Enable for 60 seconds?'))return;
 if('12H'.includes(key)&&!confirm('Servo will move. Hands and linkage clear?'))return;
 const id=++seq;
 busy=true;updateButtons();
 const ctrl=new AbortController(),timeout=setTimeout(()=>ctrl.abort(),3500);
 el('result').textContent='Sending…';
 try{
 const response=await fetch('/control',{method:'POST',headers:{'X-TX04':'panel'},body:new URLSearchParams({key}),signal:ctrl.signal});
 const message=await response.text();
 if(id===seq)el('result').textContent=message;
 }catch(e){if(id===seq)el('result').textContent='Unconfirmed. Check radio and use physical stop.'}
 finally{clearTimeout(timeout);if(id===seq){busy=false;updateButtons()}}
}
updateButtons();
function draw(d){
 if((d.mode==="TEST")!==true){location.reload();return;}
 if(!live)el('result').textContent='Connected · Choose a test';
 live=true;armed=!!d.armed;holding=!!d.hold;updateButtons();
 const test=d.mode==='TEST',i=d.stage;
 const count=labels.filter((v,j)=>d.locks&(1<<j)).length;
 el('mode').textContent=d.mode+' / '+(test?'Service':count+' of 3 signals');
 el('stage').textContent=test?(d.hold?'Holding open':d.armed?'Outputs enabled':'Monitoring'):
 d.ending?d.ending+' · '+d.step:d.step;
 el('clock').textContent=clock(d.seconds);
 el('steps').innerHTML=test?'':labels.map((v,j)=>{
 const ok=d.locks&(1<<j), selected=j===0?i<=2:i===j+5;
 return '<article class="'+(ok?'done':selected?'now':'')+'">'+v+'<span>'+
 (ok?'Locked':selected?'Active':'Waiting')+'</span></article>'
 }).join('');
 const hints=['Press channel A.','Release the grip, then squeeze for 0.4 seconds.',
 'Tune the LCD dial and hold for 1.5 seconds.',
 d.loaded?'Hands clear, then press A to close.':'Wait for 111 before inserting. Any one magnet for 0.5 s is enough.',
 'Keep clear of the door.','Choose B or C.','Outer switches up, middle off.',
 'Seat the tape and connect B1 or B2 to B3 or B4.',
 d.dark?'Align the IR pair for one second.':'Interrupt the beam for 0.2 seconds, then align.',
 'Ending playing. Keep the door clear.','Stopping playback.','Retrieve the tape. Red toggles standby.',
 'Press red to start a new round. Wi-Fi stays connected.'];
 el('hint').textContent=(!d.mcp?'Expander offline. Retrying. ': '')+
 (test?(d.armed?'Choose a control below. Red stops the test.':'Inputs are live. Enable outputs for sound, RGB and motion.'):hints[i])+
 (d.hold?' Servo release in '+d.hold+' s.':'');
 const cells={'Cassette':d.hall<0?'Unknown':d.hall===7?'All high':'LOW detected',
 'Hall 1 · 2 · 3':d.aux,
 'Pressure / FSR':d.force,'Encoder count':d.encoder,'IR · GPIO25':(d.beam?'Blocked':'Aligned')+' / '+d.rawIR,
 'Security button':d.red?'Pressed':'Released','Switches 123':d.sw,'Channels ABC':d.abc,
 'Patch cable':d.pair,
 'MCP23017':d.mcp?'Online':'Offline'};
 el('grid').innerHTML=Object.entries(cells).map(([k,v])=>'<article><span>'+k+'</span><b>'+v+'</b></article>').join('');
 el('outputs').textContent='Track '+String(d.track).padStart(4,'0')+' · Volume '+d.volume+'/30 · RGB '+d.rgb+' · Motion '+(d.hold?'holding open':d.armed?'enabled':'locked')+' · '+(d.hold?'Servo holding open command':d.door?'Open command sent':i===4&&d.armed?'Close command sent':'No open command');
}
async function poll(){
 const ctrl=new AbortController(),timer=setTimeout(()=>ctrl.abort(),3000);
 try{
 const r=await fetch('/status',{cache:'no-store',signal:ctrl.signal});
 if(!r.ok)throw Error();
 draw(await r.json());el('link').textContent='● Live';el('link').className='';
 }catch(e){live=false;updateButtons();el('link').textContent='Updates paused · retrying';el('link').className='off'}
 finally{clearTimeout(timer);setTimeout(poll,750)}
}
poll();
</script></html>)HTML";
