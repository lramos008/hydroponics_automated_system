# Crea en el escritorio el acceso directo "HAS Hidroponia", que ejecuta
# iniciar.ps1 (broker, equipo simulado y dashboard). Si se mueve la carpeta, ejecutar de nuevo.
$ErrorActionPreference = 'Stop'
$link = Join-Path ([Environment]::GetFolderPath('Desktop')) 'HAS Hidroponia.lnk'
$shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut($link)
$shortcut.TargetPath = (Get-Command powershell.exe).Source
$shortcut.Arguments = "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$(Join-Path $PSScriptRoot 'iniciar.ps1')`""
$shortcut.WindowStyle = 7
$shortcut.IconLocation = (Join-Path $PSScriptRoot 'has.ico') + ',0'
$shortcut.Description = 'Dashboard del sistema de hidroponia'
$shortcut.Save()
Write-Host "Acceso directo creado: $link"
