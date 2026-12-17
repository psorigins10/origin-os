# PowerShell launcher for Windows.
$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$Python = Get-Command py -ErrorAction SilentlyContinue
if ($Python) {
    & py -3 "$ScriptDir\run-qemu.py" @args
} else {
    & python "$ScriptDir\run-qemu.py" @args
}
exit $LASTEXITCODE
