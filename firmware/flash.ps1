# Build and flash one test with arduino-cli (for PCs without PlatformIO).
# Usage: .\flash.ps1 t2_buttons -Port COM8     (main firmware: .\flash.ps1 app)
param(
  [Parameter(Mandatory)][string]$Test,
  [string]$Port = "COM8"
)

$cli = (Get-Command arduino-cli -ErrorAction SilentlyContinue).Source
if (-not $cli) { $cli = "$env:LOCALAPPDATA\Programs\arduino-cli\arduino-cli.exe" }
# min_spiffs: the main firmware (Bluetooth + Wi-Fi) needs the 1.9 MB app space
$fqbn = "esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs"

$src = Join-Path $PSScriptRoot $(if ($Test -eq "app") { "app" } else { "tests\$Test" })
if (-not (Test-Path $src)) { throw "No test folder $src" }

# arduino-cli wants a folder holding <folder name>.ino
$sketch = Join-Path $env:TEMP "parking-guide\$Test"
if (Test-Path $sketch) { Remove-Item $sketch -Recurse -Force }
New-Item -ItemType Directory -Force $sketch | Out-Null
Copy-Item "$src\*", "$PSScriptRoot\include\*" $sketch
New-Item -ItemType File "$sketch\$Test.ino" | Out-Null

& $cli compile --fqbn $fqbn --upload -p $Port $sketch
exit $LASTEXITCODE
