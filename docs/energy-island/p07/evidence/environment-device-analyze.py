"""只从本轮实际文件核算，不将诊断材料或旧场次记成成果。"""
from pathlib import Path
import hashlib,json,re,struct
ROOT=Path(__file__).resolve().parent

def snapshot(path):
    data=path.read_bytes();head,body=data.split(b'\n',1);magic,schema,content,generation,length,expected=head.decode().split()
    assert magic=='ENERGY_ISLAND' and len(body)==int(length)
    digest=14695981039346656037
    for v in f'{schema} {content} {generation}\n'.encode()+body:digest=((digest^v)*1099511628211)&((1<<64)-1)
    assert digest==int(expected)
    r={'sha256':hashlib.sha256(data).hexdigest(),'bytes':len(data),'generation':int(generation),'fnv_verified':True}
    for line in body.decode().splitlines():
        p=line.split()
        if p[0]=='player':r['player']=[float(x) for x in p[1:11]];r['player_ids']=p[11:]
        if p[0]=='inventory':r['inventory']={p[i]:int(p[i+1]) for i in range(1,len(p),2)}
        if p[0]=='place':r.setdefault('places',{})[p[1]]=[int(x) for x in p[2:]]
        if p[0]=='records':r['records']=p[1:]
        if p[0]=='upgrades':r['upgrades']=p[1:]
        if p[0]=='ending':r['ending']=p[1:]
        if p[0]=='boosts':r['boosts']=p[1:]
    return r

def analyze(label):
    p=ROOT/(label+'-metrics.json');m=json.loads(p.read_text());assert m['target_fps']==30 and m['audio_ok']
    final=ROOT/(label+'-final.save');current=ROOT/(label+'-current.save');assert final.read_bytes()==current.read_bytes()
    s=snapshot(final)
    log=(ROOT/(label+'.log')).read_text();events=[json.loads(line) for line in log.splitlines() if line.startswith('{')]
    totals=json.loads((ROOT/(label+'-feedback-totals.json')).read_text())
    feedback=[x for x in events if x.get('event')=='feedback']
    if label!='garden-continue':
        assert sum(x['repair_started'] for x in feedback)==totals['repair_started']
    if label=='replay':
        assert m['replay_complete'] and m['frames']==8425 and s['generation']==78
        assert s['ending']==['1'] and s['records'][0]=='4' and s['upgrades']==['1','1']
        assert sum(v[1] for v in s['places'].values())==4
    if label=='garden':
        assert s['inventory']=={'wood':96,'stone':98,'crystal':100,'brace':99,'wire':99}
        assert s['places']['sun_garden']==[1,1,0] and sum(v[1] for v in s['places'].values())==1
        assert totals['repair_started']==1
    if label=='core':
        assert s['inventory']=={'wood':100,'stone':94,'crystal':100,'brace':98,'wire':97}
        assert s['places']['island_core'][1]==1 and s['ending']==['1']
        assert totals['repair_started']==1 and totals['ending']==1
    if label=='garden-continue':assert totals['repair_started']==0 and s['places']['sun_garden']==[1,1,0]
    launcher=json.loads((ROOT/(label+'-launcher.json')).read_text());assert 'finished with status 0' in launcher['stdout']
    r={'metrics':m,'final':s,'current_equals_final':True,'feedback_totals':totals,'actual_launcher_exit0':True,'focus':[x for x in events if x.get('event')=='focus'],'input':[x for x in events if x.get('event')=='input']}
    for kind in ['previous','sigterm','menu-actions','samples']:
        p=ROOT/(label+'-'+kind+('.save' if kind=='previous' else '.json'))
        if p.exists():r[kind]=snapshot(p) if kind=='previous' else json.loads(p.read_text())
    return r

if __name__=='__main__':
    reports={p.name.removesuffix('-metrics.json'):analyze(p.name.removesuffix('-metrics.json')) for p in sorted(ROOT.glob('*-metrics.json'))}
    (ROOT/'report.json').write_text(json.dumps({'source_sha256':'c4eb05b5c6efaced703c5b1c7b9330e5aec089bd27c2da0848b2822cfeb99358','elf_sha256':'c8974f5109063ac130b5652e4a4da3611efa473222666cdaefa06502e45bbfe1','cases':reports},ensure_ascii=False,indent=2)+'\n')
    print('实际场次已核算',list(reports))
