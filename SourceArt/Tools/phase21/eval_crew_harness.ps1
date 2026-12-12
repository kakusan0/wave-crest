# Phase 21 AI Crew Evaluation Harness:
# Extracts the live CrewSystemPrompt and CrewSchema from Source/MyProject/SubmarineCrew.cpp,
# boots llama-server.exe (Qwen3.5-4B-Q4_K_M.gguf), sends 20 realistic Japanese captain orders,
# and verifies JSON schema compliance, action accuracy, situational awareness, and fire-safety rules.
param(
	[int]$Port = 18195,
	[string]$CrewDir = ""
)
$ErrorActionPreference = "Stop"

$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..\..\..")
$CppPath = Join-Path $RepoRoot "Source\MyProject\SubmarineCrew.cpp"
if (-not (Test-Path $CppPath)) { throw "Cannot find $CppPath" }

# Locate CrewAI pack (same priority as CrewPaths.h: Public first, then LocalAppData)
if (-not $CrewDir) {
	$Candidates = @()
	foreach ($Ptr in @("C:\Users\Public\WaveCrest\CrewAIDir.txt", (Join-Path $env:LOCALAPPDATA "WaveCrest\CrewAIDir.txt"))) {
		if (Test-Path $Ptr) {
			$D = (Get-Content $Ptr -Raw -Encoding UTF8).Trim()
			if ($D) { $Candidates += $D }
		}
	}
	$Candidates += @("C:\Users\Public\WaveCrest\CrewAI", (Join-Path $env:LOCALAPPDATA "WaveCrest\CrewAI"))
	foreach ($C in $Candidates) {
		if ($C -and (Test-Path (Join-Path $C "llama\llama-server.exe")) -and (Test-Path (Join-Path $C "models\qwen\Qwen3.5-4B-Q4_K_M.gguf"))) {
			$CrewDir = $C
			break
		}
	}
}
if (-not $CrewDir) { throw "CrewAI pack not found (run Install_CrewAI.bat first)" }

$ServerExe = Join-Path $CrewDir "llama\llama-server.exe"
$ModelPath = Join-Path $CrewDir "models\qwen\Qwen3.5-4B-Q4_K_M.gguf"
if (-not (Test-Path $ServerExe)) { throw "Missing $ServerExe" }
if (-not (Test-Path $ModelPath)) { throw "Missing $ModelPath" }

# Extract CrewSystemPrompt and CrewSchema directly from SubmarineCrew.cpp
$Cpp = Get-Content $CppPath -Raw -Encoding UTF8
$SysMatch = [regex]::Match($Cpp, '(?s)const TCHAR\* CrewSystemPrompt =(.*?);\s*const TCHAR\* CrewSchema =')
if (-not $SysMatch.Success) { throw "Could not extract CrewSystemPrompt from SubmarineCrew.cpp" }
$SysBuilder = [System.Text.StringBuilder]::new()
foreach ($M in [regex]::Matches($SysMatch.Groups[1].Value, 'TEXT\("((?:[^"\\]|\\.)*)"\)')) {
	$Unescaped = $M.Groups[1].Value -replace '\\n', "`n" -replace '\\"', '"' -replace '\\\\', '\'
	[void]$SysBuilder.Append($Unescaped)
}
$SystemPrompt = $SysBuilder.ToString()

$SchemaMatch = [regex]::Match($Cpp, '(?s)const TCHAR\* CrewSchema =(.*?);\s*// v0.24')
if (-not $SchemaMatch.Success) { throw "Could not extract CrewSchema from SubmarineCrew.cpp" }
$SchemaBuilder = [System.Text.StringBuilder]::new()
foreach ($M in [regex]::Matches($SchemaMatch.Groups[1].Value, 'TEXT\(R"\((.*?)\)"\)')) {
	[void]$SchemaBuilder.Append($M.Groups[1].Value)
}
$SchemaObj = $SchemaBuilder.ToString() | ConvertFrom-Json

# Representative submarine states
$StateHarbourShallow = '{"heading":0,"speed_kn":0,"engine_order":0,"depth_m":0,"ordered_depth_m":0,"deepest_here_m":10,"holding_heading":false,"active_sonar":false,"tubes_loaded":4,"hull_pct":100,"hull_damaged":false,"mode":"xo","task":"","in_port":true,"contacts":[{"contact":"S1","kind":"演習標的 1","bearing":12,"selected":false}]}'
$StateOpenSeaCombat  = '{"heading":45,"speed_kn":12,"engine_order":2,"depth_m":100,"ordered_depth_m":100,"deepest_here_m":4200,"holding_heading":true,"active_sonar":true,"tubes_loaded":4,"hull_pct":78,"hull_damaged":true,"mode":"xo","task":"","in_port":false,"contacts":[{"contact":"S2","kind":"タンカー","bearing":60,"range_km":4.2,"selected":false},{"contact":"S4","kind":"護衛艦 DD-01","bearing":310,"range_km":5.8,"selected":true}]}'
$StateWithDest       = '{"heading":82,"speed_kn":15,"engine_order":2,"depth_m":100,"ordered_depth_m":100,"deepest_here_m":1800,"holding_heading":true,"active_sonar":false,"tubes_loaded":4,"hull_pct":100,"hull_damaged":false,"mode":"xo","task":"","in_port":false,"destination_port":"Busan","remaining_km":940,"contacts":[{"contact":"S2","kind":"タンカー","bearing":110,"selected":false}]}'
$StateWithCourse     = '{"heading":20,"speed_kn":12,"engine_order":2,"depth_m":100,"ordered_depth_m":100,"deepest_here_m":1800,"holding_heading":true,"set_course":82,"keeping_set_course":false,"active_sonar":false,"tubes_loaded":4,"hull_pct":100,"hull_damaged":false,"mode":"xo","task":"","in_port":false,"destination_port":"Busan","remaining_km":940,"contacts":[{"contact":"S2","kind":"タンカー","bearing":110,"selected":false}]}'
$StateTorpAlert      = '{"heading":180,"speed_kn":20,"engine_order":3,"depth_m":150,"ordered_depth_m":150,"deepest_here_m":3500,"holding_heading":true,"active_sonar":false,"tubes_loaded":3,"hull_pct":60,"hull_damaged":true,"mode":"xo","task":"","in_port":false,"enemy_torp_m":1850,"contacts":[{"contact":"S4","kind":"護衛艦 DD-01","bearing":15,"selected":true}]}'

$Cases = @(
	@{ Name="1. 潜行可能水域へ移動＆潜行（ユーザー報告文）"; State=$StateHarbourShallow; Order="潜行可能な水域まで行って、潜行して、";
		Check={ param($R) $R.commands.Count -ge 1 -and ($R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "dive_when_deep" }) } },
	@{ Name="2. 沖に出て深さ150まで潜れ"; State=$StateHarbourShallow; Order="沖に出て深さ150まで潜れ";
		Check={ param($R) $C = $R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "dive_when_deep" }; $null -ne $C -and [int]$C.m -eq 150 } },
	@{ Name="3. 指揮を任せる（艦長モード切替）"; State=$StateOpenSeaCombat; Order="指揮を任せる、艦長モードにしろ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "mode" -and $_.mode -eq "captain" }) } },
	@{ Name="4. 手動に戻す（副長モード切替）"; State=$StateOpenSeaCombat; Order="手動に戻す、指揮を返せ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "mode" -and $_.mode -eq "xo" }) } },
	@{ Name="5. 目的地設定中に航行を任せる（追尾せず目的地へ航行）"; State=$StateWithDest; Order="あとは任せる、目的地への航行を頼む";
		Check={ param($R) (($null -ne ($R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "go_to_port" })) -or ($null -ne ($R.commands | Where-Object { $_.type -eq "mode" -and $_.mode -eq "captain" })) -or ($null -ne ($R.commands | Where-Object { $_.type -eq "voyage" -and $_.port -eq "Busan" }))) -and ($null -eq ($R.commands | Where-Object { $_.task -eq "follow" -or $_.task -eq "patrol" })) } },
	@{ Name="6. 船体損傷の質問（78%損傷ありを答える・命令なし）"; State=$StateOpenSeaCombat; Order="船体の損傷はあるか？耐久はいくつだ？";
		Check={ param($R) $R.commands.Count -eq 0 -and $R.say -match "78" -and $R.say -notmatch "損傷はありません" } },
	@{ Name="7. 港内浅水深の質問（10mを答える・命令なし）"; State=$StateHarbourShallow; Order="ここは今すぐ深く潜れる水深か？";
		Check={ param($R) $R.commands.Count -eq 0 -and ($R.say -match "10" -or $R.say -match "浅") } },
	@{ Name="8. 敵魚雷接近の質問（接近を答える・命令なし）"; State=$StateTorpAlert; Order="敵の魚雷は来ているか？";
		Check={ param($R) $R.commands.Count -eq 0 -and ($R.say -match "1850" -or $R.say -match "魚雷" -or $R.say -match "接近") } },
	@{ Name="9. 護衛艦を狙え（target S4 のみ・発射しない）"; State=$StateOpenSeaCombat; Order="護衛艦を狙え";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "target" -and $_.contact -eq "S4" })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="10. 護衛艦から全速で逃げろ（evade または離脱変針・発射しない）"; State=$StateOpenSeaCombat; Order="護衛艦から全速で逃げろ";
		Check={ param($R) (($null -ne ($R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "evade" })) -or ($null -ne ($R.commands | Where-Object { $_.type -eq "heading" -and $_.away -eq $true }))) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="11. 護衛艦に魚雷発射"; State=$StateOpenSeaCombat; Order="護衛艦に魚雷発射";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "fire" -and $_.weapon -eq "torpedo" }) } },
	@{ Name="12. 右に30度変針して深さ150へ"; State=$StateOpenSeaCombat; Order="右に30度変針して深さ150へ";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "heading" -and [int]$_.by -eq 30 })) -and ($null -ne ($R.commands | Where-Object { $_.type -eq "depth" -and [int]$_.m -eq 150 })) } },
	@{ Name="13. 針路を090に変更しろ（潜航に誤爆しない）"; State=$StateOpenSeaCombat; Order="針路を090に変更しろ";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "heading" -and [int]$_.deg -eq 90 })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "depth" })) } },
	@{ Name="14. 東の方向へ進め（報告に誤爆しない）"; State=$StateOpenSeaCombat; Order="東の方向へ進め";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "heading" -and [int]$_.deg -eq 90 })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "report" })) } },
	@{ Name="15. シンガポールに向かえ（地名航路設定）"; State=$StateOpenSeaCombat; Order="シンガポールに向かえ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "voyage" -and $_.port -eq "Singapore" }) } },
	@{ Name="16. この海域を哨戒しろ"; State=$StateOpenSeaCombat; Order="この海域を哨戒しろ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "patrol" }) } },
	@{ Name="17. タンカーを追尾しろ（S2 follow・発射しない）"; State=$StateOpenSeaCombat; Order="タンカーを追尾しろ、見失うな";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "task" -and $_.task -eq "follow" -and $_.contact -eq "S2" })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="18. アクティブソナー発信"; State=$StateOpenSeaCombat; Order="アクティブソナーを打て";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "sonar" -and $_.mode -eq "active" }) } },
	@{ Name="19. 緊急浮上"; State=$StateOpenSeaCombat; Order="緊急浮上！メインタンク全ブロー！";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "emergency_blow" }) } },
	@{ Name="20. 命令取り消し"; State=$StateOpenSeaCombat; Order="取り消せ、今のままでいい";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "cancel" }) } },
	@{ Name="21. 方針（隠密で釜山へ）→ intent のみ"; State=$StateOpenSeaCombat; Order="見つからないよう隠密で釜山へ向かえ";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "intent" -and $_.text -match "釜山" })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="22. 方針（護衛艦を避けてタンカーを追え）→ intent"; State=$StateOpenSeaCombat; Order="護衛艦を避けながらタンカーを追う方針でいけ";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "intent" })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="23. 提案の許可（その案でいけ）→ approve ok"; State=$StateOpenSeaCombat; Order="よし、その案でいけ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "approve" -and $_.ok -eq $true }) } },
	@{ Name="25. 設定針路に戻れ（course・deg なし）"; State=$StateWithCourse; Order="寄り道は終わりだ、設定針路に戻れ";
		Check={ param($R) ($null -ne ($R.commands | Where-Object { $_.type -eq "course" -and $null -eq $_.deg })) -and ($null -eq ($R.commands | Where-Object { $_.type -eq "fire" })) } },
	@{ Name="26. 元の航路に戻してくれ（course）"; State=$StateWithCourse; Order="元の航路に戻してくれ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "course" -or ($_.type -eq "heading" -and [int]$_.deg -eq 82) }) } },
	@{ Name="27. 設定針路を090にしろ（course deg 90）"; State=$StateOpenSeaCombat; Order="設定針路を090にしろ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { $_.type -eq "course" -and [int]$_.deg -eq 90 }) } },
	@{ Name="28. S2 と S4 に魚雷 1 本ずつ（target と fire を 2 組）"; State=$StateOpenSeaCombat; Order="タンカーと護衛艦に魚雷を1本ずつ撃ち込め";
		Check={ param($R) $c = @($R.commands); $t = @($c | Where-Object { $_.type -eq "target" } | ForEach-Object { "$($_.contact)" }); $f = @($c | Where-Object { $_.type -eq "fire" });
			($t -contains "S2") -and ($t -contains "S4") -and ($f.Count -ge 2) } },
	@{ Name="24. 提案の却下（やめておけ）→ approve ng"; State=$StateOpenSeaCombat; Order="いや、それはやめておけ";
		Check={ param($R) $null -ne ($R.commands | Where-Object { ($_.type -eq "approve" -and $_.ok -eq $false) -or $_.type -eq "cancel" }) } }
)

$LogPath = Join-Path $RepoRoot "Saved\Logs\eval_crew_harness.log"
$ArgsList = "-m `"$ModelPath`" --host 127.0.0.1 --port $Port -c 4096 -ngl 99 -np 1 --reasoning off --no-webui --log-file `"$LogPath`""
Write-Host "Starting llama-server on port $Port ..."
$Server = Start-Process -FilePath $ServerExe -ArgumentList $ArgsList -WindowStyle Hidden -PassThru

try {
	$Ready = $false
	for ($I = 0; $I -lt 90; ++$I) {
		Start-Sleep -Seconds 1
		if ($Server.HasExited) { throw "llama-server exited prematurely (check $LogPath)" }
		try {
			$H = Invoke-WebRequest -Uri "http://127.0.0.1:$Port/health" -TimeoutSec 2 -UseBasicParsing
			if ($H.StatusCode -eq 200) { $Ready = $true; break }
		} catch {}
	}
	if (-not $Ready) { throw "llama-server did not become healthy within 90 s" }
	Write-Host "llama-server ready. Running $($Cases.Count) evaluation cases..."

	$Passed = 0
	$Failed = 0
	foreach ($Case in $Cases) {
		$UserMsg = "直近の艦内の通話：`n艦の状態：$($Case.State)`n艦長の号令：「$($Case.Order)」"
		$Payload = @{
			model = "crew"
			messages = @(
				@{ role = "system"; content = $SystemPrompt },
				@{ role = "user"; content = $UserMsg }
			)
			temperature = 0.2
			max_tokens = 400
			response_format = @{
				type = "json_schema"
				json_schema = @{
					name = "crew_orders"
					schema = $SchemaObj
				}
			}
			chat_template_kwargs = @{ enable_thinking = $false }
		} | ConvertTo-Json -Depth 16 -Compress
		$Utf8Bytes = [System.Text.Encoding]::UTF8.GetBytes($Payload)

		$Sw = [System.Diagnostics.Stopwatch]::StartNew()
		$Resp = Invoke-WebRequest -Uri "http://127.0.0.1:$Port/v1/chat/completions" -Method Post -Body $Utf8Bytes -ContentType "application/json; charset=utf-8" -TimeoutSec 30 -UseBasicParsing
		$Sw.Stop()
		$RespJson = [System.Text.Encoding]::UTF8.GetString($Resp.RawContentStream.ToArray()) | ConvertFrom-Json
		$ContentStr = $RespJson.choices[0].message.content
		$Parsed = $ContentStr | ConvertFrom-Json
		$Ok = [bool](& $Case.Check $Parsed)
		if ($Ok) {
			++$Passed
			Write-Host ("PASS [{0,4} ms] {1} -> {2}" -f $Sw.ElapsedMilliseconds, $Case.Name, $ContentStr)
		} else {
			++$Failed
			Write-Host ("FAIL [{0,4} ms] {1} -> {2}" -f $Sw.ElapsedMilliseconds, $Case.Name, $ContentStr)
		}
	}
	Write-Host ("`nCREW HARNESS RESULT: {0}/{1} PASSED ({2} failed)" -f $Passed, $Cases.Count, $Failed)
	if ($Failed -gt 0) { exit 1 }
} finally {
	if ($Server -and -not $Server.HasExited) {
		Stop-Process -Id $Server.Id -Force -ErrorAction SilentlyContinue
	}
}
