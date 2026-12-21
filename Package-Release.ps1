# Builds one mod and creates Package\<Mod>.v<version>.zip for a mod manager.
#   .\Package-Release.ps1 -Mod DontTouchMyFavs
#   .\Package-Release.ps1 -Mod FkingAutosave
param(
    [Parameter(Mandatory)]
    [ValidateSet("DontTouchMyFavs", "FkingAutosave")]
    [string]$Mod
)
$ErrorActionPreference = "Stop"

$repo = $PSScriptRoot
$modDir = "$repo\mods\$Mod"
$version = [regex]::Match((Get-Content "$modDir\xmake.lua" -Raw), 'set_version\("([^"]+)"\)').Groups[1].Value
if (!$version) { throw "No set_version in $modDir\xmake.lua" }
$archive = "$repo\Package\$Mod.v$version.zip"
$staging = "$repo\build\package\$Mod"
$plugins = "$staging\Data\SFSE\Plugins"

$xmake = (Get-Command xmake -ErrorAction SilentlyContinue).Source
if (!$xmake) { $xmake = "$env:ProgramFiles\xmake\xmake.exe" }

Push-Location $repo
try {
    & $xmake config -y -p windows -a x64 -m release
    if ($LASTEXITCODE -ne 0) { throw "xmake config failed" }
    & $xmake build -y $Mod
    if ($LASTEXITCODE -ne 0) { throw "Build failed" }
    & $xmake build -y "${Mod}Tests"
    if ($LASTEXITCODE -ne 0) { throw "Test build failed" }
    & $xmake run "${Mod}Tests"
    if ($LASTEXITCODE -ne 0) { throw "Tests failed" }
} finally {
    Pop-Location
}

if (Test-Path $staging) { Remove-Item $staging -Recurse -Force }
New-Item -ItemType Directory -Force $plugins, "$repo\Package" | Out-Null
Copy-Item "$repo\build\windows\x64\release\$Mod.dll", "$modDir\$Mod.ini" $plugins
Compress-Archive -Path "$staging\Data" -DestinationPath $archive -Force
Write-Host "Packaged: $archive"
