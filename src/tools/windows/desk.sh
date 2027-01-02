#!/bin/sh
# desk.sh <commands file> <name> <folder>: runs the commands of the file in our own program on the desktop of the Windows machine, fetches pictures and log to <folder>/<name>
V=$(cd "$(dirname "$0")" && pwd)/../vm.sh
$V 'cmd /c "more > C:\games\pes_native\desk.txt"' < $1
$V 'del /q C:\games\pes_native\out\desk\* 2>nul & schtasks /run /tn pes_native_desk >nul & (for /l %i in (1,1,240) do @if not exist C:\games\pes_native\out\desk\done.txt ping -n 2 127.0.0.1 >nul)' </dev/null
mkdir -p $3/$2; $V 'cd /d C:\games\pes_native\out\desk && tar -cf - .' </dev/null | tar -C $3/$2 -xf -; cat $3/$2/desk.log; tail -4 $3/$2/host.out; head -3 $3/$2/host.err
