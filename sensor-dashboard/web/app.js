const $=s=>document.querySelector(s);
const panels=new Map(), histories=new Map(), neutral=new Map();
let latest=null,lastEvent=0,lastVersion=-1,exportRows=[],toastTimer;
const axisColors=['#b74f35','#237361','#346fb1'];
const clamp=(x,a,b)=>Math.max(a,Math.min(b,x));
const fmt=(v,d=1)=>Number.isFinite(v)?v.toFixed(d):'—';
function toast(message){$('#toast').textContent=message;$('#toast').hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>$('#toast').hidden=true,3500)}
function makePanel(key,index){
 const article=document.createElement('article');article.className='sensor offline';
 article.innerHTML=`<div class="sensor-head"><div><h2>Sensor ${index+1}</h2><p class="hardware">Waiting for a sensor stick</p></div><span class="sensor-state">Waiting</span></div>
 <div class="orientation"><canvas class="pose" role="img" aria-label="Live sensor tilt diagram"></canvas><div class="pose-value"><p>Angle from neutral</p><strong class="angle">—</strong><span class="zero-note">Set a starting position below</span></div><div class="unavailable">Waiting for live sensor readings</div></div>
 <div class="numbers"><div><span>Pitch</span><strong class="pitch">—</strong></div><div><span>Roll</span><strong class="roll">—</strong></div><div><span>Rotation speed</span><strong class="speed">—</strong></div></div>
 <div class="sensor-body"><div class="graph-title"><h3>Acceleration <span style="font-weight:400">· m/s²</span></h3><div class="legend"><span style="--axis:#b74f35">X</span><span style="--axis:#237361">Y</span><span style="--axis:#346fb1">Z</span></div></div><canvas class="graph" role="img" aria-label="Acceleration on X, Y and Z over the last ten seconds"></canvas><div class="axis-values"><span>X <b class="ax">—</b></span><span>Y <b class="ay">—</b></span><span>Z <b class="az">—</b></span><span>Total <b class="total">—</b></span></div><div class="sensor-actions"><button class="zero-one" disabled>Set neutral</button><label>Name <select aria-label="Sensor ${index+1} handle assignment"><option value="Sensor ${index+1}">Sensor ${index+1}</option><option>Left handle</option><option>Right handle</option></select></label></div></div>`;
 $('#sensors').append(article);
 const ui={el:article,key,index,live:false,sensor:null};
 article.querySelector('.zero-one').addEventListener('click',()=>setNeutral([key]));
 const select=article.querySelector('select');
 try{const saved=localStorage.getItem('dock-sensor-name-'+key);if([...select.options].some(o=>o.value===saved))select.value=saved}catch{}
 const rename=()=>{article.querySelector('h2').textContent=select.value;try{localStorage.setItem('dock-sensor-name-'+key,select.value)}catch{}};
 select.addEventListener('change',rename);rename();panels.set(key,ui);return ui;
}
function setNeutral(keys){
 let n=0;
 for(const key of keys){const ui=panels.get(key);if(ui?.live){neutral.set(key,ui.sensor.gravity.slice());n++}}
 if(n)toast(n===1?'Neutral set for this sensor.':'Both neutral positions set.');
 render();
}
function fitCanvas(canvas){const r=canvas.getBoundingClientRect(),dpr=Math.min(devicePixelRatio||1,2),w=Math.round(r.width*dpr),h=Math.round(r.height*dpr);if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h}const c=canvas.getContext('2d');c.setTransform(dpr,0,0,dpr,0,0);c.clearRect(0,0,r.width,r.height);return [c,r.width,r.height]}
function pose(ui){
 const [c,w,h]=fitCanvas(ui.el.querySelector('.pose')),s=ui.sensor;
 if(!s)return;
 const r=s.roll*Math.PI/180,p=s.pitch*Math.PI/180;
 // World orientation with zero yaw: yaw is deliberately not inferred by this IMU.
 function project([x,y,z]){let y1=y*Math.cos(r)-z*Math.sin(r),z1=y*Math.sin(r)+z*Math.cos(r);let x2=x*Math.cos(p)+z1*Math.sin(p),z2=-x*Math.sin(p)+z1*Math.cos(p);return [w/2+x2*.83+y1*.43,h/2+y1*.32-z2*.78]}
 const scale=Math.min(w*.38,82);const pts=[[-scale,-17,0],[scale,-17,0],[scale,17,0],[-scale,17,0]].map(project);
 c.strokeStyle='#ccdcd3';c.lineWidth=1;c.beginPath();c.ellipse(w/2,h/2+29,Math.min(w*.42,95),31,0,0,Math.PI*2);c.stroke();
 c.setLineDash([3,4]);c.beginPath();c.moveTo(w*.12,h/2+29);c.lineTo(w*.88,h/2+29);c.stroke();c.setLineDash([]);
 const accent=getComputedStyle(ui.el).getPropertyValue('--accent').trim();c.fillStyle=ui.live?'#e4efe8':'#e7eae7';c.strokeStyle=accent;c.lineWidth=2;
 c.beginPath();pts.forEach((v,i)=>i?c.lineTo(...v):c.moveTo(...v));c.closePath();c.fill();c.stroke();
 const center=project([0,0,0]);
 const ends=[[scale*.78,0,0],[0,40,0],[0,0,45]].map(project);
 ends.forEach((end,i)=>{c.strokeStyle=axisColors[i];c.lineWidth=2;c.beginPath();c.moveTo(...center);c.lineTo(...end);c.stroke();c.fillStyle=axisColors[i];c.font='12px -apple-system, sans-serif';c.fillText('XYZ'[i],end[0]+5,end[1]-4)});
 c.fillStyle='#486563';c.font='12px -apple-system, sans-serif';c.textAlign='center';c.fillText('Tilt view · heading fixed',w/2,h-17);c.textAlign='left';
}
function graph(ui){
 const [c,w,h]=fitCanvas(ui.el.querySelector('.graph'));const rows=histories.get(ui.key)||[];const left=30,right=w-4,top=10,bottom=h-23;const now=performance.now();
 const recent=rows.filter(x=>now-x.t<10000);let peak=12;for(const r of recent)for(const v of r.a)peak=Math.max(peak,Math.abs(v)*1.1);peak=Math.ceil(peak/5)*5;
 const y=v=>bottom-(v+peak)/(2*peak)*(bottom-top);
 c.font='11px -apple-system, sans-serif';c.textAlign='right';
 for(const n of [-peak,0,peak]){c.strokeStyle=n===0?'#bdcfc4':'#e3ebe6';c.lineWidth=1;c.beginPath();c.moveTo(left,y(n));c.lineTo(right,y(n));c.stroke();c.fillStyle='#486563';c.fillText(n.toFixed(0),left-6,y(n)+4)}
 c.textAlign='left';c.fillText('−10 s',left,h-4);c.textAlign='right';c.fillText('now',right,h-4);c.textAlign='left';
 axisColors.forEach((color,i)=>{c.strokeStyle=color;c.lineWidth=1.7;c.beginPath();let previous=0;recent.forEach(r=>{const x=left+(1-(now-r.t)/10000)*(right-left);if(!previous||r.t-previous>250)c.moveTo(x,y(r.a[i]));else c.lineTo(x,y(r.a[i]));previous=r.t});c.stroke()});
}
function render(){
 const fresh=performance.now()-lastEvent<1200;let liveCount=0;
 for(const ui of panels.values()){
  const s=ui.sensor;ui.live=!!(fresh&&s?.live);if(ui.live)liveCount++;
  ui.el.classList.toggle('offline',!ui.live);const find=q=>ui.el.querySelector(q);
  find('.unavailable').hidden=ui.live;find('.unavailable').textContent=s?'Readings paused · check the USB and sensor cables':'Waiting for live sensor readings';
  find('.sensor-state').textContent=ui.live?'Live':s?'Disconnected':'Waiting';find('.zero-one').disabled=!ui.live;
  if(s){find('.hardware').textContent=`Mux port ${s.channel} · PIM745 · 0x${s.address.toString(16).toUpperCase()}`;}
  const z=neutral.get(ui.key);const angle=s&&z?Math.acos(clamp(z.reduce((sum,v,i)=>sum+v*s.gravity[i],0),-1,1))*180/Math.PI:null;
  find('.angle').textContent=ui.live&&angle!==null?fmt(angle)+'°':'—';find('.zero-note').textContent=z?'Relative to your captured neutral':'Set a starting position below';
  for(const [sel,value,unit]of [['.pitch',s?.pitch,'°'],['.roll',s?.roll,'°'],['.speed',s?.angular_speed,'°/s'],['.ax',s?.a?.[0],''],['.ay',s?.a?.[1],''],['.az',s?.a?.[2],''],['.total',s?.acceleration,'']])find(sel).textContent=ui.live?fmt(value)+unit:'—';
  pose(ui);graph(ui);
 }
 $('#zero').disabled=liveCount<2;$('#download').disabled=exportRows.length===0;
 const live=liveCount>0&&fresh;$('#status-dot').classList.toggle('live',live);
 $('#connection').textContent=live?`${liveCount} sensor${liveCount>1?'s':''} live`:fresh&&latest?.connected?'Arduino connected':'Waiting for USB';
 $('#status').textContent=fresh&&latest?latest.message:'Local bridge unavailable. Open Start.command to reconnect.';
 $('#rate').textContent=live?`${fmt(latest.rate,0)} Hz · live`:'— Hz';
}
function receive(state){
 latest=state;lastEvent=performance.now();
 const samples=state.sensors||[];
 for(const s of samples){
  if(!panels.has(s.key)){
   const placeholder=[...panels.values()].find(p=>p.key.startsWith('waiting'));
   const index=placeholder?placeholder.index:panels.size;
   if(placeholder){placeholder.el.remove();panels.delete(placeholder.key)}
   makePanel(s.key,index);
  }
  panels.get(s.key).sensor=s;
  if(s.live&&state.version!==lastVersion){
   let h=histories.get(s.key)||[];h.push({t:lastEvent,a:s.a});h=h.filter(r=>lastEvent-r.t<10000);histories.set(s.key,h);
   exportRows.push({t:Date.now(),key:s.key,channel:s.channel,ms:s.ms,a:s.a,g:s.g,roll:s.roll,pitch:s.pitch});
  }
 }
 exportRows=exportRows.filter(r=>Date.now()-r.t<60000);
 lastVersion=state.version;
 render();
}
makePanel('waiting-0',0);makePanel('waiting-1',1);
$('#zero').addEventListener('click',()=>setNeutral([...panels.keys()]));
$('#download').addEventListener('click',()=>{
 const head='timestamp_iso,mux_port,board_ms,ax_m_s2,ay_m_s2,az_m_s2,gx_deg_s,gy_deg_s,gz_deg_s,pitch_deg,roll_deg';
 const rows=exportRows.map(r=>[new Date(r.t).toISOString(),r.channel,r.ms,...r.a,...r.g,r.pitch,r.roll].join(','));
 const url=URL.createObjectURL(new Blob([head+'\n'+rows.join('\n')+'\n'],{type:'text/csv'}));const a=document.createElement('a');a.href=url;a.download='dock-sensors-'+new Date().toISOString().replaceAll(':','-')+'.csv';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);toast('Sensor readings downloaded.');
});
const stream=new EventSource('/events');stream.onmessage=e=>{try{receive(JSON.parse(e.data))}catch(error){console.error('Sensor data error',error)}};stream.onerror=()=>{lastEvent=0;render()};
setInterval(render,200);window.addEventListener('resize',render);
