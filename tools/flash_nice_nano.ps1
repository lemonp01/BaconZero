param(
    [Parameter(Mandatory = $true)]
    [string]$Uf2Path
)

$resolvedUf2 = Resolve-Path -LiteralPath $Uf2Path -ErrorAction Stop
$volumes = @(Get-Volume | Where-Object {
    $_.FileSystemLabel -eq 'NICENANO' -and $null -ne $_.DriveLetter
})

if ($volumes.Count -ne 1) {
    throw "Expected exactly one mounted NICENANO volume; found $($volumes.Count)."
}

$mountRoot = "$($volumes[0].DriveLetter):\"
$infoPath = Join-Path $mountRoot 'INFO_UF2.TXT'
if (-not (Test-Path -LiteralPath $infoPath)) {
    throw "The NICENANO volume does not contain INFO_UF2.TXT."
}

$bootInfo = Get-Content -LiteralPath $infoPath -Raw
if ($bootInfo -notmatch 'Board-ID:\s*nRF52840-nicenano') {
    throw "The mounted UF2 device is not Board-ID nRF52840-nicenano."
}

Copy-Item -LiteralPath $resolvedUf2.Path -Destination $mountRoot -Force

$deadline = [DateTime]::UtcNow.AddSeconds(15)
$unmountedSamples = 0
do {
    Start-Sleep -Milliseconds 100
    if (Test-Path -LiteralPath $infoPath -ErrorAction SilentlyContinue) {
        $unmountedSamples = 0
    } else {
        $unmountedSamples++
    }
} while ($unmountedSamples -lt 20 -and [DateTime]::UtcNow -lt $deadline)

if ($unmountedSamples -lt 20) {
    throw "UF2 transfer did not complete: $mountRoot is still mounted after 15 seconds."
}

Write-Host "UF2 transfer completed; $mountRoot unmounted and the application started."
