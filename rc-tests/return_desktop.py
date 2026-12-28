"""Desktop return button regression. No radio or real model is connected.
The hidden Deck still reports the last page, so check the native frame too.
"""
from PIL import Image
from flows import check,test,scenarios
from walk import ROOT,scene
if not __debug__:raise SystemExit("Run without -O")
classic="key SYS 115\ntap 170 349\nwait 450\n"
steps="""fixture 49
wait 2400
save start
key SYS 115
save system
tap 170 349
wait 500
save orig
tap 398 447
wait 650
save home
key TELE 115
settle
save bf
key EXIT 110
save linked
"""+classic+"""save again
drag 400 447 565 240
save moved
tap 566 240
wait 550
save fromdrag
"""+classic+"""save defaulted
drag 390 451 10 12
save edge
tap 112 94
wait 480
save edgehome
"""+classic+"""key TELE 1350
wait 500
save long
"""+classic+"""key SYS 114
wait 750
save native
key EXIT 110
wait 800
save stockback
tap 400 445
wait 360
save fromnative
key SYS 115
tap 140 110
tap 303 130
tap 690 354
wait 2250
tap 740 446
tap 170 349
wait 560
save mint
tap 398 448
wait 410
save themed
"""
for i in range(6):
    steps+=classic+f'tap {330+20*i} 446\nwait 330\nsave round{i}\n'
homes=['start','home','linked','fromdrag','edgehome','long','fromnative','themed']+['round'+str(i) for i in range(6)]
test('rc3_return',steps,[('system',5,['点底部返回']),('bf',2,['MSP 1.49'])]+[(k,0,['FREESTYLE']) for k in homes])
work=ROOT/'build'/scenarios['rc3_return']
def frame(name):return Image.open(work/(name+'.png')).convert('RGB')
def button(name,x=296,y=422):
    return frame(name).crop((x,y,x+208,y+50))
ref=button('orig')
assert sum(n for n,p in ref.getcolors(208*50) if min(p)>202)>150
assert ref.getpixel((104,0))[0]>215
for name in ('again','defaulted','stockback'):
    assert button(name).tobytes()==ref.tobytes(),name
for name,x,y in [('moved',461,215),('edge',8,66)]:
    assert button(name,x,y).tobytes()==ref.tobytes(),name
    assert button(name).tobytes()!=ref.tobytes()
assert button('mint').getpixel((104,0))[1]>205
for name in homes+['bf','native']:
    assert button(name).tobytes()!=ref.tobytes(),name
assert scene(work/'bf.ui')[0]['sent']>0
assert scene(work/'linked.ui')[0]['sent']==scene(work/'round5.ui')[0]['sent']
print("PASS: tap, drag, clamp, long TELE, native settings, BF, theme, reset, 6 cycles; no stray MSP")
