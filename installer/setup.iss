; Установщик для x64 и ARM64 в одном файле. Ставится без прав администратора, только для текущего пользователя.
; Сборка: installer.cmd (после build.cmd x64 и build.cmd arm64).
#ifndef AppVersion
  #error Версию передаёт installer.cmd: /DAppVersion=X.Y.Z
#endif

#define Exe "AdbScreenshot.exe"
#define Repo "https://github.com/danilinus/adb-screenshot-windows"

[Setup]
AppId=danilinus.ADBScreenshot
AppName=ADB Screenshot
AppVersion={#AppVersion}
AppVerName=ADB Screenshot {#AppVersion}
AppPublisher=danilinus
AppPublisherURL={#Repo}
AppSupportURL={#Repo}/issues
VersionInfoVersion={#AppVersion}
DefaultDirName={localappdata}\Programs\ADB Screenshot
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible or arm64
ArchitecturesInstallIn64BitMode=x64compatible or arm64
MinVersion=10.0.19041
OutputDir=..\dist
OutputBaseFilename=ADB-Screenshot-Setup
SetupIconFile=..\res\app.ico
UninstallDisplayIcon={app}\{#Exe}
UninstallDisplayName=ADB Screenshot
Compression=lzma2
SolidCompression=yes
WizardStyle=modern dynamic
ShowLanguageDialog=auto
; Приложение живёт в области уведомлений без окна, поэтому закрываем его сами (см. [Code]).
CloseApplications=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "uk"; MessagesFile: "compiler:Languages\Ukrainian.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "pl"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "tr"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "ja"; MessagesFile: "compiler:Languages\Japanese.isl"
#if FileExists(CompilerPath + "Languages\Korean.isl")
Name: "ko"; MessagesFile: "compiler:Languages\Korean.isl"
#endif
#if FileExists(CompilerPath + "Languages\ChineseSimplified.isl")
Name: "zh"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
#endif

[Tasks]
Name: "autostart"; Description: "{cm:AutoStartProgram,ADB Screenshot}"; Flags: unchecked

[Files]
Source: "..\build\x64\{#Exe}"; DestDir: "{app}"; Check: not IsArm64; Flags: ignoreversion
Source: "..\build\arm64\{#Exe}"; DestDir: "{app}"; Check: IsArm64; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
; Приложение само переименовывает ярлык по своему языку, поэтому второй рядом с ним не создаём.
Name: "{userprograms}\ADB Screenshot"; Filename: "{app}\{#Exe}"; Check: not HasLocalizedShortcut

[Registry]
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "ADB Screenshot"; ValueData: """{app}\{#Exe}"" --background"; Tasks: autostart

[Run]
Filename: "{app}\{#Exe}"; Parameters: "--settings"; Description: "{cm:LaunchProgram,ADB Screenshot}"; Flags: nowait postinstall skipifsilent

[Code]
const
  AppMutex = 'Local\danilinus.adb-screenshot';
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
  ApprovedKey = 'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';

var
  WasRunning: Boolean;

function HasLocalizedShortcut(): Boolean;
begin
  Result := FileExists(ExpandConstant('{userprograms}\ADB Скриншот.lnk'));
end;

// Запущенный exe нельзя ни заменить, ни удалить. Возвращает True, если приложение работало.
function QuitApp(): Boolean;
var
  Path: String;
  Code, I: Integer;
begin
  Path := ExpandConstant('{app}\{#Exe}');
  Result := CheckForMutexes(AppMutex) and FileExists(Path);
  if not Result then
    Exit;
  Exec(Path, '--quit', '', SW_HIDE, ewWaitUntilTerminated, Code);
  for I := 1 to 50 do
  begin
    if not CheckForMutexes(AppMutex) then
      Break;
    Sleep(100);
  end;
  // Файл освобождается чуть позже мьютекса.
  Sleep(500);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  WasRunning := QuitApp();
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Code: Integer;
begin
  // После тихого обновления (например, из winget) сочетание клавиш должно продолжать работать.
  if (CurStep = ssPostInstall) and WasRunning then
    Exec(ExpandConstant('{app}\{#Exe}'), '--background', '', SW_SHOWNORMAL, ewNoWait, Code);
end;

function InitializeUninstall(): Boolean;
begin
  QuitApp();
  Result := True;
end;

// Убирает то, что приложение создаёт само. Настройки и снимки остаются.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Command: String;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  if RegQueryStringValue(HKCU, RunKey, 'ADB Screenshot', Command) and
     (Pos(Uppercase(ExpandConstant('{app}\')), Uppercase(Command)) > 0) then
  begin
    RegDeleteValue(HKCU, RunKey, 'ADB Screenshot');
    RegDeleteValue(HKCU, ApprovedKey, 'ADB Screenshot');
  end;
  DeleteFile(ExpandConstant('{userprograms}\ADB Screenshot.lnk'));
  DeleteFile(ExpandConstant('{userprograms}\ADB Скриншот.lnk'));
  RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\AppUserModelId\danilinus.ADBScreenshot');
  RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\CLSID\{6B0E0C2A-9D5C-4E4B-9B0C-3B9E5A7F2D41}');
  DelTree(ExpandConstant('{localappdata}\ADB Screenshot'), True, True, True);
end;
