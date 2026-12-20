[Setup]
AppId=io.github.parallel_minds0.quickplayer
AppName=quickplayer
SetupIconFile=quickplayer.ico
ChangesAssociations=yes
AppVersion={#Version}
DefaultDirName={localappdata}\Programs\quickplayer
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
Name: "{userprograms}\quickplayer"; Filename: "{app}\quickplayer.exe"; IconFilename: "{app}\quickplayer.exe"
[Run]
Filename: "{app}\quickplayer.exe"; Parameters: "--register"; Flags: runhidden waituntilterminated
[UninstallRun]
Filename: "{app}\quickplayer.exe"; Parameters: "--unregister"; Flags: runhidden waituntilterminated; RunOnceId: "RemoveMediaRegistration"
