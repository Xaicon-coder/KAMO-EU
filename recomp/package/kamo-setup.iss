; KAMO-EU installer (Inno Setup 6). Built by tools/kamo_package.ps1:
;   ISCC /DAppVersion=1.0.0 /DSourceDir=<package folder> /DOutputDir=<dir> kamo-setup.iss
; Installs for the current user (no administrator rights), so KAMO-EU can update itself. The
; player picks their ROM once, on the installer's ROM page; it is checked against the
; supported European dump and remembered in rom.cfg. Updates run this installer silently.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "KAMO"
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif
#define RomSha1 "6f478a455383a2a12378f292581dfd7300300700"

[Setup]
AppId={{8A7F4C2E-5B1D-4E6A-9C3F-2D8B1A6E4F70}
AppName=KAMO-EU
AppVersion={#AppVersion}
AppVerName=KAMO-EU {#AppVersion}
AppPublisher=KAMO-EU
AppPublisherURL=https://github.com/Xaicon-coder/KAMO-EU
AppSupportURL=https://github.com/Xaicon-coder/KAMO-EU/issues
AppUpdatesURL=https://github.com/Xaicon-coder/KAMO-EU/releases
DefaultDirName={localappdata}\Programs\KAMO-EU
DefaultGroupName=KAMO-EU
DisableProgramGroupPage=yes
DisableDirPage=auto
PrivilegesRequired=lowest
OutputDir={#OutputDir}
OutputBaseFilename=KAMO-EU-Setup-{#AppVersion}
SetupIconFile=..\..\assets\icon\kamo.ico
UninstallDisplayIcon={app}\KAMO.exe
UninstallDisplayName=KAMO-EU
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
; KAMO uses the C runtime that is part of Windows since Windows 10.
MinVersion=10.0
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[CustomMessages]
es.RomTitle=Tu copia del juego
es.RomSubtitle=KAMO no incluye el juego. Elige tu ROM de Kirby & The Amazing Mirror (Europe).
es.RomText=Elige el archivo .gba de tu propia copia de Kirby & The Amazing Mirror (Europe). Solo se hace una vez: KAMO lo recordará.
es.RomLabel=Archivo de la ROM (.gba):
es.RomMissing=Elige el archivo .gba de tu ROM para continuar.
es.RomWrong=Ese archivo no es Kirby & The Amazing Mirror (Europe). KAMO solo funciona con esa versión.
es.PlayNow=Jugar ahora
es.DesktopIcon=Crear un acceso directo en el escritorio
es.DeleteSaves=¿Borrar también tus partidas guardadas?%n%nSi eliges No, se quedan en:%n%1%nAl volver a instalar KAMO en la misma carpeta, sigues desde ahí.
en.RomTitle=Your copy of the game
en.RomSubtitle=KAMO does not include the game. Choose your Kirby & The Amazing Mirror (Europe) ROM.
en.RomText=Choose the .gba file of your own copy of Kirby & The Amazing Mirror (Europe). You only do this once: KAMO will remember it.
en.RomLabel=ROM file (.gba):
en.RomMissing=Choose your ROM's .gba file to continue.
en.RomWrong=That file is not Kirby & The Amazing Mirror (Europe). KAMO only works with that version.
en.PlayNow=Play now
en.DesktopIcon=Create a desktop shortcut
en.DeleteSaves=Delete your saved games too?%n%nIf you choose No, they stay in:%n%1%nInstalling KAMO again in the same folder carries on from them.
it.RomTitle=La tua copia del gioco
it.RomSubtitle=KAMO non include il gioco. Scegli la tua ROM di Kirby & The Amazing Mirror (Europe).
it.RomText=Scegli il file .gba della tua copia di Kirby & The Amazing Mirror (Europe). Si fa una sola volta: KAMO lo ricorderà.
it.RomLabel=File ROM (.gba):
it.RomMissing=Scegli il file .gba della tua ROM per continuare.
it.RomWrong=Questo file non è Kirby & The Amazing Mirror (Europe). KAMO funziona solo con quella versione.
it.PlayNow=Gioca ora
it.DesktopIcon=Crea un collegamento sul desktop
it.DeleteSaves=Vuoi eliminare anche i salvataggi?%n%nSe scegli No, restano in:%n%1%nReinstallando KAMO nella stessa cartella riprendi da lì.
fr.RomTitle=Ta copie du jeu
fr.RomSubtitle=KAMO ne contient pas le jeu. Choisis ta ROM de Kirby & The Amazing Mirror (Europe).
fr.RomText=Choisis le fichier .gba de ta propre copie de Kirby & The Amazing Mirror (Europe). Une seule fois suffit : KAMO s'en souviendra.
fr.RomLabel=Fichier de la ROM (.gba) :
fr.RomMissing=Choisis le fichier .gba de ta ROM pour continuer.
fr.RomWrong=Ce fichier n'est pas Kirby & The Amazing Mirror (Europe). KAMO ne fonctionne qu'avec cette version.
fr.PlayNow=Jouer maintenant
fr.DesktopIcon=Créer un raccourci sur le bureau
fr.DeleteSaves=Supprimer aussi tes sauvegardes ?%n%nSi tu choisis Non, elles restent dans :%n%1%nEn réinstallant KAMO dans le même dossier, tu reprends là où tu en étais.
de.RomTitle=Deine Kopie des Spiels
de.RomSubtitle=KAMO enthält das Spiel nicht. Wähle deine ROM von Kirby & The Amazing Mirror (Europe).
de.RomText=Wähle die .gba-Datei deiner eigenen Kopie von Kirby & The Amazing Mirror (Europe). Das ist nur einmal nötig: KAMO merkt sie sich.
de.RomLabel=ROM-Datei (.gba):
de.RomMissing=Wähle die .gba-Datei deiner ROM, um fortzufahren.
de.RomWrong=Diese Datei ist nicht Kirby & The Amazing Mirror (Europe). KAMO funktioniert nur mit dieser Version.
de.PlayNow=Jetzt spielen
de.DesktopIcon=Verknüpfung auf dem Desktop erstellen
de.DeleteSaves=Auch deine Spielstände löschen?%n%nWenn du Nein wählst, bleiben sie in:%n%1%nInstallierst du KAMO wieder im selben Ordner, spielst du dort weiter.

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\KAMO-EU"; Filename: "{app}\KAMO.exe"
Name: "{autodesktop}\KAMO-EU"; Filename: "{app}\KAMO.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\KAMO.exe"; Description: "{cm:PlayNow}"; Flags: nowait postinstall skipifsilent
; After a silent update, open KAMO again.
Filename: "{app}\KAMO.exe"; Flags: nowait; Check: WizardSilent

[UninstallDelete]
Type: files; Name: "{app}\rom.cfg"
Type: files; Name: "{app}\kamo.ini"
Type: dirifempty; Name: "{app}"

[Code]
var
  RomPage: TInputFileWizardPage;

function RomIsValid(const Path: String): Boolean;
begin
  Result := (Path <> '') and FileExists(Path) and
            (CompareText(GetSHA1OfFile(Path), '{#RomSha1}') = 0);
end;

function SavedRom(): String;
var
  Lines: TArrayOfString;
begin
  Result := '';
  if LoadStringsFromFile(ExpandConstant('{app}\rom.cfg'), Lines) and (GetArrayLength(Lines) > 0) then
    Result := Trim(Lines[0]);
end;

procedure InitializeWizard();
begin
  RomPage := CreateInputFilePage(wpSelectTasks, CustomMessage('RomTitle'), CustomMessage('RomSubtitle'),
                                 CustomMessage('RomText'));
  RomPage.Add(CustomMessage('RomLabel'), 'GBA ROM (*.gba)|*.gba|*.*|*.*', '.gba');
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  // An update keeps the ROM chosen before.
  Result := (PageID = RomPage.ID) and RomIsValid(SavedRom());
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = RomPage.ID) and not WizardSilent() then begin
    if RomPage.Values[0] = '' then begin
      MsgBox(CustomMessage('RomMissing'), mbError, MB_OK);
      Result := False;
    end else if not RomIsValid(RomPage.Values[0]) then begin
      MsgBox(CustomMessage('RomWrong'), mbError, MB_OK);
      Result := False;
    end;
  end;
end;

// Uninstalling asks whether to delete the saved games (saves\); No, the default, keeps them.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Saves: String;
begin
  Saves := ExpandConstant('{app}\saves');
  if (CurUninstallStep = usUninstall) and DirExists(Saves) and not UninstallSilent() then begin
    if MsgBox(FmtMessage(CustomMessage('DeleteSaves'), [Saves]), mbConfirmation,
              MB_YESNO or MB_DEFBUTTON2) = IDYES then
      DelTree(Saves, True, True, True);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Lines: TArrayOfString;
begin
  if (CurStep = ssPostInstall) and RomIsValid(RomPage.Values[0]) then begin
    SetArrayLength(Lines, 1);
    Lines[0] := RomPage.Values[0];
    SaveStringsToUTF8File(ExpandConstant('{app}\rom.cfg'), Lines, False);
  end;
end;
