#!/bin/sh
# usage: run11.sh <label> <Y presses for weather> <max seconds>
cd "C:/Users/gmaki/AppData/Local/Temp/claude/d563ff5f0c61d939/0039cf71-d9ae-42ef-8347-6cd3db354c89/scratchpad"
uv run --no-project -q python -I pietest.py stop > /dev/null 2>&1; sleep 2
until timeout 20 sh ue.sh call editor_toolset.toolsets.scene.SceneTools get_current_level '{}' 2>/dev/null | grep -q "L_Harbor"; do sleep 10; done
sh ue.sh call editor_toolset.toolsets.object.ObjectTools set_properties '{"instance":{"refPath":"/Script/UnrealEd.Default__EditorPerformanceSettings"},"values":"{\"bThrottleCPUWhenNotForeground\":false}"}' > /dev/null
uv run --no-project -q python -I pietest.py stop > /dev/null 2>&1
uv run --no-project -q python -I pietest.py start > /dev/null
sleep 5
sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Snapshot '{"ref":"","maxDepth":40}' > /dev/null
sh ue.sh call SlateInspectorToolset.SlateInspectorToolset Click '{"ref":"sp4"}' > /dev/null
sleep 1
i=0; while [ $i -lt $2 ]; do sh ue.sh call SlateInspectorToolset.SlateInspectorToolset PressKey '{"key":"Y"}' > /dev/null; sleep 1; i=$((i+1)); done
sleep 6
for n in 1 2 3 4; do uv run --no-project -q python -I ensure11.py; done
uv run --no-project -q python -I rq11.py $3 10 > run11_$1.log 2>&1
tail -n 8 run11_$1.log | cut -c1-260
