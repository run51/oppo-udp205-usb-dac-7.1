; OPPO DAC 7.1 for Windows - the installer (Inno Setup 6 or 7). Built by build.ps1 after the .exe:
;   ISCC /DAppVersion=0.1.0 /DAppExe=..\dist\OPPO-DAC-7.1-0.1.0.exe installer\oppodac.iss
; For this user only (no administrator for the app itself): %LOCALAPPDATA%\Programs\OPPO DAC 7.1, Start menu, Windows'
; start by the clock (a task), Settings > Apps for the uninstall. Taking OPPO's control panel off Windows' start (a task,
; for all users) asks Windows once; the uninstall gives it back.
; Updates from the app: it runs the new setup with /VERYSILENT /RELAUNCH.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef AppExe
  #define AppExe "..\dist\OPPO-DAC-7.1-" + AppVersion + ".exe"
#endif
#define AppName "OPPO DAC 7.1"
#define ExeName "OPPO DAC 7.1.exe"

[Setup]
AppId={{7B5E2C61-0F3A-4C9E-9D2B-5A1E8C0D7F21}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=run51
AppPublisherURL=https://github.com/run51/oppo-udp205-usb-dac-7.1
AppSupportURL=https://github.com/run51/oppo-udp205-usb-dac-7.1/issues
DefaultDirName={localappdata}\Programs\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=..\dist
OutputBaseFilename=OPPO-DAC-7.1-Setup-{#AppVersion}
SetupIconFile=..\icon.ico
UninstallDisplayIcon={app}\{#ExeName}
UninstallDisplayName={#AppName}
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
CloseApplications=force
RestartApplications=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
fr.TaskStart=Démarrer avec Windows, près de l'horloge (sans fenêtre)
en.TaskStart=Start with Windows, by the clock (no window)
fr.TaskReplace=Remplacer le panneau du pilote OPPO (il ne démarrera plus avec Windows ; Windows demande une autorisation)
en.TaskReplace=Replace OPPO's driver panel (it no longer starts with Windows; Windows asks for permission)
fr.Launch=Ouvrir OPPO DAC 7.1
en.Launch=Open OPPO DAC 7.1

[Tasks]
Name: "startup"; Description: "{cm:TaskStart}"
Name: "replaceoppo"; Description: "{cm:TaskReplace}"

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; DestName: "{#ExeName}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#ExeName}"
Name: "{userstartup}\{#AppName}"; Filename: "{app}\{#ExeName}"; Parameters: "--tray"; Tasks: startup

[Run]
; OPPO's panel off Windows' start: the app's own step, as administrator (Windows asks)
Filename: "{app}\{#ExeName}"; Parameters: "--replace-oppo-panel"; Verb: "runas"; Flags: shellexec waituntilterminated; Tasks: replaceoppo; StatusMsg: "{cm:TaskReplace}"; Check: not Relaunch
Filename: "{app}\{#ExeName}"; Description: "{cm:Launch}"; Flags: nowait postinstall skipifsilent
; an update from the app: started again once installed
Filename: "{app}\{#ExeName}"; Flags: nowait; Check: Relaunch

[UninstallDelete]
; the app's own "start with Windows" switch writes this same shortcut
Type: files; Name: "{userstartup}\{#AppName}.lnk"

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/f /im ""{#ExeName}"""; Flags: runhidden; RunOnceId: "StopApp"

[Code]
function Relaunch(): Boolean;
var
  i: Integer;
begin
  Result := False;
  for i := 1 to ParamCount do
    if CompareText(ParamStr(i), '/RELAUNCH') = 0 then
      Result := True;
end;

// At the uninstall: OPPO's panel back at Windows' start if the app had taken it off (decided now, not when installed)
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Code: Integer;
begin
  if (CurUninstallStep = usUninstall) and
     FileExists(ExpandConstant('{localappdata}\OPPO DAC 7.1\oppo-panel-autostart.lnk')) and
     not FileExists(ExpandConstant('{commonstartup}\OPPO USB Audio Control Panel Autostart.lnk')) then
    ShellExec('runas', ExpandConstant('{app}\{#ExeName}'), '--restore-oppo-panel', '', SW_HIDE, ewWaitUntilTerminated, Code);
end;
