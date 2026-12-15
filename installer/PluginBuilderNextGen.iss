; Plugin Builder Next Gen - Inno Setup installer script
; MyAppVersion must follow PB_VERSION in PluginBuilderNextGen\CMakeLists.txt.
; Sources are read from dist\portable, created by scripts\make-release.ps1.

#define MyAppName "Plugin Builder Next Gen"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Mecanes"
#define MyAppExeName "PluginBuilderNextGenApp.exe"

[Setup]
AppId={{427DEF52-9505-4476-84E8-CCF074533360}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL=https://mecanes.fr
AppSupportURL=https://mecanes.fr
AppUpdatesURL=https://github.com/mecanes-software/pluginbuilder-nextgen/releases
AppCopyright=Copyright (C) 2026 Mecanes
DefaultDirName={localappdata}\Programs\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\release
OutputBaseFilename=PluginBuilderNextGen-{#MyAppVersion}-win64-setup
SetupIconFile=..\PluginBuilderNextGen\App\pluginbuildernextgen.ico
UninstallDisplayIcon={app}\{#MyAppExeName}
LicenseFile=..\LICENSE
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[CustomMessages]
english.AdditionalIcons=Additional icons:
french.AdditionalIcons=Icônes supplémentaires :
english.DesktopIcon=Create a desktop shortcut
french.DesktopIcon=Créer un raccourci sur le Bureau
english.LaunchApp=Launch %1
french.LaunchApp=Lancer %1

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "..\dist\portable\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchApp,{#MyAppName}}"; Flags: nowait postinstall skipifsilent
