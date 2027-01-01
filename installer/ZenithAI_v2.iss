; Zenith AI VST3 v2.0 Windows Installer (Inno Setup 6)
; Copyright (c) sea&sun / AI Sound Lab

#define MyAppName "Zenith AI"
#define MyAppVersion "2.0.0"
#define MyAppPublisher "sea&sun"
#define MyAppURL "https://seansun-tamrakok.web.app"

[Setup]
AppId={{7B2E6B1A-84D5-4E6D-B102-8C4E9F10A200}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
DefaultDirName={autopf}\sea&sun\ZenithAI
DefaultGroupName={#MyAppName}
OutputDir=dist
OutputBaseFilename=ZenithAI_Setup_v{#MyAppVersion}_x64
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
PrivilegesRequired=admin

[Files]
Source: "..\build\ZenithAI_artefacts\Release\VST3\Zenith AI.vst3\*"; DestDir: "{commoncf64}\VST3\Zenith AI.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\ZenithAI_artefacts\Release\Standalone\Zenith AI.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\Zenith AI.exe"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\Zenith AI.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "바탕화면에 바로가기 만들기"; GroupDescription: "추가 아이콘:"

[Run]
Filename: "{app}\Zenith AI.exe"; Description: "{#MyAppName} 실행하기"; Flags: nowait postinstall skipifsilent
