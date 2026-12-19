[Setup]
AppName=CVM Studio
AppPublisher=Embedded VM
AppSupportURL=https://github.com/embedded-vm/cvm/issues
SetupIconFile=..\themes\studio.ico
AppVersion={#CvmVersion}
VersionInfoVersion={#NumericVersion}.0
DefaultDirName={localappdata}\Programs\CVMStudio
PrivilegesRequired=lowest
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\CVMStudio.exe

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{userprograms}\CVM Studio"; Filename: "{app}\CVMStudio.exe"
