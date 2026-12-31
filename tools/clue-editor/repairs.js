'use strict';
let repairMode=false, timerFrame=0, holdStart=0, found=false, done=false;
const player=new Audio();
let link=null,poll=0,previous='',reading=false;
const repairInput=(label,k,value,attr='')=>`<label>${label}<input data-r="${k}" value="${esc(value)}" ${attr}></label>`;
const repairSelect=(label,k,options,value)=>selectField(label,k,options,value).replace('data-k','data-r');
const stationOptions=()=>Object.fromEntries(Object.keys(stations).map(k=>[k,stationName(k)]));
function repairFields(i){
 const r=i.repair,locked=r.id===lastRepair,all=audioRows(p);
 const stationsList=stationOptions(),sourceList=stationOptions();
 delete sourceList[r.target];
 for(const other of all)if(other!==i)delete stationsList[other.repair.target];
 $('fields').innerHTML=`<div class="group repair">
 <h3>异常物品</h3>
 ${repairSelect('绑定位置','target',stationsList,r.target)}
 ${repairInput('异常表现','symptom',r.symptom,'maxlength="24"')}
 ${repairSelect('修复方式','method',methods,r.method)}
 ${r.method==='part'?repairInput('零件名称','part',r.part,'maxlength="18"')+repairSelect('零件位置','source',sourceList,r.source):''}
 ${r.method==='code'?repairInput('正确密码 · 2 至 8 位数字','code',r.code,'maxlength="8" inputmode="numeric"'):repairInput('按住 T 的时长 · 秒','seconds',r.seconds,'type="number" min="0.5" max="15" step="0.1"')}
 <label>玩家提示<textarea rows="2" data-r="hint" maxlength="90">${esc(r.hint)}</textarea></label>
 </div><div class="group repair"><h3>声音记忆　<span class="muted">${esc(i.name)}</span></h3>
 <button class="attach" id="attachWav">${icon('upload')} ${r.wav?'更换 WAV 音频':'导入 WAV 音频'}</button>
 ${r.wav?`<audio controls preload="metadata" src="${r.wav}"></audio><small>${esc(r.filename)}</small><button class="clear" id="removeWav">移除声音</button>`:'<small>未关联录音。可导入 12 MB 以内的 WAV，未配置时保留字幕。</small>'}
 </div><div class="group repair"><h3>解锁条件</h3>
 ${locked?'<small>最终自白固定在其他十项全部完成后开放。</small>':repairInput('至少已修复的数量','minimum',r.minimum,'type="number" min="0" max="9" step="1"')}
 <details class="needs"><summary>指定前置物品（${r.needs.length}）</summary>
 ${all.filter(x=>x!==i&&x.repair.id!==lastRepair).map(x=>`<label><input type="checkbox" data-pre="${x.repair.id}" ${r.needs.includes(x.repair.id)?'checked':''} ${locked?'disabled':''}>${esc(stationName(x.repair.target))}</label>`).join('')}</details>
 <small>两项条件需同时满足。地图上的空心点可用来更换异常位置。</small></div>`;
 on('attachWav',()=>$('wavFile').click());
 if(r.wav)on('removeWav',()=>{checkpoint();r.wav='';r.filename='';draw()});
}
$('fields').addEventListener('input',e=>{
 const el=e.target,k=el.dataset.r,pre=el.dataset.pre;
 if((!k&&!pre)||!repairMode||el.disabled)return;
 const r=item().repair;
 if(el.type==='number'&&!Number.isFinite(el.valueAsNumber))return;
 checkpoint(pre?'':id+k);stopDemo();
 if(pre){
   r.needs=el.checked?[...r.needs,pre]:r.needs.filter(x=>x!==pre);
   $('fields').querySelector('.needs summary').textContent='指定前置物品（'+r.needs.length+'）';
 }else{
   r[k]=el.type==='number'?el.valueAsNumber:el.value;
   if(k==='target'&&r.source===r.target)r.source=Object.keys(stations).find(t=>t!==r.target);
   if(k==='method'||k==='target')fields();
 }
 if(space)preview(k==='target');else renderBench(item());check();
});
async function verifyAudio(data){
 const bytes=Uint8Array.from(atob(data.split(',')[1]),c=>c.charCodeAt(0));
 if(bytes.length>12582912||String.fromCharCode(...bytes.slice(8,12))!=='WAVE')throw Error();
 const context=new OfflineAudioContext(1,1,22050);
 const buffer=await context.decodeAudioData(bytes.buffer);
 if(!buffer.duration||buffer.duration>180)throw Error();
}
$('wavFile').onchange=async e=>{
 const file=e.target.files[0],current=item();e.target.value='';if(!file)return;
 try{
   if(file.size>12582912||!file.name.toLowerCase().endsWith('.wav'))throw Error();
   const url=await new Promise((ok,no)=>{
     const read=new FileReader();read.onload=()=>ok('data:audio/wav;base64,'+read.result.split(',')[1]);read.onerror=no;read.readAsDataURL(file);
   });
   await verifyAudio(url);
   if(item()!==current)return;
   checkpoint();current.repair.wav=url;current.repair.filename=file.name;
   draw();toast('已绑定录音，可在此试听或模拟修复。');
 }catch{toast('未能解码。请选择 12 MB 以内、时长不超过 3 分钟的 WAV。')}
};
function locator(r){
 const blocks=[[0,0,300,105,'储藏室'],[313,0,164,105,'工坊'],[490,0,148,105,'配电间'],[0,149,638,140,'地下室大厅']];
 const selected=Object.keys(stations).indexOf(r.target);
 const labels=blocks.map(([x,y,w,h,label])=>`<rect x="${x+3}" y="${y+3}" width="${w}" height="${h}" rx="5" stroke="#49605c" fill="#21312f"/>
 <text x="${x+16}" y="${y+23}">${label}</text>`).join('');
 const points=Object.entries(stations).map(([k,a],j)=>{
   const x=(a.room==='储藏室'?22+a.xyz[0]*30:a.room==='工坊'?335+(a.xyz[0]-8.85)*80:a.room==='配电间'?522+(a.xyz[0]-14.2)*26:21+a.xyz[0]*33.1);
   const y=a.room==='大厅'?176+(6+a.xyz[2])*17.6:33+(14+a.xyz[2])*13;
   const primary=j===selected,part=r.method==='part'&&r.source===k,assigned=audioRows(p).some(x=>x.repair.target===k);
   const color=primary?'#9ee7be':part?'#f3bc76':assigned?'#617f78':'#324541';
   return `<g class="station" data-anchor="${k}" transform="translate(${x} ${y})"><title>${esc(stationName(k))}</title>
   ${primary||part?`<circle class="chosen" r="18" stroke="${color}" opacity=".7" fill="none"/>`:''}
   <circle r="11" fill="${color}" stroke="${assigned||part?color:'#809892'}"/>
   <text class="number" y="4" text-anchor="middle" style="fill:${primary||part?'#142421':'#e0edea'}">${String(j+1).padStart(2,'0')}</text></g>`
 }).join('');
 return `<svg class="map" viewBox="-3 -4 655 308" role="img" aria-label="地下室物品位置示意图">
 ${labels}<path d="M35 130H618 M145 106V153M382 106V153M547 106V153" stroke="#61726f" stroke-dasharray="6 4" fill="none"/>${points}</svg>`;
}
function renderBench(i){
 const r=i.repair;
 const num=k=>String(Object.keys(stations).indexOf(k)+1).padStart(2,'0');
 $('bench').innerHTML=`<div class="repairTitle"><h2>${esc(stationName(r.target))}</h2><span class="pill">${esc(r.symptom)}</span><span class="space"></span><span class="mapCaption">B1　位置示意</span></div>
 ${locator(r)}
 <div class="keys"><b>●　${num(r.target)}　${stations[r.target].label}</b>${r.method==='part'?`<em>●　${num(r.source)}　零件位置</em>`:''}<span>●　其他异常</span><span>○　空闲</span></div>
 <div class="trial"><div class="line"><h3>单项试修</h3><span class="pill">${methods[r.method]}</span><span class="space"></span><span class="muted">仅测试当前步骤</span></div>
 <p>${esc(r.hint)}</p>
 <div class="line">${r.method==='code'?'<input id="trialCode" inputmode="numeric" placeholder="输入密码" maxlength="8">':''}
 <button class="primary" id="doRepair">${r.method==='code'?'确认密码':r.method==='part'&&!found?'取走'+esc(r.part):'按住修复 · '+r.seconds+' 秒'}</button>
 <span id="demoStatus">${found?'已取得零件，按住安装。':'尚未修复'}</span><span class="space"></span><button id="trialReset">重置</button></div>
 <div class="track"><div id="fill"></div></div></div>`;
 on('trialReset',()=>{stopDemo();renderBench(item())});
 const act=$('doRepair');
 if(r.method==='code')act.onclick=()=>{
   if(!/^\d{2,8}$/.test(r.code)||$('trialCode').value!==r.code)$('demoStatus').textContent='密码错误，请重试';
   else completeDemo();
 };
 else if(r.method==='part'&&!found)act.onclick=()=>{found=true;renderBench(i)};
 else{
   const start=()=>{
     if(done||holdStart||r.seconds<.5||r.seconds>15)return;
     holdStart=performance.now();
     const tick=()=>{
       const n=Math.min(100,(performance.now()-holdStart)/10/r.seconds);
       $('fill').style.width=n+'%';$('demoStatus').textContent='修复中　'+Math.floor(n)+'%';
       if(n>=100)completeDemo();else timerFrame=requestAnimationFrame(tick)
     };tick();
   };
   const end=()=>{
     if(done||!holdStart)return;
     cancelAnimationFrame(timerFrame);holdStart=0;
     $('fill').style.width='0%';$('demoStatus').textContent='已中断，重新按住';
   };
   act.onpointerdown=e=>{if(e.button===0){act.setPointerCapture(e.pointerId);start()}};
   act.onpointerup=act.onpointercancel=act.onlostpointercapture=act.onblur=end;
   act.onkeydown=e=>{if(e.key===' '||e.key==='Enter')start()};act.onkeyup=end;
 }
}
function completeDemo(){
 done=true;holdStart=0;$('fill').style.width='100%';$('doRepair').disabled=true;
 $('demoStatus').textContent='已收录 · '+item().name;
 playMemory(item());
}
function stopDemo(){
 cancelAnimationFrame(timerFrame);holdStart=0;found=false;done=false;
 if(!link)player.pause();
}
window.addEventListener('blur',()=>{if(holdStart){stopDemo();renderBench(item())}});
$('bench').onclick=e=>{
 const k=e.target.closest('[data-anchor]')?.dataset.anchor;if(!k)return;
 const linked=audioRows(p).find(i=>i.repair.target===k);
 if(linked){$('query').value='';select(linked.id)}
 else{
   const target=$('fields').querySelector('[data-r="target"]');
   target.value=k;target.dispatchEvent(new Event('input',{bubbles:true}));toast('已更换位置，请检查玩家提示和零件说明。');
 }
};
on('repairJump',()=>{ $('query').value='';select(audioRows(p).find(i=>i.repair.id==='breaker').id);$('fields').scrollTop=0 });
on('repairTab',()=>{repairMode=true;space=false;draw()});
on('inspectScene',()=>{space=!space;stopDemo();preview(true);if(space&&!view?.hasModel())$('modelInput').click()});
function playMemory(row){
 player.pause();
 if(!row.repair.wav){toast('已解锁「'+row.name+'」，当前工程没有绑定录音。');return}
 player.src=row.repair.wav;
 player.play().catch(()=>toast('浏览器未允许播放，请先在声音记忆中试听。'));
}
function disconnect(){
 clearInterval(poll);link=null;player.pause();previous='';
 $('listenGame').classList.remove('active');$('listenGame').textContent='联动播放';
}
function processEvent(raw){
 const fields=/^REPAIR1 (\d+) ([\w-]+)$/.exec(raw.trim());
 if(!fields||previous===fields[0])return;
 previous=fields[0];
 if(fields[2]==='stop'){player.pause();return}
 const row=audioRows(p).find(x=>x.id===fields[2]);
 if(row)playMemory(row);
}
async function readEvents(){
 if(reading||!link)return;
 reading=true;const handle=link;
 try{
   const f=await handle.getFile();
   if(f.size>256)throw Error();
   const raw=await f.text();
   if(handle===link)processEvent(raw);
 }catch(e){
   if(e.name!=='NotReadableError'&&handle===link){disconnect();toast('联动文件已失效，请重新选择。')}
 }finally{reading=false}
}
on('listenGame',()=>{
 if(link){disconnect();toast('已停止联动。');return}
 if(!window.showOpenFilePicker){toast('请在桌面版 Edge 或 Chrome 中使用联动。');return}
 dialog('本地声音联动','<p>请打开与游戏资源包配套的工程。启动游戏后选择 opengltest 文件夹里的 repair-events.txt，保留这个页面。解锁记忆或按 B 翻到该记忆时，编辑器会播放对应 WAV。</p><p>仅读取这一个本地事件文件。游戏本身只显示字幕。浏览器休眠可能延迟播放。</p>','选择事件文件',()=>{
   window.showOpenFilePicker({multiple:false,types:[{description:'repair-events.txt',accept:{'text/plain':['.txt']}}]}).then(async ([h])=>{
     if(h.name!=='repair-events.txt')throw Error();
     const f=await h.getFile();
     if(f.size>256)throw Error();
     const value=(await f.text()).trim();
     if(!/^REPAIR1 \d+ [\w-]+$/.test(value))throw Error();
     disconnect();link=h;previous=value;poll=setInterval(readEvents,450);
     $('listenGame').classList.add('active');$('listenGame').textContent='停止联动';toast('已联动，等待新的解锁或背包事件。');
   }).catch(e=>{if(e.name!=='AbortError')toast('请选择游戏启动后生成的 repair-events.txt。')});
 });
});
