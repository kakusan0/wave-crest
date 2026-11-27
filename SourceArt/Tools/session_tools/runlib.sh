#!/bin/sh
# usage: runlib.sh script.py -> prepend dsllib.py and run via ProgrammaticToolset
S="C:/UnrealProjects/MyProject/SourceArt/Tools/session_tools"
cd "$S" && cat dsllib.py "$1" > "_$1" && sh run.sh "_$1" | uv run --no-project -q python -I -c "
import json,sys
sys.stdout.reconfigure(encoding='utf-8',errors='replace')
t=sys.stdin.read()
try:
    r=json.loads(json.loads(t)['returnValue'])
    for k,v in r.items(): print('==',k,'=>',str(v)[:1500])
except Exception: print(t[:4000])
"
