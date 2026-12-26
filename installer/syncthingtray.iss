; Inno Setup script for Syncthing Tray Windows releases.
;
; One script covers all Windows release targets. The CI installer job compiles
; it once per target and passes the target-specific values as preprocessor
; definitions, the same pattern as soredake/mpv2winget's build_mpv.iss:
;
;   ISCC /dMyAppVersion=2.1.11 /dSourceDir=... /dOutputDir=... \
;        /dOutputBaseFilename=... /dExeName=syncthingtray.exe \
;        /dCliExeName=syncthingtray-cli.exe /dLicenseFile=... \
;        /dArchAllowed=x64compatible /dArch64Bit=x64compatible \
;        /dAppSuffix= installer\syncthingtray.iss
;
; The application registers its own autostart entry at runtime, so this
; installer deliberately creates no startup entries.

#ifndef MyAppVersion
  #error "MyAppVersion must be defined, e.g. ISCC /dMyAppVersion=2.1.11"
#endif
; MyAppVersion is supplied by CI via /dMyAppVersion=...
#ifndef SourceDir
  #error "SourceDir must point at the directory holding the release binaries"
#endif
#ifndef OutputDir
  #error "OutputDir must be defined"
#endif
#ifndef OutputBaseFilename
  #error "OutputBaseFilename must be defined"
#endif
#ifndef ExeName
  #error "ExeName must name the tray executable, e.g. syncthingtray.exe"
#endif
#ifndef LicenseFile
  #error "LicenseFile must point at the distribution license file"
#endif

; Architecture directives, matching the target the binaries were built for.
; 32-bit targets leave both blank so Setup uses 32-bit install mode.
#ifndef ArchAllowed
  #define ArchAllowed ""
#endif
#ifndef Arch64Bit
  #define Arch64Bit ""
#endif
; The CLI wrapper ships in tray bundles only.
#ifndef CliExeName
  #define CliExeName ""
#endif
; Distinguishes co-installable variants in shortcuts and in the Apps list.
; Pass e.g. /dAppSuffix="Qt 5"; the installation directory stays the same.
#ifndef AppSuffix
  #define AppSuffix ""
#endif

#define MyAppName "Syncthing Tray"
#if AppSuffix != ""
  #define MyAppDisplayName MyAppName + " (" + AppSuffix + ")"
#else
  #define MyAppDisplayName MyAppName
#endif
#define MyAppPublisher "Martchus"
#define MyAppURL "https://martchus.github.io/syncthingtray/"

[Setup]
; Stable across versions so upgrades replace the existing installation.
; Each architecture gets its own ID so different builds stay independently
; installable and uninstallable.
#if Arch64Bit == ""
AppId={{A7C3E1F2-4B58-4D90-9C6E-2F1A8B5D7E34}
#elif Arch64Bit == "arm64"
AppId={{A7C3E1F2-4B58-4D90-9C6E-2F1A8B5D7E36}
#else
AppId={{A7C3E1F2-4B58-4D90-9C6E-2F1A8B5D7E35}
#endif
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppDisplayName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
VersionInfoVersion={#MyAppVersion}.0
VersionInfoCompany={#MyAppPublisher}
VersionInfoDescription={#MyAppDisplayName} setup
VersionInfoProductName={#MyAppDisplayName}

UninstallDisplayName={#MyAppDisplayName}
UninstallDisplayIcon={app}\{#ExeName}
SetupIconFile=syncthingtray.ico

DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppDisplayName}
DisableProgramGroupPage=yes
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed={#ArchAllowed}
ArchitecturesInstallIn64BitMode={#Arch64Bit}

LicenseFile={#LicenseFile}
WizardStyle=modern
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseFilename}

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "dutch"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "polish"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "portuguese"; MessagesFile: "compiler:Languages\Portuguese.isl"
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"

[Tasks]
Name: "startmenuicon"; Description: "{cm:CreateQuickLaunchIcon}"; GroupDescription: "{cm:AdditionalIcons}"
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[InstallDelete]
; Remove the executable of another build when switching variants in the same
; directory, so two tray binaries never linger side by side.
Type: files; Name: "{app}\{#ExeName}"
#if CliExeName != ""
Type: files; Name: "{app}\{#CliExeName}"
#endif

[Files]
Source: "{#SourceDir}\{#ExeName}"; DestDir: "{app}"; Flags: ignoreversion
#if CliExeName != ""
Source: "{#SourceDir}\{#CliExeName}"; DestDir: "{app}"; Flags: ignoreversion
#endif
Source: "{#LicenseFile}"; DestDir: "{app}"; DestName: "LICENSES.md"; Flags: ignoreversion

[Icons]
Name: "{group}\{#MyAppDisplayName}"; Filename: "{app}\{#ExeName}"; Tasks: startmenuicon
Name: "{autodesktop}\{#MyAppDisplayName}"; Filename: "{app}\{#ExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#ExeName}"; Description: "{cm:LaunchProgram,{#MyAppDisplayName}}"; Flags: nowait postinstall skipifsilent
