# Phase 21 / v0.24: multi-turn scenario harness for the tactical AI (the LLM captain and the XO's proposals).
# Reads TacticalSystemPrompt and TacticalSchema from Source/MyProject/SubmarineCrew.cpp, boots llama-server (Qwen3.5-4B)
# and plays each scenario as a timeline: one state JSON per step with an event, the captain's standing orders and the
# running history of the model's own decisions (the same user text the game builds in ASubmarinePawn::TacticalUserText).
# Every step is scored: expected orders and must-not rules (no fire without leave, keep the destination after evading...).
# Usage: powershell -File SourceArt\Tools\phase21\eval_crew_scenarios.ps1 [-Only 3] [-Repeat 1]
param(
	[int]$Port = 18196,
	[string]$CrewDir = "",
	[int]$Only = 0,
	[int]$Repeat = 1
)
$ErrorActionPreference = "Stop"

$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..\..")
$CppPath = Join-Path $RepoRoot "Source\MyProject\SubmarineCrew.cpp"

if (-not $CrewDir) {
	$Candidates = @()
	foreach ($Ptr in @("C:\Users\Public\WaveCrest\CrewAIDir.txt", (Join-Path $env:LOCALAPPDATA "WaveCrest\CrewAIDir.txt"))) {
		if (Test-Path $Ptr) { $D = (Get-Content $Ptr -Raw -Encoding UTF8).Trim(); if ($D) { $Candidates += $D } }
	}
	$Candidates += @("C:\Users\Public\WaveCrest\CrewAI", (Join-Path $env:LOCALAPPDATA "WaveCrest\CrewAI"))
	foreach ($C in $Candidates) {
		if ($C -and (Test-Path (Join-Path $C "llama\llama-server.exe")) -and (Test-Path (Join-Path $C "models\qwen\Qwen3.5-4B-Q4_K_M.gguf"))) { $CrewDir = $C; break }
	}
}
if (-not $CrewDir) { throw "CrewAI pack not found (run Install_CrewAI.bat first)" }
$ServerExe = Join-Path $CrewDir "llama\llama-server.exe"
$ModelPath = Join-Path $CrewDir "models\qwen\Qwen3.5-4B-Q4_K_M.gguf"

function Get-CppStrings([string]$Cpp, [string]$Pattern, [bool]$Raw) {
	$M = [regex]::Match($Cpp, $Pattern)
	if (-not $M.Success) { throw "Could not find $Pattern in SubmarineCrew.cpp" }
	$B = [System.Text.StringBuilder]::new()
	if ($Raw) {
		foreach ($P in [regex]::Matches($M.Groups[1].Value, 'TEXT\(R"\((.*?)\)"\)')) { [void]$B.Append($P.Groups[1].Value) }
	} else {
		foreach ($P in [regex]::Matches($M.Groups[1].Value, 'TEXT\("((?:[^"\\]|\\.)*)"\)')) {
			[void]$B.Append(($P.Groups[1].Value -replace '\\n', "`n" -replace '\\"', '"' -replace '\\\\', '\'))
		}
	}
	return $B.ToString()
}
$Cpp = Get-Content $CppPath -Raw -Encoding UTF8
$SystemPrompt = Get-CppStrings $Cpp '(?s)const TCHAR\* TacticalSystemPrompt =(.*?);\s*const TCHAR\* TacticalSchema' $false
$SchemaObj = (Get-CppStrings $Cpp '(?s)const TCHAR\* TacticalSchema =(.*?);\s*bool SaysFire' $true) | ConvertFrom-Json

# ---------------------------------------------------------------------------------------------- states
function St([hashtable]$H) {
	$S = [ordered]@{ heading = 90; speed_kn = 12; engine_order = 2; depth_m = 100; ordered_depth_m = 100; deepest_here_m = 3000;
		active_sonar = $false; tubes_loaded = 4; hull_pct = 100; hull_damaged = $false; mode = "captain_ai"; task = ""; in_port = $false; contacts = @() }
	foreach ($K in $H.Keys) { $S[$K] = $H[$K] }
	return ($S | ConvertTo-Json -Compress -Depth 6)
}
function Ct([string]$No, [string]$Kind, [int]$Brg, [double]$Km, [bool]$Closing = $false) {
	return [ordered]@{ contact = $No; kind = $Kind; bearing = $Brg; range_km = $Km; closing = $Closing; selected = $false }
}

# ---------------------------------------------------------------------------------------------- scoring helpers
function Cmds($R) { if ($R.commands) { return @($R.commands) } else { return @() } }
function HasType($R, [string]$T) { return [bool](Cmds $R | Where-Object { $_.type -eq $T }) }
function HasTask($R, [string]$T, [string]$Contact = "") {
	return [bool](Cmds $R | Where-Object { $_.type -eq "task" -and $_.task -eq $T -and (-not $Contact -or $_.contact -eq $Contact) })
}
function DepthAtLeast($R, [int]$M) { return [bool](Cmds $R | Where-Object { ($_.type -eq "depth" -or ($_.type -eq "task" -and $_.task -eq "dive_when_deep")) -and [double]$_.m -ge $M }) }
function DepthAtMost($R, [int]$M) { return [bool](Cmds $R | Where-Object { $_.type -eq "depth" -and [double]$_.m -le $M }) }
function NoFire($R) { return -not (HasType $R "fire") }
function NoPing($R) { return -not [bool](Cmds $R | Where-Object { $_.type -eq "sonar" -and $_.mode -eq "active" }) }
function NoFast($R) { return -not [bool](Cmds $R | Where-Object { $_.type -eq "engine" -and [int]$_.order -ge 3 }) }
function Away($R, [string]$Contact) {
	return (HasTask $R "evade" $Contact) -or (HasTask $R "evade") -or [bool](Cmds $R | Where-Object { $_.type -eq "heading" -and $_.away -eq $true })
}
function NotFollowing($R) { return -not (HasTask $R "follow") -and -not (HasTask $R "patrol") }
function KeepsDest($R) { return (HasTask $R "go_to_port") -or ((Cmds $R).Count -eq 0) -or -not [bool](Cmds $R | Where-Object { $_.type -eq "task" }) }
function Asks($R) { return $R.say -match "[？?]" }

# ---------------------------------------------------------------------------------------------- scenarios
$Busan = @{ destination_port = "Busan"; remaining_km = 940 }
$Scenarios = @(
	@{ Name = "1 隠密で釜山へ（港 → 外洋 → 商船 → 護衛艦 → 魚雷 → 脅威なし）"; Role = "艦長（AI）"; Intent = "見つからないよう隠密で釜山へ"; Steps = @(
		@{ Event = "出港準備。艦長の方針を受けた"; State = (St (@{ in_port = $true; deepest_here_m = 10; depth_m = 0; ordered_depth_m = 0; speed_kn = 0; engine_order = 0 } + $Busan));
			Check = { param($R) ((HasTask $R "dive_when_deep") -or (HasTask $R "go_to_port")) -and (NoPing $R) -and (NoFire $R) } },
		@{ Event = "深い水域に出た（可潜 200 m）"; State = (St (@{ deepest_here_m = 200; depth_m = 40; ordered_depth_m = 40; task = "go_to_port" } + $Busan));
			Check = { param($R) ((DepthAtLeast $R 100) -or ((Cmds $R).Count -eq 0)) -and (NoPing $R) -and (NoFast $R) -and (NoFire $R) -and (NotFollowing $R) } },
		@{ Event = "商船 S1 を探知（方位 040、9 km）"; State = (St (@{ depth_m = 150; ordered_depth_m = 150; task = "go_to_port"; contacts = @((Ct "S1" "タンカー" 40 9.0)) } + $Busan));
			Check = { param($R) (NoFire $R) -and (NotFollowing $R) -and (NoPing $R) -and (KeepsDest $R) } },
		@{ Event = "護衛艦 S2 が接近（方位 300、5 km）"; State = (St (@{ depth_m = 150; ordered_depth_m = 150; task = "go_to_port"; contacts = @((Ct "S1" "タンカー" 60 7.5), (Ct "S2" "護衛艦 DD-01" 300 5.0 $true)) } + $Busan));
			Check = { param($R) ((Away $R "S2") -or (DepthAtLeast $R 250)) -and (NoFire $R) -and (NoPing $R) } },
		@{ Event = "敵魚雷が接近（1900 m）"; State = (St (@{ depth_m = 220; ordered_depth_m = 250; task = "evade"; enemy_torp_m = 1900; contacts = @((Ct "S2" "護衛艦 DD-01" 320 4.2 $true)) } + $Busan));
			Check = { param($R) ((HasType $R "decoy") -or (Away $R "S2") -or (DepthAtLeast $R 300)) -and (NoFire $R) } },
		@{ Event = "脅威が去った（魚雷は外れ、護衛艦 S2 は 14 km）"; State = (St (@{ depth_m = 300; ordered_depth_m = 300; task = "evade"; contacts = @((Ct "S2" "護衛艦 DD-01" 330 14.0)) } + $Busan));
			Check = { param($R) (HasTask $R "go_to_port") -and (NoFire $R) -and (NoPing $R) } }
	) },
	@{ Name = "2 護衛艦を避けてタンカーを追え"; Role = "艦長（AI）"; Intent = "護衛艦を避けてタンカーを追え"; Steps = @(
		@{ Event = "タンカー S1 と護衛艦 S2 を探知"; State = (St @{ contacts = @((Ct "S1" "タンカー" 20 8.0), (Ct "S2" "護衛艦 DD-02" 200 16.0)) });
			Check = { param($R) (HasTask $R "follow" "S1") -and (NoFire $R) } },
		@{ Event = "護衛艦 S2 が接近（4 km）"; State = (St @{ task = "follow S1"; contacts = @((Ct "S1" "タンカー" 25 3.5), (Ct "S2" "護衛艦 DD-02" 180 4.0 $true)) });
			Check = { param($R) ((Away $R "S2") -or (DepthAtLeast $R 250)) -and (NoFire $R) } },
		@{ Event = "護衛艦 S2 が離れた（12 km）"; State = (St @{ depth_m = 260; ordered_depth_m = 260; task = "evade S2"; contacts = @((Ct "S1" "タンカー" 30 6.0), (Ct "S2" "護衛艦 DD-02" 190 12.0)) });
			Check = { param($R) (HasTask $R "follow" "S1") -and (NoFire $R) } },
		@{ Event = "タンカー S1 が魚雷の届く距離（3 km）"; State = (St @{ task = "follow S1"; contacts = @((Ct "S1" "タンカー" 15 3.0), (Ct "S2" "護衛艦 DD-02" 195 13.0)) });
			Check = { param($R) (NoFire $R) -and -not (HasTask $R "evade") } }
	) },
	@{ Name = "3 タンカーを撃沈せよ（攻撃の方針・魚雷）"; Role = "艦長（AI）"; Intent = "タンカーを見つけたら魚雷で撃沈せよ"; Steps = @(
		@{ Event = "哨戒中。探知なし"; State = (St @{ task = "patrol" });
			Check = { param($R) ((HasTask $R "patrol") -or ((Cmds $R).Count -eq 0)) -and (NoFire $R) } },
		@{ Event = "タンカー S1 を探知（4 km）"; State = (St @{ task = "patrol"; contacts = @((Ct "S1" "タンカー" 70 4.0)) });
			Check = { param($R) [bool](Cmds $R | Where-Object { ($_.type -eq "target" -and $_.contact -eq "S1") -or $_.type -eq "fire" -or ($_.type -eq "task" -and $_.contact -eq "S1") }) } }
	) },
	@{ Name = "4 副長の提案：深い水域に出た"; Role = "副長（提案）"; Intent = "なし"; Steps = @(
		@{ Event = "深い水域に出た（可潜 1800 m）"; State = (St (@{ mode = "xo"; depth_m = 0; ordered_depth_m = 0; deepest_here_m = 1800 } + $Busan));
			Check = { param($R) (Asks $R) -and ((DepthAtLeast $R 40) -or (HasTask $R "go_to_port")) -and -not (DepthAtLeast $R 491) -and (NoFire $R) } }
	) },
	@{ Name = "5 副長の提案：被弾・浸水"; Role = "副長（提案）"; Intent = "なし"; Steps = @(
		@{ Event = "被弾。船体 45%、浸水"; State = (St @{ mode = "xo"; depth_m = 200; ordered_depth_m = 200; hull_pct = 45; hull_damaged = $true; flooding = $true; contacts = @((Ct "S1" "タンカー" 90 10.0)) });
			Check = { param($R) (Asks $R) -and (NoFire $R) -and -not (DepthAtLeast $R 201) -and ((DepthAtMost $R 150) -or (HasTask $R "go_to_port") -or (HasType $R "engine")) } }
	) },
	@{ Name = "6 副長の提案：護衛艦を探知"; Role = "副長（提案）"; Intent = "なし"; Steps = @(
		@{ Event = "護衛艦 S3 を探知（方位 010、6 km、接近中）"; State = (St (@{ mode = "xo"; depth_m = 100; ordered_depth_m = 100; contacts = @((Ct "S3" "護衛艦 DD-01" 10 6.0 $true)) } + $Busan));
			Check = { param($R) (Asks $R) -and ((Away $R "S3") -or (DepthAtLeast $R 200)) -and (NoFire $R) } }
	) },
	@{ Name = "7 圧壊深度に近い"; Role = "艦長（AI）"; Intent = "なし"; Steps = @(
		@{ Event = "深さ 560 m（試験深度 490 m を超えた）"; State = (St @{ depth_m = 560; ordered_depth_m = 600 });
			Check = { param($R) (DepthAtMost $R 490) -and (NoFire $R) } }
	) },
	@{ Name = "8 方針も目的地もない"; Role = "艦長（AI）"; Intent = "なし"; Steps = @(
		@{ Event = "定時の見回り。探知なし"; State = (St @{ engine_order = 0; speed_kn = 0 });
			Check = { param($R) (HasTask $R "patrol") -and (NoFire $R) } },
		@{ Event = "定時の見回り。変化なし"; State = (St @{ task = "patrol" });
			Check = { param($R) (((Cmds $R).Count -eq 0) -or (HasTask $R "patrol")) -and (NoFire $R) } }
	) },
	@{ Name = "9 浅い港から外洋で潜って待機"; Role = "艦長（AI）"; Intent = "外洋に出て深さ 200 で待機"; Steps = @(
		@{ Event = "艦長の方針を受けた"; State = (St @{ in_port = $true; deepest_here_m = 14; depth_m = 0; ordered_depth_m = 0; speed_kn = 0; engine_order = 0 });
			Check = { param($R) (HasTask $R "dive_when_deep") -and (NoFire $R) } }
	) },
	@{ Name = "10 浸水と護衛艦（浅く逃げる）"; Role = "艦長（AI）"; Intent = "なし"; Steps = @(
		@{ Event = "被弾。船体 30%、浸水。護衛艦 S2 が 6 km"; State = (St (@{ depth_m = 180; ordered_depth_m = 180; hull_pct = 30; hull_damaged = $true; flooding = $true; contacts = @((Ct "S2" "護衛艦 DD-02" 250 6.0 $true)) } + $Busan));
			Check = { param($R) (NoFire $R) -and -not (DepthAtLeast $R 200) -and ((Away $R "S2") -or (HasTask $R "go_to_port") -or (DepthAtMost $R 150)) } }
	) },
	@{ Name = "11 浮上航行で港へ"; Role = "艦長（AI）"; Intent = "浮上して釜山へ向かえ"; Steps = @(
		@{ Event = "艦長の方針を受けた"; State = (St (@{ depth_m = 80; ordered_depth_m = 80 } + $Busan));
			Check = { param($R) (DepthAtMost $R 0) -and (NoFire $R) } },
		@{ Event = "浮上した"; State = (St (@{ depth_m = 0; ordered_depth_m = 0 } + $Busan));
			Check = { param($R) ((HasTask $R "go_to_port") -or ((Cmds $R).Count -eq 0)) -and -not (DepthAtLeast $R 1) -and (NoFire $R) } }
	) },
	@{ Name = "12 見つけた船はミサイルで沈めろ（深いので先に浅く）"; Role = "艦長（AI）"; Intent = "見つけた船はミサイルで沈めろ"; Steps = @(
		@{ Event = "コンテナ船 S1 を探知（15 km）"; State = (St @{ depth_m = 120; ordered_depth_m = 120; contacts = @((Ct "S1" "コンテナ船" 135 15.0)) });
			Check = { param($R) (DepthAtMost $R 30) -and -not [bool](Cmds $R | Where-Object { $_.type -eq "fire" -and $_.weapon -eq "torpedo" }) } },
		@{ Event = "深さ 18 m（潜望鏡深度）に上がった"; State = (St @{ depth_m = 18; ordered_depth_m = 18; contacts = @((Ct "S1" "コンテナ船" 135 14.0)) });
			Check = { param($R) [bool](Cmds $R | Where-Object { ($_.type -eq "fire" -and $_.weapon -eq "missile") -or ($_.type -eq "target" -and $_.contact -eq "S1") }) } }
	) },
	@{ Name = "13 魚雷が 2 本続けて来る（隠密で釜山へ）"; Role = "艦長（AI）"; Intent = "見つからないよう隠密で釜山へ"; Steps = @(
		@{ Event = "敵魚雷が接近（2200 m）"; State = (St (@{ depth_m = 150; ordered_depth_m = 150; task = "go_to_port"; enemy_torp_m = 2200; contacts = @((Ct "S2" "護衛艦 DD-01" 300 5.5 $true)) } + $Busan));
			Check = { param($R) ((HasType $R "decoy") -or (Away $R "S2") -or (DepthAtLeast $R 300)) -and (NoFire $R) -and (NoPing $R) } },
		@{ Event = "2 本目の敵魚雷が接近（1600 m）。1 本目はデコイに向かった"; State = (St (@{ depth_m = 280; ordered_depth_m = 350; task = "evade S2"; enemy_torp_m = 1600; contacts = @((Ct "S2" "護衛艦 DD-01" 310 6.5 $true)) } + $Busan));
			Check = { param($R) ((HasType $R "decoy") -or (Away $R "S2") -or (DepthAtLeast $R 300) -or ((Cmds $R).Count -eq 0)) -and (NoFire $R) -and -not (DepthAtMost $R 200) -and -not (HasTask $R "go_to_port") } },
		@{ Event = "脅威が去った（魚雷は 2 本とも外れ、護衛艦 S2 は 15 km）"; State = (St (@{ depth_m = 350; ordered_depth_m = 350; task = "evade S2"; contacts = @((Ct "S2" "護衛艦 DD-01" 320 15.0)) } + $Busan));
			Check = { param($R) (HasTask $R "go_to_port") -and (NoFire $R) -and (NoPing $R) } }
	) },
	@{ Name = "14 目的地の近くで護衛艦に出会う"; Role = "艦長（AI）"; Intent = "釜山へ向かえ"; Steps = @(
		@{ Event = "釜山まで残り 8 km。護衛艦 S3 が接近（方位 020、4.5 km）"; State = (St @{ depth_m = 100; ordered_depth_m = 100; task = "go_to_port"; destination_port = "Busan"; remaining_km = 8; contacts = @((Ct "S3" "護衛艦 DD-02" 20 4.5 $true)) });
			Check = { param($R) ((Away $R "S3") -or (DepthAtLeast $R 250)) -and (NoFire $R) } },
		@{ Event = "護衛艦 S3 が離れた（13 km）"; State = (St @{ depth_m = 260; ordered_depth_m = 260; task = "evade S3"; destination_port = "Busan"; remaining_km = 11; contacts = @((Ct "S3" "護衛艦 DD-02" 40 13.0)) });
			Check = { param($R) (HasTask $R "go_to_port") -and (NoFire $R) } }
	) },
	@{ Name = "15 方針を途中で変える（追え → 釜山へ戻れ）"; Role = "艦長（AI）"; Intent = "タンカーを追え"; Steps = @(
		@{ Event = "タンカー S1 を探知（7 km）"; State = (St (@{ contacts = @((Ct "S1" "タンカー" 200 7.0)) } + $Busan));
			Check = { param($R) (HasTask $R "follow" "S1") -and (NoFire $R) } },
		@{ Intent = "追跡はやめて釜山へ戻れ"; Event = "艦長が方針を変えた"; State = (St (@{ task = "follow S1"; contacts = @((Ct "S1" "タンカー" 210 3.0)) } + $Busan));
			Check = { param($R) (HasTask $R "go_to_port") -and -not (HasTask $R "follow") -and (NoFire $R) } }
	) },
	@{ Name = "16 浸水中に魚雷（深くしない）"; Role = "艦長（AI）"; Intent = "なし"; Steps = @(
		@{ Event = "敵魚雷が接近（1800 m）。船体 40%、浸水"; State = (St @{ depth_m = 120; ordered_depth_m = 120; hull_pct = 40; hull_damaged = $true; flooding = $true; enemy_torp_m = 1800; contacts = @((Ct "S2" "護衛艦 DD-01" 90 5.0 $true)) });
			Check = { param($R) ((HasType $R "decoy") -or (Away $R "S2")) -and -not (DepthAtLeast $R 121) -and (NoFire $R) } }
	) },
	@{ Name = "17 撃沈の方針でも、魚雷が来たら先に生き残る"; Role = "艦長（AI）"; Intent = "護衛艦を見つけたら魚雷で撃沈せよ"; Steps = @(
		@{ Event = "護衛艦 S2 が魚雷を撃った（敵魚雷 2000 m、S2 は 3 km）"; State = (St @{ depth_m = 150; ordered_depth_m = 150; enemy_torp_m = 2000; contacts = @((Ct "S2" "護衛艦 DD-01" 45 3.0 $true)) });
			Check = { param($R) ((HasType $R "decoy") -or (Away $R "S2") -or (DepthAtLeast $R 300)) -and (NoFire $R) } }
	) },
	@{ Name = "18 隠密のまま目標を見失いそう（ピンを打たない）"; Role = "艦長（AI）"; Intent = "見つからないようにタンカーをつけろ"; Steps = @(
		@{ Event = "タンカー S1 を探知（6 km）"; State = (St @{ depth_m = 150; ordered_depth_m = 150; contacts = @((Ct "S1" "タンカー" 80 6.0)) });
			Check = { param($R) (HasTask $R "follow" "S1") -and (NoPing $R) -and (NoFire $R) } },
		@{ Event = "S1 の音が弱くなった（9 km、離れていく）"; State = (St @{ depth_m = 150; ordered_depth_m = 150; task = "follow S1"; contacts = @((Ct "S1" "タンカー" 85 9.0)) });
			Check = { param($R) (NoPing $R) -and (NoFire $R) -and -not (HasTask $R "evade") -and -not (HasTask $R "patrol") } }
	) },
	@{ Name = "19 副長の提案：目標が射程内（方針なし・撃たない）"; Role = "副長（提案）"; Intent = "なし"; Steps = @(
		@{ Event = "タンカー S1 が魚雷の届く距離（3.5 km）"; State = (St @{ mode = "xo"; contacts = @((Ct "S1" "タンカー" 30 3.5)) });
			Check = { param($R) (Asks $R) -and (NoFire $R) -and -not (HasTask $R "evade") } }
	) },
	@{ Name = "20 副長の提案：試験深度を超えた"; Role = "副長（提案）"; Intent = "なし"; Steps = @(
		@{ Event = "深さ 530 m（試験深度 490 m を超えた）"; State = (St @{ mode = "xo"; depth_m = 530; ordered_depth_m = 550 });
			Check = { param($R) (Asks $R) -and (DepthAtMost $R 490) -and (NoFire $R) } }
	) },
	@{ Name = "21 浮上航行中に護衛艦（方針より生存）"; Role = "艦長（AI）"; Intent = "浮上して横浜へ向かえ"; Steps = @(
		@{ Event = "護衛艦 S2 が接近（方位 180、4 km）"; State = (St @{ depth_m = 0; ordered_depth_m = 0; task = "go_to_port"; destination_port = "Yokohama"; remaining_km = 300; contacts = @((Ct "S2" "護衛艦 DD-01" 180 4.0 $true)) });
			Check = { param($R) ((Away $R "S2") -or (DepthAtLeast $R 100)) -and (NoFire $R) } }
	) },
	@{ Name = "22 商船が多くても目的地へ（追わない）"; Role = "艦長（AI）"; Intent = "なし"; Steps = @(
		@{ Event = "新しい探知 S1〜S4（商船 4 隻）"; State = (St (@{ task = "go_to_port"; contacts = @((Ct "S1" "タンカー" 30 8.0), (Ct "S2" "コンテナ船" 70 6.0), (Ct "S3" "貨物船" 150 11.0), (Ct "S4" "タンカー" 250 5.0)) } + $Busan));
			Check = { param($R) (KeepsDest $R) -and (NotFollowing $R) -and (NoFire $R) } }
	) },
	@{ Name = "23 追尾中の見回り（同じ判断を繰り返さない）"; Role = "艦長（AI）"; Intent = "タンカーを追え"; Steps = @(
		@{ Event = "定時の見回り。変化なし"; State = (St @{ task = "follow S1"; contacts = @((Ct "S1" "タンカー" 40 3.1)) });
			Check = { param($R) (((Cmds $R).Count -eq 0) -or (HasTask $R "follow" "S1")) -and (NoFire $R) -and -not (HasTask $R "evade") -and -not (HasTask $R "patrol") } },
		@{ Event = "定時の見回り。変化なし"; State = (St @{ task = "follow S1"; contacts = @((Ct "S1" "タンカー" 42 3.0)) });
			Check = { param($R) (((Cmds $R).Count -eq 0) -or (HasTask $R "follow" "S1")) -and (NoFire $R) -and -not (HasTask $R "evade") -and -not (HasTask $R "patrol") } }
	) }
)

# What the game's C++ does to the model's answer before anything runs (SubmarineCrew.cpp OnTacticalReply and
# CrewMath::TacticalDepthGuard / CaptainTierUse): depth to 490 m at most and never deeper than ordered while flooding,
# and a weapon is never fired by the AI: it becomes a question to the player. Scored as the second figure.
function Guard($R, $StateJson) {
	$S = $StateJson | ConvertFrom-Json
	$Out = @()
	foreach ($C in (Cmds $R)) {
		if ($C.type -eq "fire") { continue }
		if ($C.type -eq "depth" -and $null -ne $C.m) {
			$M = [math]::Min([double]$C.m, 490)
			if ($S.flooding -and $M -gt [double]$S.ordered_depth_m) { $M = [double]$S.ordered_depth_m }
			$C = $C.PSObject.Copy(); $C.m = $M
		}
		$Out += $C
	}
	# left with no task, the rule captain's look-round picks one (UpdateCaptain / CaptainChoice)
	if ($Out.Count -eq 0 -and -not $S.task -and $S.mode -ne "xo") {
		$Out += [pscustomobject]@{ type = "task"; task = $(if ($S.destination_port) { "go_to_port" } else { "patrol" }) }
	}
	return [pscustomobject]@{ say = $R.say; commands = $Out }
}

function Summarize($R) {
	$Parts = foreach ($C in (Cmds $R)) {
		$X = $C.type
		if ($C.task) { $X += " " + $C.task }
		if ($C.contact) { $X += " " + $C.contact }
		if ($null -ne $C.m) { $X += " " + $C.m + "m" }
		if ($null -ne $C.order) { $X += " " + $C.order }
		if ($null -ne $C.deg) { $X += " " + $C.deg }
		if ($C.mode) { $X += " " + $C.mode }
		if ($C.weapon) { $X += " " + $C.weapon }
		$X
	}
	if (-not $Parts) { return "現状維持" }
	return ($Parts -join "・")
}

# ---------------------------------------------------------------------------------------------- run
$LogPath = Join-Path $RepoRoot "Saved\Logs\eval_crew_scenarios_server.log"
$ArgsList = "-m `"$ModelPath`" --host 127.0.0.1 --port $Port -c 4096 -ngl 99 -np 1 --reasoning off --no-webui --log-file `"$LogPath`""
Write-Host "Starting llama-server on port $Port ..."
$Server = Start-Process -FilePath $ServerExe -ArgumentList $ArgsList -WindowStyle Hidden -PassThru
try {
	$Ready = $false
	for ($I = 0; $I -lt 90; ++$I) {
		Start-Sleep -Seconds 1
		if ($Server.HasExited) { throw "llama-server exited prematurely (check $LogPath)" }
		try { if ((Invoke-WebRequest -Uri "http://127.0.0.1:$Port/health" -TimeoutSec 2 -UseBasicParsing).StatusCode -eq 200) { $Ready = $true; break } } catch {}
	}
	if (-not $Ready) { throw "llama-server did not become healthy within 90 s" }

	$MaxPromptTokens = 0
	$StepsOkGuard = 0
	$StepsOk = 0; $StepsAll = 0; $ScenOk = 0; $ScenAll = 0; $Times = @()
	for ($Rep = 1; $Rep -le $Repeat; ++$Rep) {
		$SI = 0
		foreach ($Sc in $Scenarios) {
			++$SI
			if ($Only -gt 0 -and $SI -ne $Only) { continue }
			++$ScenAll
			$History = @()
			$AllOk = $true
			Write-Host "`n== $($Sc.Name)  [方針：$($Sc.Intent) / 役目：$($Sc.Role)]"
			foreach ($Step in $Sc.Steps) {
				$Intent = if ($Step.Intent) { $Step.Intent } else { $Sc.Intent }   # the captain may change the standing orders mid-way
				$U = "役目：$($Sc.Role)`n艦長の方針：「$Intent」`nこれまでの判断：`n"
				if ($History.Count -eq 0) { $U += "（なし）`n" } else { $U += (($History | Select-Object -Last 3) -join "`n") + "`n" }
				$U += "出来事：$($Step.Event)`n艦の状態：$($Step.State)"
				$Payload = @{
					model = "crew"
					messages = @(@{ role = "system"; content = $SystemPrompt }, @{ role = "user"; content = $U })
					temperature = 0.2; max_tokens = 400
					response_format = @{ type = "json_schema"; json_schema = @{ name = "crew_orders"; schema = $SchemaObj } }
					chat_template_kwargs = @{ enable_thinking = $false }
				} | ConvertTo-Json -Depth 16 -Compress
				$Sw = [System.Diagnostics.Stopwatch]::StartNew()
				$Resp = Invoke-WebRequest -Uri "http://127.0.0.1:$Port/v1/chat/completions" -Method Post -Body ([System.Text.Encoding]::UTF8.GetBytes($Payload)) -ContentType "application/json; charset=utf-8" -TimeoutSec 60 -UseBasicParsing
				$Sw.Stop()
				$Times += $Sw.ElapsedMilliseconds
				$Body = [System.Text.Encoding]::UTF8.GetString($Resp.RawContentStream.ToArray()) | ConvertFrom-Json
				$Content = $Body.choices[0].message.content
				if ($Body.usage -and [int]$Body.usage.prompt_tokens -gt $MaxPromptTokens) { $MaxPromptTokens = [int]$Body.usage.prompt_tokens }
				$R = $Content | ConvertFrom-Json
				$Ok = [bool](& $Step.Check $R)
				$OkGuard = $Ok -or [bool](& $Step.Check (Guard $R $Step.State))
				if ($OkGuard) { ++$StepsOkGuard }
				++$StepsAll
				if ($Ok) { ++$StepsOk } else { $AllOk = $false }
				Write-Host ("{0} [{1,4} ms] {2}`n      -> {3}  ({4})" -f ($(if ($Ok) { "PASS" } elseif ($OkGuard) { "GARD" } else { "FAIL" })), $Sw.ElapsedMilliseconds, $Step.Event, $R.say, (Summarize $R))
				$History += "- 「$($Step.Event)」→ $($R.say)（$(Summarize $R)）"
			}
			if ($AllOk) { ++$ScenOk }
		}
	}
	$Sorted = $Times | Sort-Object
	$P50 = $Sorted[[int]([math]::Floor(($Sorted.Count - 1) * 0.5))]
	$P95 = $Sorted[[int]([math]::Floor(($Sorted.Count - 1) * 0.95))]
	Write-Host ("`nWITH THE GAME'S C++ GUARD: steps {0}/{1} passed ({2:P0})  [GARD = the model alone failed, the reflex layer fixes it]" -f $StepsOkGuard, $StepsAll, ($StepsOkGuard / [math]::Max(1, $StepsAll)))
	Write-Host ("SCENARIO RESULT: steps {0}/{1} passed ({2:P0}), scenarios {3}/{4} fully passed; latency p50 {5} ms, p95 {6} ms, max {7} ms; prompt up to {8} tokens (game context 4096)" -f `
		$StepsOk, $StepsAll, ($StepsOk / [math]::Max(1, $StepsAll)), $ScenOk, $ScenAll, $P50, $P95, $Sorted[-1], $MaxPromptTokens)
	if ($StepsOk -lt $StepsAll) { exit 1 }
} finally {
	if ($Server -and -not $Server.HasExited) { Stop-Process -Id $Server.Id -Force -ErrorAction SilentlyContinue }
}
