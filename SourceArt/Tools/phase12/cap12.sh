#!/bin/sh
# usage: cap12.sh out.png x y z pitch yaw
cd "C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
sh ue.sh call EditorToolset.EditorAppToolset CaptureViewport "{\"captureTransform\":{\"location\":{\"x\":$2,\"y\":$3,\"z\":$4},\"rotation\":{\"pitch\":$5,\"yaw\":$6,\"roll\":0},\"scale\":{\"x\":1,\"y\":1,\"z\":1}},\"annotations\":[],\"bShowUI\":false}" > _cap.json
uv run --no-project -q python -I -c "
import re,base64,sys
t=open('_cap.json',encoding='utf-8').read()
m=re.search(r'([A-Za-z0-9+/=]{10000,})',t)
open(sys.argv[1],'wb').write(base64.b64decode(m.group(1))) if m else print(t[:300])
" "$1"
