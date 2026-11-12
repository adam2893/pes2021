#!/bin/sh
# usage: src/tools/vmui/ui.sh '<commands, ; separated>' [png to fetch into private-reference/vmui/]
# Runs ui.ps1 commands in the VM's desktop session and waits for them to finish.
cd "$(dirname "$0")/../../.." || exit 1
O="-q -i $HOME/.ssh/pesrecomp_vm -o IdentitiesOnly=yes -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR"
mkdir -p private-reference/vmui
printf '%s\n' "$1" | tr ';' '\n' > private-reference/vmui/ui_cmd.txt
scp $O private-reference/vmui/ui_cmd.txt "unraid@100.88.38.86:C:/games/PES2021/probe6/ui_cmd.txt" || exit 1
src/tools/vm.sh 'del C:\games\PES2021\probe6\ui_done.txt 2>nul & schtasks /run /tn pesprobe90 >nul'
i=0; until src/tools/vm.sh 'if exist C:\games\PES2021\probe6\ui_done.txt echo yes' | grep -q yes; do i=$((i+1)); [ $i -gt ${UI_TRIES:-60} ] && { echo timeout; exit 1; }; sleep 2; done
[ -n "$2" ] && scp $O "unraid@100.88.38.86:C:/games/PES2021/probe6/$2" private-reference/vmui/ && echo "private-reference/vmui/$2"
