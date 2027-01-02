@echo off
rem build.bat <targets>: two jobs at low priority
call C:\games\pes_native\env.bat
start /low /b /wait ninja -C %N%\build -j2 -k 0 %* > %N%\build.log 2>&1
findstr /c:"FAILED" /c:"error:" /c:"unknown" %N%\build.log
powershell -NoProfile -Command "Get-Content %N%\build.log -Tail 2"
