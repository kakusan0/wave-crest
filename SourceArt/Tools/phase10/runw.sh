#!/bin/sh
S="C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
cd "$S" && cat dsllib.py wlib.py "$1" > "_$1" && sh run.sh "_$1" | uv run --no-project -q python -I -c "
import json,sys
sys.stdout.reconfigure(encoding='utf-8',errors='replace')
t=sys.stdin.read()
try:
    r=json.loads(json.loads(t)['returnValue'])
    for k,v in r.items(): print('==',k,'=>',str(v)[:2500])
except Exception: print(t[:5000])
"
