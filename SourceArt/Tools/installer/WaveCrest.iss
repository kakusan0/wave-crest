; WAVE CREST installer (Inno Setup 6). I-a (2026-12-06): the game, per user, no admin. I-c: the optional AI crew pack,
; downloaded from the original sources during setup (crew_pack.isi; a local test list with /DPackDev).
; Built by build_installer.ps1, which passes /DAppVer=<ProjectVersion> and /DPkg=<Packaged\Windows>.
; Spec: Prompts/Installer_Spec.md

#ifndef AppVer
  #define AppVer "0.0.0"
#endif
#ifndef Pkg
  #define Pkg "..\..\..\Packaged\Windows"
#endif
#ifndef Suffix
  #define Suffix ""
#endif
#define Root "..\..\.."

[Setup]
; never change AppId: it ties updates and the uninstaller to earlier installs
AppId={{8E3C2B71-5A4D-4F6B-9C1E-7D2A0B9F4E13}
AppName=WAVE CREST
AppVersion={#AppVer}
AppVerName=WAVE CREST {#AppVer}
AppPublisher=WAVE CREST Project
AppCopyright=(C) 2026 WAVE CREST Project
VersionInfoVersion={#AppVer}
VersionInfoProductName=WAVE CREST
VersionInfoDescription=WAVE CREST Setup
; per user, no UAC: {autopf} is %LOCALAPPDATA%\Programs
PrivilegesRequired=lowest
DefaultDirName={autopf}\WAVE CREST
DefaultGroupName=WAVE CREST
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
SetupIconFile={#Root}\Build\Windows\Application.ico
UninstallDisplayIcon={app}\WaveCrest.exe
UninstallDisplayName=WAVE CREST
OutputDir={#Root}\Packaged\Installer
OutputBaseFilename=WAVE_CREST_Setup_{#AppVer}{#Suffix}
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern
; .zip and .7z(.001) from the AI crew pack are unpacked by Setup itself
ArchiveExtraction=full
; close the running game (and, later, the crew's servers inside {app}) before files are replaced or removed
CloseApplications=force
RestartApplications=no
; code signing (I-e): define a SignTool named "wavecrest" in the Inno Setup IDE or on the ISCC command line, then
; build with /DSign. Until then the installer is unsigned.
#ifdef Sign
SignTool=wavecrest
SignedUninstaller=yes
#endif

[Languages]
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"; InfoBeforeFile: "before_ja.txt"
Name: "en"; MessagesFile: "compiler:Default.isl"; InfoBeforeFile: "before_en.txt"

[CustomMessages]
ja.TypeGame=ゲームだけ
en.TypeGame=Game only
ja.TypeFull=ゲームと AI の乗員（約 5.9 GB をダウンロード。回線しだいで約 30 分）
en.TypeFull=Game and the AI crew (downloads about 5.9 GB; about 30 minutes, depending on your connection)
ja.TypeCustom=選んで入れる
en.TypeCustom=Choose
ja.CompMain=WAVE CREST（ゲーム）
en.CompMain=WAVE CREST (the game)
ja.CompCrew=AI の乗員（潜水艦。配布元からダウンロード。全部で回線しだいで約 30 分）
en.CompCrew=AI crew for the submarine (downloaded from the original sources; all of it takes about 30 minutes, depending on your connection)
ja.CompAI=副長の AI（Qwen3.5-4B・llama.cpp、約 2.8 GB）
en.CompAI=First officer AI (Qwen3.5-4B, llama.cpp; about 2.8 GB)
ja.CompEars=声の号令（Whisper・whisper.cpp、約 1.3 GB。NVIDIA の GPU が要ります）
en.CompEars=Voice orders (Whisper, whisper.cpp; about 1.3 GB; needs an NVIDIA GPU)
ja.CompVoice=乗員の声（AivisSpeech と声 6 つ、約 1.8 GB。最初の起動でさらに約 0.7 GB）
en.CompVoice=Crew voices (AivisSpeech and six voices; about 1.8 GB, plus about 0.7 GB on first start)
ja.NoNvidia=NVIDIA の GPU が見つからないので、「声の号令」は入れられません（配布元に NVIDIA 用しかありません）。副長の AI と乗員の声は入れられます。
en.NoNvidia=No NVIDIA GPU was found, so "Voice orders" cannot be installed (the original builds are NVIDIA only). The first officer AI and the crew voices can be.
ja.ManualName=取扱説明書
en.ManualName=Manual
ja.DeleteSaves=セーブ（所持金・航海・母港・天気）と設定も消しますか？%n%n%1%n%n「いいえ」を選ぶと残します（もう一度入れたときに続きから遊べます）。
en.DeleteSaves=Also delete your saves (money, voyage, home port, weather) and settings?%n%n%1%n%nChoose No to keep them (you can carry on if you install again).
ja.Unpacking=乗員の声のエンジンを展開しています… %1%%
en.Unpacking=Unpacking the crew voice engine... %1%%
ja.UnpackFail=%1 を展開できませんでした：%n%2%n%n乗員の声は出ません。もう一度インストールしてください。
en.UnpackFail=Could not unpack %1:%n%2%n%nThe crew will not speak. Please run the installer again.
ja.VCRedist=Microsoft Visual C++ ランタイムを入れています…
en.VCRedist=Installing the Microsoft Visual C++ runtime...
ja.VCRedistFail=Microsoft Visual C++ ランタイムを入れられませんでした（コード %1）。ゲームが起動しないときは、Microsoft のサイトから「Visual C++ 再頒布可能パッケージ（x64）」を入れてください。
en.VCRedistFail=The Microsoft Visual C++ runtime could not be installed (code %1). If the game does not start, install the "Visual C++ Redistributable (x64)" from Microsoft.

[Types]
Name: "game"; Description: "{cm:TypeGame}"
Name: "full"; Description: "{cm:TypeFull}"
Name: "custom"; Description: "{cm:TypeCustom}"; Flags: iscustom

[Components]
Name: "main"; Description: "{cm:CompMain}"; Types: game full custom; Flags: fixed
Name: "crew"; Description: "{cm:CompCrew}"; Types: full
Name: "crew\ai"; Description: "{cm:CompAI}"; Types: full
Name: "crew\ears"; Description: "{cm:CompEars}"; Types: full
Name: "crew\voice"; Description: "{cm:CompVoice}"; Types: full

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Pkg}\*"; DestDir: "{app}"; Excludes: "Manifest_*.txt,*.pdb"; Flags: ignoreversion recursesubdirs createallsubdirs
; licences and credits for the AI crew pack
Source: "licenses\*"; DestDir: "{app}\CrewAI\licenses"; Flags: ignoreversion; Components: crew
#ifdef PackDev
#include "crew_pack_dev.isi"
#else
#include "crew_pack.isi"
#endif
; Microsoft's VC++ runtime (redistributable; shipped with UE). Run only when it is missing.
Source: "C:\Program Files\Epic Games\UE_5.8\Engine\Extras\Redist\en-us\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall; Check: NeedsVCRedist

[Icons]
Name: "{group}\WAVE CREST"; Filename: "{app}\WaveCrest.exe"; WorkingDir: "{app}"
Name: "{group}\{cm:ManualName}"; Filename: "{app}\取扱説明書.md"
Name: "{group}\{cm:UninstallProgram,WAVE CREST}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\WAVE CREST"; Filename: "{app}\WaveCrest.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\WaveCrest.exe"; Description: "{cm:LaunchProgram,WAVE CREST}"; Flags: nowait postinstall skipifsilent

[Code]
var
  NvidiaChecked, NvidiaFound: Boolean;

// any NVIDIA display adapter (whisper.cpp's Windows builds for x64 are CUDA only)
function HasNvidia: Boolean;
var
  Locator, Service, Adapters, Adapter: Variant;
  Name: String;
  I: Integer;
begin
  if not NvidiaChecked then
  begin
    NvidiaChecked := True;
    NvidiaFound := False;
    try
      Locator := CreateOleObject('WbemScripting.SWbemLocator');
      Service := Locator.ConnectServer('.', 'root\CIMV2');
      Adapters := Service.ExecQuery('SELECT Name FROM Win32_VideoController');
      for I := 0 to Adapters.Count - 1 do
      begin
        Adapter := Adapters.ItemIndex(I);
        Name := Adapter.Name;
        if Pos('NVIDIA', Uppercase(Name)) > 0 then
          NvidiaFound := True;
      end;
    except
      NvidiaFound := False;
    end;
  end;
  Result := NvidiaFound;
end;

procedure DropEarsWithoutNvidia(Tell: Boolean);
begin
  if WizardIsComponentSelected('crew\ears') and not HasNvidia then
  begin
    WizardSelectComponents('!crew\ears');
    if Tell then
      MsgBox(CustomMessage('NoNvidia'), mbInformation, MB_OK);
  end;
end;

procedure InitializeWizard;
begin
  if WizardSilent then
    DropEarsWithoutNvidia(False);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  if CurPageID = wpSelectComponents then
    DropEarsWithoutNvidia(True);
  Result := True;
end;

// AivisSpeech Engine keeps its own data (BERT, voices) in %APPDATA%\AivisSpeech-Engine. If that folder did not exist
// before the pack was installed, it is ours: remember that, so the uninstaller can remove all of it.
function AivisData: String;
begin
  Result := ExpandConstant('{userappdata}\AivisSpeech-Engine');
end;

function AivisMarker: String;
begin
  Result := ExpandConstant('{app}\CrewAI\aivis_data_is_ours.txt');
end;

// The VC++ 2015-2022 x64 runtime registers itself here (written by its own installer, machine-wide).
function NeedsVCRedist: Boolean;
var
  Installed: Cardinal;
begin
  Result := True;
  if RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed) then
    Result := Installed <> 1;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Code: Integer;
begin
  if (CurStep = ssInstall) and WizardIsComponentSelected('crew\voice') and not DirExists(AivisData) then
  begin
    ForceDirectories(ExpandConstant('{app}\CrewAI'));
    SaveStringToFile(AivisMarker, AivisData, False);
  end;
  if (CurStep = ssPostInstall) and NeedsVCRedist then
  begin
    WizardForm.StatusLabel.Caption := CustomMessage('VCRedist');
    // the runtime installs machine-wide, so it asks for elevation on its own (this installer stays non-admin)
    if not ShellExec('runas', ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '',
                     SW_SHOW, ewWaitUntilTerminated, Code) or ((Code <> 0) and (Code <> 3010) and (Code <> 1638)) then
      MsgBox(FmtMessage(CustomMessage('VCRedistFail'), [IntToStr(Code)]), mbInformation, MB_OK);
  end;
end;

function OnUnpackProgress(const ArchiveName, FileName: String; const Progress, ProgressMax: Int64): Boolean;
begin
  if ProgressMax > 0 then
    WizardForm.StatusLabel.Caption := FmtMessage(CustomMessage('Unpacking'), [IntToStr(Progress * 100 div ProgressMax)]);
  Result := True;
end;

// AfterInstall of a downloaded archive: unpack it next to itself in one pass, then delete it
procedure UnpackArchive;
var
  Arc: String;
begin
  Arc := ExpandConstant(CurrentFileName);
  try
    ExtractArchive(Arc, ExtractFileDir(Arc), '', True, @OnUnpackProgress);
  except
    MsgBox(FmtMessage(CustomMessage('UnpackFail'), [ExtractFileName(Arc), GetExceptionMessage]), mbError, MB_OK);
  end;
  DeleteFile(Arc);
end;

// the six crew voices, as AivisSpeech Engine stores them (<uuid>.aivmx)
procedure DeleteCrewVoices;
var
  Ids: TArrayOfString;
  I: Integer;
begin
  Ids := ['47e53151-a378-46f3-abee-ce13aa07feb1', '71e72188-2726-4739-9aa9-39567396fb2a',
          '3dabea2b-cc10-41da-955b-4618ce84e716', '696c98a2-c0b7-4fe7-8cf2-c7e9b8a9bd82',
          'b2bee8fc-3f65-4c99-9607-a1075a10066b', '1f04a608-916c-4d9e-bf6e-b9da5c176f85'];
  for I := 0 to GetArrayLength(Ids) - 1 do
    DeleteFile(AivisData + '\Models\' + Ids[I] + '.aivmx');
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Saves: String;
begin
  if CurUninstallStep = usUninstall then
  begin
    if FileExists(AivisMarker) then
      DelTree(AivisData, True, True, True)
    else if DirExists(ExpandConstant('{app}\CrewAI\aivis')) then
      DeleteCrewVoices;
  end;
  if CurUninstallStep = usPostUninstall then
  begin
    // anything the crew's programs wrote at run time inside the pack folder (the 4,000+ unpacked AivisSpeech files
    // are not in the uninstall log either); then the install folder itself, which the uninstaller skipped while
    // CrewAI was still in it (RemoveDir only removes it when empty)
    DelTree(ExpandConstant('{app}\CrewAI'), True, True, True);
    RemoveDir(ExpandConstant('{app}'));
  end;
  if CurUninstallStep = usPostUninstall then
  begin
    Saves := ExpandConstant('{localappdata}\WaveCrest');
    if DirExists(Saves) and not UninstallSilent then
      if MsgBox(FmtMessage(CustomMessage('DeleteSaves'), [Saves]), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(Saves, True, True, True);
  end;
end;
