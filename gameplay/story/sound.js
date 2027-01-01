'use strict';
const Sound=(()=>{
 let recording,ctx,enabled=true,playing=[];
 function stop(){recording?.pause();recording=null;for(const n of playing){try{n.stop()}catch{}}playing=[];window.speechSynthesis?.cancel()}
 function init(){
   if(!enabled)return;
   try{ctx??=new AudioContext();if(ctx.state==='suspended')ctx.resume().catch(()=>{})}catch{}
 }
 function tone(f,last,delay,duration,vol,noise=false){
  if(!enabled||!ctx)return;
  const t=ctx.currentTime+delay, gain=ctx.createGain();
  gain.gain.setValueAtTime(.0001,t);gain.gain.exponentialRampToValueAtTime(vol,t+Math.min(duration/3,.09));gain.gain.exponentialRampToValueAtTime(.0001,t+duration);
  gain.connect(ctx.destination);
  let source;
  if(noise){
   source=ctx.createBufferSource();
   source.buffer=ctx.createBuffer(1,Math.ceil(ctx.sampleRate*duration),ctx.sampleRate);
   const data=source.buffer.getChannelData(0);
   for(let i=0;i<data.length;i++)data[i]=Math.random()*2-1;
   const filter=ctx.createBiquadFilter();filter.type='bandpass';filter.frequency.value=f;filter.Q.value=1.8;
   source.connect(filter);filter.connect(gain);
  }else{
   source=ctx.createOscillator();source.frequency.setValueAtTime(f,t);source.frequency.exponentialRampToValueAtTime(last,t+duration);
   source.connect(gain);
  }
  playing.push(source);source.start(t);source.stop(t+duration+.02);
  source.onended=()=>{playing=playing.filter(n=>n!==source);source.disconnect();gain.disconnect()}
 }
 function play(id){
  if(!enabled)return;
  stop();init();
  if(id==='camera'){tone(1500,0,0,.09,.27,true);tone(520,0,.09,.12,.35,true)}
  else if(id==='wood'||id==='locked_outside'){tone(210,45,0,.6,.23);tone(820,0,.04,.38,.44,true);tone(2210,0,.28,.21,.18,true)}
  else if(id==='unanswered_phone'||id==='emergency_dial'){for(let j=0;j<3;j++){tone(438,438,j*.63,.39,.09);tone(482,482,j*.63,.39,.055)}}
  else if(id==='wail'||id==='scream_cut'){for(let j=0;j<5;j++)tone(323+j*6,132+j*4,.18*j,id==='wail'?3.9:.44,.028)}
  else if(id==='glass_break'){for(let i=0;i<22;i++)tone(1500+Math.random()*1400,0,.03*i,.3,.15,true)}
  else if(id==='stopped_clock'){for(let j=0;j<4;j++)tone(1180,0,j*.7,.08,.16,true)}
  else if(id==='dragging'){for(let i=0;i<3;i++)tone(470,0,i*.79,.64,.28,true)}
  else {tone(510,0,0,3,.2,true);tone(1400,0,.1,2,.055,true);tone(140,65,.4,2.4,.06)}
 }
 async function playRecording(url){
  stop();
  if(!enabled)return;
  const track=recording=new Audio(url);
  try{await track.play()}
  catch{if(recording===track)notify('录音无法播放，请查看转写。')}
 }
 function say(text){
  if(!enabled||!window.speechSynthesis)return false;
  const voice=speechSynthesis.getVoices().find(v=>v.localService&&/^zh[-_]CN/i.test(v.lang));
  if(!voice)return false;
  const u=new SpeechSynthesisUtterance(text);u.voice=voice;u.lang='zh-CN';u.rate=.87;u.pitch=.78;
  speechSynthesis.speak(u);return true;
 }
 window.speechSynthesis?.getVoices();
 return {init,stop,play,playRecording,say,get enabled(){return enabled},toggle(){enabled=!enabled;if(!enabled)stop();else init()}};
})();
