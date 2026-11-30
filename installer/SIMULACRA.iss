#define MyAppName "SIMULACRA"
#define MyAppVersion "0.3.0"
#define MyAppPublisher "ACNA AUDIO"
#define MyAppExeName "SIMULACRA.exe"

[Setup]
AppId={{7C1E6B52-8D4A-4C3E-9B3D-5A1C0A2B4D6E}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\ACNA AUDIO\SIMULACRA
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=SIMULACRA_{#MyAppVersion}_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\{#MyAppExeName}
PrivilegesRequired=admin

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\build\SIMULACRA_artefacts\Release\VST3\SIMULACRA.vst3\*"; DestDir: "{commoncf}\VST3\SIMULACRA.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "..\build\SIMULACRA_artefacts\Release\Standalone\SIMULACRA.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\docs\MANUAL.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\README.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\SIMULACRA"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\SIMULACRA Manual"; Filename: "{app}\docs\MANUAL.md"
Name: "{group}\Uninstall SIMULACRA"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch SIMULACRA"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf}\VST3\SIMULACRA.vst3"
