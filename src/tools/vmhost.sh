#!/bin/sh
# Run a command on the Unraid host that runs the probe VM (libvirt domain "Windows 10").
# usage: src/tools/vmhost.sh '<shell command>'     (env PES_VMHOST overrides root@host)
exec ssh -i "$HOME/.ssh/pesrecomp_vm" -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=15 \
  -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR \
  "${PES_VMHOST:-root@100.79.94.128}" "$@"
