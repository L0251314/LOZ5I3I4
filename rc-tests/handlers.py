"""Build isolated, pinned Betaflight MSP case bodies, not a simulated mirror decoder.
Hardware side effects and config stores are shimmed for offline host tests only.
The extracted source and binaries are temporary local test data, not packaged.
"""
import argparse, hashlib, os, re, subprocess
from pathlib import Path
from urllib.request import urlopen

root=Path(__file__).resolve().parents[1]
out=root/'build/bf-interop'
out.mkdir(parents=True,exist_ok=True)
cli=argparse.ArgumentParser()
cli.add_argument('--fetch',action='store_true')
opts=cli.parse_args()
pins=[
    "0c6ee55bb60d54273fcc412a48dbf1b6a356c9a4c7d44d2106ae5bdc54dc025d",
    "858d7462cde9433d2572d4f52f3d02abf5974b8adfadbe249b721b116f1b003a",
    "b122c56bb2523c4cbdc9b28c1bd1bc376fc5fedb3668cdd36e8b6bb856cd062b",
    "302208ce3ec8a2ce06d20fec4efa3ffcf5ed03f964c78507cafbb179a24cc638",
    "7f28eeac65408a01e10ebf033c1771669611a3ad328203d92243209c7b8965b6"
]
tags=['4.4.3','4.5.2','2025.12.5','2026.6.2','2026.12.2']
cases=['MSP_SET_MODE_RANGE','MSP_SET_ADJUSTMENT_RANGE','MSP_SET_SERVO_CONFIGURATION',
       'MSP_SET_GPS_CONFIG','MSP_SET_ACC_TRIM','MSP_SET_MOTOR_CONFIG','MSP_SET_RX_CONFIG',
       'MSP_SET_PID','MSP_SET_PID_ADVANCED','MSP_SET_RC_TUNING','MSP_SET_FILTER_CONFIG',
       'MSP_SET_BATTERY_CONFIG','MSP_SET_VTX_CONFIG','MSP_SELECT_SETTING']
def extract(txt,name):
    m=re.search(r'^    case '+name+r':(.*?)^        break;',txt,re.M|re.S)
    if not m or re.search(r'^    case ',m.group(1),re.M):
        raise ValueError(name)
    body=m.group()
    if body.splitlines()[0].endswith('{'):
        end=re.match(r'\n    }',txt[m.end():])
        if not end: raise ValueError('missing brace '+name)
        body+=end.group()
    return body+'\n'
with (out/'bf_handlers.inc').open('w',encoding='utf-8',newline='\n') as inc:
    for api,tag in enumerate(tags,45):
        file=out/(tag+'-msp.c')
        endpoint=f'https://raw.githubusercontent.com/betaflight/betaflight/{tag}/src/main/msp/msp.c'
        if not file.exists():
            if not opts.fetch:raise SystemExit('Supply '+str(file)+' or run --fetch for '+endpoint)
            raw=urlopen(endpoint,timeout=50).read()
        else:raw=file.read_bytes()
        if hashlib.sha256(raw).hexdigest()!=pins[api-45]:raise ValueError('Upstream hash mismatch '+tag)
        if not file.exists():file.write_bytes(raw)
        txt=raw.decode()
        inc.write(f'static int accept{api}(unsigned cmd,sbuf_t* src) '+r'''{
    uint8_t value=0;
    unsigned i=0,dataSize=sbufBytesRemaining(src);
    switch(cmd){
''')
        for c in cases+(['MSP2_COMMON_SET_SERIAL_CONFIG'] if api<49 else []):
            inc.write(extract(txt,c))
        inc.write('    default: return MSP_RESULT_ERROR;\n    }\n    return 0;\n}\n')
    inc.write('static int acceptNamed(unsigned cmd,sbuf_t* src,sbuf_t* dst){switch(cmd){\n')
    for c in ['MSP2_CLI_SETTING','MSP2_CLI_SETTING_INFO']:
        inc.write(extract(txt,c))
    inc.write('    default: return MSP_RESULT_ERROR;\n    }\n    return 0;\n}\n')
exe=out/('bf_handlers'+('.exe' if os.name=='nt' else ''))
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra','-O2','-I',out,
                root/'rc-tests/handlers.cpp','-o',exe],check=True,timeout=120)
subprocess.run([exe],check=True,timeout=25)
