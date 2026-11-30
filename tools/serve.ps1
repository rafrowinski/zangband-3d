# Minimalny serwer plikow dla Zangband 3D (zapasowy, gdy nie ma Pythona).
param([int]$Port = 8000, [string]$Root = (Join-Path $PSScriptRoot '..\game'))
$Root = (Resolve-Path $Root).Path
$mime = @{ '.html'='text/html; charset=utf-8'; '.js'='application/javascript'; '.json'='application/json';
           '.wasm'='application/wasm'; '.png'='image/png'; '.txt'='text/plain'; '.css'='text/css' }
$l = New-Object System.Net.HttpListener
$l.Prefixes.Add("http://localhost:$Port/")
$l.Start()
Write-Host "Serwer dziala: http://localhost:$Port  (Ctrl+C albo zamknij okno, zeby zatrzymac)"
try {
  while ($l.IsListening) {
    $ctx = $l.GetContext(); $res = $ctx.Response
    try {
      $rel = [Uri]::UnescapeDataString($ctx.Request.Url.AbsolutePath.TrimStart('/'))
      if ($rel -eq '') { $rel = 'index.html' }
      $full = [IO.Path]::GetFullPath((Join-Path $Root $rel))
      if ($full.StartsWith($Root) -and (Test-Path $full -PathType Leaf)) {
        $bytes = [IO.File]::ReadAllBytes($full)
        $ext = [IO.Path]::GetExtension($full).ToLower()
        $res.ContentType = if ($mime.ContainsKey($ext)) { $mime[$ext] } else { 'application/octet-stream' }
        $res.ContentLength64 = $bytes.Length
        $res.OutputStream.Write($bytes, 0, $bytes.Length)
      } else { $res.StatusCode = 404 }
    } catch { $res.StatusCode = 500 } finally { $res.Close() }
  }
} finally { $l.Stop() }
