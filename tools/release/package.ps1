<#
.SYNOPSIS
  Assembles the mod archive from the built binaries. CI (release.yaml) and a local dry run use the same script.
.DESCRIPTION
  The archive root is the game's Data folder. It holds only this fork's plugin: the models, textures, physics files and
  BannerPhysics.ini come from the original mod, which has to be installed first.
.PARAMETER Bin
  Folder holding BannerPhysics.dll, BannerPhysics.pdb and THIRD-PARTY-NOTICES.txt.
#>
param(
    [Parameter(Mandatory)][string]$Tag,
    [string]$Bin = 'bin',
    [string]$Out = '.'
)
$ErrorActionPreference = 'Stop'
$seven = (Get-Command 7z, 7zz, 7za -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (-not $seven) { $seven = "$env:ProgramFiles\7-Zip\7z.exe" }
if (-not (Test-Path $seven)) { throw '7z not found' }

foreach ($required in 'BannerPhysics.dll', 'BannerPhysics.pdb', 'THIRD-PARTY-NOTICES.txt') {
    if (-not (Test-Path (Join-Path $Bin $required))) { throw "missing $required in $Bin" }
}

$repo = Split-Path (Split-Path $PSScriptRoot)
$stage = Join-Path ([IO.Path]::GetTempPath()) ("banners-pkg-" + [guid]::NewGuid().ToString('N'))
$plugins = Join-Path $stage 'SKSE/Plugins'
$docs = Join-Path $stage 'Docs/BannerPhysics'
New-Item -ItemType Directory -Force $plugins, $docs | Out-Null
Copy-Item (Join-Path $Bin 'BannerPhysics.dll'), (Join-Path $Bin 'BannerPhysics.pdb') $plugins
Copy-Item (Join-Path $repo 'LICENSE') (Join-Path $docs 'LICENSE.txt')
Copy-Item (Join-Path $Bin 'THIRD-PARTY-NOTICES.txt') $docs

$archive = Join-Path (Resolve-Path $Out) "BannerPhysics-fork-$Tag.7z"
if (Test-Path $archive) { Remove-Item $archive }
Push-Location $stage
try { & $seven a -t7z -mx=9 $archive 'SKSE' 'Docs' | Out-Null; if ($LASTEXITCODE -ne 0) { throw "7z failed ($LASTEXITCODE)" } } finally { Pop-Location }
Remove-Item $stage -Recurse -Force

& $seven l $archive | Select-Object -Last 14
if ($env:GITHUB_OUTPUT) { "archive=$archive" | Out-File -Append -Encoding utf8 $env:GITHUB_OUTPUT }
Write-Host "Built $archive"
