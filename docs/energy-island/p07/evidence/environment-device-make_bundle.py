"""同一冻结ELF的多情境验证包装，诊断模式由root写入临时文件。"""
from pathlib import Path
import copy,hashlib,json,zipfile
root=Path(__file__).resolve().parent
with zipfile.ZipFile(root/'frozen.gzl') as z:
    entries={i.filename:(z.read(i),copy.copy(i)) for i in z.infolist() if i.filename!='CHECKSUMS'}
original={n:hashlib.sha256(d).hexdigest() for n,(d,_) in entries.items()}
manifest=json.loads(entries['manifest.json'][0]);manifest.update(id='io.github.jark006.energy-island-validation',name='Energy Island Validation',names={'zh-CN':'能源岛内部验证'},entry='bin/validation.sh')
entries['manifest.json']=(json.dumps(manifest,ensure_ascii=False,indent=2).encode()+b'\n',entries['manifest.json'][1])
def add(name,data,mode=0o644):
    info=zipfile.ZipInfo(name,(2024,1,1,0,0,0));info.create_system=3;info.external_attr=(0o100000|mode)<<16;entries[name]=(data,info)
for p in sorted((root/'seeds').glob('*.save')):add('assets/environment-seeds/'+p.name,p.read_bytes())
script='''#!/bin/sh
set -eu
scenario=$(cat /tmp/energy-island-environment-case)
export GIZLET_SDK_AUDIO=1
export ENERGY_ISLAND_TEST_SAVE=1
export GIZLET_SDK_AUTOPLAY=0
export GIZLET_SDK_FIXED_DELTA_MS=0
export GIZLET_SDK_FRAMES=6000
export GIZLET_SDK_DEBUG_STATE=play
export ENERGY_ISLAND_STATE_OUT="/tmp/energy-island-environment-$scenario.save"
export GIZLET_SDK_SCREENSHOT="/tmp/energy-island-environment-$scenario.png"
unset ENERGY_ISLAND_CAPTURE_SAVE GIZLET_SDK_FPS
case "$scenario" in
replay)
    export GIZLET_SDK_AUTOPLAY=1 GIZLET_SDK_FIXED_DELTA_MS=50 GIZLET_SDK_FRAMES=20000
    unset GIZLET_SDK_SCREENSHOT
    ;;
home|home-back|garden|core)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/environment-seeds/$scenario.save"
    ;;
combined|coast|wind)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/environment-seeds/$scenario.save"
    export GIZLET_SDK_FRAMES=1800
    unset GIZLET_SDK_SCREENSHOT
    ;;
combined-view)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_APP_DIR/assets/environment-seeds/combined.save"
    export GIZLET_SDK_FPS=1
    ;;
garden-revisit)
    export ENERGY_ISLAND_CAPTURE_SAVE="$GIZLET_SAVE_DIR/island.save"
    ;;
garden-continue)
    unset GIZLET_SDK_DEBUG_STATE
    ;;
*) exit 2 ;;
esac
exec "$GIZLET_RUNTIME_1/bin/gizlet-run" "$GIZLET_APP_DIR/bin/energy-island" > "/tmp/energy-island-environment-$scenario.log" 2>&1
'''
add('bin/validation.sh',script.encode(),0o755)
add('CHECKSUMS',''.join(f'{hashlib.sha256(d).hexdigest()}  {n}\n' for n,(d,_) in sorted(entries.items())).encode())
with zipfile.ZipFile(root/'bundle.gzl','w',compression=zipfile.ZIP_DEFLATED,compresslevel=9,allowZip64=False) as z:
    for n,(d,info) in sorted(entries.items()):info.compress_type=zipfile.ZIP_DEFLATED;z.writestr(info,d)
assert all(hashlib.sha256(entries[n][0]).hexdigest()==sha for n,sha in original.items() if n!='manifest.json')
r={'source_sha256':hashlib.sha256((root/'frozen.gzl').read_bytes()).hexdigest(),'bundle_sha256':hashlib.sha256((root/'bundle.gzl').read_bytes()).hexdigest(),'elf_sha256':hashlib.sha256(entries['bin/energy-island'][0]).hexdigest(),'original_payload_unchanged':True,'script':script,'seeds':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted((root/'seeds').glob('*.save'))},'seed_scope':'合成材料与前置设施，只用于工程情境；真实菜单操作与成本另记'}
(root/'bundle-candidate.json').write_text(json.dumps(r,ensure_ascii=False,indent=2)+'\n')
print(r['bundle_sha256'],r['elf_sha256'])
