; OXT-Beyond installer for Windows x86-64 (Inno Setup 6.3 or later).
;
; Packs the staged installed layout written by tools/oxt/package.py
; (dist/stage/OXT-Beyond-<version>/) into OXT-Beyond-<version>-win-x86_64-setup.exe.
; tools/ci/build-installer.ps1 runs the compiler with these defines:
;
;   /DAppVersion=<version>      product version (ide/.version), for example 0.0.1
;   /DBuildNumber=<number>      build number (the staged .buildnumber)
;   /DStageDir=<folder>         the staged installed layout
;   /DOutputDir=<folder>        where the setup program is written (dist)
;   /DRepoRoot=<folder>         repository root (for ide/OXT-Beyond.ico)
;   /DWizardImageFile=<list>    optional: comma-separated wizard images
;   /DWizardSmallImageFile=<list>  optional: comma-separated small wizard images
;   /DSharedCefSource=<folder>  optional: the runtime's CEF folder, relative to
;                               the stage, when Externals\CEF holds the same files
;                               (the IDE's CEF is then stored once; see [Files])
;   /DStoredOnce=<file>         optional: stored-once.iss written by
;                               tools/oxt/installer_dedupe.py: the staged files
;                               that are the same as another, each stored once
;                               (see [Files])
;   /DHardLinkList=<file>       optional: its hardlinks.txt, the copies that
;                               Setup turns into hard links (see [Code])
;
; Without the defines, the version is read from ide/.version, the stage is
; expected in dist/stage/OXT-Beyond-<version>, the build number is read
; from the stage and Inno Setup's built-in wizard images are used, so the
; script can also be compiled on its own from the Inno Setup IDE.
;
; Setup first asks whether to install for all users (Program Files, needs
; administrator rights; the default) or for the current user only
; (%LOCALAPPDATA%\Programs); /ALLUSERS or /CURRENTUSER on the command line
; choose without asking. HKA and the {auto...} constants follow the chosen
; mode. The uninstaller removes the
; program files, shortcuts and file associations, but not the IDE's
; preferences (%APPDATA%\OXT-Beyond) or caches (%LOCALAPPDATA%\OXT-Beyond).

#if VER < EncodeVer(6, 3, 0, 0)
  #error Inno Setup 6.3 or later is required to compile this script.
#endif

#define AppName "OXT-Beyond"
#define AppExeName "OXT-Beyond.exe"
; beyond-experimental: installs beside a released OXT-Beyond, never over it:
; its own AppId, Program Files folder, Start menu folder and desktop shortcut,
; and no file association unless the user ticks it. InstallName is the name
; the user sees (the wizard, Settings > Apps, the shortcuts) and the file
; types' programmatic identifiers are its own (OXTBeyondExperimental.*), so
; that ticking them, or uninstalling, never changes a released OXT-Beyond's
; (OXTBeyond.*). AppName stays the stem of the file names (the staged
; folder, Setup's own file), which the version tells apart.
#define InstallName "OXT-Beyond Experimental"
#define RepoUrl "https://github.com/SethMorrowSoftware/beyond-experimental"

; Flavor "Core" (build-installer.ps1 -Flavor Core) names the setup program
; ...-win-x86_64-core-setup.exe, beside the full one in a release. It is the
; same product: the same AppId and folder, over a layout without the other
; platforms' runtimes and the xTalk Suite extensions (tools/oxt/components.py
; core), which the IDE's Components window adds. [InstallDelete] below
; empties Extensions and Runtime first either way, so a Core setup over a
; full install leaves the Core's files, and a full one over a Core install
; the full set; neither touches the components the IDE added, which live in
; the user's own folders.
#ifndef Flavor
  #define Flavor "Full"
#endif
#if Flavor == "Core"
  #define FlavorSuffix "-core"
#elif Flavor == "Full"
  #define FlavorSuffix ""
#else
  #error Flavor must be Full or Core.
#endif

#ifndef RepoRoot
  #define RepoRoot AddBackslash(SourcePath) + "..\.."
#endif

#ifndef AppVersion
  #define VersionFile RepoRoot + "\ide\.version"
  #if !FileExists(VersionFile)
    #error AppVersion was not defined and ide/.version was not found.
  #endif
  #define VersionHandle FileOpen(VersionFile)
  #define AppVersion Trim(FileRead(VersionHandle))
  #expr FileClose(VersionHandle)
#endif

#ifndef StageDir
  #define StageDir RepoRoot + "\dist\stage\" + AppName + "-" + AppVersion
#endif

#ifndef OutputDir
  #define OutputDir RepoRoot + "\dist"
#endif

#if !DirExists(StageDir)
  #pragma message "Staged layout not found: " + StageDir
  #error The staged installed layout does not exist. Run tools/oxt/package.py first (see tools/ci/build-installer.ps1).
#endif
#if !FileExists(StageDir + "\" + AppExeName)
  #pragma message "Missing: " + StageDir + "\" + AppExeName
  #error The staged layout has no OXT-Beyond.exe.
#endif
#if !FileExists(StageDir + "\LICENSE")
  #error The staged layout has no LICENSE file.
#endif

#ifndef BuildNumber
  #if FileExists(StageDir + "\.buildnumber")
    #define BuildNumberHandle FileOpen(StageDir + "\.buildnumber")
    #define BuildNumber Trim(FileRead(BuildNumberHandle))
    #expr FileClose(BuildNumberHandle)
  #else
    #define BuildNumber "0"
  #endif
#endif

; Windows version resources take numbers only: drop a pre-release or build
; suffix (0.1.0-beta.1 -> 0.1.0).
#define NumericVersion AppVersion
#if Pos("-", NumericVersion) > 0
  #define NumericVersion Copy(NumericVersion, 1, Pos("-", NumericVersion) - 1)
#endif
#if Pos("+", NumericVersion) > 0
  #define NumericVersion Copy(NumericVersion, 1, Pos("+", NumericVersion) - 1)
#endif

#define SetupIcon RepoRoot + "\ide\OXT-Beyond.ico"
#if !FileExists(SetupIcon)
  #pragma message "Missing: " + SetupIcon
  #error ide/OXT-Beyond.ico was not found.
#endif

[Setup]
; Fixed for every release of beyond-experimental: it names the uninstall
; registry key ({66B08364-846D-4DD9-B7C6-9CD95BBBBF51}_is1) and lets a new
; experimental version replace an installed one. It differs from
; OXT-Beyond's ({6CB5C1F5-4B20-43EF-B5F6-1C0C2C07B803}), so the two install
; side by side. Never change it.
AppId={{66B08364-846D-4DD9-B7C6-9CD95BBBBF51}
AppName={#InstallName}
AppVersion={#AppVersion}
; "OXT-Beyond Experimental 0.0.1" in the wizard and in Settings > Apps,
; instead of Inno Setup's default "OXT-Beyond Experimental version 0.0.1".
AppVerName={#InstallName} {#AppVersion}
UninstallDisplayName={#InstallName} {#AppVersion}
AppPublisher=OXT-Beyond contributors
AppPublisherURL={#RepoUrl}
AppSupportURL={#RepoUrl}/issues
AppUpdatesURL={#RepoUrl}/releases
AppComments=xTalk IDE, continuing OpenXTalk Lite by Terry Little and the OpenXTalk contributors, based on LiveCode Community.
DefaultDirName={autopf}\{#InstallName}
DefaultGroupName={#InstallName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppExeName}
; The engine and all externals are 64-bit (x64). x64compatible also admits
; Windows 11 on Arm64, which runs x64 programs.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog commandline
LicenseFile={#StageDir}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename={#AppName}-{#AppVersion}-win-x86_64{#FlavorSuffix}-setup
SetupIconFile={#SetupIcon}
WizardStyle=modern
#ifdef WizardImageFile
WizardImageFile={#WizardImageFile}
#endif
#ifdef WizardSmallImageFile
WizardSmallImageFile={#WizardSmallImageFile}
#endif
Compression=lzma2/max
SolidCompression=yes
; A 256 MB dictionary, so that the compressor finds the files that are
; nearly the same (an extension's library for each platform, the Android
; engines for each processor) further back in the stream: about 6% smaller
; on 0.2.8-dp.3's staged files (measured with xz at 64 and 256 MiB). Setup
; then needs about 256 MB of memory to unpack, and installs the same files.
LZMADictionarySize=262144
; Compress two blocks of the solid stream in parallel (each block also uses
; two match-finder threads); the compressor runs as a separate 64-bit process.
LZMANumBlockThreads=2
LZMAUseSeparateProcess=yes
ChangesAssociations=yes
; Always write a Setup log to %TEMP%, for bug reports.
SetupLogging=yes
; Install each file with the moment it was built, as UTC. Inno Setup's
; default keeps the build machine's clock time and installs it as the
; user's local time; the runner's clock is UTC, so west of UTC every file
; was dated hours in the future (04:23 UTC for a release built at 00:23).
; The IDE rebuilds an extension's cached dictionary when its source is
; newer than the cache, so until the clock caught up it rebuilt all of
; them, and built_api.js, at every launch: about 20 seconds without
; answering after the IDE had started.
TimeStampsInUTC=yes
VersionInfoVersion={#NumericVersion}
VersionInfoProductVersion={#NumericVersion}
VersionInfoTextVersion={#AppVersion}
VersionInfoProductTextVersion={#AppVersion} (build {#BuildNumber})
VersionInfoProductName={#InstallName}
VersionInfoDescription={#InstallName} Setup
VersionInfoCompany=OXT-Beyond contributors

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "fileassoc"; Description: "Open .oxtstack and .oxtscript files with {#InstallName}"; GroupDescription: "File associations:"; Flags: unchecked

[InstallDelete]
; When a new version is installed over an older one, remove the program
; folders that the IDE and engine load by listing their contents (every
; palette and library under Toolset, every extension under Extensions,
; every external under Externals), so files that a newer version no longer
; ships are not picked up. These folders hold program files only: the IDE
; keeps user extensions, plugins and preferences in the user's own folders.
Type: filesandordirs; Name: "{app}\Toolset"
Type: filesandordirs; Name: "{app}\Extensions"
Type: filesandordirs; Name: "{app}\Externals"
Type: filesandordirs; Name: "{app}\Toolchain"
Type: filesandordirs; Name: "{app}\Runtime"
; The same for the dictionaries' data, which the build generates
; (tools/ci/build_docs.sh): LiveCode's Dictionary reads every .js file in
; api_livecode_script and api_livecode_builder, and the text dictionary
; lists every entry in exports\<xtalk|builder|datagrid>\resaved, so the
; entries of an older version would show up next to the new ones.
; Versions up to 0.2.4-rc.4 installed the data in api_script and
; api_builder, which nothing reads now. The entries a user adds to the
; text dictionary, in exports\<...>\plugins, stay.
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api_livecode_script"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api_livecode_builder"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api_script"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api_builder"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api\exports\xtalk\resaved"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api\exports\builder\resaved"
Type: filesandordirs; Name: "{app}\Documentation\html_viewer\resources\data\api\exports\datagrid\resaved"

[Dirs]
; The IDE writes to these places inside the program folder at run time.
; An install for all users goes to Program Files, where standard users
; cannot write, so the Users group gets Modify on them. They hold text data
; only; no folder or file with scripts, stacks or binaries is made writable.
;
; Dictionary (Documentation/html_viewer/resources/data/api/oxt_dictionary.oxtstack):
; every time it opens, tRegenerateIndex deletes and rewrites
; exports/<xtalk|builder|datagrid>/index.txt and creates
; exports/<...>/plugins if it is missing; the entry and plugin files under
; exports are read with "open file" without a mode, which opens them for
; update (read and write), so reading an entry also needs write access.
Name: "{app}\Documentation\html_viewer\resources\data\api\exports"; Permissions: users-modify

[Files]
#ifdef SharedCefSource
  #define SharedCefExclude ",\Externals\CEF"
#else
  #define SharedCefExclude ""
#endif
; Each staged file that is byte for byte the same as an earlier one
; (tools/oxt/installer_dedupe.py, StoredOnce) is left out of the entry
; below and installed by an entry of its own from that earlier file, so
; that the setup program stores the bytes once (MergeDuplicateFiles, on by
; default): every file is still installed where it was, with its bytes.
#ifdef StoredOnce
  #include StoredOnce
#else
  #define StoredOnceExclude ""
#endif
#ifdef HardLinkList
; The copies that Setup replaces with hard links once it has installed
; them (LinkIdenticalFiles in [Code]); read from {tmp}, not installed.
Source: "{#HardLinkList}"; DestName: "hardlinks.txt"; Flags: dontcopy
#endif
; The whole staged layout, including the two empty dictionary plugin
; folders. The files listed in Excludes are installed by the entries below,
; with extra permissions. (.buildnumber needs none: revmenubar reads it with
; url "binfile:", which does not open it for writing.)
Source: "{#StageDir}\*"; DestDir: "{app}"; Excludes: "\Toolset\palettes\updates\whatsnew.txt,\Toolset\palettes\updates\updatehistory\*.txt{#SharedCefExclude}{#StoredOnceExclude}"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef SharedCefSource
; The IDE's CEF from the runtime's copy (SharedCefSource, defined by
; tools/ci/build-installer.ps1 only when the two folders hold the same
; files byte for byte). The entry above already adds every file of that
; folder, and Inno Setup stores a source file named by two entries once
; (MergeDuplicateFiles, on by default), so the 420 MB of CEF are
; compressed once and installed in both places, as before.
Source: "{#StageDir}\{#SharedCefSource}\*"; DestDir: "{app}\Externals\CEF"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
; Read by the classic Release Notes window
; (Toolset/palettes/updates/ReleaseNotes.oxtstack). whatsnew.txt, OpenXTalk
; Lite's notes of its own last update, is no longer in the package (since
; 0.2.7-rc.6.12); its entry stays for a package that has one.
Source: "{#StageDir}\Toolset\palettes\updates\whatsnew.txt"; DestDir: "{app}\Toolset\palettes\updates"; Flags: ignoreversion skipifsourcedoesntexist; Permissions: users-modify
Source: "{#StageDir}\Toolset\palettes\updates\updatehistory\*.txt"; DestDir: "{app}\Toolset\palettes\updates\updatehistory"; Flags: ignoreversion skipifsourcedoesntexist; Permissions: users-modify

[Icons]
Name: "{group}\{#InstallName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; Comment: "Start the {#InstallName} IDE"
Name: "{group}\{cm:UninstallProgram,{#InstallName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#InstallName}"; Filename: "{app}\{#AppExeName}"; WorkingDir: "{app}"; Comment: "Start the {#InstallName} IDE"; Tasks: desktopicon

[Registry]
; File associations, in HKLM (install for all users) or HKCU (install for
; the current user) through HKA. The programmatic identifiers are our own
; (OXTBeyondExperimental.*), so they do not collide with the OXTStack
; identifier that the OpenXTalk Lite IDE registers for itself, nor with a
; released OXT-Beyond's OXTBeyond.*, which uninstalling this one would
; otherwise delete. Icon 1 of the executable is the document icon
; (engine/rsrc/development.rc).
Root: HKA; Subkey: "Software\Classes\.oxtstack"; ValueType: string; ValueName: ""; ValueData: "OXTBeyondExperimental.Stack"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\.oxtstack\OpenWithProgids"; ValueType: string; ValueName: "OXTBeyondExperimental.Stack"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Stack"; ValueType: string; ValueName: ""; ValueData: "{#InstallName} Stack"; Flags: uninsdeletekey; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Stack\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#AppExeName},1"; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Stack\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExeName}"" ""%1"""; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\.oxtscript"; ValueType: string; ValueName: ""; ValueData: "OXTBeyondExperimental.Script"; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\.oxtscript\OpenWithProgids"; ValueType: string; ValueName: "OXTBeyondExperimental.Script"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Script"; ValueType: string; ValueName: ""; ValueData: "{#InstallName} Script-Only Stack"; Flags: uninsdeletekey; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Script\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#AppExeName},1"; Tasks: fileassoc
Root: HKA; Subkey: "Software\Classes\OXTBeyondExperimental.Script\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExeName}"" ""%1"""; Tasks: fileassoc
; No Software\Classes\Applications\OXT-Beyond.exe ("Open with" by the
; program's file name), which OXT-Beyond's installer writes: the two
; programs share that file name, so the key is OXT-Beyond's, and
; uninstalling this one would delete it. "Open with" still lists the
; program through OpenWithProgids when the association is ticked.

[Run]
Filename: "{app}\{#AppExeName}"; Description: "{cm:LaunchProgram,{#InstallName}}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

; [UninstallDelete] is not used. The IDE creates nothing inside the program
; folder that Setup did not install: the dictionary's index.txt files and
; plugins folders are installed (and removed) by Setup, and preferences,
; caches, logs and user extensions live in the user's own folders.
; Dictionary entries a user adds under exports\<...>\plugins are the user's
; data and are left in place.

#ifdef HardLinkList
[Code]
// The copies listed in hardlinks.txt (tools/oxt/installer_dedupe.py: files
// under Runtime that are byte for byte the same as another installed file,
// mostly the Windows x86-64 runtime's CEF, which is the IDE's own) are
// replaced with NTFS hard links to that file once Setup has installed
// them, so that about 500 MB are on the disk once instead of twice, as
// the Linux package has installed its runtime's CEF since 0.2.8-dp.2
// (tools/oxt/package_dist.py hardlink_plan). Every file stays where it was
// with the bytes it had; a standalone built from the runtime gets ordinary
// copies.
//
// A copy is replaced only when a link to the file has been made beside
// it, and is put back as a copy if the link cannot take its name, so a
// drive without hard links (FAT, exFAT, some network shares) keeps the
// copies, as before. [InstallDelete] removes Runtime before every install,
// so an install over this one never writes into a linked file, and the
// uninstaller removes a link as it removes any file.
function CreateHardLink(lpFileName, lpExistingFileName: String; lpSecurityAttributes: Cardinal): Boolean;
  external 'CreateHardLinkW@kernel32.dll stdcall';

procedure LinkIdenticalFiles;
var
  Lines: TArrayOfString;
  I, P, Linked, Kept: Integer;
  Copy_, Target, Temp: String;
  CopySize, TargetSize: Integer;
begin
  Linked := 0;
  Kept := 0;
  ExtractTemporaryFile('hardlinks.txt');
  if not LoadStringsFromFile(ExpandConstant('{tmp}\hardlinks.txt'), Lines) then begin
    Log('Hard links: hardlinks.txt could not be read; the copies stay');
    exit;
  end;
  for I := 0 to GetArrayLength(Lines) - 1 do begin
    P := Pos(#9, Lines[I]);
    if P = 0 then
      continue;
    Copy_ := ExpandConstant('{app}\') + Copy(Lines[I], 1, P - 1);
    Target := ExpandConstant('{app}\') + Copy(Lines[I], P + 1, Length(Lines[I]) - P);
    if not FileExists(Copy_) or not FileExists(Target) then begin
      Log('Hard links: ' + Copy_ + ' or ' + Target + ' is not installed; left as it is');
      Kept := Kept + 1;
      continue;
    end;
    if not FileSize(Copy_, CopySize) or not FileSize(Target, TargetSize) or (CopySize <> TargetSize) then begin
      Log('Hard links: ' + Copy_ + ' is not the size of ' + Target + '; left as a copy');
      Kept := Kept + 1;
      continue;
    end;
    Temp := Copy_ + '.oxt-link';
    DeleteFile(Temp);
    if not CreateHardLink(Temp, Target, 0) then begin
      Kept := Kept + 1;
      continue;
    end;
    if not DeleteFile(Copy_) then begin
      DeleteFile(Temp);
      Kept := Kept + 1;
      continue;
    end;
    if RenameFile(Temp, Copy_) then
      Linked := Linked + 1
    else begin
      // the link could not take the copy's name: put the copy back
      if not FileCopy(Target, Copy_, False) then
        Log('Hard links: could not put ' + Copy_ + ' back');
      DeleteFile(Temp);
      Kept := Kept + 1;
    end;
  end;
  Log(Format('Hard links: %d copies linked to the identical installed file, %d kept as copies', [Linked, Kept]));
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
    LinkIdenticalFiles;
end;
#endif
