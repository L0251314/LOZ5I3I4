"""Navigate the MK3 touch interface, verify UI geometry, per-tab labels and read-only behavior."""
import sys, json, os, re, subprocess
from pathlib import Path
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
if not __debug__:raise SystemExit("Run without -O")
ROOT=Path(__file__).resolve().parents[1]
TABS=json.loads((ROOT/'rc-tests/pages.json').read_text(encoding='utf-8'))
def scene(file):
    lines=file.read_text(encoding='utf-8').splitlines()
    assert lines,file
    tokens=lines[0].split()
    m=dict(zip(tokens[::2],map(int,tokens[1::2])))
    labels=[];hits=[]
    for line in lines[1:]:
        kind,x,y,w,h,rest=line.split(" ",5)
        x,y,w,h=map(int,(x,y,w,h))
        assert 0<=x<x+w<=800 and 0<=y<y+h<=480,(file,line)
        if kind=='T':labels.append(rest)
        elif kind=='B':hits.append((x,y,w,h,*map(int,rest.split())))
    assert m['overflow']==0 and m['keys']==len(hits) and m['keys']<=58,(file,m)
    assert not re.search(r'黑匣|黑盒|blackbox|black box|dataflash|APEX',"\n".join(labels),re.I),(file,labels)
    return m,labels,hits
def run(steps,work,limit=410):
    out=ROOT/'build'/work
    proc=subprocess.run([sys.executable,str(ROOT/'rc-tests/capture.py')],env=dict(os.environ,LOZ_WORK=work),
                        input=steps+'\n',text=True,capture_output=True,timeout=limit,errors='replace')
    if proc.returncode:
        print(proc.stdout[-750:],proc.stderr[-700:],flush=True);proc.check_returncode()
    log=(out/'last-capture.log').read_text(encoding='utf-8')
    for alert in ['LOZ OVERFLOW','SIM SETTLE TIMEOUT','Invalid address','Assertion failed']:
        assert alert not in log,(work,alert)
    return out
def generate(api):
    steps=[f'fixture {api}','wait 2400','save Home','tap 334 446','settle','save Ground','tap 764 29','save Index']
    for i,(key,title,english,icon,tabs) in enumerate(TABS):
        if i:steps+=['tap 764 29']
        steps+=[f'tap {100+i//6*193} {105+i%6*65}']
        for j,sub in enumerate(tabs):
            if j:steps+=[f'tap {190+int((j+0.5)*(596//len(tabs)))} 89']
            steps+=['settle',f'save {key}_{j}']
    steps+=['key EXIT 100','save Linked']
    return '\n'.join(steps)
def check(api,work):
    rows=[];clipped=[]
    assert scene(work/'Index.ui')[0]['page']==17
    for key,title,english,icon,tabs in TABS:
        for j,sub in enumerate(tabs):
            name=f'{key}_{j}'
            m,l,h=scene(work/(name+'.ui'))
            assert m['page']==2 and m['msp']==api and not m['dirty'] and not m['busy'],(name,m)
            assert sub in l and title in l,(name,title,l)
            assert [q[5] for q in h if q[1]==65 and q[4]==14]==list(range(len(tabs))),(name,h)
            if any(x.endswith('...') for x in l):clipped.append((name,[x for x in l if x.endswith('...')]))
            rows.append(m)
    assert scene(work/'Linked.ui')[0]['page']==0
    report={'api':'1.'+str(api),'tabs':len(TABS),'pages':len(rows),'ops_peak':max(m['ops'] for m in rows),
            'keys_peak':max(m['keys'] for m in rows),'max_error_count':max(m['err'] for m in rows),
            'received':rows[-1]['got'],'sent':rows[-1]['sent'],'ellipses':clipped}
    (work/'report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps(report,ensure_ascii=False),flush=True)
def walk(api):
    work=f'tabs{api}'
    if '--check-only' not in sys.argv:run(generate(api),work)
    check(api,ROOT/'build'/work)
if __name__=='__main__':
    apis=[int(x) for x in sys.argv[1:] if x.isdecimal()] or [49]
    assert all(45<=x<=49 for x in apis)
    with ThreadPoolExecutor(max_workers=2) as pool:list(pool.map(walk,apis))
