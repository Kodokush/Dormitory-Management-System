[Setup]
AppId=Kodokush.DormitoryManager
AppName=Dormitory Manager
AppVersion=0.9.1
DefaultDirName={localappdata}\Programs\Dormitory Manager
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=build
OutputBaseFilename=Dormitory-0.9.1-Windows-x64-Setup
SetupIconFile=dormitory.ico
UninstallDisplayIcon={app}\Dormitory.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
[Files]
Source: "build\package\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
[Icons]
Name: "{userprograms}\Dormitory Manager\Dormitory Manager"; Filename: "{app}\Dormitory.exe"
Name: "{userprograms}\Dormitory Manager\Demo"; Filename: "{app}\Dormitory.exe"; Parameters: "--demo"
