"""Longer end-to-end tests. All changes affect in-memory fixtures only."""
from pathlib import Path
import sys, json
from flows import test,scenarios,begin,ROOT,run,check,scene
if not __debug__:raise SystemExit('Enable assertions')

def snapshot():
    # Two independent copies, read-only baseline comparison, then corrupt one
    # in this test's own private virtual SD. A second launch must use copy one.
    test('snapshot',"""fixture 49
wait 2220
key TELE 100
settle
tap 765 25
tap 677 104
settle
save overview
tap 459 245
wait 2190
save first
tap 459 245
wait 2200
save second
tap 435 88
settle
save equal
tap 764 25
tap 262 104
settle
tap 342 185
tap 471 298
save changed
tap 630 426
save review
tap 287 335
wait 1070
save accepted
tap 543 426
settle
save temp
key EXIT 110
tap 763 24
tap 676 105
settle
tap 451 95
settle
save different
tap 365 149
save focus
key EXIT 100
key EXIT 100
save pending
fixture 0
wait 1190
save pendingLost
""",[('overview',2,['本地参考']),('first',2,['当前参考']),('second',2,['当前参考']),
        ('equal',2,['数值一致']),('changed',18,['46']),('review',19),('accepted',19),
        ('temp',24,['回读一致'],[],1),('different',2,['45','46'],[],1),
        ('focus',18),('pending',0,['未保存']),('pendingLost',0,['状态未知'],['FLOW 5'])])
    work=scenarios['snapshot'];out=ROOT/'build'/work
    copies=list((out/'card/LOZDATA').glob('*.lzc'))
    assert len(copies)==2 and all(f.stat().st_size==1024 for f in copies),copies
    newer=max(copies,key=lambda f:int.from_bytes(f.read_bytes()[28:32],'little'))
    assert int.from_bytes(newer.read_bytes()[28:32],'little')==2
    data=bytearray(newer.read_bytes());data[36]^=1;newer.write_bytes(data)
    run("""fixture 49
wait 2260
key TELE 110
settle
tap 765 22
tap 677 107
settle
save recovered
tap 421 93
settle
save match
""",work)
    check(out,'recovered',2,['当前参考'])
    check(out,'match',2,['数值一致'])
    (ROOT/'build/flow-snapshot.json').write_text(json.dumps({'work':work,'two_copies':True,'torn_copy':True}),encoding='utf-8')
    print("PASS torn snapshot fallback")
def editors():
    test('editors',"""fixture 49
wait 2270
key SYS 110
tap 128 200
wait 780
save radioEditor
tap 121 245
wait 400
save sound
key EXIT 100
save audioBack
key EXIT 100
wait 510
key MODEL 110
save method
tap 135 206
wait 720
save modelEditor
tap 81 303
wait 650
save radioOptions
key EXIT 100
save editorBack
key EXIT 100
wait 660
key SYS 110
tap 204 355
wait 500
save classic
key TELE 1230
wait 1120
save custom
""",[('method',1),('custom',0,['FREESTYLE'])])

def endurance():
    steps=['fixture 49','wait 2300']
    # Interleave unresponsive/armed/absent flights with rapid menu changes.
    # Skip pending reads, switch a different data source, leave at any time.
    for cycle in range(20):
        n=[98,45,0,46,99,47,48,49,50,49][cycle%10]
        i=(cycle*7+14)%24
        steps += [f'fixture {n}', 'key TELE 100','tap 765 29',
                  f'tap {100+193*(i//6)} {106+65*(i%6)}','tap 519 25',
                  'key SYS 100','tap 613 274','tap 591 442','tap 74 443',
                  f'save h{cycle}']
    steps+=['fixture 49','wait 700','key TELE 110','settle','save finalConnect',
            'key EXIT 110','wait 990','save finalHome','wait 2460','save idleHome']
    test('endurance','\n'.join(steps),[(f'h{i}',0,[],[],0) for i in range(20)]+[
         ('finalConnect',2,['FLOW 5']),('finalHome',0,['FLOW 5']),('idleHome',0,['FLOW 5'])])
    out=ROOT/'build'/scenarios['endurance']
    m=scene(out/'idleHome.ui')[0]
    assert m['busy']==0 and m['sent']==scene(out/'finalHome.ui')[0]['sent']
    print('PASS',len([s for s in steps if s.startswith(('tap','key'))]),'control events')
if __name__=='__main__':
    for test_case in [snapshot,editors,endurance]:
        if len(sys.argv)==1 or test_case.__name__ in sys.argv[1:]:test_case()
