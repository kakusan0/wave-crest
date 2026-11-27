#!/bin/sh
# usage: p13pie.sh <weather name> <watch secs>
cd "C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
uv run --no-project -q python -I pietest.py stop > /dev/null 2>&1; sleep 2
sh ue.sh call editor_toolset.toolsets.object.ObjectTools set_properties '{"instance":{"refPath":"/Script/UnrealEd.Default__EditorPerformanceSettings"},"values":"{\"bThrottleCPUWhenNotForeground\":false}"}' > /dev/null
uv run --no-project -q python -I pietest.py start > /dev/null
sleep 5
sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Snapshot '{"ref":"","maxDepth":40}' > /dev/null
sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Click '{"ref":"sp4"}' > /dev/null
sleep 1
uv run --no-project -q python -I p13pie.py weather "$1" 10
uv run --no-project -q python -I p13pie.py watch $2 5
