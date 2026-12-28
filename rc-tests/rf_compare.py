# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the stock and RC EdgeTX CRSF frame builders and exercise the radio-side guard.
Hardware drivers, clock, getSwitch and input mixer channels are host fixtures.
The stock file is from the official d218bfefc2f8ab84aba8577e58529126fe724fa5 commit.
"""
import hashlib, subprocess, os
from pathlib import Path
td=Path(__file__).resolve().parent
src=td.parent/"mk3src/radio/src"
run=td.parent/"build/rf-regression"
run.mkdir(exist_ok=True,parents=True)
def segment(t,a,b):
    start=t.index(a)
    return t[start:t.index(b,start)]
upstream=td/"upstream-crossfire.cpp"
raw=upstream.read_bytes()
if hashlib.sha256(raw).hexdigest()!="cea0fa98e35f7f4bdc6536a8c5cc05136897dfa4eb078d672922902f7f70783c":raise SystemExit("Bad reference")
a=raw.decode()
b=(src/"pulses/crossfire.cpp").read_text(encoding="utf-8")
telemetry=(src/"telemetry/crossfire.cpp").read_text(encoding="utf-8")
def builder(t):return segment(t,"#define CROSSFIRE_CH_BITS","static void crossfireSetupMixerScheduler")
before=builder(a)
after=builder(b)
addition=segment(after, "#if defined(PCBTX16SMK3)", "      /* TODO: nChannels */")
if before!=after.replace(addition,''):raise SystemExit("Unexpected changes to upstream framing")
receive=segment(b,"static bool _checkFrameCRC","static void crossfireSendPulses")+segment(b,"static bool _lenIsSane","static void crossfireProcessFrame")
# Preserve the production mirror insertion, but leave the other upstream side effects out.
mirror=segment(telemetry,"void processCrossfireTelemetryFrame(","  if (telemetryState == TELEMETRY_INIT")+ "  ++delivered;\n}\n"
(run/'stock.inc').write_text(before,encoding='utf-8')
(run/'custom.inc').write_text(after+mirror+receive,encoding='utf-8')
exe=run/('test-crsf.exe' if os.name=='nt' else 'test-crsf')
subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-Wall','-Wextra','-O2','-static','-Wno-unused-parameter',
                '-I',str(src),'-I',str(run),str(td/'rf.cpp'),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)