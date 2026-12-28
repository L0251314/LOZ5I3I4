"""Headless screenshots of the actual EdgeTX simulator. Uses a disposable SD directory.
Input from stdin: wait 500, save home, tap 710 440, key SYS 100, ...
No input or settings from a real radio.
"""
from pathlib import Path
from PIL import Image
import subprocess,sys,os
root=Path(__file__).resolve().parents[1]
exe=Path(os.environ.get('LOZ_SIM',root/'build/win'/('loz-sim.exe' if os.name=='nt' else 'loz-sim')))
out=root/'build'/os.environ.get('LOZ_WORK','screen')
card=out/'card'
card.mkdir(parents=True,exist_ok=True)
commands=sys.stdin.read().strip()
if not commands:raise SystemExit('Pass touch commands on stdin')
env=os.environ.copy()
if 'save boot' in commands:env['LOZ_TEST_SPLASH']='1'
if not (card/'RADIO/radio.yml').exists() and 'save ready' not in commands:
    seed=(root/'rc-tests/seed.steps').read_text(encoding='ascii')
    subprocess.run([str(exe),'card'],cwd=out,input=seed+'\n',text=True,capture_output=True,timeout=30,errors='replace',check=True)
work=subprocess.run([str(exe),'card'],cwd=out,input=commands+'\n',text=True,capture_output=True,env=env,timeout=330,errors='replace')
(out/'last-capture.log').write_text(work.stdout+'\n'+work.stderr, encoding='utf-8')
print(work.stdout[-600:],work.stderr[-300:])
for name in [c[5:].strip() for c in commands.splitlines() if c.startswith('save ')]:
    if 'Saved '+name+'.ui' not in work.stdout:raise RuntimeError('Missing screen '+name)
    raw=(out/(name+'.rgb565')).read_bytes()
    if len(raw)!=800*480*2:raise ValueError(name)
    img=Image.frombytes('RGB',(800,480),raw,'raw','BGR;16')
    img.save(out/(name+'.png'))
if work.returncode:raise RuntimeError('simulator exit '+hex(work.returncode))
