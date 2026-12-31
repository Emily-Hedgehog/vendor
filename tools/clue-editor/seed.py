"""Rebuild the editor's read-only starting data from a clean vendor checkout."""
import json, math, re, struct
from pathlib import Path
root = Path(__file__).resolve().parents[2]
def read(path):
    return (root/path).read_text(encoding='utf-8-sig')
config = json.loads(read('exploration/config/collectibles.json'))
scene = json.loads(read('opengltest/scene.json'))
anomalies = json.loads(read('basement/config/anomalies.json'))["anomalies"]
props = re.findall(r'\{"([^"]+)", "([^"]+)", "([^"]+)", \{',read('opengltest/src/mission_scene.h'))
with (root/'opengltest/free_abandoned_apartment.glb').open('rb') as file:
    file.seek(12)
    size,kind=struct.unpack('<II',file.read(8))
    nodes={n['name']:n for n in json.loads(file.read(size))['nodes'] if 'name' in n}
slots={}
for name,desc in scene['interacts'].items():
    if desc["tag"]!="show": continue
    mat=nodes[name].get('matrix',[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1])
    if name=='PROP_Corridor_Photo_3_147':
        mat=[-1,0,0,0,0,1,0,0,0,0,-1,0,6.55,2.227,-7.8,1]
    scale=[math.sqrt(sum(x*x for x in mat[i:i+3])) for i in [0,4,8]]
    a,b,c=[mat[i]/scale[0] for i in (0,1,2)]
    d,e,f=[mat[i]/scale[1] for i in (4,5,6)]
    g,h,j=[mat[i]/scale[2] for i in (8,9,10)]
    # T * Rz * Ry * Rx * S
    y=math.asin(max(-1,min(1,-c)))
    x,z=(math.atan2(f,j),math.atan2(b,a)) if abs(c)<0.99999999 else (0,math.atan2(-d,e))
    rotation=list(map(math.degrees,(x,y,z)))
    row=next(((i,r) for n,i,r in props if name==n),('','地下室'))
    slots[name]=dict(item=row[0],room=row[1],trs=[round(t,6) for t in mat[12:15]+rotation+scale])
assert len(props)==12 and all(n in slots for n,_,_ in props)
data=dict(catalog=config,slots=slots,rewards={a['rewardItemId']:a['name'] for a in anomalies})
Path(__file__).with_name('seed.js').write_text('const SEED = '+json.dumps(data,ensure_ascii=False,indent=2)+';\n',encoding='utf8')
print(len(slots), 'slots,',len(config['items']),'clues')
