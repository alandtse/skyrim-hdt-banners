<#
.SYNOPSIS
  Uploads the mod archive as an optional file to a mod page that belongs to another mod.
.DESCRIPTION
  Finds this mod's own file on the page by name and adds a version to it, or creates the file when it isn't there yet.
  The page's other files and its version number are never changed. Needs the API key in UNEX_APIKEY.
.PARAMETER FilesJson
  A saved reply of the Nexus file list, to try the script without the API. Implies -DryRun.
#>
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][int]$ModId,
    [Parameter(Mandatory)][string]$Name,
    [Parameter(Mandatory)][ValidateLength(1, 255)][string]$Description,
    [string]$Game = 'skyrimspecialedition',
    [string]$FilesJson,
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
if (-not (Test-Path $Archive)) { throw "archive not found: $Archive" }

if ($FilesJson) {
    $DryRun = $true
    $reply = Get-Content $FilesJson -Raw | ConvertFrom-Json
}
elseif ($env:UNEX_APIKEY) {
    $reply = Invoke-RestMethod "https://api.nexusmods.com/v1/games/$Game/mods/$ModId/files.json" -Headers @{ apikey = $env:UNEX_APIKEY }
}
else {
    Write-Host '::warning::UNEX_APIKEY is not set, so nothing was uploaded to Nexus.'
    return
}
if (-not $reply.files) { throw "no file list for mod $ModId" }

$own = @($reply.files | Where-Object { $_.name -eq $Name })
if ($own | Where-Object { $_.version -eq $Version }) {
    Write-Host "::notice::$Name $Version is already on Nexus."
    return
}
$previous = $own | Where-Object { $_.category_name -eq 'OPTIONAL' } | Sort-Object uploaded_timestamp | Select-Object -Last 1

$env:UNEX_FILEDESCRIPTION = $Description
$env:UNEX_PREVIOUSFILE = if ($previous) { "$($previous.file_id)" } else { '' }
$action = if ($previous) { "add version $Version to optional file $($previous.file_id)" } else { "create optional file, version $Version" }
if ($DryRun) {
    Write-Host "::notice::Dry run for '$Name' on mod ${ModId}: $action"
    return
}
Write-Host "'$Name' on mod ${ModId}: $action"
unex upload $ModId $Archive --game $Game --file-name $Name --version $Version --category optional `
    --no-version-update true --set-main-vortex false --archive-existing true
if ($LASTEXITCODE -ne 0) { throw "upload failed ($LASTEXITCODE)" }
