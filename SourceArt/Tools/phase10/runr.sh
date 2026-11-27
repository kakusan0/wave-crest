#!/bin/sh
S="C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
cd "$S"
L=$(echo "$1" | sed 's/,/", "/g')
if [ -z "$1" ]; then echo "RONLY = []" > rrun.py; else echo "RONLY = [\"$L\"]" > rrun.py; fi
cat route_fns.py route_eval2.py >> rrun.py
sh runw.sh rrun.py
