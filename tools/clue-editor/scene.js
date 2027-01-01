'use strict';
// Offline preview only. Never connects to an engine instance.
function viewport(host,commit,choose){
  const {THREE:T,GLTFLoader,OrbitControls,TransformControls}=Libs;
  const renderer=new T.WebGLRenderer({antialias:true,alpha:true});
  renderer.setPixelRatio(Math.min(1.6,devicePixelRatio));
  host.append(renderer.domElement);
  const world=new T.Scene(),camera=new T.PerspectiveCamera(45,1,.008,240);
  const orbit=new OrbitControls(camera,renderer.domElement);
  const gizmo=new TransformControls(camera,renderer.domElement);
  gizmo.setSize(.74);world.add(gizmo.getHelper());
  world.add(new T.HemisphereLight(0xfff7e2,0xb4d4ec,2.1));
  const sun=new T.DirectionalLight(0xffefdc,2);sun.position.set(4,7,2);world.add(sun);
  const grid=new T.GridHelper(80,160,0x617679,0x394448);world.add(grid);
  const frame=new T.Group();world.add(frame);
  const block=new T.Mesh(new T.BoxGeometry(.96,.7,.045),new T.MeshStandardMaterial({color:0x8b6b48}));
  const panel=new T.Mesh(new T.PlaneGeometry(.88,.62),new T.MeshBasicMaterial({color:0xd6cbb2,side:T.DoubleSide}));
  panel.position.z=.026;
  frame.add(block,panel);
  let model=null,selected=frame,active=null,texture='',items=[],bounds=null,queued=false;
  function paint(){
    if(queued||host.hidden)return;
    queued=true;
    requestAnimationFrame(()=>{queued=false;if(!host.hidden)renderer.render(world,camera)});
  }
  function size(){
    if(!host.clientWidth)return;
    camera.aspect=host.clientWidth/host.clientHeight;camera.updateProjectionMatrix();
    renderer.setSize(host.clientWidth,host.clientHeight,false);paint();
  }
  new ResizeObserver(size).observe(host);
  orbit.addEventListener('change',paint);
  gizmo.addEventListener('change',paint);
  gizmo.addEventListener('dragging-changed',e=>{orbit.enabled=!e.value});
  gizmo.addEventListener('mouseUp',()=>{
    if(!active||!selected)return;
    const r=new T.Euler().setFromQuaternion(selected.quaternion,'ZYX');
    const v=[...selected.position.toArray(),...[r.x,r.y,r.z].map(v=>T.MathUtils.radToDeg(v)),...selected.scale.toArray()];
    if(v.some((x,j)=>!Number.isFinite(x)||j>=6&&(x<=0||x>100)||Math.abs(x)>10000))return sync(active,items,false);
    commit(v.map(x=>+x.toFixed(6)));
  });
  function center(){
    const box=new T.Box3().setFromObject(selected);
    if(box.isEmpty())return;
    box.getCenter(orbit.target);
    const r=Math.max(.22,box.getSize(new T.Vector3()).length());
    const dir=new T.Vector3(.24,.16,1);
    if(!model)dir.applyQuaternion(selected.quaternion);
    else {
      const eye=new T.Vector3(-.762,1.6,-7);
      dir.copy(eye.sub(orbit.target)).normalize();dir.y=.6;
      if(active.node.includes('_Photo_'))dir.set(-.13,.1,-1).applyQuaternion(selected.quaternion);
    }
    let distance=r*1.6;
    if(active?.inspect && model){
      // Stand inside the same room, not on the far side of the wall.
      const a=stations[active.node], room={
        '大厅':[7,-3.1], '储藏室':[4.4,-11.4], '工坊':[11,-11.4], '配电间':[16.2,-11.4]
      }[a.room];
      dir.set(room[0]-orbit.target.x,0,room[1]-orbit.target.z);
      distance=Math.min(distance,Math.max(dir.length(),1.25));
      dir.normalize();dir.y=orbit.target.y<-2?.52:.09;
      if(active.node.endsWith('_258'))dir.set(-1,.06,.03);
      if(active.node.endsWith('_259'))dir.set(1,.08,.08);
      if(active.node.endsWith('_257')){dir.set(1,.02,-.07);distance=3.35}
      if(active.node.endsWith('_276')){dir.set(-.76,.63,.5);distance=1.55}
      if(active.node.endsWith('_281'))dir.set(1,.02,.05);
    }
    camera.position.copy(orbit.target).addScaledVector(dir.normalize(),distance);
    orbit.update();paint();
  }
  // Preview the picture insert on the five rectangular frames only. Each
  // insert gets its own material to keep shared GLB materials unchanged.
  const inserts=new Map();
  function decorate(item,source){
    const obj=model?.getObjectByName(item.node);
    if(!obj||!item.node.includes('_Photo_'))return;
    obj.traverse(child=>{
      if(!child.isMesh||child.geometry.attributes.position.count!==4)return;
      if(!inserts.has(child))inserts.set(child,{base:child.material,src:''});
      const data=inserts.get(child);
      if(data.src===source)return;
      if(child.material!==data.base){child.material.map.dispose();child.material.dispose()}
      data.src=source;
      child.material=data.base;
      if(!source){if(data.original)child.geometry=data.original;return}
      const tex=new T.TextureLoader().load(globalThis.clueMedia?.[source]||source,t=>{
        const box=child.geometry.boundingBox;
        const ratio=(box.max.x-box.min.x)/(box.max.y-box.min.y);
        const aspect=t.image.width/t.image.height;
        t.repeat.set(Math.min(1,ratio/aspect),Math.min(1,aspect/ratio));
        t.offset.set((1-t.repeat.x)/2,(1-t.repeat.y)/2);
        paint();
      });
      tex.colorSpace=T.SRGBColorSpace;
      const g=child.geometry;
      if(!data.geometry){
        data.original=g;data.geometry=g.clone();
        const pos=g.attributes.position, uv=[];
        g.computeBoundingBox();
        const {min,max}=g.boundingBox;
        for(let j=0;j<4;j++){
          uv.push((max.x-pos.getX(j))/(max.x-min.x),(pos.getY(j)-min.y)/(max.y-min.y));
        }
        data.geometry.setAttribute('uv',new T.Float32BufferAttribute(uv,2));
      }
      child.geometry=data.geometry;
      child.material=new T.MeshBasicMaterial({map:tex,side:T.DoubleSide});
    });
  }
  function sync(item,all,reset=true,variant='normal'){
    items=all;active=item;
    if(model)for(const [name,slot] of Object.entries(slots)){
      const n=model.getObjectByName(name);if(!n)continue;
      const bound=items.find(i=>i.node===name);
      decorate({node:name},bound?(bound[variant]||bound.normal):'');
      matrix(bound?.trs||slot.trs).decompose(n.position,n.quaternion,n.scale);
      n.updateMatrix();
    }
    selected=(model&&item.node&&model.getObjectByName(item.node))||frame;
    frame.visible=selected===frame&&!item.inspect;grid.visible=!model;
    if(frame.visible){
      matrix(item.trs).decompose(frame.position,frame.quaternion,frame.scale);
      if(texture!==(item[variant]||item.normal)){
        texture=item[variant]||item.normal;
        panel.material.map?.dispose();
        panel.material.map=texture?new T.TextureLoader().load(globalThis.clueMedia?.[texture]||texture,paint):null;
        if(panel.material.map)panel.material.map.colorSpace=T.SRGBColorSpace;
        panel.material.needsUpdate=true;
      }
      grid.position.y=item.trs[1]-.54;
    }
    world.updateMatrixWorld(true);
    bounds?.dispose();if(bounds)world.remove(bounds);
    bounds=new T.BoxHelper(selected,0x8cdeb6);world.add(bounds);
    if(item.inspect)gizmo.detach();
    else gizmo.attach(selected);
    bounds.visible=!item.inspect||!!model;size();if(reset)center();paint();
  }
  gizmo.addEventListener('objectChange',()=>{bounds?.update();paint()});
  renderer.domElement.addEventListener('dblclick',e=>{
    if(!model)return;
    const b=renderer.domElement.getBoundingClientRect();
    const ray=new T.Raycaster();
    ray.setFromCamera({x:(e.clientX-b.left)*2/b.width-1,y:1-(e.clientY-b.top)*2/b.height},camera);
    const key=i=>active.inspect?i.repair?.target:i.node;
    const hit=ray.intersectObjects(items.filter(i=>key(i)).map(i=>model.getObjectByName(key(i))).filter(Boolean),true)[0];
    for(let n=hit?.object;n;n=n.parent){
      const i=items.find(i=>key(i)===n.name);
      if(i){choose(i.id);break}
    }
  });
  async function load(file){
    if(file.size>110000000)throw Error('文件过大，请使用仓库原始 GLB。');
    const manager=new T.LoadingManager();
    manager.setURLModifier(url=>{if(!/^(blob:|data:)/.test(url))throw Error('仅支持资源内嵌的 GLB');return url});
    const asset=await new GLTFLoader(manager).parseAsync(await file.arrayBuffer(),'');
    if(!Object.keys(slots).every(k=>asset.scene.getObjectByName(k)))throw Error('模型与仓库的线索节点不匹配。');
    if(model){
      inserts.clear();world.remove(model);model.traverse(n=>{n.geometry?.dispose();n.material?.map?.dispose();n.material?.dispose()});
    }
    model=asset.scene;world.add(model);sync(active,items);
  }
  function inspect(node,all,reset){
    sync({node,inspect:true,normal:'',trs:blank},all,reset);
  }
  return {inspect,sync,center,load,mode:mode=>gizmo.setMode(mode),hasModel:()=>!!model};
}
