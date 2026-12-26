# Temporary: what the drivers of Windows that have colours and collating of their
# own are told by an engine. The printers print into a file of the runner's.
param([string] $Engine, [string] $Out)
$port = Join-Path $env:RUNNER_TEMP 'port.prn'
Add-PrinterPort -Name $port -ErrorAction SilentlyContinue
$n = 0
foreach ($driver in 'MS Publisher Color Printer', 'Microsoft PS Class Driver', 'Microsoft PCL6 Class Driver') {
  $n++
  Write-Host "=== $driver"
  try {
    if (-not (Get-Printer -Name "Look $n" -ErrorAction SilentlyContinue)) {
      Add-PrinterDriver -Name $driver -ErrorAction Stop
      Add-Printer -Name "Look $n" -DriverName $driver -PortName $port -ErrorAction Stop
    }
  } catch { Write-Host "not here: $_"; continue }
  python (Join-Path $PSScriptRoot 'drivers.py') $Engine "$Out-$n" "Look $n"
}
exit 0
