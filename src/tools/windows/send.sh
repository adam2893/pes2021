#!/bin/sh
# Sends this tree, the scripts beside this file and the recordings to the Windows machine: send.sh <folder with recordings>
set -e
here=$(cd "$(dirname "$0")" && pwd); cd "$here/../../.."
COPYFILE_DISABLE=1 tar --no-xattrs -cf - CMakeLists.txt cmake src tests docs/public-progress.json docs/gfx docs/me | src/tools/vm.sh 'mkdir C:\games\pes_native\source 2>nul & cd /d C:\games\pes_native\source && tar -xf -'
COPYFILE_DISABLE=1 tar --no-xattrs -cf - -C "$here" . | src/tools/vm.sh 'cd /d C:\games\pes_native && tar -xf -'
[ -z "$1" ] || COPYFILE_DISABLE=1 tar --no-xattrs -cf - -C "$1" . | src/tools/vm.sh 'mkdir C:\games\pes_native\rec 2>nul & cd /d C:\games\pes_native\rec && tar -xf -'
