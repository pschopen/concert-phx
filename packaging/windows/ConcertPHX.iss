; Concert-PHX - Windows installer (Inno Setup 6)
;
; Built by packaging/windows/build_installer.sh, which passes:
;   /DVersion=0.1.0-beta  /DNumVersion=0.1.0  /DArtefacts=<build\ConcertPHX_artefacts\Release>  /DRoot=<repository>

#ifndef Version
  #error Version is not defined
#endif

[Setup]
; keep the AppId: it ties updates and the uninstaller to earlier installations
AppId={{E4342241-DFF0-467D-BE9C-849789FE23EB}
AppName=Concert-PHX
AppVersion={#Version}
AppVerName=Concert-PHX {#Version}
AppPublisher=Concert-PHX
AppPublisherURL=https://github.com/pschopen/concert-phx
AppSupportURL=https://github.com/pschopen/concert-phx/issues
AppUpdatesURL=https://github.com/pschopen/concert-phx/releases
VersionInfoVersion={#NumVersion}
DefaultDirName={autopf}\Concert-PHX
DefaultGroupName=Concert-PHX
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0
LicenseFile={#Root}\LICENSE
InfoBeforeFile={#Root}\packaging\windows\welcome.txt
OutputBaseFilename=Concert-PHX-{#Version}-Windows-x64-Setup
UninstallDisplayName=Concert-PHX
UninstallDisplayIcon={app}\Concert-PHX.exe
WizardStyle=modern
Compression=lzma2
SolidCompression=yes

[Types]
Name: "full"; Description: "VST3 plugin and standalone application"
Name: "custom"; Description: "Choose the parts"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (C:\Program Files\Common Files\VST3)"; Types: full custom
Name: "app"; Description: "Standalone application"; Types: full

[Files]
Source: "{#Artefacts}\VST3\Concert-PHX.vst3\*"; DestDir: "{commoncf64}\VST3\Concert-PHX.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\Concert-PHX.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Root}\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "{#Root}\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Concert-PHX"; Filename: "{app}\Concert-PHX.exe"; Components: app

[UninstallDelete]
; the bundle folder itself (user presets in %APPDATA%\ConcertPHX are kept)
Type: dirifempty; Name: "{commoncf64}\VST3\Concert-PHX.vst3"
