# Arduino displays carriage returns as line breaks. Append only new progress marks.
$exe = Join-Path $PSScriptRoot 'dfu-util.exe'
$marks = 0
$active = $false
& $exe -d $args[0] -a 0 -s 0x08000000:leave -D $args[1] | ForEach-Object {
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
