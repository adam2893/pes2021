# Install Sunshine (streaming) and the Virtual Display Driver (a permanent display, so PES can create its renderer) on the probe VM.
# Run from the Mac: B64=$(iconv -t UTF-16LE src/tools/vm_install_display.ps1 | base64); src/tools/vm.sh "powershell -NoProfile -EncodedCommand $B64"
# Expects the files staged in C:\pesvm\dl (Sunshine MSI SHA-256 1D7FED8B...0CCF, checked against GitHub's digest).
# Adds the VDD signer (SignPath Foundation) to LocalMachine\TrustedPublisher so the driver installs without a prompt.
$ErrorActionPreference='Continue'; $ProgressPreference='SilentlyContinue'
$d='C:\pesvm\dl'
if ((Get-FileHash "$d\sunshine.msi").Hash -ne '1D7FED8BEECD5889DC7FF14CF9F42D6D38F37C3066C13C6C2A5F4E91847E0CCF') { throw 'sunshine.msi hash mismatch' }
$p=Start-Process msiexec -ArgumentList '/i',"$d\sunshine.msi",'/qn','/norestart','/l*v',"$d\sunshine-install.log" -Wait -PassThru; "sunshine msi exit $($p.ExitCode)"
$cert=(Get-AuthenticodeSignature "$d\vdd\VirtualDisplayDriver\mttvdd.cat").SignerCertificate
$st=New-Object Security.Cryptography.X509Certificates.X509Store('TrustedPublisher','LocalMachine'); $st.Open('ReadWrite'); $st.Add($cert); $st.Close(); "trusted publisher added: $($cert.Thumbprint)"
New-Item -ItemType Directory -Force C:\VirtualDisplayDriver | Out-Null
Copy-Item -Force "$d\vdd\VirtualDisplayDriver\vdd_settings.xml" C:\VirtualDisplayDriver\
$n="$d\nefcon\x64\nefconc.exe"
& $n --create-device-node --hardware-id 'Root\MttVDD' --class-name Display --class-guid '4d36e968-e325-11ce-bfc1-08002be10318'; "create node exit $LASTEXITCODE"
& $n --install-driver --inf-path "$d\vdd\VirtualDisplayDriver\MttVDD.inf"; "install driver exit $LASTEXITCODE"
Start-Sleep 8
Get-CimInstance Win32_VideoController | ForEach-Object { "$($_.Name) | $($_.Status) | $($_.CurrentHorizontalResolution)x$($_.CurrentVerticalResolution)" }
Get-Service -Name *sunshine* | ForEach-Object { "$($_.Name) $($_.Status) $($_.StartType)" }
