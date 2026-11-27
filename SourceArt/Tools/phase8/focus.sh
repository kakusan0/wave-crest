#!/bin/sh
cd "C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
W=$(sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Windows '{"action":"list"}')
case "$W" in *"メッセージ"*) sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Windows '{"action":"close","index":1}' > /dev/null;; esac
sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Click '{"ref":"sp4"}' > /dev/null
sleep 0.5
for k in "$@"; do sh ue.sh call SlateInspectorToolset.SlateInspectorToolset PressKey "{\"key\":\"$k\"}" > /dev/null; sleep 1.0; done
