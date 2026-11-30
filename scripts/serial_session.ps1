[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Port,
    [int]$Baud = 115200,
    [int]$DurationSeconds = 5,
    [string[]]$Command = @(),
    [string]$LogPath,
    [switch]$ResetEsp,
    [switch]$NoLineEnding
)

$ErrorActionPreference = 'Stop'
$serial = [System.IO.Ports.SerialPort]::new(
    $Port,
    $Baud,
    [System.IO.Ports.Parity]::None,
    8,
    [System.IO.Ports.StopBits]::One
)
$serial.Handshake = [System.IO.Ports.Handshake]::None
$serial.ReadTimeout = 50
$serial.WriteTimeout = 1000
$serial.DtrEnable = $false
$serial.RtsEnable = $false
$capture = [System.Text.StringBuilder]::new()

try {
    $serial.Open()
    if ($ResetEsp) {
        $serial.DtrEnable = $false
        $serial.RtsEnable = $true
        Start-Sleep -Milliseconds 100
        $serial.RtsEnable = $false
        Start-Sleep -Milliseconds 100
    }

    $header = "# $(Get-Date -Format o) $Port $Baud 8N1"
    [void]$capture.AppendLine($header)
    Write-Output $header

    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $commandsSent = $false
    while ($clock.Elapsed.TotalSeconds -lt $DurationSeconds) {
        $available = $serial.BytesToRead
        if ($available -gt 0) {
            $text = $serial.ReadExisting()
            [void]$capture.Append($text)
            [Console]::Write($text)
        }

        if (-not $commandsSent -and $clock.Elapsed.TotalMilliseconds -ge 800) {
            foreach ($item in $Command) {
                $line = if ($NoLineEnding) {
                    $item
                } else {
                    $item + [char]13 + [char]10
                }
                $serial.Write($line)
                $marker = "`r`n# TX: $item`r`n"
                [void]$capture.Append($marker)
                [Console]::Write($marker)
                Start-Sleep -Milliseconds 100
            }
            $commandsSent = $true
        }
        Start-Sleep -Milliseconds 20
    }

    $tail = $serial.ReadExisting()
    if ($tail.Length -gt 0) {
        [void]$capture.Append($tail)
        [Console]::Write($tail)
    }
}
finally {
    if ($serial.IsOpen) {
        $serial.Close()
    }
    $serial.Dispose()
}

if (-not [string]::IsNullOrWhiteSpace($LogPath)) {
    $absoluteLogPath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($LogPath)
    [System.IO.File]::WriteAllText($absoluteLogPath, $capture.ToString(), [System.Text.UTF8Encoding]::new($false))
    Write-Output "Log saved: $absoluteLogPath"
}
