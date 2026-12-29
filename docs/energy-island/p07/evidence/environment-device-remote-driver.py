"""本轮只使用RemoteOps同源协议及Launcher入口；不读取账号凭据。"""
import json
import os
from pathlib import Path
import subprocess
import time

ROOT = Path(__file__).resolve().parent
EVIDENCE = ROOT
APP = 'io.github.jark006.energy-island-validation'
SAVE = '/run/gizlet/profile/apps/' + APP
NORMAL = '/run/gizlet/profile/apps/io.github.jark006.energy-island'
JOURNAL = ROOT / 'calls.jsonl'

class Remote:
    def __init__(self):
        self.proc = subprocess.Popen(['/home/jark006/.local/bin/remote-ops-proxy', '--remote', '192.168.43.201:8022'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        self.seq = 0
        self.rpc('initialize', {'protocolVersion':'2025-06-18','capabilities':{},'clientInfo':{'name':'energy-island-particles-test','version':'1'}})
        self.proc.stdin.write(json.dumps({'jsonrpc':'2.0','method':'notifications/initialized','params':{}})+'\n'); self.proc.stdin.flush()
        self.call('environment', {})
    def rpc(self, method, params):
        self.seq += 1
        ident = self.seq
        request = {'jsonrpc':'2.0','id':ident,'method':method,'params':params}
        self.proc.stdin.write(json.dumps(request)+'\n'); self.proc.stdin.flush()
        while True:
            line = self.proc.stdout.readline()
            if not line: raise RuntimeError('proxy closed')
            response = json.loads(line)
            if response.get('id') == ident: break
        return response
    def call(self, name, args):
        args = {**args, 'response_mode':'full'}
        response = self.rpc('tools/call', {'name':name, 'arguments':args})
        with JOURNAL.open('a') as file:
            file.write(json.dumps({'utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'tool':name,'arguments':args,'response':response},ensure_ascii=False)+'\n')
        if 'error' in response: raise RuntimeError(response['error'])
        result = response['result']
        if result.get('isError'): raise RuntimeError(result)
        if 'structuredContent' in result: return result['structuredContent']
        return json.loads(result['content'][0]['text'])
    def sh(self, command, timeout=10000):
        result = self.call('sh_exec', {'shell':'sh','command':command,'timeout_ms':timeout})
        if result.get('exit_code') != 0 or result.get('timed_out'): raise RuntimeError(result)
        return result
    def upload(self, local, remote, mode=0o644):
        return self.call('upload_file', {'local_path':str(local),'remote_path':remote,'mode':mode,'overwrite':True})
    def download(self, remote, local):
        return self.call('download_file', {'remote_path':remote,'local_path':str(local),'overwrite':True})
    def close(self):
        self.proc.terminate(); self.proc.wait(timeout=5)

# SSH使用docs/device-testing.md中的临时askpass入口；凭据不归档。
def ssh(command):
    raise RuntimeError("请在本机按设备测试参考提供SSH入口，凭据不入库")
