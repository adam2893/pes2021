#!/bin/sh
# Run a command on the Windows probe VM (Unraid, over Tailscale). Game folder: C:\games\PES2021.
# usage: src/tools/vm.sh '<cmd.exe command line>'      (env PES_VM overrides user@host)
exec ssh -i "$HOME/.ssh/pesrecomp_vm" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=20 \
  -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  "${PES_VM:-unraid@100.88.38.86}" "$@"
