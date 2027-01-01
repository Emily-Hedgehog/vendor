'use strict';
const saveAs=(blob,name)=>{
 const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;a.click();
 setTimeout(()=>URL.revokeObjectURL(a.href),30000);
};
// Under file:// the browser can preview a file but cannot fetch its bytes.
// The offline launcher prepares the data URLs separately from the tracked JS.
on('save',()=>{
 let raw;
 try{raw=JSON.stringify(embeddedProject(p),null,2)}
 catch(e){return dialog('保存失败','<p>'+esc(e.message)+'</p>')}
 saveAs(new Blob([raw],{type:'application/json'}),'旧宅-线索工程.json');
 $('state').textContent='已生成工程';toast('已生成含图片和录音的工程 JSON，可通过「打开工程」恢复。');
});
on('open',()=>$('fileInput').click());
$('fileInput').onchange=async e=>{
 const f=e.target.files[0];e.target.value='';if(!f)return;
 try{
  if(f.size>512*1024*1024)throw Error();
  const loaded=readProject(JSON.parse(await f.text()));
  for(const i of audioRows(loaded))if(i.repair.wav&&!recordings.has(i.repair.wav))await verifyAudio(i.repair.wav);
  for(const row of loaded.items)for(const src of [row.normal,row.alt])if(src){
    const img=new Image();img.src=src;await img.decode();
    if(img.naturalWidth>1200||img.naturalHeight>840)throw Error();
  }
  const apply=()=>{
    checkpoint();p=loaded;$('query').value='';select(p.items[0].id);$('state').textContent='已打开工程';
  };
  if($('state').textContent==='有未保存修改')dialog('打开新工程？','<p>当前修改可通过撤销恢复。建议先保存一份工程。</p>','打开',apply);
  else apply();
 }catch{toast('打开失败。请选择有效的线索工程 JSON，当前工程未改变。')}
};
on('export',()=>{
 try{
   const files=gameFiles(p),zip=Libs.zipSync(files,{level:0});
   saveAs(new Blob([zip],{type:'application/zip'}),'旧宅-线索资源.zip');
   toast('请把资源包解压到已接入编辑器的 vendor 根目录，然后重启游戏。');
 }catch(e){dialog('请先修正配置','<p>'+esc(e.message)+'</p>')}
});
on('check',()=>dialog('导出检查','<p>'+esc(issues(p).join('\n')||'物品编号、场景节点、背包容量和章节条件检查通过。请在正式场景中确认移动后的物体仍可拾取。')+'</p>'));
on('undo',()=>travel(undo,redo));on('redo',()=>travel(redo,undo));
on('flat',()=>{space=false;repairMode=false;draw()});on('spatial',()=>{space=true;fieldTab=true;draw()});
on('properties',()=>{fieldTab=false;if(repairMode)space=false;repairMode=false;draw()});on('transform',()=>{fieldTab=true;space=true;draw()});
for(const k of ['normal','alt'])on(k,()=>{mode=k;preview()});
for(const k of ['minus','plus','zoom','fit'])on(k,()=>{
 factor=Math.min(3,Math.max(.3,k==='plus'?factor+.15:k==='minus'?factor-.15:1));preview();
});
for(const k of ['translate','rotate','scale'])on(k,()=>{
 for(const name of ['translate','rotate','scale'])$(name).classList.toggle('on',name===k);
 view?.mode(k);
});
$('translate').classList.add('on');
on('locate',()=>view?.center());on('glb',()=>$('modelInput').click());
$('modelInput').onchange=async e=>{
 const f=e.target.files[0];e.target.value='';if(!f)return;
 try{toast('正在读取本地模型…');await view.load(f);preview(true);toast('老宅场景已载入')}
 catch(err){toast('无法读取模型，请选择原项目中的 free_abandoned_apartment.glb')}
};
on('play',()=>{
 const i=item(),img=i[mode]||i.normal;
 dialog(i.name,(i.zoom&&img?'<img alt="图片预览" src="'+img+'">':'<small class="muted">'+(i.zoom?'未设置查看图片':'已关闭放大查看')+'</small>')+'<p>'+esc(i.viewText)+'</p>',null,null,'player');
});
function add(copy){
 const current=item();
 const template=copy?clone(current):{name:'新线索',viewText:'',category:'paper',chapter:'memories',normal:'',alt:'',pickup:true,zoom:true,trigger:0};
 const free=Object.keys(slots).filter(n=>!p.items.some(i=>i.node===n));
 const choices=free.map(node=>'<option value="'+node+'">'+roomOf({node})+' · '+node+'</option>').join('');
 const name=copy?current.name+' 副本':template.name;
 dialog(copy?'复制线索':'新增线索',`<label>名称<input id="newName" value="${esc(name)}" maxlength="60"></label>
 <label>唯一编号<input id="newID" maxlength="64" value="clue_${Date.now().toString(36)}"></label>
 <label>场景节点<select id="newNode">${choices}<option value="">暂不绑定，保存为草稿</option></select></label>
 <p class="muted">第一章的普通物品需要绑定独立的可交互节点。地下室的工具箱不计入一楼的解锁数量。声音奖励由第二章的异常配置决定。</p><p id="problem"></p>`,'创建',()=>{
   const id=$('newID').value.trim(),name=$('newName').value.trim(),node=$('newNode').value;
   if(!validId(id)||p.items.some(i=>i.id.toLowerCase()===id.toLowerCase())||!name||p.items.length>=128){
     $('problem').textContent='请填写名称和唯一的英文编号，以字母开头，可含数字、下划线和短横线。工程最多 128 条。';return false;
   }
   checkpoint();p.items.push({...template,id,name,required:false,node,trs:[...(slots[node]?.trs||blank)],pickupPrompt:'拾取「'+name+'」'});
   p.capacity=Math.max(p.capacity,p.items.length);$('query').value='';select(id);
 });
}
on('add',()=>add(false));on('duplicate',()=>add(true));
on('delete',()=>{
 const i=item();if(i.id===anchor||i.chapter==='sealed')return;
 dialog('删除线索？','<p>将移除「'+esc(i.name)+'」及它在本工程中的节点绑定。可以撤销。</p>','删除',()=>{
   checkpoint();p.items=p.items.filter(x=>x.id!==id);select(anchor);
 });
});
on('rules',()=>dialog('章节解锁条件',`<p>第一章至少收集指定份数，并凑齐所有标记为必需的物品，才能解锁地下室。第二章的声音线索由对应异常发放。</p>
 <label>最低收集数量<input type="number" id="min" min="1" max="128" value="${p.minimum}"></label>
 <label>背包容量<input type="number" id="cap" min="1" max="256" value="${p.capacity}"></label>
 <p class="muted">当前必需物品　${esc(p.items.filter(i=>i.required).map(i=>i.name).join('、')||'无')}</p>`,'应用',()=>{
 if(!$('min').value||!$('cap').value||!$('min').checkValidity()||!$('cap').checkValidity())return false;
 checkpoint();p.minimum=+$('min').value;p.capacity=+$('cap').value;check()
}));
on('help',()=>dialog('编辑与接入',`<p>选择「第二章 · 异常修复」可绑定老宅内已有物品，配置修复条件并导入声音。点击「联动播放」可以从本地游戏读取解锁事件。</p><p>① 选择一条线索，在右侧拖入正常图或异常图。正常图未设置时，画布上的插画仅用于示意。异常图可绑定地下室事件。</p>
<p>② 在「3D 场景」中载入 opengltest/free_abandoned_apartment.glb，双击物品选择，拖动坐标轴或输入数值。编辑器可在五个相框上预览贴图，游戏内通过放大查看展示。</p>
<p>③ Ctrl+S 保存含图片的工程。Ctrl+Z 撤销，Ctrl+Y 重做。导出游戏包后，把 ZIP 解压到已接入本工具的仓库根目录，重启游戏。</p>
<p>④ 对准线索先按 I 查看，再按 Q 拾取。按 B 切换背包物品并按住看图。未注册的模型表面贴图需等待引擎公开新接口。</p>
<p>开场照片的位置可以调整，其剧情节点不能替换。声音线索与异常一一对应，禁止单独删除。修改工程不会自动写回仓库。</p>`));
document.addEventListener('keydown',e=>{
 if($('dialog').open||!(e.ctrlKey||e.metaKey))return;
 const key=e.key.toLowerCase();
 if(key==='s'){e.preventDefault();$('save').click()}
 if(key==='o'){e.preventDefault();$('open').click()}
 if(e.target.matches('input,textarea'))return;
 if(key==='z'||key==='y'){e.preventDefault();$(key==='y'||e.shiftKey?'redo':'undo').click()}
});
window.addEventListener('beforeunload',e=>{if($('state').textContent==='有未保存修改'){e.preventDefault();e.returnValue=''}});
draw();
