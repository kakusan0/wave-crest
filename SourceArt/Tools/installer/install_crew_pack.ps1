# WAVE CREST AI Crew Pack Downloader for portable (itch.io app) builds.
# Downloads the pinned AI crew components (llama.cpp + Qwen3.5-4B, whisper.cpp CUDA + large-v3-turbo,
# AivisSpeech Engine + 6 AivisHub voices) with SHA-256 verification into %LOCALAPPDATA%\WaveCrest\CrewAI
# (persists across itch.io app delta updates).
$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

$DefaultDir = Join-Path $env:PUBLIC "WaveCrest\CrewAI"
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  WAVE CREST / 波頭 - AI 乗員パック 導入ツール" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "インストール先（既定）: $DefaultDir"
Write-Host "※ itch.io アプリのサンドボックス起動・自動更新後もそのまま引き継がれます。"
Write-Host ""
Write-Host "  1) すべてダウンロード（AI 副長 + 声の号令 + 乗員の声 / 約 5.6 GB）"
Write-Host "  2) 既存の AI 乗員パックのフォルダを登録する（ダウンロード不要）"
Write-Host "  Q) やめる"
$choice = (Read-Host "選択 [1/2/Q]").Trim().ToUpper()
if ($choice -eq "Q" -or $choice -eq "") { exit 0 }

$cfgDir = Join-Path $env:PUBLIC "WaveCrest"
New-Item -ItemType Directory -Force $cfgDir | Out-Null

function Register-PackDir($path) {
	$enc = New-Object System.Text.UTF8Encoding($false)
	[System.IO.File]::WriteAllText((Join-Path $cfgDir "CrewAIDir.txt"), $path, $enc)
	[System.IO.File]::WriteAllText((Join-Path $PSScriptRoot "CrewAIDir.txt"), $path, $enc)
	# Ensure itch.io app sandbox user can read and execute all pack binaries/models
	& icacls $path /grant "*S-1-1-0:(OI)(CI)RX" /T /C /Q | Out-Null
}

if ($choice -eq "2") {
	$existing = (Read-Host "既存の CrewAI フォルダのパスを入力（例: D:\CrewAIPack）").Trim().Trim('"')
	if (-not (Test-Path $existing)) { throw "フォルダが見つかりません: $existing" }
	Register-PackDir $existing
	Write-Host "登録しました: $existing" -ForegroundColor Green
	exit 0
}

$Dest = $DefaultDir
New-Item -ItemType Directory -Force $Dest | Out-Null
Register-PackDir $Dest

$Items = @(
	@{ Name="llama-b11193-bin-win-vulkan-x64.zip"; Sub="llama"; Url="https://github.com/ggml-org/llama.cpp/releases/download/b11193/llama-b11193-bin-win-vulkan-x64.zip"; Sha="a106346b30d79883626bd9cf9f0d787ff949eeaf3feaf6a4f31d41a2ecf9086b"; Kind="zip"; Check="llama\llama-server.exe" },
	@{ Name="Qwen3.5-4B-Q4_K_M.gguf"; Sub="models\qwen"; Url="https://huggingface.co/unsloth/Qwen3.5-4B-GGUF/resolve/main/Qwen3.5-4B-Q4_K_M.gguf"; Sha="00fe7986ff5f6b463e62455821146049db6f9313603938a70800d1fb69ef11a4"; Kind="file"; Check="models\qwen\Qwen3.5-4B-Q4_K_M.gguf" },
	@{ Name="whisper-bin-win-cuda-12.4.0-x64.zip"; Sub="whisper"; Url="https://github.com/ggml-org/whisper.cpp/releases/download/b5907/whisper-bin-win-cuda-12.4.0-x64.zip"; Sha="34f872ce724ca1ff0a4afca481853e5ee74250f8cb22153e499f953562846039"; Kind="zip"; Check="whisper\Release\whisper-server.exe" },
	@{ Name="ggml-large-v3-turbo-q5_0.bin"; Sub="models\whisper"; Url="https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin"; Sha="394221709cd5ad1f40c46e6031ca61bce88931e6e088c188294c6d5a55ffa7e2"; Kind="file"; Check="models\whisper\ggml-large-v3-turbo-q5_0.bin" },
	@{ Name="AivisSpeech-Engine-Windows-x64-1.3.1.7z.001"; Sub="aivis"; Url="https://github.com/Aivis-Project/AivisSpeech-Engine/releases/download/1.3.1/AivisSpeech-Engine-Windows-x64-1.3.1.7z.001"; Sha="76fe463bb68910090b9310a24248fa8e927fadc298f84e3d83b011cfdcf7cd80"; Kind="7z"; Check="aivis\Windows-x64\run.exe" },
	@{ Name="aida_shigeru.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/47e53151-a378-46f3-abee-ce13aa07feb1/download?model_type=AIVMX"; Sha="6dabe29de5ec2c1715e12a430805e1bff6ec64a315cccec2d26fad029df83243"; Kind="file"; Check="models\voices\aida_shigeru.aivmx" },
	@{ Name="fumifumi.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/71e72188-2726-4739-9aa9-39567396fb2a/download?model_type=AIVMX"; Sha="dec42930f9fdd5948831a271fcc8b377f56001273c6d3035cf68465b6dbaf91a"; Kind="file"; Check="models\voices\fumifumi.aivmx" },
	@{ Name="lux.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/3dabea2b-cc10-41da-955b-4618ce84e716/download?model_type=AIVMX"; Sha="499085a46e43066a2ad736dd54af8cc81ebb20019c0e4252c773b4403031f1ca"; Kind="file"; Check="models\voices\lux.aivmx" },
	@{ Name="rotejin_elder.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/696c98a2-c0b7-4fe7-8cf2-c7e9b8a9bd82/download?model_type=AIVMX"; Sha="9d23aa4901a9d6ace2ec35fa8933dbaaebdb76f8cfa7d60da0153864497d2bc2"; Kind="file"; Check="models\voices\rotejin_elder.aivmx" },
	@{ Name="tategami_kei.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/b2bee8fc-3f65-4c99-9607-a1075a10066b/download?model_type=AIVMX"; Sha="f9ad6bcdecb939dcae02edaedbb8ec4d44540440a0cef041a15ddd36c8d3ee75"; Kind="file"; Check="models\voices\tategami_kei.aivmx" },
	@{ Name="yukyu.aivmx"; Sub="models\voices"; Url="https://api.aivis-project.com/v1/aivm-models/1f04a608-916c-4d9e-bf6e-b9da5c176f85/download?model_type=AIVMX"; Sha="93dc8ab3372ad30f0a63e57bbdb4b2f714d371be3b5897be67073f61697737fb"; Kind="file"; Check="models\voices\yukyu.aivmx" }
)

$idx = 0
foreach ($it in $Items) {
	$idx++
	$checkPath = Join-Path $Dest $it.Check
	if (Test-Path $checkPath) {
		Write-Host "[$idx/$($Items.Count)] 済み: $($it.Name)" -ForegroundColor DarkGray
		continue
	}
	$subDir = Join-Path $Dest $it.Sub
	New-Item -ItemType Directory -Force $subDir | Out-Null
	$outFile = Join-Path $subDir $it.Name
	Write-Host "[$idx/$($Items.Count)] ダウンロード中: $($it.Name) ..." -ForegroundColor Yellow
	& curl.exe -L --fail --retry 3 -C - -o $outFile $it.Url
	if ($LASTEXITCODE -ne 0) { throw "ダウンロードに失敗しました: $($it.Name)" }
	$hash = (Get-FileHash -Algorithm SHA256 -Path $outFile).Hash.ToLower()
	if ($hash -ne $it.Sha) {
		Remove-Item $outFile -Force -ErrorAction SilentlyContinue
		throw "SHA-256 が一致しません: $($it.Name) (got $hash)"
	}
	if ($it.Kind -eq "zip") {
		Write-Host "  展開中..."
		Expand-Archive -Path $outFile -DestinationPath $subDir -Force
		Remove-Item $outFile -Force
	} elseif ($it.Kind -eq "7z") {
		Write-Host "  展開中 (tar)..."
		& tar.exe -xf $outFile -C $subDir
		if ($LASTEXITCODE -ne 0) { throw "展開に失敗しました: $($it.Name)" }
		Remove-Item $outFile -Force
	}
}

& icacls $Dest /grant "*S-1-1-0:(OI)(CI)RX" /T /C /Q | Out-Null
Write-Host ""
Write-Host "AI 乗員パックの導入が完了しました！" -ForegroundColor Green
Write-Host "ゲームを起動して Q キーを押しながら話しかけてみてください。"
