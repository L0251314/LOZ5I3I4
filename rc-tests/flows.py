"""Regression scenarios for the real native GUI, using an isolated simulation card only.
Tests that can change settings get a unique work directory on every run.
"""
import sys,json,subprocess,os,time
from pathlib import Path
from walk import ROOT,scene,run
if not __debug__:raise SystemExit("Enable assertions")
scenarios={}
def check(d,name,number,has=(),missing=(),dirty=None):
    m,labels,hits=scene(d/(name+'.ui'))
    txt=' '.join(labels)
    assert m['page']==number,(name,m,txt)
    for s in has:assert s in txt,(name,s,txt)
    for s in missing:assert s not in txt,(name,s,txt)
    if dirty is not None:assert m['dirty']==dirty,(name,m)
    return m
def begin(tag):
    return 'flow-'+tag+'-'+str(time.time_ns())
def test(tag,steps,expect,setup=None,second='',again=[]):
    work=begin(tag)
    path=ROOT/'build'/work
    print("START",work,flush=True)
    if setup:setup(path)
    d=run(steps,work)
    for args in expect:check(d,*args)
    if second:
        run(second,work)
        for args in again:check(d,*args)
    scenarios[tag]=work
    print('PASS',tag,work,flush=True)
    (ROOT/'build'/('flow-'+tag+'.json')).write_text(json.dumps({'work':work}),encoding='utf-8')
def demoCard(path):
    # Never use a third-party script. These test fixtures are never launched.
    base=path/'card/SCRIPTS/TOOLS'
    for name in ['Rates.lua','BenchTimer/main.lua','ChannelCheck.lua','ELRS.lua','Info/main.lua','Info.lua','Demo.LUA','ignored.txt','.notes.lua','TestDir/.txt']:
        p=base/name;p.parent.mkdir(parents=True,exist_ok=True)
        p.write_text('-- LOCAL PREVIEW ONLY\nreturn {run=function() return 2 end}\n',encoding='ascii')
def radio():
    test("radio", """fixture 49
wait 2300
save home
tap 758 31
save control
tap 385 319
save checklist
tap 163 120
tap 566 195
save checked
tap 71 451
tap 578 324
save telemetry
wait 1200
tap 695 437
save instruments
tap 482 446
save flight
tap 163 195
tap 81 320
wait 1280
tap 210 319
wait 1470
tap 210 319
tap 83 325
save timer
tap 72 451
tap 650 142
save pack
key EXIT 110
tap 187 445
save models
tap 304 141
save album
tap 300 160
tap 291 325
tap 614 392
wait 2230
key EXIT 110
tap 664 131
wait 1300
save manage
key EXIT 110
wait 650
tap 746 444
save sys
tap 150 115
save style
tap 233 130
tap 690 352
wait 2260
save classic
tap 744 444
tap 610 278
save advanced
tap 732 444
tap 634 349
save about
key EXIT 110
tap 71 446
save racing
key EXIT 110
save quick
key EXIT 110
wait 750
power 53
wait 440
save shutdown
power -1
wait 450
save recovered
""",[('home',0,['FREESTYLE']),('control',10),('checklist',9),('checked',9),
        ('telemetry',6),('instruments',12),('flight',3),('timer',13),('pack',15),('models',1),
        ('album',8),('sys',5),('style',7),('classic',7,['经典橙']),('advanced',11),('about',14),
        ('racing',0,['RACING','地速'])],
        second="""fixture 49
wait 2130
save restart
key SYS 110
tap 140 110
save reloaded
""",again=[('restart',0,['RACING','地速']),('reloaded',7,['经典橙'])])
def scripts():
    test('scripts',"""wait 2260
tap 594 444
wait 900
save catalog
tap 460 205
wait 2280
save pin
tap 239 369
save more
tap 42 367
tap 202 101
save authorize
key EXIT 110
save cancel
""",[('catalog',4,['ELRS','6 个工具','BenchTimer'],['ignored','.notes']),('pin',4,['ChannelCheck']),('more',4,['Rates']),
      ('authorize',16,['ChannelCheck','启动工具']),('cancel',4)],demoCard,second="""wait 2230
tap 577 445
wait 720
save pinned
""",again=[('pinned',4,['ChannelCheck'])])
    d=ROOT/'build'/scenarios['scripts']
    for f in ['pin','pinned']:
        l=scene(d/(f+'.ui'))[1];assert l.index('ChannelCheck')<l.index('ELRS')
def link():
    test('link',"""fixture 49
wait 2300
save restart
key TELE 110
settle
key EXIT 100
save linked
fixture 0
wait 1800
save lost
fixture 99
wait 800
key TELE 120
settle
save armed
fixture 98
wait 510
tap 520 30
settle
save muted
fixture 50
wait 505
tap 520 30
settle
save unseen
fixture 45
wait 505
tap 520 30
settle
save legacy
key EXIT 100
save legacyhome
fixture 49
wait 800
key TELE 110
settle
tap 240 451
wait 4580
save repeat
key EXIT 110
wait 1300
save returned
wait 1600
save passive
""",[('linked',0,['FLOW 5','6S']),('lost',0,[],['FLOW 5','ACRO*','6S','24.2']),
      ('armed',2,['飞控已解锁']),('muted',2,['超时']),('unseen',2,['仅识别版本']),
      ('legacy',2,['4.4.3']),('legacyhome',0,['4.4.3']),('repeat',2,['停止连续']),
      ('returned',0),('passive',0)])
    d=ROOT/'build'/scenarios['link']
    assert scene(d/'returned.ui')[0]['sent']==scene(d/'passive.ui')[0]['sent']
def shortcuts():
    test('shortcuts',"""fixture 49
wait 2220
key TELE 110
settle
tap 766 27
save idx
tap 253 109
settle
tap 432 88
settle
tap 711 25
wait 2170
save pinned
tap 767 27
tap 530 38
save shortcuts
tap 108 135
settle
save shortcutreturn
tap 769 37
tap 691 161
settle
tap 470 89
settle
save queries
tap 516 149
settle
save protocol
tap 763 449
save protocol2
key EXIT 110
save linked
""",[('idx',17,['常用与收藏']),('pinned',2,['Rates']),('shortcuts',17,['我的收藏','Rates']),
        ('shortcutreturn',2,['Rates']),('queries',2,['motor_pwm_protocol']),
        ('protocol',2,['DSHOT600','数据类型','lookup']),('linked',0)],second="""fixture 49
wait 2250
key TELE 110
settle
tap 763 28
tap 563 32
tap 110 140
settle
save afterstart
""",again=[('afterstart',2,['Rates','角速度'])])
def osd():
    test('osd',"""fixture 49
wait 2200
key TELE 100
settle
tap 762 30
tap 520 235
settle
save grid
tap 217 255
save select
tap 641 381
save before
tap 316 243
save place
tap 740 258
save moved
tap 595 428
save review
tap 272 343
wait 925
tap 558 420
settle
save confirm
tap 192 418
save gridafter
""",[('grid',2,['锚点']),('select',2,['高度']),('before',18,['移动 OSD']),
      ('moved',18,['X 32','Y 10']),('review',19),('confirm',24,['回读一致'],[],1),
      ('gridafter',2,['X 32','Y 10'],[],1)])
def pid():
    test("pid","""fixture 49
wait 2400
save home2
key TELE 110
settle
save bf1
tap 763 25
save index1
tap 262 105
settle
save pid1
tap 342 187
save edit1
tap 471 298
tap 630 426
save confirm1
tap 277 338
wait 1000
tap 557 427
settle
save result1
tap 531 410
save savepage
tap 321 342
wait 1000
tap 563 421
settle
save saved
tap 230 407
tap 438 83
settle
save rates1
tap 628 89
settle
save filters1
tap 763 25
tap 513 237
settle
save osd1
tap 355 91
settle
save list1
tap 350 194
save osdedit1
key EXIT 110
key EXIT 110
save newhome
""",[('pid1',2,['PID 调校','45']),('edit1',18,['手动修改']),('confirm1',19,['45','46']),
     ('result1',24,['回读一致'],[],1),('savepage',20,['确认保存']),('saved',24,['回读一致'],[],0),
     ('rates1',2,['角速度']),('filters1',2,['低通']),('osd1',2,['锚点']),('newhome',0,['FLOW 5'])])

def airframes():
    steps=['fixture 49','wait 2300','key TELE 100','settle','key EXIT 100']
    expect=[]
    for i,style in enumerate(['FREESTYLE','RACING','WHOOP','CINEWHOOP']):
        steps+=['tap 187 241',f'tap {110+192*i} 155','tap 610 397','key EXIT 100','wait 2240','save '+style]
        expect.append((style,0,[style,'FLOW 5']))
    test('airframes','\n'.join(steps),expect)
def boot():
    test('boot',"""fixture 49
wait 1050
save boot
key EXIT 110
wait 1600
key EXIT 110
wait 2900
save fly
power 55
wait 320
save off
power -1
wait 420
save cancel
""",[('fly',0),('cancel',0)])
def themes():
    steps=['fixture 49','wait 2240','key SYS 110','tap 140 110']
    expect=[]
    for i,title in enumerate(['经典橙','薄荷','冰川','鸢尾','樱花','熔岩','琥珀','月白']):
        steps+=[f'tap {233+70*i} 130',f'save color{i}']
        expect.append((f'color{i}',7,[title]))
    steps+=['tap 303 130','tap 690 354','wait 2250','tap 680 228','save alt']
    test('themes','\n'.join(steps),expect+[('alt',0)],second="""fixture 49
wait 2190
key SYS 110
tap 143 110
save reloaded
tap 233 130
tap 690 355
wait 2180
save restored
""",again=[('reloaded',7,['薄荷']),('restored',7,['经典橙'])])
if __name__=='__main__':
    from concurrent.futures import ThreadPoolExecutor
    tests=[radio,scripts,pid,osd,link,shortcuts,airframes,boot,themes]
    selected=sys.argv[1:] or [f.__name__ for f in tests]
    assert set(selected)<=set(f.__name__ for f in tests)
    with ThreadPoolExecutor(max_workers=2) as pool:
        tasks=[pool.submit(f) for f in tests if f.__name__ in selected]
        for task in tasks:task.result()
