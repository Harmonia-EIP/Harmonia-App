; Installateur Windows de Harmonia (Inno Setup 6), construit par le CI (build-deploy.yml).
;
;   iscc /DAppVersion=1.4.3 /DBuildDir=<build>\Harmonia_artefacts\Release /O<dossier> [/DSoundsDir=<sons>] installer\Harmonia.iss
;
; Installe les deux formats :
;   - Standalone : C:\Program Files\Harmonia\Harmonia.exe
;   - VST3       : C:\Program Files\Common Files\VST3\Harmonia.vst3 (dossier standard que les DAW scannent)
;
; Deux installateurs avec ce script :
;   - HarmoniaSetup.exe  (avec /DSoundsDir, dossier de packaging\fetch_sounds.py) : le téléchargement du site, 1,4 Go.
;     Pose aussi la bibliothèque de sons dans C:\ProgramData\Harmonia\Samples, commune au plugin et à l'app.
;   - HarmoniaUpdate.exe (sans) : mise à jour légère, pour qui a déjà ces sons (UpdateChecker.cpp choisit).
;
; Lancé par le plugin pour une mise à jour :
;   - depuis l'app standalone : /SILENT /relaunch=1  -> pas d'assistant, l'app est relancée à la fin
;   - depuis un DAW (VST3)    : sans option          -> assistant normal, qui propose de fermer le DAW

#ifndef AppVersion
  #error Passer la version : iscc /DAppVersion=x.y.z
#endif
#ifndef BuildDir
  #define BuildDir "..\build\Harmonia_artefacts\Release"
#endif

#ifdef SoundsDir
  #define OutputName "HarmoniaSetup"
#else
  #define OutputName "HarmoniaUpdate"
#endif

[Setup]
; Ne jamais changer AppId : c'est lui qui fait qu'une nouvelle version remplace l'ancienne
AppId={{FAFAAE20-DA2B-4CD6-83C1-4BE82480D064}
AppName=Harmonia
AppVersion={#AppVersion}
AppVerName=Harmonia {#AppVersion}
VersionInfoVersion={#AppVersion}
AppPublisher=Harmonia
AppPublisherURL=https://harmonia-eip.com
DefaultDirName={autopf}\Harmonia
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputBaseFilename={#OutputName}
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; le dossier VST3 commun est dans Program Files : droits administrateur nécessaires
PrivilegesRequired=admin
; un DAW ou l'app qui utilise encore les fichiers : l'assistant propose de les fermer
CloseApplications=yes
RestartApplications=no
UninstallDisplayIcon={app}\Harmonia.exe
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#BuildDir}\Standalone\Harmonia.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\VST3\Harmonia.vst3\*"; DestDir: "{commoncf64}\VST3\Harmonia.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef SoundsDir
; nocompression : du FLAC, déjà compressé
Source: "{#SoundsDir}\*"; DestDir: "{commonappdata}\Harmonia\Samples"; Flags: ignoreversion recursesubdirs createallsubdirs nocompression
#endif

[InstallDelete]
; une ancienne version du bundle ne doit pas laisser de fichiers orphelins
Type: filesandordirs; Name: "{commoncf64}\VST3\Harmonia.vst3"
#ifdef SoundsDir
Type: filesandordirs; Name: "{commonappdata}\Harmonia\Samples"
#endif

[Icons]
Name: "{autoprograms}\Harmonia"; Filename: "{app}\Harmonia.exe"
Name: "{autodesktop}\Harmonia"; Filename: "{app}\Harmonia.exe"; Tasks: desktopicon

[Run]
; installation manuelle : case « Lancer Harmonia » à la fin de l'assistant
Filename: "{app}\Harmonia.exe"; Description: "{cm:LaunchProgram,Harmonia}"; Flags: nowait postinstall skipifsilent
; mise à jour depuis l'app standalone (/SILENT /relaunch=1) : on la relance
Filename: "{app}\Harmonia.exe"; Flags: nowait; Check: ShouldRelaunch

[Code]
function ShouldRelaunch: Boolean;
begin
  Result := WizardSilent and (ExpandConstant('{param:relaunch|0}') = '1');
end;
