param(
    [Parameter(Mandatory = $true)]
    [ValidatePattern('^COM[0-9]+$')]
    [string]$Port,
    [Parameter(Mandatory = $true)]
    [string]$BundleDir
)

$ErrorActionPreference = 'Stop'
$BundleDir = (Resolve-Path $BundleDir).Path
$manifestPath = Join-Path $BundleDir 'flasher_args.json'
$checksumsPath = Join-Path $BundleDir 'SHA256SUMS.txt'

if (-not (Test-Path $manifestPath)) { throw "Missing flasher_args.json in $BundleDir" }
if (-not (Test-Path $checksumsPath)) { throw "Missing SHA256SUMS.txt in $BundleDir" }

$manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json
$settings = $manifest.flash_settings
if ($settings.flash_size -ne '16MB') { throw "Unexpected flash size in manifest: $($settings.flash_size)" }
if (-not $manifest.flash_files) { throw 'Manifest has no flash_files entries.' }

# Verify every image against the bundle's SHA-256 list before touching the watch.
$expected = @{}
Get-Content $checksumsPath | ForEach-Object {
    if ($_ -match '^([0-9a-fA-F]{64})\s+\*?(.+)$') {
        $expected[$Matches[2].Trim()] = $Matches[1].ToLowerInvariant()
    }
}
$images = @()
foreach ($property in $manifest.flash_files.PSObject.Properties) {
    $offsetText = $property.Name
    $fileName = [string]$property.Value
    $imagePath = Join-Path $BundleDir $fileName
    if (-not (Test-Path $imagePath)) { throw "Missing image: $fileName" }
    if (-not $expected.ContainsKey($fileName)) { throw "No SHA-256 entry for $fileName" }
    $actual = (Get-FileHash -Algorithm SHA256 $imagePath).Hash.ToLowerInvariant()
    if ($actual -ne $expected[$fileName]) { throw "SHA-256 mismatch: $fileName" }
    $offsetDigits = $offsetText -replace '^0[xX]', ''
    $offset = [Convert]::ToUInt32($offsetDigits, 16)
    $images += [pscustomobject]@{ Offset = $offset; File = $fileName; Path = $imagePath }
}
$images = @($images | Sort-Object Offset)
if ($images.Count -lt 4) { throw "Only $($images.Count) firmware images found; refusing to flash." }

Write-Host "Verified $($images.Count) firmware images (SHA-256)." -ForegroundColor Green
Write-Host "Target: ESP32-S3 | Port: $Port | Flash: 16 MB | Erase-all: DISABLED"
Write-Host 'Images to write:'
$images | ForEach-Object { Write-Host ('  0x{0:X8}  {1}' -f $_.Offset, $_.File) }
Write-Host ''
$confirmation = Read-Host "Type FLASH to write these images to $Port"
if ($confirmation -cne 'FLASH') { Write-Host 'Cancelled; no data written.'; exit 0 }

$flashMode = if ($settings.flash_mode) { [string]$settings.flash_mode } else { 'dio' }
$flashFreq = if ($settings.flash_freq) { [string]$settings.flash_freq } else { '80m' }
$esptoolArgs = @('--chip','esp32s3','--port',$Port,'--baud','460800','write-flash',
    '--flash-mode',$flashMode,'--flash-size','16MB','--flash-freq',$flashFreq)
foreach ($image in $images) {
    $esptoolArgs += @(('0x{0:X}' -f $image.Offset), $image.Path)
}

Write-Host ''
Write-Host 'Starting esptool. This writes only the manifest-listed regions; it does not run erase-flash.' -ForegroundColor Cyan
& py -m esptool @esptoolArgs
if ($LASTEXITCODE -ne 0) { throw "esptool failed with exit code $LASTEXITCODE" }

Write-Host ''
Write-Host 'Flash completed. To capture boot diagnostics, run:' -ForegroundColor Green
Write-Host "  py -m serial.tools.miniterm $Port 115200"
Write-Host 'Press Ctrl+] to exit the serial monitor.'
