; OPPO DAC 7.1 for Windows - the installer (Inno Setup 6 or 7). Built by build.ps1 after the .exe and
; installer\get_driver.py (OPPO's driver taken out of OPPO's own setup, installer\driver\):
;   ISCC /DAppVersion=0.1.0 /DAppExe=..\dist\OPPO-DAC-7.1-0.1.0.exe installer\oppodac.iss
; As administrator (a driver goes into Windows): the app in Program Files with OPPO's driver 3.34.0 alone (signed by
; Microsoft; no OPPO control panel, update tool or spy tool: the app does their work), the driver's ASIO library
; registered and its "control panel" button pointed at the app. OPPO's own package, if installed, is removed first.
; Start menu, start with Windows by the clock (a task), Settings > Apps; the uninstall takes the driver out too.
; Updates from the app: it runs the new setup with /VERYSILENT /RELAUNCH (the driver is left as it is then).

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
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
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
fr.Driver=Installation du pilote USB DAC d'OPPO…
en.Driver=Installing OPPO's USB DAC driver…
fr.Launch=Ouvrir OPPO DAC 7.1
en.Launch=Open OPPO DAC 7.1

[Tasks]
Name: "startup"; Description: "{cm:TaskStart}"

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; DestName: "{#ExeName}"; Flags: ignoreversion
Source: "driver\*"; DestDir: "{app}\driver"; Flags: ignoreversion

[INI]
; the "control panel" button of ASIO hosts (JRiver, foobar2000…): this app, on its sound page
Filename: "{app}\driver\custom.ini"; Section: "ASIO"; Key: "AsioControlPanel"; String: """{app}\{#ExeName}"""
Filename: "{app}\driver\custom.ini"; Section: "ASIO"; Key: "AsioControlPanelArgs"; String: """--asio"""

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#ExeName}"
Name: "{userstartup}\{#AppName}"; Filename: "{app}\{#ExeName}"; Parameters: "--tray"; Tasks: startup

[Run]
; OPPO's own package out (if there), the driver into Windows, ASIO registered: the app's own step (administrator)
Filename: "{app}\{#ExeName}"; Parameters: "--install-driver"; Flags: runhidden waituntilterminated; StatusMsg: "{cm:Driver}"; Check: not Relaunch
Filename: "{app}\{#ExeName}"; Description: "{cm:Launch}"; Flags: nowait postinstall skipifsilent runasoriginaluser
; an update from the app: started again once installed
Filename: "{app}\{#ExeName}"; Parameters: "--updated"; Flags: nowait runasoriginaluser; Check: Relaunch

[UninstallDelete]
; the app's own "start with Windows" switch writes this same shortcut
Type: files; Name: "{userstartup}\{#AppName}.lnk"

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/f /im ""{#ExeName}"""; Flags: runhidden; RunOnceId: "StopApp"
Filename: "{app}\{#ExeName}"; Parameters: "--remove-driver"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveDriver"

[Code]
// The app may be running by the clock (in this user's session or another): stopped before its files are replaced
// (Windows' Restart Manager does not reach an app with no window in another session, and a silent setup then gives up)
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  rc: Integer;
begin
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/f /im "{#ExeName}"', '', SW_HIDE, ewWaitUntilTerminated, rc);
  if rc = 0 then
    Sleep(1500);
  Result := '';
end;

function Relaunch(): Boolean;
var
  i: Integer;
begin
  Result := False;
  for i := 1 to ParamCount do
    if CompareText(ParamStr(i), '/RELAUNCH') = 0 then
      Result := True;
end;
