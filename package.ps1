# Build the players' setup: one exe (launcher\launcher.c) with the DLL inside it. It installs per user into its own
# editor folder, so the game's folder and online play are never touched.
#   powershell -ExecutionPolicy Bypass -File package.ps1
# Output: dist\MX Simulator Editor Setup <version>.exe
$ErrorActionPreference = "Stop"

# Always build first, so the setup never carries an old DLL.
& (Join-Path $PSScriptRoot "build.bat")
if ($LASTEXITCODE -ne 0) { throw "build.bat failed." }

$dll = Join-Path $PSScriptRoot "build\opengl32.dll"
if (-not ([IO.File]::ReadAllText($dll, [Text.Encoding]::ASCII) -match "MXMOD_PRETEND_UNARMED")) {
    throw "$dll isn't the editor mod (its marker MXMOD_PRETEND_UNARMED is missing)."
}
$version = (Select-String -Path (Join-Path $PSScriptRoot "src\protocol.h") -Pattern 'MXMOD_VERSION "([^"]+)"').Matches[0].Groups[1].Value

$dist = Join-Path $PSScriptRoot "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$setup = Join-Path $dist "MX Simulator Editor Setup $version.exe"
Copy-Item (Join-Path $PSScriptRoot "build\MX Simulator Editor Setup.exe") $setup -Force
$setupHash = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
Write-Host "Built $setup"
Write-Host "SHA-256: $setupHash  (publish this with the release so players can check the download)"
