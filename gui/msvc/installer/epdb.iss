; Encrypted Password Database installer (Inno Setup 6), 64-bit Windows, or
; 32-bit Windows with /DArch32 (11/17/2026)
;
; The installer packs the exact files of the release zip, it does not
; build anything. Build the release zip first, then from this folder:
;
;   build_installer.bat <unzipped release folder> <vc_redist.x64.exe>
;   build_installer.bat <unzipped 32-bit release folder> <vc_redist.x86.exe> x86
;
; or call ISCC directly:
;
;   "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DStageDir=C:\path\encrypted_password_database_2026_102_windows_binaries ^
;       /DRedist=C:\path\vc_redist.x64.exe epdb.iss
;
; The output is output\encrypted_password_database_<v_v>_windows_setup.exe,
; or output\encrypted_password_database_<v_v>_windows_32bit_setup.exe with
; /DArch32. The 32-bit setup has its own AppId and installs in
; Program Files (x86); both use the same user data folder.
;
; 12/18/2026: FIPS mode is opt-in (--fips, EPDB_FIPS=1 or FCRYPT_FIPS=1);
; the Windows FIPS policy does not turn it on. The setup installs the
; OpenSSL 3.5 FIPS provider (fips.dll) and openssl.exe from the same
; OpenSSL build as the programs, runs "openssl fipsinstall" (the FIPS
; self-test, which writes fipsmodule.cnf) and writes openssl.cnf in
; {app}. The programs read both from their own folder in FIPS mode, so
; OPENSSL_CONF and OPENSSL_MODULES are not set. A failed fipsinstall is
; logged and never fails the setup: only --fips then reports it.
; fips.dll and openssl.exe come from the release folder if it has them,
; else from OpenSSLDir (/DOpenSSLDir=..., default e:\3plibs\openssl64,
; or e:\3plibs\openssl32 with /DArch32): lib\ossl-modules\fips.dll and
; bin\openssl.exe.
;
; User data is never touched: databases, keys and the configuration
; file live in %USERPROFILE%\.encrypted_password_database and are left
; in place by an upgrade and by the uninstaller. Releases before
; 2026.102 were zip files with no installer, so there is no older
; install to remove; the installed program uses the same
; %USERPROFILE%\.encrypted_password_database as the unzipped programs.

#define AppVersion "2026.111"
#define AppVersionFile "2026_111"
#ifdef Arch32
  #define VcArch "x86"
  #define SetupName "windows_32bit_setup"
#else
  #define VcArch "x64"
  #define SetupName "windows_setup"
#endif
#define AppName "Encrypted Password Database"
#define AppExe "encrypted_password_database.exe"

#ifndef StageDir
  #error Define StageDir, the unzipped release zip folder: ISCC /DStageDir=... /DRedist=... epdb.iss
#endif
#ifndef Redist
  #error Define Redist, the path of vc_redist.x64.exe (vc_redist.x86.exe with /DArch32)
#endif

; 12/18/2026: The OpenSSL FIPS provider and openssl.exe, see above
#ifndef OpenSSLDir
  #ifdef Arch32
    #define OpenSSLDir "e:\3plibs\openssl32"
  #else
    #define OpenSSLDir "e:\3plibs\openssl64"
  #endif
#endif
#if FileExists(StageDir + "\fips.dll")
  #define FipsDll StageDir + "\fips.dll"
#else
  #define FipsDll OpenSSLDir + "\lib\ossl-modules\fips.dll"
#endif
#if FileExists(StageDir + "\openssl.exe")
  #define OpenSSLExe StageDir + "\openssl.exe"
#else
  #define OpenSSLExe OpenSSLDir + "\bin\openssl.exe"
#endif
#if !FileExists(FipsDll)
  #error fips.dll not found in StageDir or OpenSSLDir\lib\ossl-modules: build OpenSSL with enable-fips and nmake install_fips, or pass /DOpenSSLDir=...
#endif
#if !FileExists(OpenSSLExe)
  #error openssl.exe not found in StageDir or OpenSSLDir\bin: pass /DOpenSSLDir=... (the OpenSSL 3.5 build of this setup's architecture)
#endif

[Setup]
; Keep these AppIds for every release so a new setup upgrades in place
#ifdef Arch32
AppId={{E9916811-6FBD-4705-88F0-CC397BDC9B97}
#else
AppId={{2E131134-605A-4BF4-ADD0-2DFF8FF2A0E3}
#endif
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=DataReel
AppPublisherURL=https://datareel.com
AppSupportURL=https://datareel.com/encrypted_password_database/help/
VersionInfoVersion={#AppVersion}
VersionInfoCompany=DataReel
DefaultDirName={autopf}\DataReel\Encrypted Password Database
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired=admin
#ifdef Arch32
ArchitecturesAllowed=x86compatible
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif
; UTF-8 text needs Windows 10 version 1903 or later
MinVersion=10.0.18362
OutputBaseFilename=encrypted_password_database_{#AppVersionFile}_{#SetupName}
OutputDir=output
LicenseFile=..\..\..\LICENSE
SetupIconFile=..\..\icons\encrypted_password_database.ico
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
ChangesEnvironment=yes
CloseApplications=yes
UninstallDisplayName={#AppName} {#AppVersion}
UninstallDisplayIcon={app}\{#AppExe}

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "addpath"; Description: "Add the program folder to the system PATH (for epdb_auth_tool and fcrypt)"; GroupDescription: "Command line:"; Flags: unchecked

[Files]
Source: "{#StageDir}\encrypted_password_database.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\epdb_auth_tool.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\smartcard_list.bat"; DestDir: "{app}"; Flags: ignoreversion
; 11/27/2026: fcrypt, fdecrypt and fmigrate (file encryption), the fcrypt
; release that EPDB bundles, copied into the release zip from the fcrypt
; Windows release zip of the same version and architecture
Source: "{#StageDir}\fcrypt.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\fdecrypt.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\fmigrate.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\..\fcrypt\README.txt"; DestDir: "{app}\docs"; DestName: "fcrypt_README.txt"; Flags: ignoreversion
Source: "..\..\..\fcrypt\LICENSE"; DestDir: "{app}\docs"; DestName: "fcrypt_LICENSE.txt"; Flags: ignoreversion
; 12/18/2026: The OpenSSL 3.5 FIPS provider and openssl.exe (for
; fipsinstall at install), same OpenSSL build and architecture
Source: "{#FipsDll}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#OpenSSLExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\README.txt"; DestDir: "{app}"; DestName: "README_windows.txt"; Flags: ignoreversion
Source: "{#StageDir}\sha256sum.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\..\README.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
; 11/18/2026: The white paper and the AI-assisted guide files, as on the web site
Source: "..\..\..\docs\security_design.html"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\..\AGENTS.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\..\CLAUDE.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\..\GEMINI.md"; DestDir: "{app}\docs"; Flags: ignoreversion
; 11/26/2026: The help pages for Help > Help Contents (docs\make_help_html.py)
Source: "..\..\..\docs\help\*"; DestDir: "{app}\docs\help"; Flags: ignoreversion recursesubdirs
Source: "{#Redist}"; DestDir: "{tmp}"; DestName: "vc_redist.{#VcArch}.exe"; Flags: deleteafterinstall; Check: VCRuntimeNeeded

[InstallDelete]
; 11/26/2026: The help of the release installed before, so no old page stays
Type: filesandordirs; Name: "{app}\docs\help"
; 12/18/2026: fipsmodule.cnf is made again for the new fips.dll
Type: files; Name: "{app}\fipsmodule.cnf"

[UninstallDelete]
; 12/18/2026: Made at install, not by [Files]
Type: files; Name: "{app}\fipsmodule.cnf"
Type: files; Name: "{app}\openssl.cnf"

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
; 12/18/2026: FIPS mode is opt-in; this extra shortcut starts the GUI with --fips
Name: "{group}\{#AppName} (FIPS mode)"; Filename: "{app}\{#AppExe}"; Parameters: "--fips"; Comment: "Encrypted Password Database in FIPS 140-3 mode (OpenSSL FIPS provider only)"
Name: "{group}\README"; Filename: "{app}\README.txt"
Name: "{group}\Security Design (white paper)"; Filename: "{app}\docs\security_design.html"
Name: "{group}\Help"; Filename: "{app}\docs\help\index.html"
Name: "{group}\List Smart Cards (no PIN)"; Filename: "{app}\smartcard_list.bat"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{tmp}\vc_redist.{#VcArch}.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing the Microsoft Visual C++ runtime..."; Flags: waituntilterminated; Check: VCRuntimeNeeded
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Registry]
Root: HKLM; Subkey: "SYSTEM\CurrentControlSet\Control\Session Manager\Environment"; ValueType: expandsz; ValueName: "Path"; ValueData: "{olddata};{app}"; Tasks: addpath; Check: NeedsAddPath(ExpandConstant('{app}'))

[Code]
// The x86 runtime registers in the 32-bit registry view; the PATH lives
// in the native view (not redirected)
#ifdef Arch32
const RtRoot = HKLM32; EnvRoot = HKLM;
#else
const RtRoot = HKLM64; EnvRoot = HKLM64;
#endif

// The programs are built with MSVC 14.52 and need a VC++ 2015-2026
// runtime ({#VcArch}) of that version or newer
function VCRuntimeNeeded: Boolean;
var
  Installed, Minor, Bld: Cardinal;
begin
  Result := True;
  if RegQueryDWordValue(RtRoot, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\{#VcArch}', 'Installed', Installed) and
     (Installed = 1) and
     RegQueryDWordValue(RtRoot, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\{#VcArch}', 'Minor', Minor) and
     RegQueryDWordValue(RtRoot, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\{#VcArch}', 'Bld', Bld) then
    Result := (Minor < 52) or ((Minor = 52) and (Bld < 37025));
end;

function NeedsAddPath(Dir: String): Boolean;
var
  Path: String;
begin
  if not RegQueryStringValue(EnvRoot, 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment', 'Path', Path) then
  begin
    Result := True;
    exit;
  end;
  Result := Pos(';' + Uppercase(Dir) + ';', ';' + Uppercase(Path) + ';') = 0;
end;

// 12/18/2026: Set up the FIPS provider for FIPS mode (opt-in): run the
// FIPS self-test, which writes fipsmodule.cnf, and write openssl.cnf next
// to the programs. Nothing here can fail the setup: a failure is logged
// (Setup log, /LOG) and only --fips or EPDB_FIPS=1 then reports it.
procedure SetupFipsProvider();
var
  App, AppFwd, Conf: String;
  ResultCode: Integer;
begin
  App := ExpandConstant('{app}');
  if not Exec(App + '\openssl.exe',
              'fipsinstall -out "' + App + '\fipsmodule.cnf" -module "' + App + '\fips.dll"',
              App, SW_HIDE, ewWaitUntilTerminated, ResultCode) then
  begin
    Log('FIPS: could not run openssl.exe fipsinstall: ' + SysErrorMessage(ResultCode) + '. FIPS mode (opt-in) will not be available until it is run.');
  end
  else if (ResultCode <> 0) or not FileExists(App + '\fipsmodule.cnf') then
  begin
    Log('FIPS: openssl fipsinstall failed, exit code ' + IntToStr(ResultCode) + '. FIPS mode (opt-in) will not be available until it is run again.');
  end
  else
    Log('FIPS: openssl fipsinstall passed, wrote ' + App + '\fipsmodule.cnf');

  // OpenSSL reads a backslash as an escape character, so the .include
  // path uses forward slashes. A path with spaces needs no quotes.
  AppFwd := App;
  StringChangeEx(AppFwd, '\', '/', True);
  Conf := 'config_diagnostics = 1' + #13#10 +
          'openssl_conf = openssl_init' + #13#10 +
          '.include ' + AppFwd + '/fipsmodule.cnf' + #13#10 +
          '[openssl_init]' + #13#10 +
          'providers = provider_sect' + #13#10 +
          '[provider_sect]' + #13#10 +
          'fips = fips_sect' + #13#10 +
          'base = base_sect' + #13#10 +
          'default = default_sect' + #13#10 +
          '[base_sect]' + #13#10 +
          'activate = 1' + #13#10 +
          '[default_sect]' + #13#10 +
          'activate = 1' + #13#10;
  if not SaveStringToFile(App + '\openssl.cnf', Conf, False) then
    Log('FIPS: could not write ' + App + '\openssl.cnf');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    try
      SetupFipsProvider();
    except
      Log('FIPS: setting up the FIPS provider failed: ' + GetExceptionMessage);
    end;
  end;
end;

// Remove the program folder from the system PATH on uninstall. Nothing
// in %USERPROFILE%\.encrypted_password_database is removed.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Path, Dir: String;
  P: Integer;
begin
  if CurUninstallStep <> usUninstall then exit;
  if not RegQueryStringValue(EnvRoot, 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment', 'Path', Path) then exit;
  Dir := ExpandConstant('{app}');
  P := Pos(';' + Uppercase(Dir), Uppercase(Path));
  if P > 0 then
  begin
    Delete(Path, P, Length(Dir) + 1);
    RegWriteExpandStringValue(EnvRoot, 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment', 'Path', Path);
  end;
end;
