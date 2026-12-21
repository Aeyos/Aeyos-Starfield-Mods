# Builds the plugin and creates Package\DontTouchMyFavs.v<version>.zip for a mod manager.
$ErrorActionPreference = "Stop"

$repo = $PSScriptRoot
$version = [regex]::Match((Get-Content "$repo\xmake.lua" -Raw), 'set_version\("([^"]+)"\)').Groups[1].Value
$archive = "$repo\Package\DontTouchMyFavs.v$version.zip"
$staging = "$repo\build\package"
$plugins = "$staging\Data\SFSE\Plugins"

$xmake = (Get-Command xmake -ErrorAction SilentlyContinue).Source
if (!$xmake) { $xmake = "$env:ProgramFiles\xmake\xmake.exe" }

Push-Location $repo
try {
    & $xmake config -y -p windows -a x64 -m release
    if ($LASTEXITCODE -ne 0) { throw "xmake config failed" }
    & $xmake build -y DontTouchMyFavs
    if ($LASTEXITCODE -ne 0) { throw "Build failed" }
} finally {
    Pop-Location
}

if (Test-Path $staging) { Remove-Item $staging -Recurse -Force }
New-Item -ItemType Directory -Force $plugins, "$repo\Package" | Out-Null
Copy-Item "$repo\build\windows\x64\release\DontTouchMyFavs.dll", "$repo\Plugin\DontTouchMyFavs.ini" $plugins
Compress-Archive -Path "$staging\Data" -DestinationPath $archive -Force
Write-Host "Packaged: $archive"
