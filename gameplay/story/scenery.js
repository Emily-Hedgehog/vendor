'use strict';
// Original procedural scenery. Draw once per change of location.
function paint(canvas,scene,boards=0){
 const g=canvas.getContext('2d'),W=1600,H=950;canvas.width=W;canvas.height=H;
 let seed=9103;const r=()=>((seed=seed*16807%2147483647)/2147483647);
 const grad=(x,y,a,b,c)=>{let q=g.createLinearGradient(x,y,a,b);c.forEach((v,i)=>q.addColorStop(i/(c.length-1),v));return q};
 function box(x,y,w,h,c){g.fillStyle=c;g.fillRect(x,y,w,h)}
 function line(x,y,a,b,c,l=1){g.strokeStyle=c;g.lineWidth=l;g.beginPath();g.moveTo(x,y);g.lineTo(a,b);g.stroke()}
 function poly(a,c){g.beginPath();for(let i=0;i<a.length;i+=2)g.lineTo(a[i],a[i+1]);g.closePath();g.fillStyle=c;g.fill()}
 function glow(x,y,d,c){let f=g.createRadialGradient(x,y,0,x,y,d);f.addColorStop(0,c);f.addColorStop(1,'transparent');box(x-d,y-d,d*2,d*2,f)}
 function circle(x,y,a,c){g.beginPath();g.arc(x,y,a,0,Math.PI*2);g.fillStyle=c;g.fill()}
 function tree(x,y,h,a,w,n,col){
   let X=x+Math.sin(a)*h,Y=y-Math.cos(a)*h;
   line(x,y,X,Y,col,w);
   if(n>0){
    tree(X,Y,h*(.66+r()*.17),a+r()*.64-.32,w*.69,n-1,col);
    tree(X,Y,h*(.54+r()*.27),a+.2+r()*.78,w*.52,n-1,col);
    if(r()>.15)tree(x+(X-x)*.78,y+(Y-y)*.78,h*(.56+r()*.25),a-.29-r()*.77,w*.5,n-1,col);
   }
 }
 function pane(x,y,w,h,lit){
  box(x-6,y-7,w+12,h+14,'#0a1011');box(x-3,y-3,w+6,h+6,'#293231');
  box(x,y,w,h,grad(x,y,x+w,y+h,lit?['#714934','#edb472','#966744']:['#172326','#081113','#293434']));
  if(lit){glow(x+w/2,y+h*.68,w*.93,'#ffc276aa');poly([x,y,x+w*.27,y,x+w*.1,y+h,x,y+h],'#452e22bb')}
  for(let i=0;i<3;i++)box(x+i*w*.5-2,y,4,h,'#0e1414');
  line(x,y+h*.38,x+w,y+h*.38,'#101616',5);
  box(x-9,y+h+3,w+18,7,'#080d0e');
  if(lit)glow(x+w/2,y+h/2,w*2.4,'#e98c3d40')
 }
 if(scene==='outside'){
  box(0,0,W,H,grad(0,0,0,H,['#102328','#577173','#95a29a','#15282c','#071013']));
  glow(1030,248,595,'#c3d2bfab');glow(1020,200,210,'#c8d4c689');
  circle(1020,200,65,'#d4d6be');
  for(let i=0;i<148;i++){
    g.save();g.translate(r()*W,r()*550);g.scale(1,.05+r()*.19);glow(0,0,180+r()*350,r()<.52?'#0b252e61':'#c3c4aa47');g.restore()
  }
  for(let i=0;i<55;i++)tree(r()*W,720,85+94*r(),r()*.5-.25,5,4,'#263e4077');
  for(let i=0;i<16;i++)tree(r()*W,745,155+50*r(),r()*.5-.25,11,5,'#17292bcc');
  box(0,700,W,250,grad(0,700,0,950,['#15201f','#293738','#0a1012']));
  const wall=grad(780,365,1260,710,['#455052','#1c292b','#0e171a']);
  box(671,437,726,289,wall);poly([668,447,847,325,1250,325,1406,450],'#0b1417');
  box(1187,276,46,114,'#182327');box(1181,268,57,12,'#0b1517');
  for(let i=0;i<16;i++)line(835-11*i,327+7*i,1251+9*i,327+7*i,'#69757333',2);
  box(631,439,800,19,'#090e10');box(646,434,775,5,'#263639');
  poly([777,705,777,392,956,259,1140,392,1140,705],grad(760,310,1080,725,['#566162','#283536','#0f1b1e']));
  for(let i=0;i<460;i++){let x=682+r()*703,y=459+r()*243;box(x,y,1+r()*9,r()*52,'#06141924')}
  for(let i=0;i<34;i++){let y=310+i*12.2,d=Math.min(178,(y-263)*1.35);line(955-d,y,955+d,y,'#0a0e1155',2)}
  poly([724,415,955,232,1185,414,1146,409,955,268,769,414],'#070d10');
  line(724,412,955,231,'#627777',3);line(955,231,1185,411,'#3a4949',3);
  pane(919,324,72,67,false);
  for(let x of [699,830,999,1190,1307]){pane(x,473,68,87,x===999);if(x!==999)pane(x,605,68,78,false)}
  box(654,567,757,15,'#081113');box(917,575,116,143,'#090d0e');
  box(939,589,80,128,grad(950,599,975,722,['#393934','#171e1e']));
  box(941,590,3,128,'#ffc579');box(941,714,80,4,'#daa56c');
  poly([807,591,870,549,1088,549,1151,591],'#0a1113');box(808,590,346,11,'#070c0e');
  for(let x of [831,889,1060,1122])box(x,599,13,123,'#0c1315');
  for(let j=0;j<5;j++){box(844-j*9,719+j*8,280+j*18,8,'#0c1416');box(844-j*9,719+j*8,280+j*18,2,'#52605c')}
  poly([897,760,1058,760,1293,950,619,950],grad(0,750,0,950,['#253438','#52605b','#142326']));
  for(let i=0;i<350;i++){let y=764+r()*190;box(965+(r()-.5)*(y-670)*1.8,y,r()*85+3,r()*3,r()<.3?'#9baba52f':'#07151a6b')}
  for(let i=0;i<130;i++){g.save();g.translate(250+r()*1400,636+r()*180);g.scale(1,.09+r()*.16);glow(0,0,130+r()*220,'#90b1ad27');g.restore()}
  for(let i=0;i<3600;i++){let x=r()*W,y=720+r()*230;if(Math.abs(x-960)<(y-650)*1.17)continue;line(x,y,x+r()*42-21,y-10-r()*68,'#09151782',1+r()*5)}
  for(let [x,y,ang] of [[1542,870,-.19],[1323,767,.27],[492,788,.04],[160,900,-.18]])tree(x,y,250,ang,38,7,'#071316');
  for(let i=0;i<75;i++) {let x=r()*W;if(Math.abs(x-980)>220) tree(x,970,r()*80,r()-.5,5,3,'#050e10')}
  box(0,0,W,H,grad(0,0,1000,0,['#030809f5','#071012cf','#05090a00']));
 } else {
  const abyss=scene==='cellar',steps=scene==='stairs',wall=scene==='wall';
  box(0,0,W,H,grad(0,0,0,900,['#060d0f',abyss?'#503f34':'#30464a','#0b1215']));
  const v=715;
  for(let side of [-1,1]){
   const x=v+side*183,z=v+side*930;
   poly([x,244,z,-130,z,1100,x,645],grad(x,0,z,0,[abyss?'#554637':'#465453','#1d2729','#071013']));
   for(let i=0;i<51;i++){
    let d=183+Math.pow(i/50,1.5)*720;
    line(v+side*d,337-.5*d,v+side*d,532+.62*d,'#05121460',1+i*.05)
   }
   for(let j=0;j<3;j++)line(x,569+33*j,z,911+57*j,'#101a1c',10+j*3);
   if(abyss)for(let i=0;i<4;i++){line(x,282+i*13,z,-15+i*41,'#0c1314',11+i*2);line(x,280+i*13,z,-18+i*41,'#8c817054',3)}
  }
  for(let i=0;i<50;i++){let x=i*90-1450;line(v+(x-v)*.25,645,x,950,'#060b0e',3)}
  for(let i=0;i<21;i++){let y=644+Math.pow(i/21,2)*330;line(0,y,W,y,'#070e1199',3)}
  box(531,244,369,401,grad(530,330,865,660,['#192a2b','#4e564b','#172124']));
  if(steps){
   box(560,240,310,400,'#0a1114');
   for(let i=0;i<13;i++){box(592-i*9,378+i*24,254+i*18,23,'#171d1f');box(592-i*9,378+i*24,254+i*18,4,'#515951')}
   glow(708,289,245,'#e9bc70d0');
   for(let i=boards;i<3;i++){
    g.save();g.translate(709,390+i*93);g.rotate(i===1?.21:-.1);
    box(-265,-29,530,61,'#1d1715');box(-266,-30,530,54,'#88664b');
    for(let l=0;l<28;l++)box(-258+r()*240,-29+r()*51,r()*275,1.9,'#27151166');
    for(let a of [-211,211])circle(a,0,6,'#262427');g.restore()
   }
  }else{
   box(615,312,198,339,'#0d1516');box(625,325,179,318,'#252724');
   for(let j=0;j<4;j++){let x=634+j%2*82,y=340+Math.floor(j/2)*147;box(x,y,76,130,'#12191b');box(x+4,y+4,66,120,'#242e2c')}
   box(621,325,4,315,'#ffe4a4');box(625,637,179,5,'#dab983');circle(778,509,6,'#b49873');
   if(!wall)for(let j=0;j<4;j++){let x=140+j*94,y=290+j*23;box(x,y,75,123-j*9,'#101516');box(x+8,y+7,58,106-j*9,'#685c47');box(x+12,y+11,50,96-j*9,'#243031')}
  }
  line(v,0,v,194,'#030a0d',4);poly([660,230,701,188,731,188,776,230],'#05090b');
  circle(v,232,13,'#ffe0aa');glow(v,245,280,abyss?'#ff88467e':'#ffdb917d');
  if(wall){box(0,0,W,H,'#32090dcc');for(let x of [368,731,1080]){glow(x,320,300,'#a66a574d');circle(x,340,43,'#0c0b0d');poly([x-38,380,x-153,285,x-163,303,x-52,440,x-36,610,x-20,784,x-6,784,x+1,615,x+17,782,x+33,775,x+37,597,x+58,419,x+165,305,x+148,290,x+36,383],'#0b0b0e');for(let a of [-153,153])circle(x+a,295,8,'#a48a69')}}
 }
 const img=g.getImageData(0,0,W,H), px=img.data;
 for(let i=0;i<px.length;i+=4){const n=(r()+r()-1)*18;for(let j=0;j<3;j++)px[i+j]+=n}
 g.putImageData(img,0,0)
}
