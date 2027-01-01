"""Generate story, editor and fallback repair data from the installed game package."""
import argparse, base64, json, math, re, struct
from pathlib import Path
root = Path(__file__).resolve().parents[2]
def read(path):
    return (root/path).read_text(encoding='utf-8-sig')
here = Path(__file__).resolve().parent
clues = root/'opengltest/resources/clues'
config = json.loads(read(clues/'catalog.json'))
repairs = json.loads(read(clues/'repairs.json'))

scene = json.loads(read('opengltest/scene.json'))
anomalies = repairs["anomalies"]
props = re.findall(r'\{"([^"]+)", "([^"]+)", "([^"]+)", \{',read('opengltest/src/mission_scene.h'))
with (root/'opengltest/free_abandoned_apartment.glb').open('rb') as file:
    file.seek(12)
    size,kind=struct.unpack('<II',file.read(8))
    nodes={n['name']:n for n in json.loads(file.read(size))['nodes'] if 'name' in n}
def to_trs(mat):
    scale=[math.sqrt(sum(x*x for x in mat[i:i+3])) for i in [0,4,8]]
    a,b,c=[mat[i]/scale[0] for i in (0,1,2)]
    d,e,f=[mat[i]/scale[1] for i in (4,5,6)]
    g,h,j=[mat[i]/scale[2] for i in (8,9,10)]
    # T * Rz * Ry * Rx * S
    y=math.asin(max(-1,min(1,-c)))
    x,z=(math.atan2(f,j),math.atan2(b,a)) if abs(c)<0.99999999 else (0,math.atan2(-d,e))
    rotation=list(map(math.degrees,(x,y,z)))
    return [round(t,6) for t in mat[12:15]+rotation+scale]

slots={}
for name,desc in scene['interacts'].items():
    if desc["tag"]!="show": continue
    mat=nodes[name].get('matrix',[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1])
    if name=='PROP_Corridor_Photo_3_147':
        mat=[-1,0,0,0,0,1,0,0,0,0,-1,0,6.55,2.227,-7.8,1]
    row=next(((i,r) for n,i,r in props if name==n),('','地下室'))
    slots[name]=dict(item=row[0],room=row[1],trs=to_trs(mat))
assert len(props)==12 and all(n in slots for n,_,_ in props)

# Use the same named anchors as the repair controller, never infer jobs by order.
targets = {}
zones = {}
for node,label,room,zone,xyz in re.findall(
        r'\{"([^"]+)", "([^"]+)", "([^"]+)", (\d+), \{([^}]+)\}',
        read('gameplay/repairs/targets.inc')):
    targets[node] = dict(label=label,room=room,xyz=[float(x.strip().rstrip('f')) for x in xyz.split(',')])
    zones[int(zone)] = room

media = {}
def asset(path,enabled):
    if not enabled:
        return ''
    if not (clues/path).is_file():
        raise ValueError('Missing game asset: '+path)
    url = '../../opengltest/resources/clues/'+path
    media[url] = path
    return url

bindings = {}
header,*lines = read(clues/'bindings.txt').splitlines()
if header != 'CLUES1 '+str(len(lines)):
    raise ValueError('Invalid bindings header')
for line in lines:
    key,node,pickup,zoom,normal,alt,trigger,moved,*matrix = line.split()
    if not re.fullmatch('[a-zA-Z][a-zA-Z0-9_-]{0,63}',key) or len(matrix)!=16 or key in bindings:
        raise ValueError('Invalid binding: '+key)
    node = '' if node=='-' else node
    if node and node not in slots:
        raise ValueError('Unknown scene node: '+node)
    bindings[key] = dict(node=node,pickup=bool(int(pickup)),zoom=bool(int(zoom)),
        normal=asset('clue_'+key+'.png',int(normal)),alt=asset('clue_'+key+'_alt.png',int(alt)),
        trigger=int(trigger),moved=int(moved),matrix=' '.join(matrix),trs=to_trs(list(map(float,matrix))))

items = {i['id']:i for i in config['items']}
if set(items)!={k for k,b in bindings.items() if b['pickup']} or len(items)!=len(config['items']):
    raise ValueError('Catalog and pickup bindings differ.')
# Display-only nodes have no text in the game catalog. Retain their original positions
# and images without adding them to the story inventory or the basement rule.
editor_items = [items.get(k) or dict(id=k,name=k,category='paper',chapter='memories',
                pickupPrompt='',viewText=k) for k in bindings]
rules = config['basementRule']
areas,images = {},{}
for key,item in items.items():
    b = bindings[key]
    if item['chapter']=='memories':
        areas.setdefault(slots[b['node']]['room'],[]).append(key)
    if b['zoom'] and b['normal']:
        images[key] = dict(normal=b['normal'],alt=b['alt'],trigger=b['trigger'])

rooms = {zones[n]:[] for n in sorted(zones)}
defaults,tasks = {},{}
for a in anomalies:
    key,reward,steps = a['id'],a['rewardItemId'],a['steps']
    first,last = steps[0],steps[-1]
    target = last['id']
    method = dict(install_part='part',place_object='hold',unlock_code='code')[last['action']]
    if (len(steps)!=(2 if method=='part' else 1) or
            (method=='part' and first['action']!='collect_part') or
            targets[target]['label']!=a['name'] or reward not in items or reward in defaults):
        raise ValueError('Unsupported repair: '+key)
    source = first['id'] if method=='part' else next(n for n in targets if n!=target)
    code = last['key'] if method=='code' else ''
    filename = reward+'.wav'
    wav = asset('audio/'+filename,(clues/'audio'/filename).is_file())
    needs,minimum = a['trigger']['requires'],a['trigger']['minimumResolved']
    defaults[reward] = dict(id=key,target=target,method=method,symptom=a['description'],
        hint=first['hint'],seconds=last['value'] or 2,part=first['key'] if method=='part' else '螺丝',
        source=source,code=code,needs=needs,minimum=minimum,wav=wav,filename=filename if wav else '')
    actions = []
    for step in steps:
        place = targets[step['id']]
        if key not in rooms[place['room']]:
            rooms[place['room']].append(key)
        actions.append(dict(step,room=place['room'],label=place['label']))
    tasks[key] = dict(name=a['name'],desc=a['description'],reward=reward,need=needs,
                      minimum=minimum,steps=actions,code=code or None,wav=wav)

if set(tasks)!=set(repairs['taskRequiredAnomalies']) or set(defaults)!={k for k,i in items.items() if i['chapter']=='sealed'}:
    raise ValueError('Inconsistent required repairs or reward IDs')
seed = dict(catalog=dict(config,items=editor_items),slots=slots,rewards={a['rewardItemId']:a['name'] for a in anomalies},bindings=bindings)
story = dict(items={k:[v['name'],v['viewText']] for k,v in items.items()},areas=list(areas.items()),
             required=rules['requiredItemIds'],minimum=rules['minimumGrowthCollected'],images=images,
             tasks=tasks,rooms=[(room,ids) for room,ids in rooms.items() if ids])
def js(name,data):
    return '// Generated from opengltest/resources/clues by tools/clue-editor/seed.py\nconst '+name+' = '+json.dumps(data,ensure_ascii=False,indent=2)+';\n'

parser = argparse.ArgumentParser()
parser.add_argument('--check',action='store_true',help='Compare only, without modifying files')
parser.add_argument('--media',action='store_true',help='Cache local images and audio for file:// export')
args = parser.parse_args()
outputs = {here/'seed.js':js('SEED',seed),
           here/'repair-data.js':js('REPAIR_DATA',dict(targets=targets,defaults=defaults)),
           root/'gameplay/story/catalog.js':js('catalog',story),
           root/'gameplay/repairs/defaults.json':read(clues/'repairs.json').rstrip()+'\n'}
stale = []
for path,text in outputs.items():
    if path.exists() and read(path)==text:
        continue
    stale.append(str(path.relative_to(root)))
    if not args.check:
        path.write_bytes(text.encode('utf8'))
if args.check and stale:
    raise SystemExit('Out of sync: '+', '.join(stale))
if args.media and not args.check:
    cache = root/'build/clue-editor/media.js'
    cache.parent.mkdir(parents=True,exist_ok=True)
    with cache.with_suffix('.tmp').open('wb') as out:
        out.write(b'globalThis.clueMedia = {\n')
        for url,rel in media.items():
            mime = 'audio/wav' if rel.endswith('.wav') else 'image/png'
            out.write(('  "'+url+'": "data:'+mime+';base64,').encode('ascii'))
            out.write(base64.b64encode((clues/rel).read_bytes()))
            out.write(b'",\n')
        out.write(b'};\n')
    cache.with_suffix('.tmp').replace(cache)
print(len(items),'clues,',len(tasks),'repairs,',len(media),'media files.', 'Checked.' if args.check else 'Synchronized.')
