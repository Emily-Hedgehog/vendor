'use strict';
// The prototype consumes plain events only. No engine, network or model dependency.
function createStory(catalog) {
  const {areas,tasks,required,minimum} = catalog;
  const growth=areas.flatMap(a=>a[1]), jobs=Object.keys(tasks);
  const titles=['报名','回忆','封存','重生','天堂？地狱？'];
  const ends={
    lost:['脚边那摊血，照出了我的脸。','刚才追着我的，也是我。','我早就死了。','这场测试，是让无处可归的死者找回自己的灵魂。','我回到老宅，原来是为了回魂。','可我还没听完那些声音，它就松开了我的手。','门开了。我的灵魂走了出去。','这一次，它自由了。','结局一　魂离'],
    stayed:['我决定留下。','屏幕上，游戏测试完成这几个字还亮着。','奖励一栏，始终是空的。','我听见有人在楼上哭。','那声音从我胸口传来。','我找回了自己的灵魂。','可门外的清晨，再也没有来过。','结局三　虚假重生'],
    trapped:['原来，楼梯上面没有天堂。','我终于听清了磁带里自己的声音。','那晚锁上门、害死家人的人，是我。','我找回了灵魂，却把它也锁在了这里。','我和它，谁也走不出这栋老宅。','墙上还空着一个位置。','下一个就是你。','结局二　永恒囚禁']
  };
  const initial=()=>({version:1,chapter:0,area:0,growth:[],steps:{},memories:[],distance:4,lightMs:0,reward:0,returns:0,boards:0,ending:null});
  const count=(s,k)=>s.steps[k]||0;
  const done=(s,k)=>count(s,k)===tasks[k].steps.length;
  const ready=(s,k)=>tasks[k].need.every(x=>done(s,x))&&
    jobs.filter(x=>x!==k&&done(s,x)).length>=(tasks[k].minimum||0);
  const zones=c=>c===1?areas:catalog.rooms;
  const here=(s,k)=>catalog.rooms[s.area][0]===tasks[k].steps[count(s,k)]?.room;
  const unlock=s=>s.growth.length>=minimum&&required.every(k=>s.growth.includes(k));
  const complete=s=>jobs.every(k=>done(s,k));
  function next(s,event,id,value){
    if(s.ending)return s;
    const t={...s}, c=s.chapter;
    if(event==='start'&&c===0)t.chapter=1;
    else if(event==='move'&&[1,2].includes(c)&&Number.isInteger(id)&&id>=0&&id<zones(c).length&&id!==s.area){t.area=id;t.distance=4;}
    else if(event==='avoid'&&[1,2].includes(c))t.distance=4;
    else if(event==='take'&&c===1&&areas[s.area][1].includes(id)&&!s.growth.includes(id))t.growth=[...s.growth,id];
    else if(event==='down'&&c===1&&unlock(s)&&s.distance>0)Object.assign(t,{chapter:2,area:0,distance:4,lightMs:0});
    else if(event==='shot'&&[1,2].includes(c)&&s.distance>0){
      t.distance--;t.lightMs=30000;
      if(!t.distance&&c===2)t.ending='lost';
    }
    else if(event==='solve'&&c===2&&catalog.rooms[s.area][1].includes(id)&&ready(s,id)&&!done(s,id)&&here(s,id)){
      const a=tasks[id], n=count(s,id)+1;
      if(a.code&&n===a.steps.length&&value!==a.code)return s;
      t.steps={...s.steps,[id]:n};
      if(n===a.steps.length)t.memories=[...s.memories,a.reward];
    }
    else if(event==='escape'&&c===2&&complete(s)&&s.distance>0)Object.assign(t,{chapter:3,area:0,lightMs:0,distance:4});
    else if(event==='reward'&&c===3&&!s.reward)t.reward=1;
    else if(event==='stay'&&c===3&&s.reward)t.ending='stayed';
    else if(event==='exit'&&c===3&&s.reward){
      t.returns++;
      if(t.returns===2)t.chapter=4;
    }
    else if(event==='break'&&c===4&&s.boards<3)t.boards++;
    else if(event==='wall'&&c===4&&s.boards===3)t.ending='trapped';
    else return s;
    return t;
  }
  // Rebuild ownership from completed steps; never trust a saved unlock flag.
  function restore(raw){
    const s=JSON.parse(raw), bad=()=>{throw Error('存档不完整或版本不兼容')};
    const range=(n,max)=>Number.isInteger(n)&&n>=0&&n<=max;
    const unique=(list,allowed)=>Array.isArray(list)&&new Set(list).size===list.length&&list.every(k=>allowed.includes(k));
    if(!s||s.version!==1||Object.keys(s).sort().join()!==Object.keys(initial()).sort().join()||
       !range(s.chapter,4)||!range(s.area,zones(s.chapter).length-1)||!range(s.reward,1)||!range(s.returns,2)||!range(s.boards,3)||
       !range(s.distance,4)||!range(s.lightMs,30000)||!unique(s.growth,growth)||!s.steps||
       typeof s.steps!=='object'||Array.isArray(s.steps)||![null,'lost','stayed','trapped'].includes(s.ending))bad();
    for(const [k,v] of Object.entries(s.steps))
      if(!jobs.includes(k)||!range(v,tasks[k].steps.length)||!v||!ready(s,k))bad();
    const earned=jobs.filter(k=>done(s,k)).map(k=>tasks[k].reward);
    const c=s.chapter;
    if(!unique(s.memories,earned)||s.memories.length!==earned.length||
       (c===0&&s.growth.length)||(c>=2&&!unlock(s))||(c<2&&Object.keys(s.steps).length)||
       (c>=3&&!complete(s))||(c<3&&(s.reward||s.returns))||
       (s.returns&&!s.reward)||((s.returns===2)!==(c===4))||(c<4&&s.boards)||
       ((c===0||c>=3)&&(s.distance!==4||s.area||s.lightMs))||
       ((s.ending==='lost')!==(c===2&&s.distance===0))||
       (s.ending==='stayed'&&(c!==3||s.reward!==1))||
       (s.ending==='trapped'&&(c!==4||s.boards!==3)))bad();
    return s;
  }
  return {initial,titles,ends,next,restore,count,done,ready,unlock,complete,required,jobs,here,growth};
}
const Story=createStory(catalog);
