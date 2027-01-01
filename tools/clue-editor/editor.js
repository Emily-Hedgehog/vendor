'use strict';
const $=id=>document.getElementById(id);
const paths={
 logo:'M12 2 2 7l10 5 10-5-10-5ZM2 12l10 5 10-5M2 17l10 5 10-5',
 folder:'M2 19V5h8l2 3h9v3M2 19l3-8h17l-3 8Z',save:'M4 3h13l4 4v14H3V3ZM8 3v6h8V3M7 21v-8h10v8',
 undo:'M8 4 2 10l6 6M2 10h12q8 0 7 10',redo:'M16 4l6 6-6 6M22 10H10q-8 0-7 10',
 plus:'M5 12h14M12 5v14',minus:'M5 12h14',search:'M17 17l5 5M19 11a8 8 0 1 1-16 0 8 8 0 1 1 16 0',
 settings:'M3 7h7M14 7h7M3 17h3M10 17h11M10 5h4v4h-4zM6 15h4v4H6z',
 image:'M3 4h18v16H3ZM3 16l6-6 5 6 3-3 4 4M15 8h1',cube:'M12 2 3 7v10l9 5 9-5V7L12 2ZM3 7l9 5 9-5M12 12v10',
 eye:'M2 12q10-16 20 0-10 16-20 0ZM15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
 copy:'M8 8h12v13H8ZM4 16V3h12',trash:'M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7M14 10v7',
 focus:'M3 9V3h6M15 3h6v6M21 15v6h-6M9 21H3v-6',help:'M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0M9 9q1-5 6-2 2 3-3 6v1M12 17v.5',
 book:'M12 6Q6 3 2 5v14q6-2 10 1 4-3 10-1V5q-4-2-10 1v14',paper:'M5 2h10l5 5v15H5ZM14 2v6h6M9 12h7M9 16h6',
 memory_clue:'M3 10v4M7 6v12M12 3v18M17 7v10M21 10v4',
 box:'M3 14v6h18v-6M12 3v12M7 10l5 5 5-5',upload:'M3 15v5h18v-5M12 15V3M7 8l5-5 5 5'
};
const icon=k=>`<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linejoin="round" stroke-linecap="round"><path d="${paths[k==='photo'?'image':k]}"/></svg>`;
document.querySelectorAll('[data-i]').forEach(b=>b.insertAdjacentHTML('afterbegin',icon(b.dataset.i)));
const esc=v=>String(v??'').replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const clone=structuredClone;
let p=initialProject(),id=anchor,mode='normal',factor=1,space=false,view=null,fieldTab=false,undo=[],redo=[],timer,editKey='',last=0;
const item=()=>p.items.find(x=>x.id===id);
function toast(t){clearTimeout(timer);$('toast').textContent=t;timer=setTimeout(()=>$('toast').textContent='',3500)}
const on=(k,fn)=>$(k).onclick=fn;
function dialog(title,body,yes,fn,css=''){
 const el=$('dialog');el.className=css;
 el.innerHTML=`<h2>${esc(title)}</h2>${body}<div class="line"><button id="cancel">${yes?'取消':'关闭'}</button>${yes?'<button id="confirm" class="primary">'+yes+'</button>':''}</div>`;
 on('cancel',()=>el.close());
 if(yes)on('confirm',()=>{if(fn()!==false)el.close()});
 el.showModal();
}
function snapshot(){return {p:clone(p),id}}
function checkpoint(key=''){
 const now=Date.now();
 if(!key||editKey!==key||now-last>750){
   undo.push(snapshot());if(undo.length>35)undo.shift();
 }
 editKey=key;last=now;redo=[];$('state').textContent='有未保存修改';
}
function travel(back,to){
 if(!back.length)return;
 to.push(snapshot());({p,id}=back.pop());editKey='';$('state').textContent='有未保存修改';
 $('query').value='';draw();
}
function check(){
 const problems=issues(p);
 $('undo').disabled=!undo.length;$('redo').disabled=!redo.length;
 $('check').classList.toggle('warn',problems.length>0);
 $('check').textContent=problems.length?'●　'+problems.length+' 项待修正　›':'✓　配置检查通过';
 $('status').textContent='最低收集 '+p.minimum+' 份　·　必需 '+p.items.filter(i=>i.required).length+' 份　·　背包容量 '+p.capacity;
}
function list(){
 const q=$('query').value.trim().toLowerCase(), top=$('list').scrollTop;
 const all=p.items.filter(i=>(i.id+i.name+roomOf(i)+(i.repair?stationName(i.repair.target):'')).toLowerCase().includes(q));
 $('count').textContent=p.items.length;
 const state=Array.from($('list').querySelectorAll('details'),d=>d.open);
 $('list').innerHTML=['memories','sealed'].map((chapter,n)=>{
   const a=all.filter(i=>i.chapter===chapter);
   return `<details ${q||state[n]!==false||item().chapter===chapter?'open':''}><summary>${n?'第二章　封存':'第一章　回忆'}<span>${a.length}</span></summary>${a.map(i=>`<button data-id="${i.id}" title="${esc(i.name+' / '+roomOf(i))}" class="${id===i.id?'on':''}">${icon(i.category)}<span>${esc(i.name)||'未命名'}</span>${i.repair?.wav?'<b>WAV</b>':i.required?'<b>必需</b>':i.normal?'<b>图</b>':''}</button>`).join('')}</details>`;
 }).join('')+(all.length?'':'<p class="group muted">没有匹配的线索</p>');
 $('list').scrollTop=top;
}
function select(next){
 id=next;editKey='';mode='normal';factor=1;
 repairMode=item().chapter==='sealed';
 stopDemo();
 if(repairMode){space=false;fieldTab=false;$('fields').scrollTop=0}
 draw();$('list').querySelector('.on')?.scrollIntoView({block:'nearest'});
}
$('list').onclick=e=>{const b=e.target.closest('[data-id]');if(b)select(b.dataset.id)};
$('query').oninput=list;
function preview(reset=false){
 const i=item(),src=i[mode]||i.normal;
 $('title').textContent=i.name||'未命名';$('room').textContent=roomOf(i)+'　/　'+types[i.category];
 $('text').textContent=i.viewText;
 $('legend').textContent=src?(mode==='alt'&&!i.alt?'未设异常图 · 沿用正常图':mode==='alt'?'异常图片':'正常图片'):'示意图 · 未导入图片，不随游戏包导出';
 if($('picture').getAttribute('src')!==(src||'sample.svg'))$('picture').src=src||'sample.svg';
 $('zoom').textContent=Math.round(factor*100)+'%';$('display').style.transform='scale('+factor+')';
 for(const k of ['normal','alt'])$(k).classList.toggle('on',k===mode);
 const soundScene=i.chapter==='sealed'&&repairMode&&space;
 $('flat').parentElement.hidden=soundScene;$('play').hidden=soundScene;
 if(i.chapter==='sealed'&&!repairMode)space=false;
 const bench=repairMode && i.chapter==='sealed'&&!space;
 $('inspectScene').hidden=!repairMode;
 $('inspectScene').textContent=space?'返回试修':'3D 定位';
 $('bench').hidden=!bench;
 $('listenGame').hidden=i.chapter!=='sealed';
 $('stage').classList.toggle('repairMode',bench);
 if(bench)renderBench(i);
 $('flat').hidden=soundScene;

 $('spatial').disabled=$('transform').disabled=i.chapter==='sealed';
 $('flat').classList.toggle('on',!space&&!bench);$('spatial').classList.toggle('on',space);
 for(const k of ['three','gizmo','sceneTools'])$(k).hidden=!space;
 for(const k of ['photo','scaleTools'])$(k).hidden=space;
 $('states').classList.toggle('inScene',space);
 $('states').hidden=soundScene;$('gizmo').hidden=!space||soundScene;
 if (soundScene)$('spatial').hidden=true;else $('spatial').hidden=false;
 if(space){
   try{
     if(!view)view=viewport($('three'),trs=>{checkpoint();item().trs=trs;fields();check()},select);
     if(soundScene)view.inspect(i.repair.target,p.items,reset);
     else view.sync(i,p.items,reset,mode);
   }catch(e){space=false;preview();toast('3D 预览不可用，请检查浏览器硬件加速。');return}
 }
 if(soundScene){
   $('sceneNote').textContent=view.hasModel()?'只读定位 · '+stationName(i.repair.target)+'，双击其他异常物品可切换。':'请载入 opengltest/free_abandoned_apartment.glb 查看选定物品。';
   return;
 }
 $('sceneNote').textContent=space?(view.hasModel()?'相框贴图仅在编辑器中预览 · 双击选择，拖动坐标轴调整':'替身模型 · 可载入 opengltest 目录下的 free_abandoned_apartment.glb'):'';
}
function field(name,k,x,attr=''){return `<label>${name}<input data-k="${k}" value="${esc(x)}" ${attr}></label>`}
function selectField(name,k,values,x,attr=''){
 return `<label>${name}<select data-k="${k}" ${attr}>${Object.entries(values).map(([v,t])=>`<option value="${esc(v)}" ${String(x)===v?'selected':''}>${esc(t)}</option>`).join('')}</select></label>`;
}
function fields(){
 const i=item(),sound=i.chapter==='sealed',locked=i.id===anchor;
 if(sound)fieldTab=false;else repairMode=false;
 $('transform').hidden=sound;$('repairTab').hidden=!sound;
 $('repairTab').classList.toggle('on',repairMode);
 $('duplicate').disabled=sound;$('delete').disabled=locked||sound;
 if(repairMode){
   $('properties').classList.remove('on');
   repairFields(i);return;
 }
 $('properties').classList.toggle('on',!fieldTab);$('transform').classList.toggle('on',fieldTab);
 $('duplicate').disabled=sound;$('delete').disabled=locked||sound;
 const toggle=(name,k,off=false)=>`<label><input type="checkbox" data-k="${k}" ${i[k]?'checked':''} ${off?'disabled':''}>${name}</label>`;
 const changed=audioRows(p).find(row=>row.repair.id==='photo_changed');
 const img=(k,label)=>`<div><button class="asset" data-img="${k}">${i[k]?'<img alt="" src="'+i[k]+'">':icon('upload')}<span>${label}${i[k]?' · 更换':''}</span></button>${i[k]?'<button class="clear" data-clear="'+k+'">移除</button>':''}</div>`;
 const nodeOptions={'':'选择未占用节点'};
 for(const [node,s] of Object.entries(slots))if(node===i.node||!p.items.some(t=>t.node===node))nodeOptions[node]=s.room+' · '+node;
 const binding=selectField('场景节点','node',nodeOptions,i.node,locked?'disabled':'');
 if(fieldTab){
  $('fields').innerHTML=`<div class="group">${binding}<small>${esc(i.node||'未绑定节点')}<br>修改后将在下次启动游戏时应用。</small></div>`+
   ['位置 · 米','旋转 · 度','缩放 · 倍率'].map((name,j)=>`<div class="group xyz"><h3>${name}</h3><div class="row">${['X','Y','Z'].map((axis,n)=>field(axis,'v'+(3*j+n),i.trs[3*j+n],'type="number" step="'+(j===1?1:0.01)+'"')).join('')}</div></div>`).join('')+
   '<div class="group"><button id="resetTrs" data-act="reset">重置节点变换</button><small>可直接拖动 3D 坐标轴。左键环绕，右键平移，滚轮缩放。按移动、旋转或缩放按钮切换工具。</small></div>';
  return;
 }
 $('fields').innerHTML=`<div class="group">${field('线索名称','name',i.name,'maxlength="60"')}
 <div class="row">${field('物品编号','id',i.id,'readonly title="'+i.id+'"')}${selectField('物品类型','category',sound?{memory_clue:types.memory_clue}:{photo:'照片',book:'书籍',paper:'纸张'},i.category,sound?'disabled':'')}</div>
 <label>查看文本<textarea rows="3" maxlength="1500" data-k="viewText">${esc(i.viewText)}</textarea></label></div>
 <div class="group"><h3>线索图片</h3><div class="row">${img('normal','正常图片')}${img('alt','异常图片')}</div>
 <small>点击或拖入 PNG、JPG、WebP，单张不超过 16 MB</small>
 ${i.alt?selectField('异常图片生效条件','trigger',['进入地下室','修复'+stations[changed.repair.target].label,'完成全部异常'],i.trigger):''}</div>
 <div class="group"><h3>${sound?'第二章 · 封存':'第一章 · 回忆'}</h3>
 ${sound?field('解锁物品','reward',stationName(i.repair.target),'readonly')+field('音效标识','audioCue',i.audioCue):binding+field('拾取提示','pickupPrompt',i.pickupPrompt)}
 <div class="row">${toggle('允许放大','zoom')}${sound?'':toggle('允许拾取','pickup',locked)}</div>${sound?'':toggle('剧情必需','required',!i.pickup)}</div>`;
}
function draw(){stopDemo();list();fields();preview(true);check()}
$('fields').oninput=e=>{
 const el=e.target,k=el.dataset.k,i=item();
 if(!k||el.readOnly||el.disabled)return;
 const num=el.type==='number';
 if(num&&!Number.isFinite(el.valueAsNumber))return;
 checkpoint(id+k);
 const v=el.type==='checkbox'?el.checked:el.value;
 if(num)i.trs[+k.slice(1)]=el.valueAsNumber;
 else if(k==='node'){i.node=v;i.trs=[...(slots[v]?.trs||blank)]}
 else if(k==='name'){
   if(i.pickupPrompt==='拾取「'+i.name+'」')i.pickupPrompt='拾取「'+v+'」';
   i.name=v;
   const prompt=$('fields').querySelector('[data-k="pickupPrompt"]');if(prompt)prompt.value=i.pickupPrompt;
 }else if(k==='pickup'){i.pickup=v;if(!v)i.required=false}
 else i[k]=k==='trigger'?Number(v):v;
 if(['node','pickup'].includes(k))fields();
 list();preview(k==='node');check();
};
$('fields').onchange=e=>{if(e.target.type==='number'&&!Number.isFinite(e.target.valueAsNumber))fields()};
let pending;
async function upload(f,k){
 const target=item();
 try{
   const url=await toPNG(f);
   if(target!==item())return;
   checkpoint();target[k]=url;mode=k;factor=1;fields();preview();list();check();toast('图片已嵌入工程');
 }catch{toast('无法导入，请使用 16 MB 以内有效的 PNG、JPG 或 WebP。')}
}
$('fields').onclick=e=>{
 const b=e.target.closest('button');if(!b)return;
 if(b.dataset.img){pending=b.dataset.img;$('imageInput').click()}
 if(b.dataset.clear){checkpoint();item()[b.dataset.clear]='';draw()}
 if(b.dataset.act==='reset'){checkpoint();item().trs=[...(slots[item().node]?.trs||blank)];draw()}
};
$('imageInput').onchange=e=>{const f=e.target.files[0];e.target.value='';if(f)upload(f,pending)};
document.ondragover=e=>{e.preventDefault();e.target.closest('.asset')?.classList.add('over')};
document.ondragleave=e=>e.target.closest('.asset')?.classList.remove('over');
document.ondrop=e=>{
 e.preventDefault();const b=e.target.closest('.asset');b?.classList.remove('over');
 const f=e.dataTransfer.files[0];if(f&&(b||e.target.closest('#photo')))upload(f,b?.dataset.img||mode);
};

