@echo off
setlocal EnableDelayedExpansion

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSINSTALL="

if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do (
        set "VSINSTALL=%%i"
    )
)

if not defined VSINSTALL (
    if exist "C:\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" (
        set "VSINSTALL=C:\BuildTools"
    )
)

if not defined VSINSTALL (
    echo [ERROR] Visual Studio / MSVC Build Tools not found.
    exit /b 1
)

set "VCVARS=%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" (
    echo [ERROR] vcvarsall.bat not found at %VCVARS%
    exit /b 1
)

if not exist "bin" mkdir "bin"
if not exist "obj_x86" mkdir "obj_x86"
if not exist "obj_x64" mkdir "obj_x64"

echo ========================================================
echo Building RenameFile.exe (x86 - Universal Win7/2008/Win11)
echo ========================================================
call "%VCVARS%" x64_x86 >nul
if errorlevel 1 exit /b 1

rc /nologo /fo obj_x86\app.res src\app.rc
if errorlevel 1 exit /b 1

cl /nologo /O2 /MT /EHsc /W3 /utf-8 ^
   /DUNICODE /D_UNICODE /DWINVER=0x0600 /D_WIN32_WINNT=0x0600 ^
   /Foobj_x86\ ^
   src\main.cpp src\renamer.cpp src\updater.cpp obj_x86\app.res ^
   /Fe:bin\RenameFile.exe ^
   /link /SUBSYSTEM:WINDOWS,6.00 /MANIFEST:NO /OPT:REF /OPT:ICF
if errorlevel 1 exit /b 1

echo.
echo ========================================================
echo Building RenameFile_x64.exe (x64 - Native 64-bit)
echo ========================================================
endlocal
setlocal EnableDelayedExpansion

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do (
    set "VSINSTALL=%%i"
)
if not defined VSINSTALL set "VSINSTALL=C:\BuildTools"
set "VCVARS=%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat"

call "%VCVARS%" x64 >nul
if errorlevel 1 exit /b 1

rc /nologo /fo obj_x64\app.res src\app.rc
if errorlevel 1 exit /b 1

cl /nologo /O2 /MT /EHsc /W3 /utf-8 ^
   /DUNICODE /D_UNICODE /DWINVER=0x0600 /D_WIN32_WINNT=0x0600 ^
   /Foobj_x64\ ^
   src\main.cpp src\renamer.cpp src\updater.cpp obj_x64\app.res ^
   /Fe:bin\RenameFile_x64.exe ^
   /link /SUBSYSTEM:WINDOWS,6.00 /MANIFEST:NO /OPT:REF /OPT:ICF
if errorlevel 1 exit /b 1

echo.
echo Build succeeded!
echo   bin\RenameFile.exe      (32-bit Universal: Server 2008 / Win7 / Win10 / Win11 x86 ^& x64)
echo   bin\RenameFile_x64.exe  (64-bit Native: Server 2008 x64 / Win7 x64 / Win10 / Win11 x64)
exit /b 0
