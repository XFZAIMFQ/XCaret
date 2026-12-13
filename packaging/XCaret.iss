[Setup]
AppId=XCaret.Desktop
AppName=XCaret
AppVersion={#AppVer}
VersionInfoVersion={#AppVer}.0
AppPublisher=XCaret
DefaultDirName={commonpf64}\XCaret
PrivilegesRequired=admin
DisableDirPage=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.22000
WizardStyle=modern
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=XCaret-{#AppVer}-windows-x64-setup
SetupIconFile=..\src\resources\XCaret.ico
UninstallDisplayIcon={app}\XCaret.exe
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
RestartApplications=no

[Files]
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\XCaret.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\dist\WebView2-LICENSE.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{commonprograms}\XCaret"; Filename: "{app}\XCaret.exe"; Parameters: "--settings"

[Run]
Filename: "{app}\XCaret.exe"; Parameters: "--settings"; Description: "Open XCaret settings"; Flags: postinstall nowait skipifsilent

[UninstallRun]
Filename: "{app}\XCaret.exe"; Parameters: "--quit"; RunOnceId: "QuitXCaret"; Flags: runhidden skipifdoesntexist

[Code]
procedure CurUninstallStepChanged(Step: TUninstallStep);
var
  Command: String;
begin
  if (Step = usUninstall) and
     RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'XCaret', Command) and
     (CompareText(Command, ExpandConstant('"{app}\XCaret.exe" --startup')) = 0) then
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'XCaret');
end;
