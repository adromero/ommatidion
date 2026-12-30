$env:MSYSTEM = $null; $env:VIRTUAL_ENV = $null; $env:PYTHONPATH = $null; $env:PYTHONHOME = $null
if (Test-Path "$PSScriptRoot\local.ps1") { . "$PSScriptRoot\local.ps1" }
if (-not $env:IDF_PATH) { Write-Error 'Set IDF_PATH, or set it in src\local.ps1'; exit 1 }
. "$env:IDF_PATH\export.ps1" | Out-Null
Set-Location $PSScriptRoot
if ($args[0] -eq 'all-errors') { idf.py reconfigure | Out-Null; ninja -C build -k 0 } else { idf.py @args }
exit $LASTEXITCODE
