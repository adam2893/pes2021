@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File C:\games\PES2021\probe6\vm\selftest\selftest_vm.ps1 -Tag %1 > C:\games\PES2021\probe6\vm\selftest\selftest_console.txt 2>&1
