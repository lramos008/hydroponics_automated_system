# Lee la red de pass.txt (Escritorio), la carga en el ESP32 por USB, crea el
# usuario del broker y arranca Mosquitto en la red local.
# pass.txt: solo la clave (se usa la red actual de la PC) o nombre y clave en dos lineas.
param(
  [string]$Puerto = 'COM3',
  [string]$Archivo = (Join-Path ([Environment]::GetFolderPath('Desktop')) 'pass.txt')
)
$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot
if (-not (Test-Path -LiteralPath $Archivo)) { throw "Falta $Archivo" }
$lines = @(Get-Content -LiteralPath $Archivo -Encoding UTF8 | Where-Object { $_ -ne '' })
if ($lines.Count -eq 0) { throw 'El archivo esta vacio.' }
# Se aceptan las lineas con etiqueta ("SSID: nombre", "Clave: xxxx").
$lines = @($lines | ForEach-Object { $_ -replace '^\s*(ssid|red|wifi|nombre|clave|contrase.a|password|pass)\s*:\s*', '' })
if ($lines.Count -eq 1) {
  $ssid = (Get-NetConnectionProfile | Where-Object { $_.InterfaceAlias -like '*Wi-Fi*' } | Select-Object -First 1).Name
  if (-not $ssid) { throw 'La PC no esta en una red WiFi: poner el nombre en la linea 1 y la clave en la 2.' }
  $lines = @($ssid, $lines[0])
}
Write-Host "Red: $($lines[0])"

function Quote([string]$s) { '"' + $s.Replace('\', '\\').Replace('"', '\"') + '"' }

$mosquitto = "$env:ProgramFiles\mosquitto"
$local = Join-Path $root 'local'
New-Item -ItemType Directory -Force $local | Out-Null

# Clave del broker: se genera aca y queda en local\ (fuera de git).
$passFile = Join-Path $local 'mqtt-clave.txt'
if (-not (Test-Path -LiteralPath $passFile)) {
  $bytes = New-Object byte[] 18
  [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
  [IO.File]::WriteAllText($passFile, [Convert]::ToBase64String($bytes).Replace('+', 'A').Replace('/', 'B'))
}
$mqttPass = [IO.File]::ReadAllText($passFile).Trim()
$users = Join-Path $local 'mosquitto.passwd'
& "$mosquitto\mosquitto_passwd.exe" -c -b $users has $mqttPass

$conf = Join-Path $local 'mosquitto.conf'
@"
per_listener_settings true
persistence false
listener 1883
allow_anonymous false
password_file $users
listener 1884 localhost
allow_anonymous true
listener 9001 localhost
protocol websockets
allow_anonymous true
"@ | Set-Content -LiteralPath $conf -Encoding ascii

# IP de esta PC en la red (la interfaz que tiene salida).
$ip = (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | Select-Object -First 1).IPv4Address.IPAddress
if (-not $ip) { throw 'La PC no esta conectada a una red.' }

$serial = New-Object IO.Ports.SerialPort $Puerto, 115200
$serial.Encoding = New-Object Text.UTF8Encoding $false
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$serial.Open()
try {
  $serial.Write("wifi $(Quote $lines[0]) $(Quote $lines[1])`n")
  Start-Sleep -Milliseconds 500
  $serial.Write("broker mqtt://${ip}:1883 has $(Quote $mqttPass)`n")
  Start-Sleep -Seconds 1
} finally { $serial.Close() }

Write-Host "Listo: red cargada en el ESP32, broker en ${ip}:1883."
$dashboard = Join-Path (Split-Path (Split-Path $root)) 'software\dashboard\serve.ps1'
Start-Process powershell -WindowStyle Minimized -ArgumentList '-ExecutionPolicy', 'Bypass', '-File', "`"$dashboard`""
Start-Sleep -Seconds 2
Start-Process 'http://localhost:8765/dashboard.html?fuente=mqtt'
$python = 'C:\Espressif\tools\python\v6.1.1\venv\Scripts\python.exe'
$sim = Join-Path $PSScriptRoot 'stm32_simulado.py'
Start-Process $python -ArgumentList "`"$sim`"", '--sin-puente', '--puerto', $Puerto
Write-Host 'Arrancando Mosquitto (Ctrl+C para cortar). Si Windows pregunta, permitirlo solo en redes privadas.'
& "$mosquitto\mosquitto.exe" -c $conf -v
