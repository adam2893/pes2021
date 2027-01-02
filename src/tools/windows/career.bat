@echo off
rem career.bat: 60 days of a new career, and a save made on the Mac (macsaves\career_0001.sav) gone on with
call C:\games\pes_native\env.bat
set PATH=%N%\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;%PATH%
set H=%N%\build\pes_host.exe --data C:\games\PES2021\Data --career --no-log
if not exist %N%\out\saves mkdir %N%\out\saves
%H% --saves %N%\out\saves --script %N%\career.txt > %N%\out\career.out 2>&1
echo career %errorlevel%
%H% --saves %N%\macsaves --script %N%\load.txt > %N%\out\load.out 2>&1
echo load %errorlevel%
