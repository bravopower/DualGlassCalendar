; Dual Glass Calendar - Inno Setup 6 Installer Script (v1.0.0)

#define MyAppName "Dual Glass Calendar"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Dual Glass Calendar"
#define MyAppExeName "DualGlassCalendar.exe"

[Setup]
AppId={{B8A2F7E4-9D31-4C5A-8B62-1E74A0D3C912}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
VersionInfoVersion=1.0.0.0
VersionInfoProductName={#MyAppName}
VersionInfoProductVersion=1.0.0.0
VersionInfoDescription={#MyAppName} Windows Installer
DefaultDirName={localappdata}\Programs\DualGlassCalendar
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
DisableDirPage=no
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=..\release
OutputBaseFilename=DualGlassCalendar-Setup-1.0.0
SetupIconFile=..\resources\icons\app.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName}
LicenseFile=..\LICENSE
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
CloseApplications=yes
CloseApplicationsFilter=*.exe
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "autostart"; Description: "Launch Dual Glass Calendar automatically at Windows startup"; GroupDescription: "Startup options:"; Flags: unchecked

[Files]
Source: "..\build-release\DualGlassCalendar.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\resources\icons\app.ico"; DestDir: "{app}\resources\icons"; Flags: ignoreversion
Source: "..\resources\fonts\OFL.txt"; DestDir: "{app}\resources\fonts"; Flags: ignoreversion
Source: "..\resources\defaults\default_settings.json"; DestDir: "{app}\resources\defaults"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\resources\icons\app.ico"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\resources\icons\app.ico"; Tasks: desktopicon

[Registry]
; Single fixed HKCU Run entry prevents duplicate startup items across upgrades; removed on uninstall.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "DualGlassCalendar"; ValueData: """{app}\{#MyAppExeName}"""; Tasks: autostart; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
procedure CurStepChanged(CurStep: TSetupStep);
begin
  // If user upgrades and unchecks the autostart task, clean up any prior Run entry
  if CurStep = ssPostInstall then
  begin
    if not WizardIsTaskSelected('autostart') then
    begin
      RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'DualGlassCalendar');
    end;
  end;
end;
