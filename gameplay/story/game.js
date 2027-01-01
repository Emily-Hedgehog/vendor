'use strict';
const $=id=>document.getElementById(id);
const ui=$('ui'), C=catalog;
let S=Story;
const icons={
 camera:'M2 7H6L8 4H16L18 7H22V20H2ZM16 13A4 4 0 1 1 8 13A4 4 0 1 1 16 13Z',
 audio:'M2 10H6L11 5V19L6 14H2ZM15 9Q18 12 15 15M18 5Q25 12 18 19',
 muted:'M2 10H6L11 5V19L6 14H2ZM15 9L21 15M21 9L15 15',
 photo:'M2 4H22V20H2ZM3 17L9 11L14 16L17 13L21 17M17 8A1 1 0 1 1 15 8A1 1 0 1 1 17 8',
 book:'M12 6Q6 3 2 5V19Q6 17 12 20Q18 17 22 19V5Q18 3 12 6V20',
 paper:'M5 2H15L20 7V22H5ZM15 2V8H20M8 12H17M8 16H15',
 pause:'M8 4V20M16 4V20',arrow:'M3 12H21M15 6L21 12L15 18',
 memory:'M3 10V14M6 7V17M9 4V20M12 9V15M15 5V19M18 8V16M21 10V14',
 puzzle:'M12 2L22 12L12 22L2 12ZM12 7V13M12 16V17',
 bag:'M2 6H10L12 8H22V20H2ZM2 11H22', exit:'M12 3H4V21H12M8 12H22M16 6L22 12L16 18'
};
function svg(name,size=20){return `<svg width="${size}" height="${size}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linejoin="round" aria-hidden="true"><path d="${icons[name]}"/></svg>`}
const btn=(action,label,cls='secondary',disabled=false)=>`<button data-act="${action}" class="${cls}" ${disabled?'disabled':''}>${label}</button>`;
const numbers=['引子','第一章','第二章','第三章','第四章'];
let wallTimer;
let s=null,layer='',returnLayer=[],scene='',noteTimer,flashTimer,typeTimer,advance=null,tick=performance.now();
const key=desktop?'old-house.3d.v1.':'old-house.repairs.v1.', volatile={};
function notify(text){clearTimeout(noteTimer);$('toast').textContent=text;if(text)noteTimer=setTimeout(()=>notify(''),2900)}
function save(slot,state=s){
 const raw=JSON.stringify(state);volatile[slot]=raw;
 try{localStorage.setItem(key+slot,raw);return true}catch{notify('浏览器无法写入本地存档，请导出 JSON。');return false}
}
function load(slot){
 try{return S.restore(volatile[slot]||localStorage.getItem(key+slot))}catch{return null}
}
function checkpoint(){
 if(s&&!s.ending)save('auto')
}
function resume(state){
 if(desktop && desktop.live){
   desktop.live=false;
   if(!state || ![1,2].includes(state.chapter))desktop.post('home');
 }
 s=state;layer='';returnLayer=[];tick=performance.now();Sound.stop();render()}
function change(event,id,value){
 const n=S.next(s,event,id,value);
 if(n===s)return false;
 s=n;layer='';checkpoint();render();return true
}
function scenery(room){
 const tag=room+'-'+(s?.boards||0);if(scene===tag)return;
 scene=tag;document.body.dataset.room=room;paint($('view'),room,s?.boards||0)
}
$('rain').innerHTML=Array.from({length:100},(_,i)=>`<i style="left:${i}%;animation-delay:-${Math.random()*2}s;animation-duration:${.9+Math.random()*.8}s"></i>`).join('');
function audioButton(){return btn('sound',svg(Sound.enabled?'audio':'muted')+(Sound.enabled?'声音开':'声音关'),'quiet')}
function menu(){
 const auto=load('auto');scenery('outside');
 ui.innerHTML=`<header><div class="kicker">记忆采集计划　/　Nº 0317</div>${audioButton()}</header>
 <div class="menu"><div class="bar"><h1>旧宅</h1><span class="stamp">归途</span></div>
 <p>十年以后，我又回到了这里。</p>
 ${btn('new','开始游戏','')+btn('continue','继续游戏','',!auto)+btn('load','读取存档','')+btn('help','操作说明','')}</div>
 <footer><span class="small">${auto?'自动存档　/　'+numbers[auto.chapter]+' · '+S.titles[auto.chapter]:'尚无自动存档'}</span>
 <span class="small">档案 0317　·　四章交互版</span></footer>`
}
const panel=(heading,content,extra='')=>`<div class="scrim"><section role="dialog" aria-label="${heading}" class="panel ${extra}"><div class="kicker">旧宅　/　0317</div><h2>${heading}</h2>${content}</section></div>`;
const stack=(...buttons)=>'<div class="stack">'+buttons.join('')+'</div>';
const action=(...buttons)=>'<div class="actions">'+buttons.join('')+'</div>';
const hint=txt=>'<div class="small">'+txt+'</div>';
const escapeText=text=>String(text).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
const itemName=k=>desktop?C.items[k][0]:escapeText(C.items[k][0]);
function evidence(k,fallback){
 const image=C.images[k];
 if(!image)return fallback;
 const alternate=image.trigger===0?s.chapter>=2:image.trigger===1?S.done(s,'photo_changed'):S.complete(s);
 return '<img class="evidence" alt="" src="'+(alternate&&image.alt||image.normal)+'">';
}
function getTitle(c){return numbers[c]+'　/　'+S.titles[c]}
function journal(){
 const first=s.chapter===1;
 const zones=first?C.areas:C.rooms,list=zones[s.area][1];
 const n=first?s.growth.length:s.memories.length;
 const missing=S.required.filter(k=>!s.growth.includes(k)).map(itemName);
 const tip=first?(missing.length?'至少收集 '+C.minimum+' 份。还缺必需品 '+missing.join('、')+'。':n<C.minimum?'还需收集 '+(C.minimum-n)+' 份成长资料。':'资料已齐，地下室的门开了。'):
  (S.complete(s)?'声音记忆已集齐。返回出口。':'先处理可操作的异常。带锁的条目可以查看前置条件。');
 const rows=list.map(k=>{
  const owned=first?s.growth.includes(k):S.done(s,k);
  const a=C.tasks[k];
  const tag=owned?'已收录':first?(S.required.includes(k)?'必需':'拾取'):!S.ready(s,k)?'未解锁':`${S.count(s,k)} / ${a.steps.length}`;
  return btn((first?'find:':'task:')+k,svg(first?k.split('_')[0]:'puzzle')+`<span>${first?itemName(k):escapeText(a.name)}</span><b>${tag}</b>`,'entry'+(owned?' received':''))
 }).join('');
 return `<div class="left"><div class="kicker">${first?'一楼':'地下室'}　/　0${s.area+1}</div><h2>${zones[s.area][0]}</h2>
 <p>${first?'墙上和地上，都是小时候留下的东西。':'请找回你藏得最深的记忆。'}</p></div>
 <section class="panel journal"><div class="bar"><h3>${first?'成长资料':'声音记忆'}</h3><span><strong>${n}</strong> / ${first?S.growth.length:S.jobs.length}</span></div>
 <div class="track"><i style="width:${100*n/(first?S.growth.length:S.jobs.length)}%"></i></div>
 <div class="tabs">${zones.map(([name],i)=>btn('move:'+i,name,i===s.area?'cur':'')).join('')}</div>
 ${rows}<p class="hint">${tip}</p>
 ${btn(first?'down':'escape',(first?'进入地下室':'离开地下室')+svg('arrow'),'primary',!s.distance||!(first?S.unlock(s):S.complete(s)))}</section>`
}
function narrative(){
 let heading,copy,buttons;
 if(s.chapter===0){
   heading='报名游戏测试';
   copy='测试邀请上说，报名的人得先交一份成长资料，让他们判断我是否适合参加。可那些东西，都留在了十年前的家里。';
   copy+='</p><p>那一年，家里人接连离世。街坊说房子不吉利，后来，大家陆续搬走了。';
   buttons=btn('start','接受邀请，返回老宅 '+svg('arrow'),'primary')
 }else if(s.chapter===3){
   heading=s.reward?(s.returns?'门后，还是那间屋子':'没有收到奖励'):'游戏测试完成';
   copy=!s.reward?'我带着那些声音走出了地下室。胸口重新有了心跳。屏幕上写着，遗失的灵魂已归还。':s.returns?'我明明跨过了门槛，脚下却还是同一块松动的地板。楼梯上方有一线光。':'奖励栏里空空如也。楼上传来一阵压得很低的哀嚎。窗外的天，一直没有亮。';
   buttons=!s.reward?btn('reward','领取测试奖励','primary'):btn('exit',s.returns?'循着光去楼梯':'继续寻找出口','primary')+btn('stay','选择留下')
 }else{
   if(s.boards===3)return `<div class="wall"><h2>墙上的人影被钉住了。最右边，还空着一处。</h2>${btn('wall','听那道声音','secondary')}</div>`;
   heading='通往天堂的楼梯';
   copy=['测试邀请的背面写着，通关的人可以去天堂。可楼梯尽头，三块木板封得严严实实。','第一块木板落在脚边。缝里吹来的风，比楼下更冷。','我听见墙后有指甲刮擦的声音。只剩最后一块了。'][s.boards];
   buttons=btn('break','撬开第'+['一','二','三'][s.boards]+'块木板　'+svg('arrow'),'primary')
 }
 return `<section class="narrative"><div class="kicker">${s.chapter===0?'测试邀请　/　0317':s.chapter===3?'测试回执　/　0317':'楼梯间　/　0'+s.boards+' ─ 03'}</div><h2>${heading}</h2><p>${copy}</p>${action(buttons)}</section>`
}
function game(){
 const exploring=s.chapter===1||s.chapter===2;
 scenery(['outside','hall','cellar','hall',s.boards===3?'wall':'stairs'][s.chapter]);
 ui.innerHTML=`<header><div class="kicker">${getTitle(s.chapter)}</div><div class="inline">${audioButton()}${s.chapter?btn('bag',svg('bag')+'物品夹 <kbd>B</kbd>','quiet'):''}${btn('pause',svg('pause')+'暂停 <kbd>Esc</kbd>','quiet')}</div></header>
 <section class="hero">${exploring?journal():narrative()}</section>
 <footer>${exploring?`<div class="tools">${btn('shot',svg('camera')+'拍照 <kbd>K</kbd>','secondary',!s.distance)}${btn('avoid','退开 <kbd>R</kbd>','secondary',s.distance===4)}</div>
 <span class="small ${s.distance<=1?'warning':''}">${s.distance===4?'停步连拍会引来亡灵':s.distance===0?'入口被挡住了，立即退开':s.distance===1?'只差一步！再拍就会接触':'最近一张照片　/　相距 '+s.distance+' 步'}　·　<b id="light"></b></span>`:hint(s.chapter===0?'十年以前　/　旧居':s.chapter===3?'测试编号　0317':'木板　'+s.boards+' / 3')}</footer>`;
 updateLight()
}

function overlay(){
 const [type,k]=layer.split(':');
 const back=btn('close','返回');
 const resumeGame=btn('close','继续游戏','primary');
 if(type==='pause')return panel('暂停',stack(resumeGame,btn('bag','查看已收录物品'),btn('store','保存到手动槽'),btn('load','读取存档'),btn('export','导出当前 JSON'),btn('help','操作说明'),btn('home','回到主菜单')));
 if(type==='confirm')return panel('重新报名？','<p>这会覆盖当前自动存档。你可以先读取原进度，再从暂停菜单手动保存。</p>'+action(btn('fresh','重新开始','primary'),back));
 if(type==='stay')return panel('真的留下吗？','<p>我不再找出口了。就在这里，等天亮。</p>'+hint('确认后，本次旅程将在这里结束。')+action(btn('accept','确认留下','primary'),btn('close','再想想')));
 if(type==='help'&&desktop)return panel('操作说明',`<p>W A S D 移动，鼠标转向。F 开门，E 手电，K 拍照，按住 Tab 查看照片。V 定位目标。</p>
 <p>对准每件线索，先按 I 查看，再按 Q 拾取。按住 I 可持续查看。拾取时异常图会短暂闪现。按 B 切换并按住查看背包线索。</p>
 <p>地下室按提示用 T 修复物品，完成后在地下室按 T 离开。</p>
 <p>3D 场景按 P 暂停或继续，Esc 退出程序。读档从老宅入口恢复线索和修复进度。右上角开关控制剧情界面声音。</p>${back}`);
 if(type==='help')return panel('操作说明',`<p>点击地点切换房间，再点物品查看和收录。至少收集 ${C.minimum} 份资料，包括全部必需品。地下室按提示取零件、长按修复或输入密码。</p><p>按 K 拍照，照亮周围 30 秒。亡灵只在相片里显形。站在原地连拍会让它逼近，按 R 退开，或换房间拉开距离。</p><p>按 B 查阅物品夹，按 Esc 或 P 暂停。进度会在本机自动保存，暂停时可另存 JSON。</p>${back}`);
 if(type==='load'){
   let rows=['auto','manual'].map(slot=>{
    const data=load(slot);
    return btn('restore:'+slot,(slot==='auto'?'自动':'手动')+'存档　'+(data?getTitle(data.chapter):'暂无可用记录'),'secondary',!data)
   });
   return panel('读取存档',stack(...rows,btn('import','导入 JSON 文件'),back))
 }
 if(type==='bag'){
  let ids=[...s.growth,...s.memories];
  return panel('物品夹',hint('成长资料 '+s.growth.length+' / '+S.growth.length+(s.chapter>=2?'　声音记忆 '+s.memories.length+' / '+S.jobs.length:''))+'<div class="sep"></div><div class="bag">'+(ids.map(i=>btn('view:'+i,itemName(i),'')).join('')||'尚未收录物品。')+'</div>'+action(back))
 }
 if(type==='find'||type==='view'){
  const owned=s.growth.includes(k)||s.memories.includes(k),sound=s.memories.includes(k);
  if(!owned&&!C.areas[s.area][1].includes(k))return '';
  const visual=sound?'<div class="record">'+Array.from({length:64},(_,i)=>`<i style="height:${4+Math.abs(Math.sin(i*3.1)*Math.sin(i*13))*48}px"></i>`).join('')+'</div>':svg(k.split('_')[0],62);
  if(desktop)return desktop.item(k,sound,action,visual);
  return panel(itemName(k),hint(sound?'声音记忆　/　录音转写':owned?'成长资料　/　已收录':'成长资料　/　尚未收录')+`<div class="paper">${sound?visual:evidence(k,visual)}<p>${escapeText(C.items[k][1])}</p></div>`+
      action(owned?(sound?btn('play:'+k,'重听声音','primary'):''):btn('take:'+k,'收进物品夹','primary'),btn('close',owned?'返回':'放回原处')))
 }
 if(type==='task'){
  const a=C.tasks[k],n=S.count(s,k),step=a.steps[n];
  if(!S.ready(s,k)){
   const missing=a.need.filter(i=>!S.done(s,i)).map(i=>escapeText(C.tasks[i].name));
   if(a.minimum>s.memories.length)missing.push('共需完成 '+a.minimum+' 项修复');
   return panel('暂时无法处理','<p>请先满足以下条件。</p><div class="paper">'+missing.join('、')+'</div>'+action(back));
  }
  if(!S.here(s,k))return panel('请前往'+step.room,escapeText(step.hint)+action(back));
  const code=step.action==='unlock_code';
  const label=code?'确认密码':step.action==='collect_part'?'拾取'+escapeText(step.key):
    '长按 '+step.value+' 秒'+(step.action==='install_part'?'安装'+escapeText(step.key):'修复');
  const input=code?'<input id="code" maxlength="8" autocomplete="off" inputmode="numeric" aria-label="输入密码" placeholder="输入密码">':'';
  const button=btn((step.value?'hold:':'solve:')+k,label,'primary');
  const info='<div class="eyebrow">'+step.room+' · '+step.label+'　/　步骤 '+(n+1)+' / '+a.steps.length+'</div>';
  return panel(escapeText(a.name),info+'<p>'+escapeText(a.desc)+'</p><div class="paper">'+escapeText(step.hint)+'</div>'+input+action(button,back))
 }
 return ''
}
function render(){
 cancelHold();
 notify('');clearTimeout(wallTimer);clearTimeout(flashTimer);document.body.classList.remove('flash');
 if(s?.ending){ending();return}
 document.body.classList.toggle('lit',!!s?.lightMs);
 if(desktop && s && [1,2].includes(s.chapter)){
   if(!layer)return desktop.enter();
   scenery(s.chapter===1?'hall':'cellar');
   ui.innerHTML='<header><div class="kicker">'+getTitle(s.chapter)+'</div></header>';
 }else if(s)game();else menu();
 if(s?.boards===3&&!layer)wallTimer=setTimeout(()=>change('wall'),3200);
 if(layer){
   for(const child of ui.children)child.inert=true;
   ui.insertAdjacentHTML('beforeend',overlay());
   $('code')?.focus()
 }
}
function updateLight(){
 if($('light'))$('light').textContent=s.lightMs?'余光 '+Math.ceil(s.lightMs/1000)+' 秒':'余光已灭';
 document.body.classList.toggle('lit',!!s?.lightMs)
}
function listen(k){
 const src=C.tasks[Object.keys(C.tasks).find(id=>C.tasks[id].reward===k)];
 if(!src||!s.memories.includes(k))return;
 if(desktop)return desktop.play(k);
 if(src.wav)Sound.playRecording(src.wav);
 else notify('这段记忆暂无录音。')
}
function ending(){
 layer='';Sound.stop();clearTimeout(typeTimer);advance=null;
 const lines=S.ends[s.ending];let i=-1,j=0,run='';
 $('world').hidden=true;
 ui.innerHTML='<section class="black"><div id="words" aria-live="off"></div></section>';
 function later(fn,ms){clearTimeout(typeTimer);typeTimer=setTimeout(fn,ms)}
 function done(){
    clearTimeout(typeTimer);advance=null;
    ui.querySelector('.black').insertAdjacentHTML('beforeend',action(btn('replay','重看字幕'),btn('retry',s.ending==='lost'?'退回安全位置':'回到选择前'),' '+btn('home','主菜单')))
 }
 function type(){
    $('words').textContent=run.slice(0,++j);
    if(j===run.length)later(i===lines.length-1?done:next,1750);
    else later(type,'。……，、。'.includes(run[j-1])?340:115)
 }
 function next(){
   i++;run=lines[i];j=0;
   if(run==='下一个就是你。')Sound.say(run);
   type()
 }
 advance=()=>{
   if(i<0)return next();
   clearTimeout(typeTimer);
   if(j<run.length){j=run.length;$('words').textContent=run;later(i===lines.length-1?done:next,1750)}
   else if(i===lines.length-1)done();else next()
 };
 later(next,950);
}
function sheet(which,from=''){returnLayer=from?[...returnLayer,from]:[];layer=which;Sound.stop();render()}
function closeSheet(){layer=returnLayer.pop()||'';Sound.stop();render()}
function flash(){
 Sound.play('camera');document.body.classList.add('flash');
 flashTimer=setTimeout(()=>document.body.classList.remove('flash'),1200)
}
function fresh(){s=S.initial();checkpoint();resume(s)}
function dispatch(cmd){
 const [act,k]=cmd.split(':');Sound.init();
 desktop?.stop();
 if(act==='home'){checkpoint();clearTimeout(typeTimer);advance=null;$('world').hidden=false;resume(null);return}
 if(act==='replay')return ending();
 if(act==='retry'){
   $('world').hidden=false;
   const back=s.ending==='lost'?{...s,distance:4,lightMs:0,ending:null}:
     {...s,chapter:3,returns:0,boards:0,ending:null};
   resume(back);checkpoint();return
 }
 if(s?.ending)return;
 if(act==='sound'){Sound.toggle();render();return}
 if(act==='close')return closeSheet();
 if(act==='new')return load('auto')?sheet('confirm'):fresh();
 if(act==='fresh')return fresh();
 if(act==='continue')return resume(load('auto'));
 if(act==='restore'){let data=load(k);if(data){resume(data);checkpoint()}return}
 if(act==='import')return $('file').click();
 if(act==='export'){
   const file=new Blob([JSON.stringify(s,null,2)],{type:'application/json'});
   let a=document.createElement('a');a.href=URL.createObjectURL(file);a.download='旧宅-存档.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),3000);return
 }
 if(act==='store'){if(save('manual'))notify('当前进度已保存到手动槽。');return}
 if(['help','bag','load','pause','stay'].includes(act))return sheet(act,layer==='pause'?'pause':'');
 if(act==='accept')return change('stay')
 if(act==='find'||act==='view')return sheet(cmd,layer==='bag'?'bag':'');
 if(act==='task')return sheet(S.done(s,k)?'view:'+C.tasks[k].reward:cmd);
 if(act==='play')return listen(k);
 if(act==='solve'){
   const a=C.tasks[k],value=$('code')?.value;
   if(!change('solve',k,value))return notify('密码不对，请核对提示。');
   if(s.ending)return;
   if(S.done(s,k)){sheet('view:'+a.reward);listen(a.reward)}else sheet('task:'+k);
   return
 }
 if(act==='move')return change(act,Number(k));
 if(!change(act,k))return;
 if(s.ending)return;
 if(act==='shot')flash();
 if(act==='avoid')notify('你离开原地，脚步声渐渐远了。');
 if(act==='reward')Sound.play('wail');
 if(act==='break')Sound.play('wood');
 if(act==='take'){
   notify('已收录　'+C.items[k][0]);
   const alt=C.images[k]?.alt;
   if(alt){
     const img=new Image();img.className='pickup-preview';img.src=alt;
     ui.append(img);setTimeout(()=>img.remove(),1500)
   }
 }
}
$('file').onchange=async e=>{
 const f=e.target.files[0];e.target.value='';if(!f)return;
 try{if(f.size>64000)throw Error();
  const imported=S.restore(await f.text());
  if(imported.ending)throw Error();
  resume(imported);checkpoint();notify('已恢复章节与物品。')
 }catch{notify('无法读取这份存档。当前进度未改变。')}
};
let holdTimer;
function cancelHold(){
 clearTimeout(holdTimer);
 ui.querySelector('[data-holding]')?.removeAttribute('data-holding');
}
function beginHold(button){
 const k=button.dataset.act.split(':')[1];
 const step=C.tasks[k].steps[S.count(s,k)];
 cancelHold();
 button.style.setProperty('--duration',step.value+'s');
 button.dataset.holding='';
 holdTimer=setTimeout(()=>dispatch('solve:'+k),step.value*1000);
}
ui.addEventListener('pointerdown',e=>{
 const b=e.target.closest('button[data-act^="hold:"]');
 if(!b||e.button!==0||!e.isPrimary)return;
 b.setPointerCapture(e.pointerId);beginHold(b)
});
for(const event of ['pointerup','pointercancel','lostpointercapture'])ui.addEventListener(event,cancelHold);
window.addEventListener('blur',cancelHold);
document.addEventListener('keyup',e=>{if([' ','Enter','t','T'].includes(e.key))cancelHold()});
ui.addEventListener('click',e=>{
 const b=e.target.closest('button');
 if(b){if(b.dataset.act?.startsWith('hold:'))return;if(layer&&!b.closest('.scrim'))return;dispatch(b.dataset.act)}
 else if(advance)advance()
});
document.addEventListener('keydown',e=>{
 if((desktop?.live&&!layer)||e.repeat||e.ctrlKey||e.metaKey||e.altKey)return;
 const k=e.key.toLowerCase();
 if(advance){if(k===' '||k==='enter'){e.preventDefault();advance()}return}
 if(s?.ending)return;
 const hold=ui.querySelector('button[data-act^="hold:"]');
 if(hold&&(k==='t'||(e.target===hold&&[' ','enter'].includes(k)))){
   e.preventDefault();beginHold(hold);return
 }
 if(layer){if(k==='escape')closeSheet();else if(k==='enter'&&e.target.id==='code')dispatch('solve:'+layer.split(':')[1]);else if(k==='p'&&layer==='pause')closeSheet();return}
 if(!s)return;
 if(k==='escape'||k==='p')dispatch('pause');
 if(k==='b'&&s.chapter)dispatch('bag');
 if(s.chapter===1||s.chapter===2){
  if(k==='k')dispatch('shot');
  if(k==='r')dispatch('avoid')
 }
});
setInterval(()=>{
 const now=performance.now(),dt=Math.round(now-tick);tick=now;
 if(!s||s.ending||layer||!s.lightMs||document.hidden)return;
 s.lightMs=Math.max(0,s.lightMs-dt);updateLight()
},100);
window.addEventListener('blur',()=>{if(!desktop?.live&&s&&!s.ending&&!layer){checkpoint();sheet('pause')}});
document.addEventListener('visibilitychange',()=>{if(!desktop?.live&&document.hidden&&s&&!s.ending){checkpoint();if(!layer)sheet('pause')}});
window.addEventListener('pagehide',checkpoint);
if(desktop)desktop.init();else render();
