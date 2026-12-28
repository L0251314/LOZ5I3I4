"""Expand and validate every populated table in the 1.49 reference fixture."""
from walk import TABS,ROOT,scene,run
import sys,json,re
if not __debug__:raise SystemExit("Enable assertions")
src=ROOT/'build/tabs49'
dst=ROOT/'build/details49'
def count(file):
    ui,labels,regions=scene(file)
    if any(h[4:]==(15,1,0) for h in regions):
        match=re.fullmatch(r'(\d+) / (\d+)',labels[-1])
        assert match,(file,labels[-1])
        return int(match[1]),int(match[2])
    return 1,1
def pages():
    for i,(key,title,en,icon,tabs) in enumerate(TABS):
        for j,tab in enumerate(tabs):
            name=f'{key}_{j}'
            p,n=count(src/(name+'.ui'))
            assert p==1
            if n>1:yield (i,j,name,n,tab)
steps=['fixture 49','wait 2200','key TELE 110','settle']
total={}
for i,j,name,n,sub in pages():
    steps+=['tap 762 28',f'tap {100+i//6*193} {105+i%6*65}']
    if j:steps+=[f'tap {190+int((j+.5)*(596//len(TABS[i][4])))} 89']
    steps+=['settle']
    for k in range(2,n+1):
        steps+=['tap 758 445',f'save {name}_{k}']
    total[name]=n
if '--check-only' not in sys.argv:run('\n'.join(steps),dst.name)
ellipses=[];peak=0
for i,j,name,n,sub in pages():
    for k in range(2,n+1):
        path=dst/f'{name}_{k}.ui'
        ui,l,h=scene(path)
        assert ui['page']==2 and not ui['dirty'] and not ui['busy'] and ui['msp']==49
        assert count(path)==(k,n) and sub in l,(name,k,n,count(path),l)
        peak=max(peak,ui['ops'])
        for v in l:
            if v.endswith('...'):ellipses.append([path.name,v])
report=dict(counts=total,extra=sum(x-1 for x in total.values()),ellipsis=ellipses,peak=peak)
(dst/'report.json').write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8')
print(json.dumps(report,ensure_ascii=False))
