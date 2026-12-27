# Arranca el broker, el equipo simulado y el dashboard, y los cierra al cerrar
# la ventana. Con -Controles el equipo simulado se ve, para provocar fallas.
# Sin Mosquitto instalado, abre el dashboard con su simulador interno.
param([switch]$Controles)
$ErrorActionPreference = 'Stop'

function Find-Program([string[]]$paths) {
  $paths | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
function Get-PageUrl([string]$file) { ([Uri](Join-Path $PSScriptRoot $file)).AbsoluteUri }
function Get-ByProfile([string]$dir) {
  Get-CimInstance Win32_Process -Filter "Name='msedge.exe'" |
    Where-Object { $_.CommandLine -and $_.CommandLine.Contains($dir) }
}
function Stop-ByProfile([string]$dir) {
  Get-ByProfile $dir | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
}
function Test-Port([int]$port) {
  $c = New-Object Net.Sockets.TcpClient
  try { $c.Connect('localhost', $port); $true } catch { $false } finally { $c.Close() }
}

$edge = Find-Program @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
                       "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe")
if (-not $edge) { throw 'No se encontro Microsoft Edge.' }
$broker = Find-Program @("$env:ProgramFiles\mosquitto\mosquitto.exe")

# Perfiles propios: permiten saber cuando se cerro la ventana y no tocan el Edge de siempre.
$window = Join-Path $env:TEMP 'has-dashboard'
$device = Join-Path $env:TEMP 'has-equipo'
$common = '--no-first-run', '--no-default-browser-check', '--disable-background-mode', '--disable-sync'

$already = [bool](Get-ByProfile $window)
$mosquitto = $null
try {
  $page = Get-PageUrl 'dashboard.html'
  if ($broker -and -not $already) {
    Stop-ByProfile $device
    if (-not (Test-Port 9001)) {
      $conf = Join-Path $PSScriptRoot 'mqtt\mosquitto.conf'
      $mosquitto = Start-Process $broker -ArgumentList "-c `"$conf`"" -WindowStyle Hidden -PassThru
      for ($i = 0; $i -lt 25 -and -not (Test-Port 9001); $i++) { Start-Sleep -Milliseconds 200 }
    }
    if (Test-Port 9001) {
      $sim = @("--user-data-dir=`"$device`"") + $common +
        '--disable-background-timer-throttling', '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows'
      if ($Controles) { $sim += "--app=$(Get-PageUrl 'equipo-simulado.html')" }
      else { $sim += '--headless', '--disable-gpu', (Get-PageUrl 'equipo-simulado.html') }
      Start-Process $edge -ArgumentList $sim
      $page += '?fuente=mqtt'
    }
  } elseif ($already -and $broker) { $page += '?fuente=mqtt' }

  Start-Process $edge -ArgumentList (@("--user-data-dir=`"$window`"") + $common + "--app=$page")
  if ($already) { return }   # la primera instancia se encarga de cerrar todo

  Start-Sleep -Seconds 3
  while (Get-ByProfile $window) { Start-Sleep -Seconds 1 }
}
finally {
  if (-not $already) {
    Stop-ByProfile $device
    if ($mosquitto -and -not $mosquitto.HasExited) { Stop-Process -Id $mosquitto.Id -Force }
  }
}
