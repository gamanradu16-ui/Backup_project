# generate_test_data.ps1
# Creates reproducible test folders for benchmarking the backup tool.
#
# Usage (from PowerShell):
#   powershell -ExecutionPolicy Bypass -File generate_test_data.ps1
#   powershell -ExecutionPolicy Bypass -File generate_test_data.ps1 -Root "D:\teddy_testdata"
#   powershell -ExecutionPolicy Bypass -File generate_test_data.ps1 -SkipLarge
#
# Worst-case "changed" test (flips the LAST byte of every file, size stays the same):
#   powershell -ExecutionPolicy Bypass -File generate_test_data.ps1 -ChangeLastByte
#
# Same -Seed => byte-for-byte identical data every time you regenerate.

param(
    [string]$Root = (Join-Path $env:USERPROFILE "Desktop\teddy_testdata"),
    [int]$Seed = 42,
    [int]$SmallCount = 10000,        # number of small files
    [int]$SmallSizeKB = 10,          # size of each small file
    [int]$MediumCount = 200,         # number of medium files
    [int]$MediumMinMB = 1,           # medium files are between MinMB and MaxMB
    [int]$MediumMaxMB = 5,
    [int]$LargeSizeGB = 3,           # size of the single large file
    [switch]$SkipLarge,              # don't create the large file
    [switch]$ChangeLastByte          # modify existing data instead of creating it
)

$ErrorActionPreference = "Stop"

# ---------- Mode 2: modify the last byte of every existing file ----------
if ($ChangeLastByte) {
    if (-not (Test-Path $Root)) {
        Write-Error "Folder '$Root' does not exist. Generate the data first."
    }
    $files = Get-ChildItem -Path $Root -Recurse -File
    $changed = 0
    foreach ($f in $files) {
        if ($f.Length -eq 0) { continue }
        $fs = [System.IO.File]::Open($f.FullName, 'Open', 'ReadWrite')
        try {
            $fs.Seek(-1, 'End') | Out-Null
            $b = $fs.ReadByte()
            $fs.Seek(-1, 'End') | Out-Null
            $fs.WriteByte([byte]($b -bxor 0xFF))   # flip all bits of the last byte
        }
        finally { $fs.Dispose() }
        $changed++
    }
    Write-Host "Changed the last byte of $changed files in '$Root' (sizes unchanged)."
    exit 0
}

# ---------- Mode 1: generate the test folders ----------
if (Test-Path $Root) {
    Write-Error "Folder '$Root' already exists. Delete it first, or pass a different -Root."
}

$rng = New-Object System.Random($Seed)
$sw  = [System.Diagnostics.Stopwatch]::StartNew()

# small: $SmallCount files of $SmallSizeKB KB, spread over 100 subfolders
#        (so the backup also has to create directories)
$smallDir = Join-Path $Root "small"
$buffer = New-Object byte[] ($SmallSizeKB * 1KB)
$perFolder = [int][Math]::Ceiling($SmallCount / 100)
for ($i = 0; $i -lt $SmallCount; $i++) {
    $sub = Join-Path $smallDir ("dir_{0:D3}" -f [int][Math]::Floor($i / $perFolder))
    if ($i % $perFolder -eq 0) { New-Item -ItemType Directory -Path $sub -Force | Out-Null }
    $rng.NextBytes($buffer)
    [System.IO.File]::WriteAllBytes((Join-Path $sub ("file_{0:D5}.bin" -f $i)), $buffer)
}
Write-Host "small : $SmallCount files x $SmallSizeKB KB"

# medium: $MediumCount files, random size between MinMB and MaxMB
$mediumDir = Join-Path $Root "medium"
New-Item -ItemType Directory -Path $mediumDir -Force | Out-Null
$mediumTotal = 0L
for ($i = 0; $i -lt $MediumCount; $i++) {
    $sizeMB = $rng.Next($MediumMinMB, $MediumMaxMB + 1)
    $buf = New-Object byte[] ($sizeMB * 1MB)
    $rng.NextBytes($buf)
    [System.IO.File]::WriteAllBytes((Join-Path $mediumDir ("file_{0:D3}.bin" -f $i)), $buf)
    $mediumTotal += $buf.Length
}
Write-Host ("medium: $MediumCount files, {0:N0} MB total" -f ($mediumTotal / 1MB))

# empty folder: checks that NEW_DIRECTORY works for folders with no files
New-Item -ItemType Directory -Path (Join-Path $Root "empty_folder") -Force | Out-Null
Write-Host "empty : 1 empty folder"

# large: one file of $LargeSizeGB GB, written in 4 MB chunks
#        (never holds the whole file in memory)
if (-not $SkipLarge) {
    $largeDir = Join-Path $Root "large"
    New-Item -ItemType Directory -Path $largeDir -Force | Out-Null
    $chunk = New-Object byte[] (4MB)
    $chunks = [int](($LargeSizeGB * 1GB) / $chunk.Length)
    $fs = [System.IO.File]::Create((Join-Path $largeDir "big.bin"))
    try {
        for ($c = 0; $c -lt $chunks; $c++) {
            $rng.NextBytes($chunk)
            $fs.Write($chunk, 0, $chunk.Length)
            if ($c % 64 -eq 0) {
                Write-Progress -Activity "Writing big.bin" -PercentComplete (100 * $c / $chunks)
            }
        }
    }
    finally { $fs.Dispose() }
    Write-Progress -Activity "Writing big.bin" -Completed
    Write-Host "large : 1 file x $LargeSizeGB GB"
}

$sw.Stop()
Write-Host ("Done in {0:N1} s -> {1}" -f $sw.Elapsed.TotalSeconds, $Root)
