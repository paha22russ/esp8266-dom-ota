$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$env:PYTHONUTF8=1
python -m platformio run
if($LASTEXITCODE){throw "Build failed"}
python sign.py
if($LASTEXITCODE){throw "Signing failed"}
git add src/main.cpp src/version.h update.bin
git diff --cached --stat
git commit -m "OTA $(Get-Content src/version.h)"
if($LASTEXITCODE){throw "Commit failed"}
git push origin main
