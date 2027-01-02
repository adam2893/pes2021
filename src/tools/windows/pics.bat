@echo off
call C:\games\pes_native\env.bat
set PATH=%N%\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;%PATH%
set D=C:\games\PES2021\Data
set H=%N%\build\pes_host.exe
set O=%N%\out\pic
set S=%N%\source\docs\gfx
if not exist %O% mkdir %O%
call :run menu --menu --saves %N%\out\saves2 --no-log --frames 200
call :run demoa --player --frames 30
call :run demob --practice --3d --start %S%\demo-b-teams.txt --frames 60
call :run demob-goal --practice --3d --start %S%\demo-b-goal.txt --frames 60
call :run demob-st016 --practice --3d --ground st016:night --start %S%\demo-b-teams.txt --frames 60
call :run plain --practice --start %S%\demo-b-teams.txt --frames 60
exit /b
:run
set n=%1
shift
set a=
:more
if "%1"=="" goto go
set a=%a% %1
shift
goto more
:go
%H% --data %D% %a% --snapshot %O%\%n%.bmp > %O%\%n%.log 2>&1 < nul
echo %n% %errorlevel%
exit /b
