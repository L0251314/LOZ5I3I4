"""Regression for the OSD refresh and empty-area click-through. Uses a mock FC."""
from pathlib import Path
from PIL import Image
from flows import test,scenarios,ROOT
if not __debug__:raise SystemExit("Enable assertions")
test("touch","""fixture 49
wait 2400
key TELE 110
settle
tap 762 28
tap 486 235
tap 487 89
settle
save alarms
tap 758 445
tap 758 445
tap 758 445
tap 758 445
save last
tap 762 28
save idx
tap 486 235
save initial
tap 606 89
save immediate
settle
save complete
tap 758 445
save next
tap 758 445
save next2
tap 762 28
tap 486 235
tap 725 89
settle
save end
tap 183 415
save blank
key EXIT 110
save fly
tap 449 69
save gap
key TELE 110
settle
save beforeEnter
key ENTER 95
wait 510
save afterEnter
key SYS 100
save sys
key UP 100
save scripts
key DOWN 100
save systemAgain
key EXIT 100
save finish
""",[('alarms',2,['1 / 5']),('last',2,['5 / 5']),('complete',2,['1 / 5','计时器 1']),
      ('next',2,['2 / 5']),('next2',2,['3 / 5']),('end',2,['视频制式','1 / 3']),
      ('blank',2,['视频制式']),('fly',0),('gap',0),('beforeEnter',2),('afterEnter',0),
      ('sys',5),('scripts',4),('systemAgain',5),('finish',0)])
d=ROOT/'build'/scenarios['touch']
for name in ['complete','next','next2','end','blank','beforeEnter']:
    with Image.open(d/(name+'.png')) as im:
        # A dimmed toolbar would indicate that the Quick Menu intercepted
        # a blank-area tap even if the underlying scene report was correct.
        r,g,b=im.getpixel((487,24))
        assert r>225 and g>140 and b<60,(name,(r,g,b))
print('PASS OSD and hardware-key routing')
