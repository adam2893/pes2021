# Changes to the Windows VM on the Unraid server

2026-12-22, on the user's request ("edit the VM config on unraid so it will run more smoothly", "make sure to not mess with the ability for unraid to still have enough CPU and ram for
jellyfin"). Only the virtual machine "Windows 10" and its own disk were changed. The addresses in use, the ssh user and `C:\games\PES2021` are the same as before.

| What | Before | Now | Undo |
|---|---|---|---|
| Memory | 6 GiB | 8 GiB | definition `win10_before.xml` |
| Processor | 4 virtual processors, free to move | 6 (3 cores with 2 threads), fixed to 3 of the 6 real cores | same |
| Hyper-V features and timers | basic; Windows used the slow ACPI timer (3.58 MHz) | runtime, stimer, reset, frequencies, tlbflush, ipi, hypervclock; 10 MHz | same |
| Disk of the VM | 100 GB | 200 GB (sparse, on the array as before), C: extended | not practical; harmless |
| Virtual display driver | graphics device "default" | the Arc B580 | `C:\VirtualDisplayDriver\vdd_settings.xml.me_before` |
| Screens | the emulated VGA screen and the virtual one | only the virtual one (1440 x 900; after a restart Windows comes up with 1280 x 800, and `lab_run.ps1` sets 1440 x 900 until the next restart) | `DisplaySwitch /extend` |
| Service `ESRV_SVC_QUEENCREEK` (Intel usage statistics) | starts by itself | manual | set to Automatic |

To undo the definition: shut the VM down, `virsh define` the saved file (`private-reference/me/vmconfig/win10_before.xml`), start it.

**Result.** Before: processor at 86 to 96 %, picture encoded by the processor, 47 to 52 match steps per second. After: 52.7 to 58.1 in seven of eight samples and 49.2 in one (nominal 54), encoding on the graphics card,
the VM uses about 3.1 of its 6 threads during a match. Jellyfin answered in about 2 ms throughout, with 11 to 12 GB of memory available on the server. **Not measured:** picture rate on
the screen and how streaming feels to a player.

**Known side effects and limits**

- When the VM stopped, the graphics card went back to the server for a moment and the server's own local desktop program crashed (Xorg, for a monitor plugged into the server). It stays
  down until the server is restarted. The web page, the containers and Jellyfin were not affected.
- Jellyfin is set to use the same graphics card for converting video, but the VM holds it while it runs. Those conversions already failed on 19, 20 and 22 December, before any change here. Not touched.
- The disk of the VM lies on a hard disk of the array, so starting and loading are slow. Moving it to the SSD would help and is the user's decision.
