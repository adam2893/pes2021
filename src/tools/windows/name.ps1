$N='C:\games\pes_native'; $env:PATH="$N\tools\SDL3-3.4.22\x86_64-w64-mingw32\bin;$N\tools\llvm-mingw-20261215-ucrt-x86_64\bin;$env:PATH"
$d="$N\out\" + [string][char]0x0421 + [char]0x043F + [char]0x00E9 + [char]0x65E5
New-Item -ItemType Directory -Force $d | Out-Null; Copy-Item "$N\macsaves\career_0001.sav" $d
$p=Start-Process "$N\build\pes_host.exe" -ArgumentList "--data C:\games\PES2021\Data --career --saves `"$d`" --no-log --script $N\load.txt" -PassThru -Wait -NoNewWindow -RedirectStandardOutput "$N\out\name.out"
"code $($p.ExitCode)"; (Get-ChildItem $d | Select-Object -ExpandProperty Name) -join ' '; Get-Content "$N\out\name.out" -Tail 3

