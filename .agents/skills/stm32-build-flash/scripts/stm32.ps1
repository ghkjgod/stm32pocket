[CmdletBinding()]
param(
    [ValidateSet('check', 'scaffold', 'configure', 'build', 'flash', 'verify', 'serial-test', 'hello-swd-test', 'all')]
    [string]$Action = 'build',
    [string]$ProjectRoot = (Get-Location).Path,
    [string]$Preset = 'debug',
    [string]$ToolRoot = '',
    [string]$Target = 'stm32f103c8',
    [string]$Pack = '',
    [string]$ProbeUid = '',
    [string]$Port = '',
    [int]$Baud = 115200,
    [int]$CaptureSeconds = 4,
    [string]$ExpectedText = '',
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Resolve-ExistingPath {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Resolve-Path -LiteralPath $Path).Path
}

function Resolve-Tool {
    param(
        [Parameter(Mandatory = $true)][string]$CommandName,
        [Parameter(Mandatory = $true)][string[]]$Candidates
    )

    foreach ($candidate in $Candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }

    $command = Get-Command $CommandName -ErrorAction SilentlyContinue
    if ($null -ne $command) {
        return $command.Source
    }

    throw "Required tool '$CommandName' was not found in PATH or under '$script:EffectiveToolRoot'."
}

function Get-NewestFile {
    param(
        [Parameter(Mandatory = $true)][string]$Root,
        [Parameter(Mandatory = $true)][string]$Filter
    )

    if (-not (Test-Path -LiteralPath $Root -PathType Container)) {
        return $null
    }

    return Get-ChildItem -LiteralPath $Root -Recurse -File -Filter $Filter |
        Sort-Object LastWriteTime, FullName -Descending |
        Select-Object -First 1
}

function Invoke-Native {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )

    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code $LASTEXITCODE`: $FilePath $($Arguments -join ' ')"
    }
}

function Copy-HelloTemplate {
    $templateRoot = Resolve-ExistingPath (Join-Path $PSScriptRoot '..\assets\stm32f103c8-hello')
    if (-not (Test-Path -LiteralPath $script:ResolvedProjectRoot)) {
        New-Item -ItemType Directory -Path $script:ResolvedProjectRoot -Force | Out-Null
    }

    $files = Get-ChildItem -LiteralPath $templateRoot -Recurse -File
    $collisions = @()
    foreach ($file in $files) {
        $relative = $file.FullName.Substring($templateRoot.Length).TrimStart('\', '/')
        $destination = Join-Path $script:ResolvedProjectRoot $relative
        if ((Test-Path -LiteralPath $destination) -and -not $Force) {
            $collisions += $destination
        }
    }

    if ($collisions.Count -gt 0) {
        throw "Scaffold would overwrite existing files. Re-run with -Force only if replacement is intended:`n$($collisions -join "`n")"
    }

    foreach ($file in $files) {
        $relative = $file.FullName.Substring($templateRoot.Length).TrimStart('\', '/')
        $destination = Join-Path $script:ResolvedProjectRoot $relative
        $destinationDirectory = Split-Path -Parent $destination
        New-Item -ItemType Directory -Path $destinationDirectory -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $destination -Force:$Force
        Write-Host "Created $relative"
    }
}

function Initialize-Tools {
    if ($script:ToolsInitialized) {
        return
    }

    $cmakeCandidates = @()
    $ninjaCandidates = @()
    $pyocdCandidates = @()
    if (Test-Path -LiteralPath $script:EffectiveToolRoot -PathType Container) {
        $cmakeCandidates += Get-ChildItem -LiteralPath $script:EffectiveToolRoot -Directory -Filter 'cmake-*' |
            Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'bin\cmake.exe' }
        $ninjaCandidates += Get-ChildItem -LiteralPath $script:EffectiveToolRoot -Directory -Filter 'ninja-*' |
            Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'ninja.exe' }
        $pyocdCandidates += Get-ChildItem -LiteralPath $script:EffectiveToolRoot -Directory -Filter 'pyocd-*' |
            Sort-Object Name -Descending |
            ForEach-Object { Join-Path $_.FullName 'Scripts\pyocd.exe' }
    }

    $script:CMake = Resolve-Tool 'cmake.exe' $cmakeCandidates
    $script:Ninja = Resolve-Tool 'ninja.exe' $ninjaCandidates
    $script:Gcc = Resolve-Tool 'arm-none-eabi-gcc.exe' @((Join-Path $script:EffectiveToolRoot 'bin\arm-none-eabi-gcc.exe'))
    $script:Pyocd = Resolve-Tool 'pyocd.exe' $pyocdCandidates

    if ($Pack) {
        $script:ResolvedPack = Resolve-ExistingPath $Pack
    } else {
        $packRoot = Join-Path $script:EffectiveToolRoot 'cmsis-packs'
        $packFile = Get-NewestFile $packRoot 'Keil.STM32F1xx_DFP.*.pack'
        if ($null -eq $packFile) {
            throw "No STM32F1 CMSIS pack was found under '$packRoot'. Pass -Pack explicitly."
        }
        $script:ResolvedPack = $packFile.FullName
    }

    $pathDirectories = @(
        (Split-Path -Parent $script:CMake),
        (Split-Path -Parent $script:Ninja),
        (Split-Path -Parent $script:Gcc),
        (Split-Path -Parent $script:Pyocd)
    ) | Select-Object -Unique
    $env:Path = ($pathDirectories -join ';') + ';' + $env:Path
    $env:PYTHONUTF8 = '1'
    $script:ToolsInitialized = $true
}

function Get-ProbeArguments {
    $arguments = @('--target', $Target, '--pack', $script:ResolvedPack)
    if ($ProbeUid) {
        $arguments += @('--uid', $ProbeUid)
    }
    return $arguments
}

function Invoke-Check {
    Initialize-Tools
    Write-Host "Project:  $script:ResolvedProjectRoot"
    Write-Host "Tool root: $script:EffectiveToolRoot"
    Write-Host "CMake:    $script:CMake"
    Write-Host "Ninja:    $script:Ninja"
    Write-Host "GCC:      $script:Gcc"
    Write-Host "pyOCD:    $script:Pyocd"
    Write-Host "Pack:     $script:ResolvedPack"
    Invoke-Native $script:CMake @('--version')
    Invoke-Native $script:Ninja @('--version')
    Invoke-Native $script:Gcc @('--version')
    Invoke-Native $script:Pyocd @('list', '--probes')
}

function Invoke-Configure {
    Initialize-Tools
    Push-Location $script:ResolvedProjectRoot
    try {
        $arguments = @(
            '--preset', $Preset,
            "-DPYOCD_EXECUTABLE:FILEPATH=$script:Pyocd",
            "-DPYOCD_PACK:FILEPATH=$script:ResolvedPack",
            "-DPYOCD_TARGET:STRING=$Target"
        )
        Invoke-Native $script:CMake $arguments
    } finally {
        Pop-Location
    }
}

function Invoke-Build {
    Invoke-Configure
    Push-Location $script:ResolvedProjectRoot
    try {
        Invoke-Native $script:CMake @('--build', '--preset', $Preset)
    } finally {
        Pop-Location
    }
}

function Invoke-Flash {
    Invoke-Configure
    Push-Location $script:ResolvedProjectRoot
    try {
        Invoke-Native $script:CMake @('--build', '--preset', $Preset, '--target', 'flash')
    } finally {
        Pop-Location
    }
}

function Invoke-Verify {
    Initialize-Tools
    $binary = Get-NewestFile (Join-Path $script:ResolvedProjectRoot 'build') '*.bin'
    if ($null -eq $binary) {
        throw 'No .bin image was found under the project build directory. Build the project first.'
    }

    # pyOCD commander's command parser treats backslashes as escape characters.
    $binaryPathForCommander = $binary.FullName.Replace('\', '/')
    $arguments = @('commander') + (Get-ProbeArguments) + @('-c', "compare 0x08000000 $binaryPathForCommander")
    Write-Host "Comparing target flash with $($binary.FullName)"
    $output = & $script:Pyocd @arguments 2>&1
    $exitCode = $LASTEXITCODE
    $output | ForEach-Object { Write-Host $_ }
    $outputText = $output -join "`n"
    if (($exitCode -ne 0) -or ($outputText -match '(?m)^Error:')) {
        throw "pyOCD flash comparison failed (exit code $exitCode)."
    }
}

function Invoke-SerialTest {
    Initialize-Tools
    if (-not $Port) {
        throw 'Pass an explicit serial port, for example -Port COM6.'
    }
    if ($Port -notin [System.IO.Ports.SerialPort]::GetPortNames()) {
        throw "Serial port '$Port' is not currently present. Available ports: $([System.IO.Ports.SerialPort]::GetPortNames() -join ', ')"
    }
    $serial = [System.IO.Ports.SerialPort]::new($Port, $Baud, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
    $serial.ReadTimeout = 100
    $serial.DtrEnable = $false
    $serial.RtsEnable = $false
    $captured = [System.Text.StringBuilder]::new()

    try {
        $serial.Open()
        $serial.DiscardInBuffer()
        Start-Sleep -Milliseconds 150
        $resetArguments = @('reset') + (Get-ProbeArguments)
        Invoke-Native $script:Pyocd $resetArguments

        $watch = [System.Diagnostics.Stopwatch]::StartNew()
        while ($watch.Elapsed.TotalSeconds -lt $CaptureSeconds) {
            $text = $serial.ReadExisting()
            if ($text.Length -gt 0) {
                [void]$captured.Append($text)
            }
            Start-Sleep -Milliseconds 40
        }
    } finally {
        if ($serial.IsOpen) {
            $serial.Close()
        }
        $serial.Dispose()
    }

    $result = $captured.ToString()
    Write-Host 'SERIAL_CAPTURE_BEGIN'
    Write-Host $result.TrimEnd()
    Write-Host 'SERIAL_CAPTURE_END'
    if ($ExpectedText -and -not $result.Contains($ExpectedText)) {
        throw "Serial output did not contain expected text '$ExpectedText'."
    }
}

function Invoke-HelloSwdTest {
    Initialize-Tools
    $commands = @(
        'reset halt',
        'continue',
        'sleep 250',
        'halt',
        'read32 0x20000000',
        'continue',
        'sleep 2000',
        'halt',
        'read32 0x20000000',
        'read32 0x40013808',
        'read32 0x4001380c',
        'continue'
    )
    $arguments = @('commander') + (Get-ProbeArguments)
    foreach ($command in $commands) {
        $arguments += @('-c', $command)
    }

    $output = & $script:Pyocd @arguments 2>&1
    $exitCode = $LASTEXITCODE
    $output | ForEach-Object { Write-Host $_ }
    $outputText = $output -join "`n"
    if (($exitCode -ne 0) -or ($outputText -match '(?m)^Error:')) {
        throw "pyOCD runtime test failed (exit code $exitCode)."
    }

    $counterMatches = [regex]::Matches($outputText, '(?m)^20000000:\s+([0-9a-fA-F]{8})')
    if ($counterMatches.Count -ne 2) {
        throw 'Could not read two SysTick counter samples at 0x20000000.'
    }
    $firstCounter = [Convert]::ToUInt32($counterMatches[0].Groups[1].Value, 16)
    $secondCounter = [Convert]::ToUInt32($counterMatches[1].Groups[1].Value, 16)
    $counterDelta = [uint32]($secondCounter - $firstCounter)
    if (($counterDelta -lt 1800) -or ($counterDelta -gt 2200)) {
        throw "Unexpected SysTick counter delta: $counterDelta ms."
    }
    if ($outputText -notmatch '(?m)^40013808:\s+00000045') {
        throw 'USART1 BRR is not 0x45 (115200 baud from 8 MHz HSI).'
    }
    if ($outputText -notmatch '(?m)^4001380c:\s+0000200c') {
        throw 'USART1 CR1 does not have UE, TE, and RE enabled.'
    }
    Write-Host "HELLO_SWD_TEST_PASS counter_delta_ms=$counterDelta USART1_BRR=0x45 USART1_CR1=0x200C"
}

$script:ResolvedProjectRoot = [System.IO.Path]::GetFullPath($ProjectRoot)
$script:EffectiveToolRoot = if ($ToolRoot) {
    [System.IO.Path]::GetFullPath($ToolRoot)
} elseif ($env:STM32_TOOL_ROOT) {
    [System.IO.Path]::GetFullPath($env:STM32_TOOL_ROOT)
} else {
    'D:\DevTools\embedded-arm'
}
$script:ToolsInitialized = $false
$script:ResolvedPack = ''
$script:CMake = ''
$script:Ninja = ''
$script:Gcc = ''
$script:Pyocd = ''

switch ($Action) {
    'check' { Invoke-Check }
    'scaffold' { Copy-HelloTemplate }
    'configure' { Invoke-Configure }
    'build' { Invoke-Build }
    'flash' { Invoke-Flash }
    'verify' { Invoke-Verify }
    'serial-test' { Invoke-SerialTest }
    'hello-swd-test' { Invoke-HelloSwdTest }
    'all' {
        Invoke-Check
        Invoke-Build
        Invoke-Flash
        Invoke-Verify
        if ($Port) {
            Invoke-SerialTest
        } else {
            Write-Host 'Serial test skipped because -Port was not provided.'
        }
    }
}
