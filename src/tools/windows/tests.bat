@echo off
rem tests.bat <programs of tests without _test>: runs each, with its last lines
call C:\games\pes_native\env.bat
set PATH=%N%\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;%PATH%
set PES_DATA=C:\games\PES2021\Data
set PES_REPLAY_OUT=%N%\out
cd /d %N%\build
:next
if "%1"=="" exit /b
%1_test.exe > %N%\out\%1.txt 2>&1 < nul
echo %1 %errorlevel%
powershell -NoProfile -Command "Get-Content %N%\out\%1.txt -Tail 2"
shift
goto next
