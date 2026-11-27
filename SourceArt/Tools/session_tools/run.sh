#!/bin/sh
# usage: run.sh script.py  -> runs it through ProgrammaticToolset
S="C:/UnrealProjects/MyProject/SourceArt/Tools/session_tools"
cd "$S" && uv run --no-project -q python -I -c "
import json,sys; s=open(sys.argv[1],encoding='utf-8').read(); json.dump({'script':s}, open(sys.argv[1]+'.json','w',encoding='utf-8'), ensure_ascii=False)" "$1" && sh ue.sh call editor_toolset.toolsets.programmatic.ProgrammaticToolset execute_tool_script "$1.json"
