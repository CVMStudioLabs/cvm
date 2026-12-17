[Setup]
AppName=CVM Studio
AppVersion=1.0-dev
DefaultDirName={localappdata}\Programs\CVMStudio
PrivilegesRequired=lowest
OutputBaseFilename=Studio-setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\CVMStudio.exe

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{userprograms}\CVM Studio"; Filename: "{app}\CVMStudio.exe"
