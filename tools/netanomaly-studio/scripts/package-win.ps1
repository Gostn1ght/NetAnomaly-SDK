Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if (-not $IsWindows -or [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64') { throw 'Use an x64 Windows runner' }
Push-Location (Join-Path $PSScriptRoot '..')
try {
  & node node_modules/electron/install.js
  if ($LASTEXITCODE -ne 0) { throw 'Electron download failed' }
  $runtime = (Resolve-Path -LiteralPath 'node_modules/electron/dist/electron.exe').Path
  $dist = Join-Path (Get-Location) 'dist'
  $stage = Join-Path $dist ('NetAnomaly-Studio-' + [Guid]::NewGuid().ToString('N'))
  New-Item -ItemType Directory -Force -Path $stage | Out-Null
  Get-ChildItem -LiteralPath (Split-Path -Parent $runtime) | Copy-Item -Destination $stage -Recurse
  $exe = Join-Path $stage 'NetAnomaly Studio.exe'
  Rename-Item -LiteralPath (Join-Path $stage 'electron.exe') -NewName 'NetAnomaly Studio.exe'
  $appPath = Join-Path $stage 'resources/app'
  New-Item -ItemType Directory -Force -Path $appPath | Out-Null
  Copy-Item -LiteralPath @('package.json','main.cjs','web') -Destination $appPath -Recurse
  Copy-Item -LiteralPath 'README.md' -Destination $stage
  Copy-Item -LiteralPath 'node_modules/three/LICENSE' -Destination (Join-Path $stage 'LICENSE-Three.js.txt')
  if (-not (Test-Path -LiteralPath (Join-Path $appPath 'web/studio.js') -PathType Leaf)) { throw 'Web bundle missing' }
  $out = Join-Path $dist 'NetAnomaly-Studio-win-x64.zip'
  Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $out -CompressionLevel Fastest -Force
  if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Executable missing' }
  Get-FileHash -LiteralPath $out -Algorithm SHA256 | Format-List
} finally { Pop-Location }
