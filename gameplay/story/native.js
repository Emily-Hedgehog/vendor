'use strict';
// Browser-only play continues to use the original room navigation.
const desktop = location.origin==='https://oldhouse.example' && window.chrome?.webview ? (()=>{
 const bridge=window.chrome.webview;
 const test=new URLSearchParams(location.search).has('test');
 const post=message=>bridge.postMessage(message);
 const safe=text=>String(text).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
 const assets='https://assets.example/';
 let audio=null, live=false;
 function stop(){if(audio){audio.pause();audio=null}}
 function play(id){
   stop();
   if(!Sound.enabled)return notify('剧情界面声音已关闭。');
   audio=new Audio(assets+'audio/'+id+'.wav');
   audio.play().catch(e=>{if(e.name!=='AbortError')notify('没有可播放的本地录音，请查看转写。')})
 }
 function item(k,sound,action,visual){
   const image=sound?visual:'<img class="evidence" alt="" src="'+assets+'clue_'+k+'.png">';
   return panel(itemName(k),hint(sound?'声音记忆　/　录音转写':'成长资料　/　原件')+
      '<div class="paper">'+image+'<p>'+C.items[k][1]+'</p></div>'+
      action(sound?btn('play:'+k,'重听声音','primary'):'',btn('close','返回')))
 }
 function configure({items,repairs}){
   const id=k=>{if(!/^[a-zA-Z0-9_-]{1,64}$/.test(k))throw Error('Invalid clue ID');return k};
   C.items=Object.fromEntries(items.items.map(i=>[id(i.id),[safe(i.name),safe(i.viewText)]]));
   const growth=items.items.filter(i=>i.category!=='memory_clue').map(i=>i.id);
   C.areas=[['旧宅',growth]];
   C.minimum=items.basementRule.minimumGrowthCollected;
   C.required=items.basementRule.requiredItemIds;
   C.tasks=Object.fromEntries(repairs.anomalies.map(a=>[id(a.id),{
      steps:a.steps,need:a.trigger.requires,reward:id(a.rewardItemId)
   }]));
   S=createStory(C);
 }
 function enter(){
   const resume=live;
   live=true;stop();Sound.stop();
   ui.innerHTML='<section class="hero"><div class="kicker">正在返回老宅…</div></section>';
   post(resume?'resume':'play:'+JSON.stringify(s))
 }
 function message({data}){
   const {op,state}=data;
   if(op==='recording'){
     if(!state)stop();
     else if(Sound.enabled && Object.hasOwn(C.items,state))play(state);
     return
   }
   if(op==='config'){
     configure(data);
     if(test){localStorage.removeItem(key+'auto');localStorage.removeItem(key+'manual')}
     render();post('loaded');
   }else if(op==='invalid'){
     live=false;resume(null);notify('线索包与存档不匹配。请检查资源或读取其他存档。')
   }else{
     s=S.restore(JSON.stringify({...S.initial(),...state}));
     if(op==='sync'){checkpoint();return}
     if(op==='pause'){checkpoint();sheet('pause')}
     else{
       live=false;
       if(op==='lost'){
         checkpoint();s.distance=0;s.ending='lost';render()
       }else if(op==='finish'){
         if(!change('escape'))throw Error('Incomplete repairs')
       }
     }
   }
   if(test)runCheck(op).catch(e=>post("error:"+e.message))
 }
 function init(){
    window.addEventListener('error',e=>post('error:'+e.message));
    bridge.addEventListener('message',message);
    post('ready')
 }
 // Only --story-ui-test uses the isolated test profile and this scripted route.
 async function runCheck(op){
   function click(a){
     const b=ui.querySelector('[data-act="'+a+'"]');
     if(!b||b.disabled)throw Error('Missing button '+a);
     b.click()
   }
   function checkEnding(id,next){
     if(s.ending!==id || getComputedStyle(ui.querySelector('.black')).backgroundColor!=='rgb(0, 0, 0)' || !$('world').hidden || $('words').textContent)
       throw Error('Expected black screen '+id);
     advance();
     if($('words').textContent!==S.ends[id][0][0])throw Error('Typewriter '+id);
     for(let i=0;advance && i<40;i++)advance();
     if($('words').textContent!==S.ends[id].at(-1))throw Error('Ending title '+id);
     click(next)
   }
   if(op==='config'){
      if(ui.querySelector('h1')?.textContent!=='旧宅'||!$('view').width)throw Error('Missing home page');
      click('help');click('close');click('new');click('start')
   }else if(op==='pause'){
      click('store');click('bag');click('view:photo_childhood');
      await ui.querySelector('img.evidence').decode();
      click('close');
      if(!s.memories.length || !Object.keys(s.steps).some(k=>!S.done(s,k)))throw Error('Missing partial repair');
      click('view:'+s.memories[0]);click('play:'+s.memories[0]);
      audio.muted=true;
      await new Promise((ok,fail)=>{
        audio.onloadedmetadata=ok;
        audio.onerror=()=>fail(Error('Audio asset'));
      });
      if(!(audio.duration>0))throw Error('Empty recording');
      click('close');click('close');click('close')
   }else if(op==='lost'){
      if(!S.unlock(s) || !load('manual') || !load('auto'))throw Error('Inventory mismatch');
      checkEnding('lost','retry')
   }else if(op==='finish'){
      if(s.memories.length!==11 || load('auto')?.chapter!==3)throw Error('Missing rewards');
      click('reward');click('stay');click('accept');checkEnding('stayed','retry');
      click('exit');click('exit');click('break');click('break');click('break');click('wall');
      checkEnding('trapped','home');
      if(!ui.querySelector('.menu'))throw Error('Menu');
      post('passed')
   }else throw Error('Unexpected event '+op)
 }
 return {get live(){return live},set live(v){live=v},init,post,item,play,enter,stop}
})():null;
