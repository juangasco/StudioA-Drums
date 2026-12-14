; Windows installer (Inno Setup 6). Built by the GitHub workflow:
;   ISCC.exe /DProduct="..." /DVersion=... /DAssetPrefix=... /DMusicFolder="..." /DRepo=... /DSamplesTag=...
;            /DBundleId=... /DArtDir=<Release artefacts dir> /DOutDir=<dir> installer.iss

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
ArchitecturesInstallIn64ModeOnly=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
OutputDir={#OutDir}
OutputBaseFilename={#AssetPrefix}-Installer-Windows
UninstallDisplayName={#Product}

[Types]
Name: "full"; Description: "Plugin, standalone app and normalized samples"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "clap"; Description: "CLAP plugin"; Types: full custom
Name: "standalone"; Description: "Standalone app"; Types: full custom
Name: "samples"; Description: "Download the samples (internet connection needed)"; Types: full
Name: "samples\normalized"; Description: "Normalized samples (recommended)"; Types: full; Flags: exclusive
Name: "samples\original"; Description: "Original samples (levels as recorded)"; Flags: exclusive

[Files]
Source: "{#ArtDir}\VST3\{#Product}.vst3\*"; DestDir: "{commoncf64}\VST3\{#Product}.vst3"; Components: vst3; Excludes: "*.lib,*.exp,*.pdb,*.ilk"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#ArtDir}\CLAP\{#Product}.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion
Source: "{#ArtDir}\Standalone\{#Product}.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Product}"; Filename: "{app}\{#Product}.exe"; Components: standalone

[Run]
Filename: "{app}\{#Product}.exe"; Description: "Open {#Product}"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[Code]
var
  DownloadPage: TDownloadWizardPage;

function SamplesSet: String;
begin
  if WizardIsComponentSelected('samples\original') then
    Result := 'Original'
  else if WizardIsComponentSelected('samples\normalized') then
    Result := 'Normalized'
  else
    Result := '';
end;

function OnDownloadProgress(const Url, FileName: String; const Progress, ProgressMax: Int64): Boolean;
begin
  Result := True;
end;

procedure InitializeWizard;
begin
  DownloadPage := CreateDownloadPage('Downloading the samples', 'This can take a few minutes.', @OnDownloadProgress);
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = wpReady) and (SamplesSet <> '') then
  begin
    DownloadPage.Clear;
    DownloadPage.Add('https://github.com/{#Repo}/releases/download/{#SamplesTag}/{#AssetPrefix}-Samples-' + SamplesSet + '.zip', 'samples.zip', '');
    DownloadPage.Show;
    try
      try
        DownloadPage.Download;
        Result := True;
      except
        if DownloadPage.AbortedByUser then
          Log('Download aborted by the user.')
        else
          SuppressibleMsgBox('The samples could not be downloaded: ' + GetExceptionMessage + #13#10#13#10 +
            'Check the internet connection, or untick the samples and download them from the release page.', mbCriticalError, MB_OK, IDOK);
        Result := False;
      end;
    finally
      DownloadPage.Hide;
    end;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  ResultCode: Integer;
  Ps: String;
begin
  if (CurStep = ssPostInstall) and (SamplesSet <> '') then
  begin
    WizardForm.StatusLabel.Caption := 'Installing the samples in your Music folder...';
    { Samples go where the plugin looks by default: Music\<MusicFolder>\Samples. One sample set at a time. }
    Ps := '$ErrorActionPreference=''Stop''; $ProgressPreference=''SilentlyContinue''; ' +
          '$d=Join-Path ([Environment]::GetFolderPath(''MyMusic'')) ''{#MusicFolder}\Samples''; ' +
          'New-Item -ItemType Directory -Force $d | Out-Null; ' +
          'Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $d ''Normalized Samples''),(Join-Path $d ''Original Samples''); ' +
          'Expand-Archive -LiteralPath ''' + ExpandConstant('{tmp}\samples.zip') + ''' -DestinationPath $d -Force';
    if (not Exec('powershell.exe', '-NoProfile -ExecutionPolicy Bypass -Command "' + Ps + '"', '', SW_HIDE, ewWaitUntilTerminated, ResultCode)) or (ResultCode <> 0) then
      MsgBox('The samples could not be installed (error ' + IntToStr(ResultCode) + '). You can download them from the release page and choose the folder in the plugin.', mbError, MB_OK);
  end;
end;
