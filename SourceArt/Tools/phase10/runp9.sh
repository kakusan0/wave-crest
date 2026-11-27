#!/bin/sh
# usage: runp9.sh "Fn1,Fn2,..."
S="C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
cd "$S"
L=$(echo "$1" | sed 's/,/", "/g')
{ echo "P9ONLY = [\"$L\"]"; cat ship_fns.py p9fns.py; } > p9run.py
sh runlib.sh p9run.py
