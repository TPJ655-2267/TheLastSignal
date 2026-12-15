#pragma once

// Served locally by the ESP32. All data is read-only.
static const char dashboard[] = R"HTML(<!doctype html>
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
</style>
<main><header>TX–04 / The Last Signal <span id="link" class="off">Connecting</span></header>
<section><div><small id="mode">Operator monitor</small><h1 id="stage">Waiting for ESP32</h1></div><time id="clock"></time></section>
<div id="steps"></div><p id="hint"></p>
<h2>Physical inputs</h2><div id="grid"></div>
<h2>Output commands</h2><p id="outputs"></p>
<p>Read only · The frequency stays on the LCD. Output commands do not confirm movement or playback.</p></main>
<script>
const el=id=>document.getElementById(id);
const labels=['A · Carrier','B · Filters','C · Cable'];
function clock(n){return Math.floor(n/60)+':'+String(n%60).padStart(2,'0')}
function draw(d){
 if((d.mode==="TEST")!==false){location.reload();return;}
 const test=d.mode==='TEST',i=d.stage;
 const count=labels.filter((v,j)=>d.locks&(1<<j)).length;
 el('mode').textContent=d.mode+' / '+(test?'Service':count+' of 3 signals');
 el('stage').textContent=test?(d.hold?'Cassette test':'Hardware test'):
 d.ending?d.ending+' · '+d.step:d.step;
 el('clock').textContent=clock(d.seconds);
 el('steps').innerHTML=test?'':labels.map((v,j)=>{
 const ok=d.locks&(1<<j), selected=j===0?i===1||i===2:i===j+5;
 return '<article class="'+(ok?'done':selected?'now':'')+'">'+v+'<span>'+
 (ok?'Locked':selected?'Active':'Waiting')+'</span></article>'
 }).join('');
 const hints=['Any channel can start. A opens the cassette path.','Release the grip, then squeeze for 0.4 seconds.',
 'Tune the LCD dial and hold for 1.5 seconds.',
 d.loaded?'Hands clear, then press A to close.':'Move magnets away. Change any 1 to 0 for half a second.',
 'Keep clear of the door.',d.locks===7?'Checking tape and cable.':d.locks&2?'Choose C.':d.locks&4?'Choose B.':'Choose B or C.','Outer switches up, middle off.',
 'Connect B1 or B2 to B3 or B4. Keep it connected.',
 d.aligned?'Keep aligned. Tap and release Security to confirm.':'Face the IR pair together for one full second.',
 'Ending playing. Keep the door clear.','Stopping playback.','Retrieve the tape. Hold red 5 s and release for standby.',
 'Hold red 5 s and release to start a new round. Wi-Fi stays connected.'];
 el('hint').textContent=(!d.mcp?'Expander offline. Retrying. ': '')+
 (test?'Raw switches and buttons show 0 when active.':hints[i])+
 (d.hold?' Servo release in '+d.hold+' s.':'');
 const cells={'Cassette':d.hall<0?'Unknown':d.loaded?'Detected':i===3?'Waiting for change':'Unconfirmed',
 'Hall 1 · 2 · 3':d.aux,
 'Pressure / FSR':d.force,'Encoder count':d.encoder,'IR · GPIO25':(d.beam?'Blocked':'Aligned')+' / '+d.rawIR,
 'Security button':d.red?'Pressed':'Released','Switches 123':d.sw,'Channels ABC':d.abc,
 'Patch cable':d.pair,'Panel LEDs':[1,2,4].map(m=>d.leds&m?'●':'○').join(' '),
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
 }catch(e){el('link').textContent='Updates paused · retrying';el('link').className='off'}
 finally{clearTimeout(timer);setTimeout(poll,750)}
}
poll();
</script></html>)HTML";
