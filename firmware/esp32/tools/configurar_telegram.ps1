# Carga en el ESP32 el bot de Telegram al que van los avisos. Antes:
#   1. En Telegram, hablar con @BotFather, mandar /newbot y seguir los pasos.
#   2. Abrir el bot creado y mandarle cualquier mensaje.
# La clave del bot se lee de telegram.txt (Escritorio) o se pide por teclado.
# Cerrar antes el simulador, para que el puerto quede libre.
param(
  [string]$Puerto = 'COM3',
  [string]$Archivo = (Join-Path ([Environment]::GetFolderPath('Desktop')) 'telegram.txt')
)
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

if (Test-Path -LiteralPath $Archivo) {
  $token = (Get-Content -LiteralPath $Archivo -Raw)
} else {
  $secure = Read-Host 'Pegar la clave del bot (no se muestra)' -AsSecureString
  $token = [Runtime.InteropServices.Marshal]::PtrToStringAuto(
    [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secure))
}
$token = ([string]$token -replace '^\s*(token|clave)\s*:\s*', '').Trim()
if ($token -notmatch '^\d+:[A-Za-z0-9_-]{30,}$') { throw 'Eso no parece la clave de un bot.' }

# El error de Invoke-RestMethod puede incluir la direccion, que lleva la clave.
try { $updates = Invoke-RestMethod "https://api.telegram.org/bot$token/getUpdates" }
catch { throw 'Telegram no respondio o la clave es incorrecta.' }
$chat = ($updates.result | Where-Object { $_.message } | Select-Object -Last 1).message.chat.id
if (-not $chat) { throw 'No hay mensajes: mandarle uno al bot y volver a correr esto.' }

$serial = New-Object IO.Ports.SerialPort $Puerto, 115200
$serial.Encoding = New-Object Text.UTF8Encoding $false
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$serial.Open()
try {
  $serial.Write("telegram $token $chat`n")
  Start-Sleep -Milliseconds 500
  $serial.DiscardInBuffer()
  $serial.Write("aviso Prueba: los avisos quedaron configurados`n")
  Start-Sleep -Seconds 8
  $serial.ReadExisting() -split "`n" | Where-Object { $_ -match 'avisos:' } |
    ForEach-Object { Write-Host ($_ -replace '\x1b\[[0-9;]*m', '').Trim() }
} finally { $serial.Close() }
Write-Host 'Listo. Tendria que haber llegado un mensaje de prueba al celular.'
