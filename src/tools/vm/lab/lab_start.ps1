# Starts the lab copy of the game as the Windows account peslab, on the desktop of the signed-in user. Runs as the task me_lab_start.
$c = Import-Clixml C:\games\me_lab\cred.xml
$p = Start-Process C:\games\PES2021_lab\PES2021.exe -WorkingDirectory C:\games\PES2021_lab -Credential $c -LoadUserProfile -PassThru
"{0:s} started {1}" -f (Get-Date), $p.Id | Set-Content C:\games\me_lab\start.txt
