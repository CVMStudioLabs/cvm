[Setup]
AppName=CVM Studio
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
