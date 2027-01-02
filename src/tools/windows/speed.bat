@echo off
rem speed.bat: demonstration B, held to 60 a second and free
call C:\games\pes_native\env.bat
set PATH=%N%\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;%PATH%
set D=C:\games\PES2021\Data
set S=%N%\source\docs\gfx\demo-b-teams.txt
%N%\build\match_speed.exe %D% %S% 12 play 2560 1440
%N%\build\match_speed.exe %D% %S% 12 play 2560 1440 free
