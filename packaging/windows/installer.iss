; Inno Setup 6 — установщик NEXUS Studio. Сначала выполните build_release.bat.
#define AppVer "1.0.0"
[Setup]
AppId={{6E1B3C52-9B0D-4C6C-A7F1-4E2A0C7D5B11}
AppName=NEXUS Studio
AppVersion={#AppVer}
AppPublisher=NEXUS Studio
DefaultDirName={autopf}\NEXUS Studio
DefaultGroupName=NEXUS Studio
OutputDir=..\..\dist
OutputBaseFilename=NexusStudio-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
WizardStyle=modern
UninstallDisplayIcon={app}\NexusStudio.exe
[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
[Tasks]
Name: "desktopicon"; Description: "Создать ярлык на рабочем столе"; Flags: unchecked
Name: "assoc"; Description: "Сопоставить файлы .nexus с NEXUS Studio"
[Files]
Source: "..\..\dist\NexusStudio\*"; DestDir: "{app}"; Excludes: "portable.flag"; Flags: recursesubdirs ignoreversion
[Icons]
Name: "{group}\NEXUS Studio"; Filename: "{app}\NexusStudio.exe"
Name: "{autodesktop}\NEXUS Studio"; Filename: "{app}\NexusStudio.exe"; Tasks: desktopicon
[Registry]
Root: HKA; Subkey: "Software\Classes\.nexus"; ValueType: string; ValueData: "NexusStudio.Project"; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\NexusStudio.Project"; ValueType: string; ValueData: "Проект NEXUS Studio"; Flags: uninsdeletekey; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\NexusStudio.Project\shell\open\command"; ValueType: string; ValueData: """{app}\NexusStudio.exe"" ""%1"""; Tasks: assoc
[Run]
Filename: "{app}\NexusStudio.exe"; Description: "Запустить NEXUS Studio"; Flags: nowait postinstall skipifsilent
