# Servidor estatico minimo para desarrollo (solo localhost). Uso: .\serve.ps1
param([int]$Port = 8765)
$root = [IO.Path]::GetFullPath($PSScriptRoot)
$types = @{ '.html' = 'text/html'; '.js' = 'text/javascript'; '.css' = 'text/css' }
$listener = New-Object Net.HttpListener
$listener.Prefixes.Add("http://localhost:$Port/")
$listener.Start()
Write-Host "Dashboard en http://localhost:$Port/dashboard.html  (Ctrl+C para salir)"
try {
  while ($listener.IsListening) {
    $ctx = $listener.GetContext()
    $rel = [Uri]::UnescapeDataString($ctx.Request.Url.AbsolutePath).TrimStart('/')
    if ($rel -eq '') { $rel = 'dashboard.html' }
    $file = [IO.Path]::GetFullPath((Join-Path $root $rel))
    $res = $ctx.Response
    try {
      $ext = [IO.Path]::GetExtension($file)
      if ($file.StartsWith($root + [IO.Path]::DirectorySeparatorChar) -and $types[$ext] -and (Test-Path -LiteralPath $file -PathType Leaf)) {
        $bytes = [IO.File]::ReadAllBytes($file)
        $res.ContentType = $types[$ext] + '; charset=utf-8'
        $res.Headers['Cache-Control'] = 'no-store'
        $res.OutputStream.Write($bytes, 0, $bytes.Length)
      } else { $res.StatusCode = 404 }
      $res.Close()
    } catch { }
  }
} finally { $listener.Close() }
