[Setup]
; Preserve the original implicit AppId for existing installations.
AppId=CVM Studio
AppName=CVM Studio
ArchitecturesAllowed=x64compatible
MinVersion=10.0
WizardStyle=modern
DisableWelcomePage=no
ChangesAssociations=yes
CloseApplications=yes
AppPublisher=Embedded VM
AppSupportURL=https://github.com/CVMStudioLabs/cvm/issues
SetupIconFile=..\themes\studio.ico
AppVersion={#CvmVersion}
VersionInfoVersion={#NumericVersion}.0
DefaultDirName={localappdata}\Programs\CVMStudio
PrivilegesRequired=lowest
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\CVMStudio.exe

[Messages]
WelcomeLabel2=Write and debug C programs for your desktop or simulate a Pico 2. The compiler, debugger, examples and offline manual are included.%n%nSetup installs for your account. Close Studio before upgrading. Store projects outside the installation folder.

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Flags: unchecked
Name: "openwith"; Description: "Add Open with CVM Studio for C sources and headers"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{userprograms}\CVM Studio"; Filename: "{app}\CVMStudio.exe"
Name: "{userdesktop}\CVM Studio"; Filename: "{app}\CVMStudio.exe"; Tasks: desktopicon

[Registry]
Root: HKCU; Subkey: "Software\Classes\SystemFileAssociations\.c\shell\CVMStudio"; ValueType: string; ValueData: "Open with CVM Studio"; Tasks: openwith; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\SystemFileAssociations\.c\shell\CVMStudio\command"; ValueType: string; ValueData: """{app}\CVMStudio.exe"" ""%1"""; Tasks: openwith
Root: HKCU; Subkey: "Software\Classes\SystemFileAssociations\.h\shell\CVMStudio"; ValueType: string; ValueData: "Open with CVM Studio"; Tasks: openwith; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\SystemFileAssociations\.h\shell\CVMStudio\command"; ValueType: string; ValueData: """{app}\CVMStudio.exe"" ""%1"""; Tasks: openwith

[Run]
Filename: "{app}\CVMStudio.exe"; Description: "Launch CVM Studio"; Flags: nowait postinstall skipifsilent
