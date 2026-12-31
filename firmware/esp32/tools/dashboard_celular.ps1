# Habilita el dashboard en el celular (misma red WiFi): pide una clave la primera
# vez, arranca el broker y sirve la pagina en la red. Correr antes, al menos una
# vez, "Conectar WiFi.cmd".
# Cambiar la clave: borrar local\celular.passwd y volver a correr esto.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$local = Join-Path $root 'local'
$mosquitto = "$env:ProgramFiles\mosquitto"
$python = 'C:\Espressif\tools\python\v6.1.1\venv\Scripts\python.exe'
$dashboard = Join-Path (Split-Path (Split-Path $root)) 'software\dashboard'
. (Join-Path $PSScriptRoot 'broker.ps1')
if (-not (Test-Path -LiteralPath (Join-Path $local 'mosquitto.passwd'))) { throw 'Correr antes "Conectar WiFi.cmd".' }

$phone = Join-Path $local 'celular.passwd'
if (-not (Test-Path -LiteralPath $phone)) {
  Write-Host 'Elegir una clave para entrar desde el celular (se pide dos veces, no se muestra).'
  & "$mosquitto\mosquitto_passwd.exe" -c $phone celular
  if ($LASTEXITCODE) { Remove-Item -LiteralPath $phone -ErrorAction SilentlyContinue; throw 'No se guardo la clave.' }
}
$conf = Write-BrokerConf $local

# El broker que estuviera corriendo con esta configuracion se reinicia.
Get-CimInstance Win32_Process -Filter "Name='mosquitto.exe'" |
  Where-Object { $_.CommandLine -like "*$conf*" } |
  ForEach-Object { Stop-Process -Id $_.ProcessId -Force }
Start-Process "$mosquitto\mosquitto.exe" -ArgumentList '-c', "`"$conf`"" -WindowStyle Minimized
Start-Process $python -ArgumentList "`"$dashboard\serve_lan.py`"" -WindowStyle Minimized

$ip = (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | Select-Object -First 1).IPv4Address.IPAddress
Write-Host ''
Write-Host "En el celular, en la misma red WiFi, abrir:  http://${ip}:8766/dashboard.html"
Write-Host 'Si Windows pregunta por el firewall, permitir solo en redes privadas.'
Write-Host 'Quedan dos ventanas minimizadas (broker y pagina): cerrarlas para terminar.'
