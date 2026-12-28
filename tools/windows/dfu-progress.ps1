param([string]$Vid, [string]$PidValue, [string]$Image)

$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot 'dfu-util.exe'
if (!$Vid -or !$PidValue -or !$Image -or !(Test-Path -LiteralPath $Image -PathType Leaf)) {
    [Console]::Error.WriteLine("Expected a VID, PID and existing DFU image. Got '$Image'.")
    exit 2
}

# Filter for DFU mode only, alternate 0. An STM32 lists several alternates.
[Console]::Write('Waiting for DFU [')
for ($attempt = 0; ; $attempt++) {
    $listing = & $exe -l -d ',0483:df11' -a 0
    if ($LASTEXITCODE -ne 0) {
        [Console]::Error.WriteLine('] device scan failed')
        exit $LASTEXITCODE
    }
    $devices = @($listing | Where-Object {
        $_ -match '^Found DFU: \[0483:df11\]' -and $_ -notmatch '\balt=[1-9]'
    })
    if ($devices.Count -gt 1) {
        [Console]::Error.WriteLine('] multiple STM32 DFU devices found. Connect only the target board.')
        exit 1
    }
    if ($devices.Count -eq 1) { break }
    if ($attempt -eq 10) {
        [Console]::Error.WriteLine('] timed out waiting for STM32 DFU (0483:df11)')
        exit 1
    }
    [Console]::Write('#')
    Start-Sleep -Seconds 1
}
[Console]::WriteLine(('.' * (10 - $attempt)) + '] ready')

# Arduino displays carriage returns as line breaks. Append only new progress marks.
$marks = 0
$active = $false
& $exe -d "${Vid}:$PidValue,0x0483:0xdf11" -a 0 -s 0x08000000:leave -D $Image | ForEach-Object {
    if ($_ -match '^\s*Download\s+\[[^]]*\]\s*(\d+)%\s+\d+ bytes\s*$') {
        if (!$active) {
            [Console]::Write('Download [')
            $active = $true
            $marks = 0
        }
        $target = [int][Math]::Floor([int]$Matches[1] / 4)
        if ($target -gt $marks) {
            [Console]::Write(('=' * ($target - $marks)))
            $marks = $target
        }
        if ($marks -eq 25) {
            [Console]::WriteLine('] 100%')
            $active = $false
        }
    } elseif ($_.Trim()) {
        if ($active) {
            [Console]::WriteLine('] interrupted')
            $active = $false
        }
        [Console]::WriteLine($_)
    }
}
if ($active) { [Console]::WriteLine('] incomplete') }
exit $LASTEXITCODE
