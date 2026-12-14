; Inno Setup Script for Nighthawk PDF Reader
#define MyAppName "Nighthawk PDF Reader"
#define MyAppVersion "1.5.0"
#define MyAppPublisher "Nighthawk"
#define MyAppURL "https://www.nighthawkpdfreader.app/"
#define MyAppExeName "Nighthawk.exe"

[Setup]
; Unique AppId for consistent installs and clean uninstalls
AppId={{D37A1792-7E9B-4D88-9A92-6FBF32AE5E18}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}

; Destination
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes

; Privileges & Antivirus Safe Heuristics:
; 'lowest' installs to %LocalAppData%\Programs\Nighthawk for standard users without triggering UAC elevation warnings.
; 'dialog' gives users the choice to install machine-wide or per-user.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ChangesAssociations=yes

; Output configuration
OutputDir=build\installer
OutputBaseFilename=Nighthawk-Setup
SetupIconFile=res\nighthawk.ico

; Compression: Standard LZMA2 (whitelisted/parsed by all major AV engines)
Compression=lzma2/max
SolidCompression=yes

; Architecture (Native 64-bit Windows)
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible

; UI & Wizard Settings
WizardStyle=modern
DisableWelcomePage=no
UninstallDisplayName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}

; PE Version Info embedded into Setup.exe
VersionInfoVersion={#MyAppVersion}.0
VersionInfoCompany=Nighthawk
VersionInfoDescription=Nighthawk PDF Reader Setup
VersionInfoCopyright=Copyright (C) 2026 Nighthawk
VersionInfoProductName=Nighthawk PDF Reader
VersionInfoProductVersion={#MyAppVersion}.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
; Desktop shortcut option (checked by default)
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "build\Release\Nighthawk.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
; Start Menu Shortcut
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
; Desktop Shortcut (toggleable via checkbox in installer)
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\Nighthawk.PDF"; ValueType: string; ValueName: ""; ValueData: "Nighthawk PDF Document"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\Nighthawk.PDF\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#MyAppExeName},0"
Root: HKA; Subkey: "Software\Classes\Nighthawk.PDF\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""
Root: HKA; Subkey: "Software\Classes\.pdf\OpenWithProgids"; ValueType: string; ValueName: "Nighthawk.PDF"; ValueData: ""; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\Applications\{#MyAppExeName}"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "{#MyAppName}"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\Applications\{#MyAppExeName}\SupportedTypes"; ValueType: string; ValueName: ".pdf"; ValueData: ""
Root: HKA; Subkey: "Software\Classes\Applications\{#MyAppExeName}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#MyAppExeName}"" ""%1"""

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\nighthawk.log"
