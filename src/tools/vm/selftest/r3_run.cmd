@echo off
cd /d C:\games\PES2021
set D=C:\games\PES2021\probe6\vm\selftest
start "" /min powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File C:\games\PES2021\probe6\vm\replay_input.ps1 -Script %D%\r3_marker.txt -Watch %D%\out_r3\run.log -OutDir %D%\out_r3 -Tag r3
"C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe" -o -G -cf %D%\r3_main.txt -logo %D%\out_r3\run.log C:\games\PES2021\PES2021.exe
