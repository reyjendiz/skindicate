; Built by build.py: ISCC /DVersion=1.0.0 skindicate.iss
; VISE_* can be given from outside to try the setup with a bundle on a local server
#ifndef VISE_VER
  #define VISE_VER "1.2.2"
  #define VISE_SHA "06f92c6684e45f3eb51930889db33a2e8033fbecb0dd18bd5c2ab4086c249cdd"
  #define VISE_FROM "https://github.com/letilav0/VISE/releases/download/v1.2.2/"
#endif
#define VISE_ZIP "VISE-Runner-Bundle-" + VISE_VER + "-windows-x64.zip"

[Setup]
AppId={{7D2E3B0A-5C1B-4F0E-9B7C-5A1D1C0E6E21}
AppName=Skindicate
AppVersion={#Version}
AppPublisher=reyjendiz
AppPublisherURL=https://github.com/reyjendiz/skindicate
DefaultDirName={code:FindLoader}
AppendDefaultDirName=no
DirExistsWarning=no
UsePreviousAppDir=yes
DisableWelcomePage=no
DisableProgramGroupPage=yes
DefaultGroupName=Skindicate
PrivilegesRequired=lowest
UninstallFilesDir={app}\Skindicate\_tool\uninstall
UninstallDisplayIcon={app}\Skindicate\Skindicate.exe
OutputDir=..\dist
OutputBaseFilename=Skindicate-{#Version}-Setup
SetupIconFile=..\src\app.ico
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
ShowLanguageDialog=auto

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ru"; MessagesFile: "compiler:Languages\Russian.isl"

[Messages]
en.SelectDirLabel3=Choose the folder of your launcher: the one with tequila.exe, vodka.exe or another loader in it.
ru.SelectDirLabel3=Выбери папку лаунчера: ту, где лежит tequila.exe, vodka.exe или другой загрузчик.
en.SelectDirBrowseLabel=The mod goes into its folders "plugins" and "Skindicate". To choose another one, click Browse.
ru.SelectDirBrowseLabel=Мод ляжет в её папки «plugins» и «Skindicate». Чтобы выбрать другую, нажми «Обзор».

[CustomMessages]
en.Pack=130 ready tattoos
ru.Pack=130 готовых тату
en.Desk=Shortcut on the desktop
ru.Desk=Ярлык на рабочем столе
en.Open=Open Skindicate now
ru.Open=Открыть Skindicate сейчас
en.NoLoader=There is no launcher in this folder. Choose the folder with tequila.exe, vodka.exe or another loader.
ru.NoLoader=В этой папке нет лаунчера. Выбери папку, где лежит tequila.exe, vodka.exe или другой загрузчик.
en.Running=The game is running. Close it, then press Install again.
ru.Running=Игра запущена. Закрой её и нажми «Установить» ещё раз.
en.GameCap=Where is the game?
ru.GameCap=Где игра?
en.GameSub=The mod only reads one file from it and changes nothing there.
ru.GameSub=Мод только читает оттуда один файл и ничего в ней не меняет.
en.GameAsk=Choose the folder of the game, the one with the folder "data" in it:
ru.GameAsk=Выбери папку игры, в которой есть папка «data»:
en.NoGame=This is not the folder of the game: data\ttdb\peds\decorations_2_3.ttpf is not there.
ru.NoGame=Это не папка игры: в ней нет data\ttdb\peds\decorations_2_3.ttpf.
en.ViseCap=VISE
ru.ViseCap=VISE
en.ViseSub=The mod works on top of VISE. It is missing or old, so the official version {#VISE_VER} is downloaded from GitHub.
ru.ViseSub=Мод работает поверх VISE. Его нет или он старый, поэтому качаю официальную версию {#VISE_VER} с GitHub.
en.ViseInst=Installing VISE...
ru.ViseInst=Ставлю VISE...
en.ViseFail=VISE could not be installed. Install it yourself from github.com/letilav0/VISE and start this setup again.%n%n%1
ru.ViseFail=VISE не установился. Поставь его сам с github.com/letilav0/VISE и запусти эту установку ещё раз.%n%n%1
en.Prep=Preparing the tattoos, this takes 1 to 4 minutes...
ru.Prep=Готовлю тату, это займёт от 1 до 4 минут...
en.PrepFail=The tattoos could not be prepared. Run "Add to game.cmd" in the folder Skindicate: it tells what is wrong.
ru.PrepFail=Не получилось подготовить тату. Запусти «Add to game.cmd» в папке Skindicate: там будет написано, что не так.

[Types]
Name: "full"; Description: "Skindicate"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "main"; Description: "Skindicate"; Types: full custom; Flags: fixed
Name: "pack"; Description: "{cm:Pack}"; Types: full

[Tasks]
Name: "desk"; Description: "{cm:Desk}"

[Dirs]
Name: "{app}\Skindicate\Any place"
Name: "{app}\Skindicate\Any place (as is)"
Name: "{app}\Skindicate\Back"
Name: "{app}\Skindicate\Front"
Name: "{app}\Skindicate\Arms"
Name: "{app}\Skindicate\Legs back"
Name: "{app}\Skindicate\Legs front"
Name: "{app}\Skindicate\Whole body"

[InstallDelete]
Type: filesandordirs; Name: "{app}\Skindicate\_tool\add"

[Files]
Source: "..\build\stage\plugins\my_tattoo.asi"; DestDir: "{app}\plugins"; Flags: ignoreversion; Components: main
Source: "..\build\stage\Skindicate\*"; DestDir: "{app}\Skindicate"; Flags: ignoreversion; Components: main
Source: "..\build\stage\Skindicate\_tool\*"; DestDir: "{app}\Skindicate\_tool"; Flags: ignoreversion recursesubdirs; Components: main
Source: "..\build\stage\Skindicate\Templates\*"; DestDir: "{app}\Skindicate\Templates"; Flags: ignoreversion; Components: main
Source: "..\tattoos\*"; DestDir: "{app}\Skindicate"; Flags: ignoreversion recursesubdirs; Components: pack

[Icons]
Name: "{group}\Skindicate"; Filename: "{app}\Skindicate\Skindicate.exe"
Name: "{userdesktop}\Skindicate"; Filename: "{app}\Skindicate\Skindicate.exe"; Tasks: desk

[Run]
Filename: "{app}\Skindicate\Skindicate.exe"; Description: "{cm:Open}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; only what the mod made itself; the user's own pictures and the list of worn tattoos stay
Type: filesandordirs; Name: "{app}\mods\textures\my-tattoos"
Type: files; Name: "{app}\Skindicate\_tool\game.txt"
Type: files; Name: "{app}\Skindicate\Result.png"

[Code]
const Pool = 'data\ttdb\peds\decorations_2_3.ttpf';
var
  GamePage: TInputDirWizardPage;
  Load: TDownloadWizardPage;

function HasLoader(D: String): Boolean;
var F: TFindRec; N: String;
begin
  Result := FileExists(AddBackslash(D) + 'vise_core.dll');
  if not Result and FindFirst(AddBackslash(D) + '*.exe', F) then
    try
      repeat
        N := Lowercase(F.Name);
        Result := (N <> 'uninstall.exe') and (Pos('unins', N) <> 1) and (Pos('setup', N) = 0);
      until Result or not FindNext(F);
    finally
      FindClose(F);
    end;
end;

function FindLoader(Param: String): String; { the setup's own folder, then two levels of each drive }
var I, K: Integer; Roots: TStringList; F: TFindRec; R: String;
begin
  Result := '';
  Roots := TStringList.Create;
  try
    Roots.Add(ExpandConstant('{src}\'));
    for I := Ord('C') to Ord('H') do begin
      Roots.Add(Chr(I) + ':\');
      if FindFirst(Chr(I) + ':\*', F) then
        try
          repeat
            if (F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and (F.Name <> '.') and (F.Name <> '..') then
              Roots.Add(Chr(I) + ':\' + F.Name + '\');
          until not FindNext(F);
        finally
          FindClose(F);
        end;
    end;
    for I := 0 to Roots.Count - 1 do begin
      R := Roots[I];
      if FileExists(R + 'tequila.exe') or FileExists(R + 'vodka.exe') or FileExists(R + 'vise_core.dll') then
        Result := R
      else if FindFirst(R + '*', F) then
        try
          repeat
            if (F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and (F.Name <> '.') and (F.Name <> '..') then
              if FileExists(R + F.Name + '\tequila.exe') or FileExists(R + F.Name + '\vodka.exe') then
                Result := R + F.Name;
          until (Result <> '') or not FindNext(F);
        finally
          FindClose(F);
        end;
      if Result <> '' then Break;
    end;
  finally
    Roots.Free;
  end;
  K := Length(Result);
  if (K > 3) and (Result[K] = '\') then Result := Copy(Result, 1, K - 1);
  if Result = '' then Result := ExpandConstant('{sd}\Launcher');
end;

function IsGame(D: String): Boolean;
begin
  Result := (D <> '') and FileExists(AddBackslash(D) + Pool);
end;

function FindGame(App: String): String; { in the loader's log, or next to the loader }
var L: TArrayOfString; I, P, Up: Integer; D: String; F: TFindRec;
begin
  Result := '';
  if LoadStringsFromFile(AddBackslash(App) + 'vise.log', L) then
    for I := GetArrayLength(L) - 1 downto 0 do begin
      P := Pos('game folder: ', L[I]);
      if P > 0 then begin
        D := Trim(Copy(L[I], P + 13, 400));
        if IsGame(D) then begin Result := D; Exit; end;
      end;
    end;
  D := RemoveBackslashUnlessRoot(App);
  for Up := 0 to 2 do begin
    if IsGame(D) then begin Result := D; Exit; end;
    if FindFirst(AddBackslash(D) + '*', F) then
      try
        repeat
          if (F.Attributes and FILE_ATTRIBUTE_DIRECTORY <> 0) and (F.Name <> '.') and (F.Name <> '..') and IsGame(AddBackslash(D) + F.Name) then begin
            Result := AddBackslash(D) + F.Name; Exit;
          end;
        until not FindNext(F);
      finally
        FindClose(F);
      end;
    D := ExtractFileDir(D);
  end;
end;

function ViseGood(App: String): Boolean;
var S: AnsiString; T: String; P: Integer; V, W: Int64;
begin
  Result := False;
  if not FileExists(App + '\vise_core.dll') or not FileExists(App + '\xinput1_4.dll') or not FileExists(App + '\plugins\vise-textures.asi') then Exit;
  if not LoadStringFromFile(App + '\vise-bundle.json', S) then Exit;
  T := String(S);
  P := Pos('"version"', T);
  if P = 0 then Exit;
  T := Copy(T, P + 9, 60);
  T := Copy(T, Pos('"', T) + 1, 40);
  T := Copy(T, 1, Pos('"', T) - 1);
  P := Pos('-', T);
  if P > 0 then T := Copy(T, 1, P - 1);
  Result := StrToVersion(T, V) and StrToVersion('{#VISE_VER}', W) and (ComparePackedVersion(V, W) >= 0);
end;

function InUse(F: String): Boolean; { a loaded library cannot be opened for writing }
var S: TFileStream;
begin
  Result := False;
  if FileExists(F) then
    try
      S := TFileStream.Create(F, fmOpenReadWrite or fmShareDenyNone);
      S.Free;
    except
      Result := True;
    end;
end;

procedure InitializeWizard;
begin
  GamePage := CreateInputDirPage(wpSelectDir, CustomMessage('GameCap'), CustomMessage('GameSub'), CustomMessage('GameAsk'), False, '');
  GamePage.Add('');
  Load := CreateDownloadPage(CustomMessage('ViseCap'), CustomMessage('ViseSub'), nil);
end;

function ShouldSkipPage(Id: Integer): Boolean;
begin
  Result := False;
  if Id = GamePage.ID then begin
    if not IsGame(GamePage.Values[0]) then GamePage.Values[0] := FindGame(WizardDirValue);
    Result := IsGame(GamePage.Values[0]);
  end;
end;

function NextButtonClick(Id: Integer): Boolean;
begin
  Result := True;
  if (Id = wpSelectDir) and not HasLoader(WizardDirValue) then begin
    SuppressibleMsgBox(CustomMessage('NoLoader'), mbError, MB_OK, IDOK);
    Result := False;
  end;
  if (Id = GamePage.ID) and not IsGame(GamePage.Values[0]) then begin
    if IsGame(AddBackslash(GamePage.Values[0]) + 'Game') then
      GamePage.Values[0] := AddBackslash(GamePage.Values[0]) + 'Game'
    else begin
      SuppressibleMsgBox(CustomMessage('NoGame'), mbError, MB_OK, IDOK);
      Result := False;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var App, T: String; Code: Integer;
begin
  Result := '';
  App := ExpandConstant('{app}');
  if InUse(App + '\plugins\my_tattoo.asi') or InUse(App + '\vise_core.dll') then begin
    Result := CustomMessage('Running');
    Exit;
  end;
  if ViseGood(App) then Exit;
  Load.Clear;
  Load.Add('{#VISE_FROM}{#VISE_ZIP}', 'vise.zip', '{#VISE_SHA}');
  Load.Show;
  try
    try
      Load.Download;
      Load.SetText(CustomMessage('ViseInst'), '');
      T := ExpandConstant('{tmp}\vise');
      ForceDirectories(T);
      if not Exec(ExpandConstant('{sys}\tar.exe'), '-xf "' + ExpandConstant('{tmp}\vise.zip') + '" -C "' + T + '"', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
        RaiseException('tar ' + IntToStr(Code));
      if not FileExists(T + '\Install-VISE.cmd') then T := T + '\' + ChangeFileExt('{#VISE_ZIP}', '');
      if not Exec(ExpandConstant('{cmd}'), '/c ""' + T + '\Install-VISE.cmd" /install "' + App + '" --no-trainer"', T, SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
        RaiseException('Install-VISE.cmd ' + IntToStr(Code));
      if not ViseGood(App) then RaiseException('vise-bundle.json');
    except
      Result := FmtMessage(CustomMessage('ViseFail'), [GetExceptionMessage]);
    end;
  finally
    Load.Hide;
  end;
end;

procedure CurStepChanged(Step: TSetupStep);
var Code: Integer; L: TArrayOfString; T: String;
begin
  if Step <> ssPostInstall then Exit;
  T := ExpandConstant('{app}\Skindicate\_tool\');
  if not IsGame(GamePage.Values[0]) then GamePage.Values[0] := FindGame(ExpandConstant('{app}'));
  SetArrayLength(L, 1);
  L[0] := GamePage.Values[0];
  SaveStringsToUTF8FileWithoutBOM(T + 'game.txt', L, False);
  WizardForm.StatusLabel.Caption := CustomMessage('Prep');
  WizardForm.FilenameLabel.Caption := '';
  WizardForm.ProgressGauge.Style := npbstMarquee;
  if not Exec(T + 'add\add.exe', 'setup', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
    SuppressibleMsgBox(CustomMessage('PrepFail'), mbError, MB_OK, IDOK);
  WizardForm.ProgressGauge.Style := npbstNormal;
end;

function InitializeUninstall: Boolean;
begin
  Result := not InUse(ExpandConstant('{app}\plugins\my_tattoo.asi'));
  if not Result then SuppressibleMsgBox(CustomMessage('Running'), mbError, MB_OK, IDOK);
end;
