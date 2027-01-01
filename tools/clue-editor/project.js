'use strict';
const types={photo:'照片',book:'书籍',paper:'纸张',memory_clue:'声音记忆'};
const slots=SEED.slots;
const anchor='photo_childhood';
const anchorNode='PROP_Corridor_Photo_3_147';
const blank=[0,0,0,0,0,0,1,1,1];
const roomOf=i=>slots[i.node]?.room|| (i.chapter==='sealed'?'地下室':'未绑定');
const own=(o,k)=>Object.prototype.hasOwnProperty.call(o,k);
function initialProject(){
  const c=SEED.catalog;
  return attachRepairs({format:'clues/1',capacity:c.inventoryCapacity,minimum:c.basementRule.minimumGrowthCollected,
    items:c.items.map(raw=>{
      const {node,trs,pickup,zoom,normal,alt,trigger}=SEED.bindings[raw.id];
      return {...raw,node,trs:[...trs],pickup,zoom,normal,alt,trigger,
        required:c.basementRule.requiredItemIds.includes(raw.id)};
    })});
}
// References keep undo snapshots small. Only built-in files may use a relative URL.
const pictures=new Set(Object.values(SEED.bindings).flatMap(b=>[b.normal,b.alt]).filter(Boolean));
const recordings=new Set(Object.values(defaults).map(r=>r.wav).filter(Boolean));
function embeddedProject(project){
  const embed=url=>{
    if(!url||url.startsWith('data:'))return url;
    const data=globalThis.clueMedia?.[url];
    if(!data)throw Error('缺少内置资源，请通过「启动线索编辑器.cmd」重新载入。');
    return data;
  };
  return {...project,items:project.items.map(i=>{
    const row={...i,normal:embed(i.normal),alt:embed(i.alt)};
    if(i.repair)row.repair={...i.repair,wav:embed(i.repair.wav)};
    return row;
  })};
}
const validId=id=>typeof id==='string' && /^[A-Za-z][A-Za-z0-9_-]{0,63}$/.test(id);
function readProject(p){
  const fail=()=>{throw Error('工程格式或字段无效，请打开本编辑器保存的工程 JSON。')};
  if(p?.format!=='clues/1'||!Array.isArray(p.items)||!p.items.length||p.items.length>128||
     !Number.isInteger(p.minimum)||!Number.isInteger(p.capacity))fail();
  const ids=new Set();
  for(const i of p.items){
    if(!i||typeof i.category!=='string'||!validId(i.id)||ids.has(i.id)||!own(types,i.category)||!['sealed','memories'].includes(i.chapter)||
        (i.chapter==='sealed')!==(i.category==='memory_clue')||
        (i.chapter==='sealed')!==own(SEED.rewards,i.id)||
        !['name','viewText','pickupPrompt','node','normal','alt'].every(k=>typeof i[k]==='string')||
        (i.audioCue!==undefined && typeof i.audioCue!=='string')||
        (i.node&&!own(slots,i.node))||![0,1,2].includes(i.trigger)||
        !['required','pickup','zoom'].every(k=>typeof i[k]==='boolean')||
        !Array.isArray(i.trs)||i.trs.length!==9||!i.trs.every(Number.isFinite))fail();
    for(const src of [i.normal,i.alt])if(src&&!pictures.has(src)&&!/^data:image\/png;base64,iVBORw0KGgo[A-Za-z0-9+/=]+$/.test(src))fail();
    ids.add(i.id);
  }
  if(!ids.has(anchor)||Object.keys(SEED.rewards).some(id=>!ids.has(id)))fail();
  return attachRepairs(p);
}
function issues(p){
  const out=[], used=new Set(),files=new Set();
  let growth=0, count=0;
  for(const i of p.items){
    const warn=t=>out.push((i.name||i.id)+' · '+t);
    if(!i.name.trim()||!i.viewText.trim())warn('名称和查看文本不能为空');
    if(i.id===anchor&&(!i.pickup||i.node!==anchorNode))warn('开场照片须保留原节点和拾取功能');
    if(i.chapter==='sealed'){
      if(!i.audioCue?.trim()||!i.pickup||i.node||i.required)warn('声音奖励需保留音效和原有章节关联');
    }else{
      if(!i.node)warn('请先绑定一个场景节点');
      else if(used.has(i.node))warn('同一节点只能绑定一条线索');
      used.add(i.node);
      if(i.pickup&&i.node&&roomOf(i)!=='地下室')growth++;
      if(i.required){
        if(!i.pickup||roomOf(i)==='地下室')warn('必需物品须能在一楼拾取');
      }
      if(i.trs.some((v,j)=>j>=6?(v<=0||v>100):Math.abs(v)>10000))warn('位置或旋转超限，缩放须大于 0 且不超过 100');
    }
    for(const key of ['normal','alt']){
      const f=(i.id+(key==='alt'?'_alt':'')).toLowerCase();
      if(files.has(f))warn('资源名与其他线索冲突，请使用不同编号');
      files.add(f);
    }
    if(i.alt&&!i.normal)warn('请先设置正常图片');
    if(i.pickup)count++;
  }
  if(p.minimum<1||p.minimum>growth)out.push('一楼可拾取 '+growth+' 份，请调整最低收集数量。');
  if(p.capacity<count||p.capacity>256)out.push('背包容量应在 '+count+' 至 256 之间。');
  return out.concat(repairProblems(p));
}
function matrix(trs){
  const T=Libs.THREE;
  const v=new T.Vector3(...trs);
  const r=new T.Euler(...trs.slice(3,6).map(x=>x*Math.PI/180),'ZYX');
  return new T.Matrix4().compose(v,new T.Quaternion().setFromEuler(r),new T.Vector3(...trs.slice(6)));
}
function gameFiles(p){
  readProject(p);
  const problems=issues(p);
  if(problems.length)throw Error(problems.join('\n'));
  p=embeddedProject(p);
  const config={schemaVersion:1, inventoryCapacity:p.capacity,basementRule:{
    minimumGrowthCollected:p.minimum,requiredItemIds:p.items.filter(i=>i.required).map(i=>i.id)},items:[]};
  const dir='opengltest/resources/clues/', files={}, rows=['CLUES1 '+p.items.length];
  for(const i of p.items){
    const {id,name,category,chapter,pickupPrompt,viewText,audioCue}=i;
    const asset='clue_'+id;
    if(i.pickup)config.items.push({id,name,category,chapter,pickupPrompt,viewText,audioCue,
      viewAsset:i.normal&&i.zoom?asset:undefined});
    for(const k of ['normal','alt'])if(i[k]){
      const bytes=atob(i[k].split(',')[1]);
      files[dir+asset+(k==='alt'?'_alt':'')+'.png']=Uint8Array.from(bytes,c=>c.charCodeAt(0));
    }
    // Preserve the source matrix exactly when only text, media or rules changed.
    const b=SEED.bindings[id];
    const unchanged=b?.node===i.node&&i.trs.every((v,j)=>v===b.trs[j]);
    const moved=unchanged?b.moved:Number(!!i.node&&i.trs.some((v,j)=>v!==slots[i.node].trs[j]));
    const transform=unchanged?b.matrix:matrix(i.trs).toArray().map(x=>+x.toFixed(9)).join(' ');
    rows.push([id,i.node||'-',+i.pickup,+i.zoom,+!!i.normal,+!!i.alt,i.trigger,moved,transform].join(' '));
  }
  files[dir+'bindings.txt']=Libs.strToU8(rows.join('\n')+'\n');
  files[dir+'catalog.json']=Libs.strToU8(JSON.stringify(config,null,2));
  exportRepairs(p,files,dir);
  return files;
}
async function toPNG(file){
  if(!file||!['image/png','image/jpeg','image/webp'].includes(file.type)||file.size>16*1024*1024)
    throw Error('请选择 16 MB 以内的 PNG、JPG 或 WebP。');
  const src=URL.createObjectURL(file), img=new Image();
  try{
    img.src=src;await img.decode();
    const c=document.createElement('canvas');
    const k=Math.min(1,1200/img.width,840/img.height);
    c.width=Math.max(1,Math.round(img.width*k));c.height=Math.max(1,Math.round(img.height*k));
    const ctx=c.getContext('2d');
    ctx.imageSmoothingQuality='high';ctx.drawImage(img,0,0,c.width,c.height);
    return c.toDataURL('image/png');
  }finally{URL.revokeObjectURL(src)}
}
