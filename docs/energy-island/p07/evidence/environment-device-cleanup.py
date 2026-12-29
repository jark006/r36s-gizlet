"""仅清理本轮测试身份，正常安装冻结正式包并核对原档。"""
import json,time
from remote_driver import Remote,ROOT,APP,SAVE,NORMAL
r=Remote();results=[]
def add(kind,result):results.append({'kind':kind,'result':result});(ROOT/'cleanup-install.json').write_text(json.dumps(results,ensure_ascii=False,indent=2)+'\n')
try:
    add('before',r.sh('/tmp/energy-island-environment-input-probe --state /dev/input/event4\nsha256sum '+NORMAL+'/island.save '+NORMAL+'/island.previous'))
    for kind in ['input','awake']:
        job=json.loads((ROOT/(kind+'-job.json')).read_text());status=r.call('process_output',{'job_id':job['job_id'],'max_bytes':4096});add(kind+'-status',status)
        if status['state']=='running':r.sh('kill -TERM '+str(status['pid']));time.sleep(0.5)
        add(kind+'-stopped',r.call('process_output',{'job_id':job['job_id'],'max_bytes':4096}))
    add('old-awake-stopped',r.call('process_output',{'job_id':30,'max_bytes':4096}))
    add('input_after',r.sh('/tmp/energy-island-environment-input-probe --state /dev/input/event4\ncat /proc/bus/input/devices\nls /tmp/energy-island-input.sock /tmp/energy-island-input.ready 2>/dev/null || true'))
    add('uninstall',r.sh('gizlet uninstall '+APP,30000))
    r.call('remove',{'path':SAVE,'recursive':True})
    # 逐个精确路径删除；完整日志／图已归档到主机。
    from pathlib import Path
    cases=['replay','garden','garden-continue','core','combined','coast','wind','home','home-back','combined-view']
    paths=[f'/tmp/energy-island-environment-{case}{ext}' for case in cases for ext in ['.log','.save','.png']]
    paths += ['/tmp/energy-island-environment-bundle.gzl','/tmp/energy-island-environment-bundle.part','/tmp/energy-island-environment-case','/tmp/energy-island-environment-awake','/tmp/energy-island-environment-input-probe']
    
    for path in paths:
        r.sh('if test -e '+path+'; then unlink '+path+'; fi')
    # 已安装合集的payload与冻结原包逐字节一致；正式包经SSH已独立传输并校验。
    add('original_sha',r.sh('sha256sum /tmp/energy-island-environment-original.gzl'))
    add('install_original',r.sh('gizlet install /tmp/energy-island-environment-original.gzl',30000))
    add('installed_elf',r.sh('set -eu\nmkdir -p /tmp/energy-island-environment-installed\nmount -t squashfs -o loop,ro /media/tf1/apps/io.github.jark006.energy-island/payload.sqfs /tmp/energy-island-environment-installed\nsha256sum /tmp/energy-island-environment-installed/bin/energy-island\numount /tmp/energy-island-environment-installed\nrmdir /tmp/energy-island-environment-installed'))
    add('final',r.sh('sha256sum '+NORMAL+'/island.save '+NORMAL+'/island.previous\ngizlet list\nps -eo pid,ppid,uid,args | sed -n \'/native-io.github.jark006.energy-island\\|energy-island-environment/p\'\nunlink /tmp/energy-island-environment-original.gzl'))
    print('清理与正式ID安装核对完成')
finally:r.close()
