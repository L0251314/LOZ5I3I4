"""Exercise the actual desktop entry point on a fresh, private simulation card."""
from pathlib import Path
import os,subprocess,sys,shutil,hashlib,json
from PIL import Image
if not __debug__:raise SystemExit("Enable assertions")
base=Path(__file__).resolve().parents[1]
import time
work=base/'build'/('shell-'+str(time.time_ns()))
work.mkdir(parents=True,exist_ok=True)
exe=Path(os.environ.get('LOZ_SIM',base/'LOZ5I3I4-Simulator.exe'))
target=work/exe.name
shutil.copyfile(exe,target)
assert target.read_bytes()==exe.read_bytes()
proc=subprocess.run([str(target),'--self-check'],cwd=work,capture_output=True,timeout=45)
if proc.returncode:
    print(proc.stdout[-350:],proc.stderr[-320:])
    proc.check_returncode()
report={'sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'case':'self-check'}
for key in ['boot','home','bf']:
    path=work/('shell-'+key+'.bgra')
    raw=path.read_bytes()
    assert len(raw)==1112*650*4
    frame=Image.frombytes('RGB',(1112,650),raw,'raw','BGRX')
    frame.save(path.with_suffix('.png'))
    report[key]=hashlib.sha256(raw).hexdigest()
assert len(set(report.values()))==5
(work/'shell.json').write_text(json.dumps(report,indent=2),encoding='ascii')
print("PASS Win32",report)
