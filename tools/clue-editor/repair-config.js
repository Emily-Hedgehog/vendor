'use strict';
const stations=REPAIR_DATA.targets;
const defaults=REPAIR_DATA.defaults;
const lastRepair='confession_tape';
const methods={hold:'长按修复',part:'寻找零件并安装',code:'输入密码'};
const audioRows=project=>project.items.filter(i=>i.chapter==='sealed');
const stationName=k=>stations[k].room+' · '+stations[k].label;
function attachRepairs(p){
  for(const i of audioRows(p)){
    if(i.repair===undefined)i.repair=structuredClone(defaults[i.id]);
    const r=i.repair;
    if(!r||r.id!==defaults[i.id].id||!['method','target','source','symptom','part','code','hint','wav','filename'].every(k=>typeof r[k]==='string')||
       !Object.hasOwn(methods,r.method)||!Object.hasOwn(stations,r.target)||!Object.hasOwn(stations,r.source)||
       !Array.isArray(r.needs)||!r.needs.every(x=>typeof x==='string')||!Number.isInteger(r.minimum)||!Number.isFinite(r.seconds)||
       r.wav&&!recordings.has(r.wav)&&!/^data:audio\/wav;base64,UklGR[A-Za-z0-9+/=]+$/.test(r.wav))throw Error('修复配置或音频无效');
  }
  return p;
}
function repairProblems(p){
  const problems=[],rs=audioRows(p).map(i=>i.repair),used=new Set();
  const ids=rs.map(r=>r.id),solved=new Set();
  for(const r of rs){
    const error=m=>problems.push(stationName(r.target)+' · '+m);
    if(used.has(r.target))error('修复物品重复，请更换绑定');
    used.add(r.target);
    if(!r.symptom.trim()||!r.hint.trim()||r.hint.length>90||r.symptom.length>24)error('请填写异常表现与提示，提示不超过 90 字');
    if(r.seconds<.5||r.seconds>15)error('时长须在 0.5–15 秒之间');
    if(r.method==='code'&&!/^\d{2,8}$/.test(r.code))error('密码须为 2–8 位数字');
    if(r.method==='part'&&(!r.part.trim()||r.part.length>18||r.source===r.target))error('指定名称和不同的零件来源');
    if(r.minimum<0||r.minimum>10||new Set(r.needs).size!==r.needs.length||r.needs.some(x=>!ids.includes(x)||x===r.id))error('无效前置条件');
    if(r.id===lastRepair&&!ids.every(x=>x===lastRepair||r.needs.includes(x)))error('自白必须最后解锁');
  }
  for(let n=0;n<rs.length;n++)for(const r of rs)
    if(solved.size>=r.minimum&&r.needs.every(x=>solved.has(x)))solved.add(r.id);
  if(solved.size!==rs.length)problems.push('前置条件循环或最低修复数过高，无法解锁全部线索。');
  return problems;
}
// The existing basement service owns completion and rewards. Step IDs are GLB
// anchors. Each step remains a standard CollectPart/InstallPart/etc. action.
function repairCatalog(rows){
  const order=Object.keys(defaults);
  const anomalies=[...rows].sort((a,b)=>order.indexOf(a.id)-order.indexOf(b.id)).map(i=>{
    const r=i.repair,part=r.method==='part',code=r.method==='code';
    const steps=part?[{id:r.source,action:'collect_part',key:r.part,hint:r.hint}]:[];
    steps.push({id:r.target,action:part?'install_part':code?'unlock_code':'place_object',
      key:part?r.part:code?r.code:r.target,value:code?0:r.seconds,
      hint:part?'装上'+r.part+'，修好'+stations[r.target].label+'。':r.hint,requires:part?[r.source]:[]});
    return {id:r.id,name:stations[r.target].label,category:'environmental',description:r.symptom,
      rewardItemId:i.id,trigger:{requires:r.needs,minimumResolved:r.minimum},steps};
  });
  return {schemaVersion:1,taskRequiredAnomalies:anomalies.map(a=>a.id),anomalies};
}
function exportRepairs(p,files,dir){
 const rows=audioRows(p);
 files[dir+'repairs.json']=Libs.strToU8(JSON.stringify(repairCatalog(rows),null,2));
 for(const i of rows)if(i.repair.wav)
   files[dir+'audio/'+i.id+'.wav']=Uint8Array.from(atob(i.repair.wav.split(',')[1]),c=>c.charCodeAt(0));
}
