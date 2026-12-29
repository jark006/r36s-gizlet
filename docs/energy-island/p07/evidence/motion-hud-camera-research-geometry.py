import json, math, struct
from pathlib import Path

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,s): return tuple(x*s for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b):return(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def ray_tri(a,b,t):
 d=sub(b,a);e1=sub(t[1],t[0]);e2=sub(t[2],t[0]);p=cross(d,e2);det=dot(e1,p)
 if abs(det)<1e-9:return None
 s=sub(a,t[0]);u=dot(s,p)/det
 if u<0 or u>1:return None
 q=cross(s,e1);v=dot(d,q)/det
 if v<0 or u+v>1:return None
 fraction=dot(e2,q)/det
 return fraction if 0<=fraction<=1 else None

def distance2(point,tri):
 a,b,c=tri;ab=sub(b,a);ac=sub(c,a);n=cross(ab,ac);nn=dot(n,n)
 if nn>1e-15:
  ap=sub(point,a); projected=sub(point,mul(n,dot(ap,n)/nn));v=sub(projected,a)
  d00=dot(ab,ab);d01=dot(ab,ac);d11=dot(ac,ac);d20=dot(v,ab);d21=dot(v,ac);den=d00*d11-d01*d01
  beta=(d11*d20-d01*d21)/den;gamma=(d00*d21-d01*d20)/den
  if beta>=0 and gamma>=0 and beta+gamma<=1:return dot(ap,n)**2/nn
 best=math.inf
 for start,end in ((a,b),(b,c),(c,a)):
  e=sub(end,start);n=dot(e,e);r=max(0,min(1,dot(sub(point,start),e)/n)) if n else 0
  q=sub(point,add(start,mul(e,r)));best=min(best,dot(q,q))
 return best

def triangles(path,root,yaw):
 data=Path(path).read_bytes();o=12;out=[]
 for _ in range(struct.unpack_from('<I',data,8)[0]):
  ns,nv=struct.unpack_from('<II',data,o);o+=8;name=data[o:o+ns].decode();o+=ns
  values=list(struct.iter_unpack('<9f',data[o:o+nv*36]));o+=nv*36
  vs=[add(root,(v[0]*math.cos(yaw)+v[2]*math.sin(yaw),v[1],-v[0]*math.sin(yaw)+v[2]*math.cos(yaw))) for v in values]
  for j in range(0,len(vs),3):out.append(tuple(vs[j:j+3]))
 return out

def slab(a,b,lo,hi):
 enter=0;leave=1
 for i in range(3):
  d=b[i]-a[i]
  if abs(d)<1e-10:
   if a[i]<lo[i] or a[i]>hi[i]:return None
   continue
  aa=(lo[i]-a[i])/d;bb=(hi[i]-a[i])/d;enter=max(enter,min(aa,bb));leave=min(leave,max(aa,bb))
  if enter>leave:return None
 return enter

results=[]
for line in Path('build/camera-research/failure-samples.jsonl').read_text().splitlines():
 sample=json.loads(line);root=sample['root'];a=sample['shoulder'];b=sample['eye'];name=sample['name']
 if name.startswith('workshop'):
  root=add(root,(3.3,0,-1.8));tris=triangles('assets/models/workshop.eim',root,math.pi)
 elif name.startswith('core'):
  tris=triangles('assets/models/island-core.eim',root,0)
 else:
  center=add(root,(4.9,1.9,3.5));size=(3.3,.16,2.7);lo=sub(center,mul(size,.5));hi=add(center,mul(size,.5));hit=slab(a,b,lo,hi)
  results.append({**sample,'roof_segment_hit':hit});continue
 hits=[t for tri in tris if (t:=ray_tri(a,b,tri)) is not None]
 results.append({**sample,'mesh_segment_hits':len(hits),'first_fraction':min(hits) if hits else None,'eye_nearest_surface_m':math.sqrt(min(distance2(b,t) for t in tris))})
Path('build/camera-research/geometric-failures.json').write_text(json.dumps(results,ensure_ascii=False,indent=2)+'\n')
for r in results:print(r['name'],{k:v for k,v in r.items() if k not in ('name','root','player','shoulder','eye')})
