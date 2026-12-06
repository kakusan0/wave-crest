# Installer I-b (2026-12-06): a development copy of the AI crew pack, laid out like the real one, made of directory
# junctions to what is already on this PC (nothing is copied or downloaded). Editor runs read it through
# DefaultEditor.ini [CrewAI] PackDir; a packaged build can use it with -CrewAIDir=D:\CrewAIPack.
#   powershell -File SourceArt/Tools/installer/make_dev_pack.ps1
param([string]$Pack = "D:\CrewAIPack")
$links = [ordered]@{
    "llama"          = (Split-Path (Get-Command llama-server.exe -ErrorAction SilentlyContinue).Source)
    "whisper"        = "D:\tools\whisper.cpp\bin"            # holds Release\, as the official zip does
    "aivis"          = "D:\tools\AivisSpeech-Engine"         # holds Windows-x64\, as the official 7z does
    "models\qwen"    = "D:\models\Qwen3.5-4B"
    "models\whisper" = "D:\models\whisper"
    "models\voices"  = "D:\models\aivis"
}
New-Item -ItemType Directory -Force "$Pack\models" | Out-Null
foreach ($k in $links.Keys) {
    $to = $links[$k]; $at = Join-Path $Pack $k
    if (-not $to -or -not (Test-Path $to)) { "skip $k (no $to)"; continue }
    if (Test-Path $at) { "have $k"; continue }
    New-Item -ItemType Junction -Path $at -Target $to | Out-Null
    "$k -> $to"
}
