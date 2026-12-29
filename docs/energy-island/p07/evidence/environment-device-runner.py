"""有限设备步骤；所有情境共用同一ELF包装，原档只做哈希核对。"""
import argparse,hashlib,json,re,time
from pathlib import Path
from remote_driver import Remote,ssh,ROOT,APP,SAVE,NORMAL
parser=argparse.ArgumentParser();parser.add_argument('action',choices=['baseline','install-bundle','start','sample','collect','menu-garden','menu-core','view-channel','continue','sigterm','exit-menu']);parser.add_argument('--case',default='replay');parser.add_argument('--label');parser.add_argument('--keep-save',action='store_true');args=parser.parse_args()
case=args.case;label=args.label or case
assert re.fullmatch('[a-z-]+',case) and re.fullmatch('[a-z-]+',label)
r=Remote()
def record(name,value):
    (ROOT/(name+'.json')).write_text(json.dumps(value,ensure_ascii=False,indent=2)+'\n')
def paths(suffix):return '/tmp/energy-island-environment-'+case+suffix
def collect():
    check=r.sh('set -eu\ncmp '+paths('.save')+' '+SAVE+'/island.save\nsha256sum '+paths('.save')+' '+SAVE+'/island.save\nif test -f '+SAVE+'/island.previous; then sha256sum '+SAVE+'/island.previous; fi')
    record(label+'-save-check',check)
    for remote,suffix in [(paths('.log'),'.log'),(paths('.save'),'-final.save'),(SAVE+'/island.save','-current.save')]:r.download(remote,ROOT/(label+suffix))
    assert (ROOT/(label+'-current.save')).read_bytes()==(ROOT/(label+'-final.save')).read_bytes()
    previous=r.sh('if test -f '+SAVE+'/island.previous; then echo present; fi')['stdout']
    if 'present' in previous:r.download(SAVE+'/island.previous',ROOT/(label+'-previous.save'))
    text=(ROOT/(label+'.log')).read_text();rows=[json.loads(line) for line in text.splitlines() if line.startswith('{')]
    metrics=[x for x in rows if 'target_fps' in x];totals=[x for x in rows if x.get('event')=='feedback_totals'];assert len(metrics)==len(totals)==1
    record(label+'-metrics',metrics[0]);record(label+'-feedback-totals',totals[0])
    if case not in ['replay','combined','coast','wind']:r.download(paths('.png'),ROOT/(label+'.png'))
    launcher=r.sh("sed -n '/Gizlet launcher:.*energy-island-validation/p' /run/gizlet-session.log | tail -n 2")
    record(label+'-launcher',launcher);assert 'finished with status 0' in launcher['stdout']
    print(json.dumps(metrics[0]),flush=True)
header=Path('/usr/include/linux/input-event-codes.h').read_text()
def constant(name):return int(re.search(r'^#define\s+'+name+r'\s+(0x[0-9a-fA-F]+|[0-9]+)\b',header,re.M)[1],0)
resolved=None
def send(events):
    request=''.join(f'{kind} {code} {value} {delay}\n' for kind,code,value,delay in events)
    result=r.call('exec',{'program':'/tmp/energy-island-environment-input-probe','args':[request],'timeout_ms':30000});assert result['exit_code']==0 and result['stdout']=='OK\n',result
semantics={'east':'BTN_EAST','south':'BTN_SOUTH','north':'BTN_NORTH','west':'BTN_WEST','start':'BTN_START','back':'BTN_SELECT','dpad_up':'BTN_DPAD_UP','dpad_down':'BTN_DPAD_DOWN','dpad_left':'BTN_DPAD_LEFT','dpad_right':'BTN_DPAD_RIGHT','right_shoulder':'BTN_TR','left_shoulder':'BTN_TL'}
def tap(name,delay=150):
    global resolved
    if resolved is None:resolved=json.loads(r.sh('gizlet input resolve --json')['stdout'])
    key=constant(semantics[resolved['gamepad'][name][0]]);send([(constant('EV_KEY'),key,1,100),(constant('EV_KEY'),key,0,delay)])
def log(name):
    data=r.sh('cat '+paths('.log'))['stdout'];(ROOT/(label+'-'+name+'.log')).write_text(data);return [json.loads(line) for line in data.splitlines() if line.startswith('{')]
def axis(name,value,delay):send([(constant('EV_ABS'),constant(name),value,delay),(constant('EV_ABS'),constant(name),0,150)])
try:
    if args.action=='baseline':
        record('baseline',r.sh('gizlet target\nsha256sum '+NORMAL+'/island.save '+NORMAL+'/island.previous\ngizlet input resolve --json\nps -eo pid,ppid,uid,args | sed -n \'/energy-island/p\''))
    elif args.action=='install-bundle':
        record('bundle-upload',r.upload(ROOT/'bundle.gzl','/tmp/energy-island-environment-bundle.gzl'))
        record('bundle-install',r.sh('gizlet install /tmp/energy-island-environment-bundle.gzl',60000))
    elif args.action=='start':
        if not args.keep_save:r.sh('rm -f '+SAVE+'/island.save '+SAVE+'/island.previous')
        r.sh('rm -f '+paths('.log')+' '+paths('.save')+' '+paths('.png'))
        r.call('write_text',{'path':'/tmp/energy-island-environment-case','content':case+'\n'})
        r.sh('chmod 644 /tmp/energy-island-environment-case')
        record(label+'-start',{'launcher_request':ssh('gizlet start '+APP)})
    elif args.action=='sample':
        sample=r.sh("date -u +%FT%TZ\nps -eo pid,ppid,uid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\\/bin\\/energy-island$/ {print; p=$1; system(\"sed -n \\\"/VmRSS:/p; /VmHWM:/p; /Threads:/p\\\" /proc/\"p\"/status\")}'\ncat /sys/class/devfreq/ff400000.gpu/cur_freq\nhead -4 /proc/meminfo\ntail -4 "+paths('.log'))
        p=ROOT/(label+'-samples.json');samples=json.loads(p.read_text()) if p.exists() else [];samples.append(sample);record(label+'-samples',samples);print(sample['stdout'],flush=True)
    elif args.action=='collect':collect()
    elif args.action=='view-channel':
        axis('ABS_Y',32767,2300)
    elif args.action=='continue':
        tap('a');time.sleep(1.0)
    elif args.action in ['menu-garden','menu-core']:
        place=2 if args.action=='menu-garden' else 5
        tap('a');tap('a');time.sleep(3.2);before=log('panel-wait');assert not any(x.get('repair_started') for x in before)
        tap('b');time.sleep(1.4);after=log('feedback');assert sum(x.get('repair_started',False) for x in after)==1
        if place==2:
            tap('a');tap('down');tap('down');tap('a');tap('b');axis('ABS_Y',32767,2300)
            tap('start');time.sleep(1.5);tap('b')
            send([(constant('EV_KEY'),constant('BTN_MODE'),1,100),(constant('EV_KEY'),constant('BTN_MODE'),0,1800)])
            tap('down',500);tap('b',500);rows=log('after-fn');focus=[x for x in rows if x.get('event')=='focus'];assert any(not x['active'] for x in focus) and any(x['active'] for x in focus)
            tap('select');tap('r1')
            for i in range(5):tap('down')
            tap('a');time.sleep(1.0);rows=log('companion');assert any(x.get('panel_after')==13 for x in rows)
            tap('b');tap('b')
        else:
            tap('a');tap('down');tap('a');tap('a');tap('a');tap('b')
            axis('ABS_Y',32767,1100);axis('ABS_RX',-32768,200);axis('ABS_RY',32767,100)
        record(label+'-menu-actions',{'place':place,'material_source':'合成100库存，修复与停供／结尾由真实菜单提交','repair_feedback_once':True})
    elif args.action=='sigterm':
        result=r.sh(r'''set -eu
app_pid=$(ps -eo pid,args | awk '$NF ~ /native-io.github.jark006.energy-island-validation-.*\/bin\/energy-island$/ {print $1}')
[ -n "$app_pid" ]
supervisor_pid=$(ps -o ppid= -p "$app_pid" | tr -d ' ')
started_ns=$(date +%s%N)
kill -TERM "$app_pid"
count=0
while kill -0 "$app_pid" 2>/dev/null || kill -0 "$supervisor_pid" 2>/dev/null; do
    count=$((count+1)); [ "$count" -le 100 ] || exit 71; sleep 0.05
done
finished_ns=$(date +%s%N)
printf 'SIGTERM process_and_supervisor_exit_ms=%s\n' "$(((finished_ns-started_ns)/1000000))"
''',10000);record(label+'-sigterm',result);collect()
    else:
        tap('start')
        for i in range(4):tap('down')
        tap('a',1000);collect()
finally:
    r.close();(ROOT/'askpass.sh').unlink(missing_ok=True)
