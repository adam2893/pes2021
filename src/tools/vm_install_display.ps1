# Install Sunshine (streaming) and the Virtual Display Driver (a permanent display, so PES can create its renderer) on the probe VM.
# Run from the Mac: B64=$(iconv -t UTF-16LE src/tools/vm_install_display.ps1 | base64); src/tools/vm.sh "powershell -NoProfile -EncodedCommand $B64"
# Expects the files staged by the download step in C:\pesvm\dl (Sunshine MSI SHA-256 1D7FED8B...0CCF, checked against GitHub).
# Adds the VDD signer (SignPath Foundation) to LocalMachine\TrustedPublisher so the driver installs without a prompt.
