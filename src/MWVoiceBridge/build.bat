@echo off
setlocal
set VCVARS="C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
if not exist %VCVARS% (
    echo ERROR: vcvars32.bat not found at %VCVARS%
    exit /b 1
)
call %VCVARS%
if errorlevel 1 exit /b 1

set OUTDIR=%~dp0..\..\scripts
if not exist "%OUTDIR%" mkdir "%OUTDIR%"

pushd "%~dp0"
cl /nologo /std:c++17 /O2 /LD /EHsc /MT /W3 ^
   /Fe:"%OUTDIR%\MWVoiceBridge.asi" ^
   dllmain.cpp audio_options_hook.cpp telemetry_hook.cpp sidecar_launcher.cpp d3d9_overlay_hook.cpp ^
   /link /SUBSYSTEM:WINDOWS user32.lib advapi32.lib
set ERR=%ERRORLEVEL%
del /Q *.obj *.exp *.lib 2>nul
popd
exit /b %ERR%
