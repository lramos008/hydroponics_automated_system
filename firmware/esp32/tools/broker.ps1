# Configuracion del broker en local\ (fuera de git), comun a los scripts de tools\.
# Si ya se cargo la clave del celular, agrega el puerto 9002 para la red.
function Write-BrokerConf([string]$local) {
  $conf = Join-Path $local 'mosquitto.conf'
  $text = @"
per_listener_settings true
persistence false
listener 1883
allow_anonymous false
password_file $(Join-Path $local 'mosquitto.passwd')
listener 1884 localhost
allow_anonymous true
listener 9001 localhost
protocol websockets
allow_anonymous true
"@
  $phone = Join-Path $local 'celular.passwd'
  if (Test-Path -LiteralPath $phone) {
    # El celular puede ver todo y mandar comandos, nada mas.
    $acl = Join-Path $local 'celular.acl'
    "user celular`ntopic read has/#`ntopic write has/cmd" | Set-Content -LiteralPath $acl -Encoding ascii
    $text += @"

listener 9002
protocol websockets
allow_anonymous false
password_file $phone
acl_file $acl
"@
  }
  $text | Set-Content -LiteralPath $conf -Encoding ascii
  $conf
}
