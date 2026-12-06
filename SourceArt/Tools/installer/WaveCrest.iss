; WAVE CREST installer (Inno Setup 6). Installer stage I-a (2026-12-06): the game only, per user, no admin.
; Built by build_installer.ps1, which passes /DAppVer=<ProjectVersion> and /DPkg=<Packaged\Windows>.
; Spec: Prompts/Installer_Spec.md

#ifndef AppVer
  #define AppVer "0.0.0"
#endif
#ifndef Pkg
  #define Pkg "..\..\..\Packaged\Windows"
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
OutputBaseFilename=WAVE_CREST_Setup_{#AppVer}
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern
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
ja.ManualName=取扱説明書
en.ManualName=Manual
ja.DeleteSaves=セーブ（所持金・航海・母港・天気）と設定も消しますか？%n%n%1%n%n「いいえ」を選ぶと残します（もう一度入れたときに続きから遊べます）。
en.DeleteSaves=Also delete your saves (money, voyage, home port, weather) and settings?%n%n%1%n%nChoose No to keep them (you can carry on if you install again).
ja.VCRedist=Microsoft Visual C++ ランタイムを入れています…
en.VCRedist=Installing the Microsoft Visual C++ runtime...
ja.VCRedistFail=Microsoft Visual C++ ランタイムを入れられませんでした（コード %1）。ゲームが起動しないときは、Microsoft のサイトから「Visual C++ 再頒布可能パッケージ（x64）」を入れてください。
en.VCRedistFail=The Microsoft Visual C++ runtime could not be installed (code %1). If the game does not start, install the "Visual C++ Redistributable (x64)" from Microsoft.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Pkg}\*"; DestDir: "{app}"; Excludes: "Manifest_*.txt,*.pdb"; Flags: ignoreversion recursesubdirs createallsubdirs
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
  if (CurStep = ssPostInstall) and NeedsVCRedist then
  begin
    WizardForm.StatusLabel.Caption := CustomMessage('VCRedist');
    // the runtime installs machine-wide, so it asks for elevation on its own (this installer stays non-admin)
    if not ShellExec('runas', ExpandConstant('{tmp}\vc_redist.x64.exe'), '/install /quiet /norestart', '',
                     SW_SHOW, ewWaitUntilTerminated, Code) or ((Code <> 0) and (Code <> 3010) and (Code <> 1638)) then
      MsgBox(FmtMessage(CustomMessage('VCRedistFail'), [IntToStr(Code)]), mbInformation, MB_OK);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Saves: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    Saves := ExpandConstant('{localappdata}\WaveCrest');
    if DirExists(Saves) and not UninstallSilent then
      if MsgBox(FmtMessage(CustomMessage('DeleteSaves'), [Saves]), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(Saves, True, True, True);
  end;
end;
