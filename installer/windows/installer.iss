; Windows installer (Inno Setup 6). Built by the GitHub workflow:
;   ISCC.exe /DProduct="..." /DVersion=... /DAssetPrefix=... /DMusicFolder="..." /DRepo=... /DSamplesTag=...
;            /DBundleId=... /DArtDir=<Release artefacts dir> /DOutDir=<dir> [/DSamplesDir=<dir>] installer.iss
; SamplesDir holds "Normalized Samples" and "Original Samples"; both are installed.

#ifndef Product
  #error Pass /DProduct=... (see installer/config.env)
#endif

[Setup]
AppId={#BundleId}
AppName={#Product}
AppVersion={#Version}
AppVerName={#Product} {#Version}
AppPublisher=GCO Studios
AppPublisherURL=https://github.com/{#Repo}
DefaultDirName={autopf}\GCO Studios\{#Product}
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir={#OutDir}
OutputBaseFilename={#AssetPrefix}-Installer-Windows
UninstallDisplayName={#Product}

[Types]
Name: "full"; Description: "Plugin, standalone app and samples"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "clap"; Description: "CLAP plugin"; Types: full custom
Name: "standalone"; Description: "Standalone app"; Types: full custom
#ifdef SamplesDir
Name: "samples"; Description: "Samples, Normalized and Original (Music\{#MusicFolder}\Samples)"; Types: full
#endif

[Files]
Source: "{#ArtDir}\VST3\{#Product}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Product}.vst3"; Components: vst3; Excludes: "*.lib,*.exp,*.pdb,*.ilk"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#ArtDir}\CLAP\{#Product}.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
Source: "{#ArtDir}\Standalone\{#Product}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
#ifdef SamplesDir
Source: "{#SamplesDir}\Normalized Samples\*"; DestDir: "{code:SamplesDest}\Normalized Samples"; Components: samples; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#SamplesDir}\Original Samples\*"; DestDir: "{code:SamplesDest}\Original Samples"; Components: samples; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
Type: filesandordirs; Name: "{code:SamplesDest}\Normalized Samples"; Components: samples
Type: filesandordirs; Name: "{code:SamplesDest}\Original Samples"; Components: samples
#endif

[Icons]
Name: "{autoprograms}\{#Product}"; Filename: "{app}\{#Product}.exe"; Components: standalone

[Run]
Filename: "{app}\{#Product}.exe"; Description: "Open {#Product}"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[Code]
#ifdef SamplesDir
var
  SamplesPage: TInputDirWizardPage;

function DefaultSamplesDest: String;
var
  Music: String;
begin
  if not RegQueryStringValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders', 'My Music', Music) or (Music = '') then
    Music := ExpandConstant('{%USERPROFILE}') + '\Music';
  Result := Music + '\{#MusicFolder}\Samples';
end;

procedure InitializeWizard;
begin
  SamplesPage := CreateInputDirPage(wpSelectComponents, 'Samples folder', 'Where should the samples be installed?',
    'The plugin finds the samples on its own in the folder below. If you choose another folder, select it in the plugin with "Samples folder..." after installing.',
    False, '');
  SamplesPage.Add('');
  SamplesPage.Values[0] := DefaultSamplesDest;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = SamplesPage.ID) and not WizardIsComponentSelected('samples');
end;

function SamplesDest(Param: String): String;
begin
  Result := SamplesPage.Values[0];
end;
#endif
