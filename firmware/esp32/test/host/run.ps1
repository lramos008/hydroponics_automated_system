# Compila y corre los tests en la PC con gcc. Necesita haber compilado el
# firmware una vez, para que exista cJSON en managed_components.
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot)
$core = Join-Path $root 'components\has_core'
$cjson = Get-ChildItem (Join-Path $root 'managed_components') -Recurse -Filter cJSON.c | Select-Object -First 1
$exe = Join-Path $env:TEMP 'has_test_core.exe'
gcc -Wall -Wextra -Wno-unused-parameter -std=gnu11 -I"$core\include" -I"$($cjson.DirectoryName)" `
  "$PSScriptRoot\test_core.c" "$core\has_proto.c" "$core\has_bridge.c" "$core\has_sim.c" "$core\has_boot.c" $cjson.FullName -lm -o $exe
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $exe
exit $LASTEXITCODE
