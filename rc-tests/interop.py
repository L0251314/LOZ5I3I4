"""Build the official BF MSP telemetry parser for each target API. No RF or USB.
Supply the pinned source files locally or use --fetch to get them from GitHub.
Only the verified, unmodified msp_shared.c is compiled, with a minimal host shim.
"""
import argparse, hashlib, os, re, subprocess, sys
from pathlib import Path
from urllib.request import urlopen
root=Path(__file__).resolve().parents[1]
out=root/'build/bf-interop'
stub=out/'include'
out.mkdir(parents=True,exist_ok=True)
stub.mkdir(exist_ok=True)
cli=argparse.ArgumentParser()
cli.add_argument('--fetch',action='store_true')
opts=cli.parse_args()
pins=[
 'c0f7836458bd1965067bbf6e0a2c10a0531996de775ee66eb9f2a3215366c28e',
 '92fd861400aeab66618bc854744cfdd6b6fe551a3889f50d9ef05c544e642429',
 '5c91b2c49b2e9931e2ed6789d37f7c80cced7e4b8b5720d0062d3e748ff9e5c3']
def run(args):
    subprocess.run([str(x) for x in args],check=True,cwd=out,timeout=100)
for v,tag in enumerate(('4.4.3','4.5.2','2025.12.5','2026.6.2','2026.12.2')):
    src=out/(tag+'-msp_shared.c')
    endpoint=f'https://raw.githubusercontent.com/betaflight/betaflight/{tag}/src/main/telemetry/msp_shared.c'
    if not src.exists():
        if not opts.fetch: raise SystemExit('Missing '+str(src)+'; run again with --fetch or supply '+endpoint)
        data=urlopen(endpoint,timeout=30).read()
    else:data=src.read_bytes()
    if hashlib.sha256(data).hexdigest()!=pins[v//2]:
        raise ValueError('Upstream source does not match pin: '+tag)
    if not src.exists():src.write_bytes(data)
    for h in re.findall(r'#include "([^"]+)"',data.decode()):
        path=stub/h
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_text('/* Test adapter supplied by -include */\n',encoding='ascii')
    size=320 if v<2 else 512
    obj=out/(tag+'.o')
    exe=out/('interop-'+tag+('.exe' if os.name=='nt' else ''))
    run([os.environ.get('CC','gcc'),'-std=c11','-O2','-Wall','-I',stub,
        '-include',root/'rc-tests/interop_adapter.h','-DMSP_TLM_INBUF_SIZE=192',
        '-DMSP_TLM_OUTBUF_SIZE='+str(size),'-c',src,'-o',obj])
    run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra','-O2',
        '-DINTEROP_IN=192','-DINTEROP_OUT='+str(size),root/'rc-tests/interop.cpp',obj,'-o',exe])
    run([exe,v+45])
