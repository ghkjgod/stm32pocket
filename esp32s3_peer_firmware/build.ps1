[CmdletBinding()]
param(
    [ValidateSet('check', 'build', 'clean', 'reconfigure', 'flash', 'monitor')]
    [string]$Action = 'build',
    [string]$Port = 'COM14'
)

$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot

function Assert-Ch340Port {
    param([Parameter(Mandatory = $true)][string]$PortName)

    $escapedPort = [regex]::Escape($PortName)
    $device = Get-CimInstance Win32_PnPEntity | Where-Object {
        $_.Name -match "\($escapedPort\)$"
    } | Select-Object -First 1

    if ($null -eq $device) {
        throw "Serial port $PortName was not found."
    }
    if ($device.DeviceID -notmatch 'VID_1A86&PID_7523') {
        throw "Refusing to flash $PortName because it is not the expected CH340 (VID_1A86&PID_7523): $($device.DeviceID)"
    }

    Write-Host "Verified $PortName as CH340 VID_1A86&PID_7523."
}

if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
    throw "Open an ESP-IDF 6.0.1 shell before running this script."
}
Push-Location -LiteralPath $projectRoot
try {
    switch ($Action) {
        'check' {
            Assert-Ch340Port -PortName $Port
            idf.py --version
        }
        'build' {
            idf.py build
        }
        'clean' {
            idf.py fullclean
        }
        'reconfigure' {
            idf.py reconfigure
        }
        'flash' {
            Assert-Ch340Port -PortName $Port
            idf.py -p $Port flash
        }
        'monitor' {
            idf.py -p $Port monitor
        }
    }

    if ($LASTEXITCODE -ne 0) {
        throw "idf.py action '$Action' failed with exit code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}

