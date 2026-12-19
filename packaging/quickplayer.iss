[Setup]
AppId=io.github.parallel_minds0.quickplayer
AppName=Quickplayer
AppVersion={#Version}
DefaultDirName={localappdata}\Programs\Quickplayer
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist\release
OutputBaseFilename=quickplayer-{#Version}-windows-x86_64-setup
Compression=lzma2
SolidCompression=yes
UninstallDisplayIcon={app}\quickplayer.exe
[Files]
Source: "..\dist\quickplayer-windows-x86_64\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
[Icons]
Name: "{userprograms}\Quickplayer"; Filename: "{app}\quickplayer.exe"
