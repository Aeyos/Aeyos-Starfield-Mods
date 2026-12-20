param(
    [string]$Configuration = "Release",
    [string]$Version = "1.0.5"
)

$ErrorActionPreference = "Stop"

$repo = $PSScriptRoot
$buildDll = Join-Path $repo "build\windows\x64\release\DontTouchMyFavs.dll"
if (!(Test-Path $buildDll)) {
    $buildDll = Join-Path $repo "build\DontTouchMyFavs.dll"
}
if (!(Test-Path $buildDll)) {
    throw "Built DLL not found. Build the plugin first: cmake --build build --config $Configuration"
}

$packageRoot = Join-Path $repo "Package"
$pluginDir = Join-Path $packageRoot "Data\SFSE\Plugins"
$archive = Join-Path $packageRoot "DontTouchMyFavs.v$Version.zip"

New-Item -ItemType Directory -Force $pluginDir | Out-Null
Copy-Item $buildDll (Join-Path $pluginDir "DontTouchMyFavs.dll") -Force

if (Test-Path $archive) {
    Remove-Item $archive -Force
}

Compress-Archive -Path (Join-Path $packageRoot "Data") -DestinationPath $archive -Force

Write-Host "Packaged: $archive"
Write-Host "Contents:"
Get-ChildItem $pluginDir -Recurse | ForEach-Object { Write-Host "  $($_.FullName.Substring($packageRoot.Length + 1))" }
