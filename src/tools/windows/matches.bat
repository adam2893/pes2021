@echo off
rem matches.bat: fingerprint of every frame of every recording in rec\, in the order of their names
call C:\games\pes_native\env.bat
set PATH=%N%\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;%PATH%
set F=
for /f "delims=" %%r in ('dir /b /on %N%\rec\*.txt') do call set F=%%F%% %N%\rec\%%r
%N%\build\match_states.exe C:\games\PES2021\Data %F% > %N%\out\states.txt
echo matches %errorlevel%
%N%\build\library_maths.exe
