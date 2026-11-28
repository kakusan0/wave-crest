param(
    [switch]$Package,
    [switch]$SkipBlender,
    [string]$BlenderExe = "D:\software\steamapps\common\Blender\blender.exe",
    [string]$UE5Dir = "C:\Program Files\Epic Games\UE_5.8"
)

$ErrorActionPreference = "Stop"

$ProjectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
$UProject = Join-Path $ProjectRoot "MyProject.uproject"
$BuildBat = Join-Path $UE5Dir "Engine\Build\BatchFiles\Build.bat"
$RunUatBat = Join-Path $UE5Dir "Engine\Build\BatchFiles\RunUAT.bat"
$EditorCmd = Join-Path $UE5Dir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$BlenderScript = Join-Path $ProjectRoot "SourceArt\Tools\build_harbour_styles.py"
$ImportScript = Join-Path $ProjectRoot "SourceArt\Tools\phase18\p18_import_harbours.py"
$PackagedDir = Join-Path $ProjectRoot "Packaged"

Write-Host "=== WAVE CREST Phase 18 (港の見た目＋VFX) ビルド＆インポート ===" -ForegroundColor Cyan
Write-Host "ProjectRoot: $ProjectRoot"

$running = Get-Process -Name "UnrealEditor", "CrashReportClientEditor" -ErrorAction SilentlyContinue
if ($running) {
    Write-Host "UnrealEditor / CrashReportClientEditor を終了しています..." -ForegroundColor Yellow
    $running | ForEach-Object { $_.CloseMainWindow() | Out-Null }
    Start-Sleep -Seconds 3
    Get-Process -Name "UnrealEditor", "CrashReportClientEditor" -ErrorAction SilentlyContinue | Stop-Process -Force
}

if (-not $SkipBlender) {
    Write-Host "`n[1/3] Blender で 5 種類の港メッシュ (25 FBX) を生成中..." -ForegroundColor Green
    if (-not (Test-Path $BlenderExe)) {
        throw "Blender が見つかりません: $BlenderExe (-BlenderExe でパスを指定できます)"
    }
    & $BlenderExe -b --factory-startup --python $BlenderScript
    if ($LASTEXITCODE -ne 0) { throw "Blender の実行に失敗しました (exit $LASTEXITCODE)" }
} else {
    Write-Host "`n[1/3] Blender 生成をスキップしました (-SkipBlender)" -ForegroundColor Yellow
}

Write-Host "`n[2/3] UE 5.8 C++ (MyProjectEditor) をビルド中..." -ForegroundColor Green
& $BuildBat MyProjectEditor Win64 Development "-Project=$UProject" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "C++ ビルドに失敗しました (exit $LASTEXITCODE)" }

Write-Host "`n[3/3] UE 5.8 コマンドレットで港メッシュを /Game/CruiseShip/Meshes/Harbours へ取り込み中..." -ForegroundColor Green
& $EditorCmd $UProject -run=pythonscript "-script=$ImportScript" -unattended -nosplash -nop4
if ($LASTEXITCODE -ne 0) { throw "UE コマンドレットのインポートに失敗しました (exit $LASTEXITCODE)" }

if ($Package) {
    Write-Host "`n[Package] Shipping exe をパッケージ化中..." -ForegroundColor Green
    & $RunUatBat BuildCookRun "-project=$UProject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -archive "-archivedirectory=$PackagedDir" -utf8output -unattended
    if ($LASTEXITCODE -ne 0) { throw "パッケージ化に失敗しました (exit $LASTEXITCODE)" }
}

Write-Host "`n=== すべて完了しました ===" -ForegroundColor Cyan
