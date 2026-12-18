@echo off
rem Builds output\encrypted_password_database_<v_v>_windows_setup.exe from
rem an unzipped release zip folder and vc_redist.x64.exe, or with "x86" as
rem the third argument output\encrypted_password_database_<v_v>_windows_32bit_setup.exe
rem from the unzipped 32-bit release zip folder and vc_redist.x86.exe.
rem Usage: build_installer.bat <unzipped release folder> <vc_redist.x64.exe> [x64|x86] [OpenSSL install folder]
rem vc_redist.x64.exe and vc_redist.x86.exe are in the Visual Studio folder VC\Redist\MSVC\<version>
rem 12/18/2026: The setup ships fips.dll and openssl.exe (FIPS mode is
rem opt-in). They are taken from the release folder if it has them, else
rem from the OpenSSL install folder of the same build and architecture
rem (lib\ossl-modules\fips.dll and bin\openssl.exe), by default
rem e:\3plibs\openssl64, or e:\3plibs\openssl32 for x86.
if "%~2"=="" (
  echo Usage: %0 release_folder vc_redist.exe [x64^|x86] [openssl_install_folder]
  exit /b 1
)
cd /d %~dp0
set EPDB_ARCH_OPT=
set EPDB_OSSL=e:\3plibs\openssl64
if /i "%~3"=="x86" (
  set EPDB_ARCH_OPT=/DArch32
  set EPDB_OSSL=e:\3plibs\openssl32
)
if not "%~4"=="" set EPDB_OSSL=%~f4
set EPDB_FIPS_OK=0
if exist "%~f1\fips.dll" set EPDB_FIPS_OK=1
if exist "%EPDB_OSSL%\lib\ossl-modules\fips.dll" set EPDB_FIPS_OK=1
if "%EPDB_FIPS_OK%"=="0" (
  echo ERROR: fips.dll is in neither %~f1 nor %EPDB_OSSL%\lib\ossl-modules
  exit /b 1
)
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" %EPDB_ARCH_OPT% "/DStageDir=%~f1" "/DRedist=%~f2" "/DOpenSSLDir=%EPDB_OSSL%" epdb.iss
