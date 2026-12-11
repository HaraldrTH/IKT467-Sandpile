# Run from the v10 project folder. Requires a built v9 binary and a built v10 binary.
param(
  [Parameter(Mandatory=$true)][string]$V9Batch,
  [Parameter(Mandatory=$true)][string]$V10Batch
)
$ErrorActionPreference = "Stop"
$root = Join-Path $env:TEMP ("sandpile_parity_" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $root | Out-Null
$old = Join-Path $root 'v9'
$active = Join-Path $root 'v10_active'
$reference = Join-Path $root 'v10_reference'
$argsCommon = @('--geometries','square4,square8,triangular6,cubic6,fcc12,cubic26',
 '--sizes','4','--thresholds','29','--trials','2','--additions','30',
 '--initial-excess-min','1','--initial-excess-max','3','--seed','12345',
 '--save-every','1000')
& $V9Batch @argsCommon '--output' $old
if ($LASTEXITCODE -ne 0) { throw 'v9 baseline failed' }
foreach($pair in @(@('active',$active),@('reference',$reference))) {
  & $V10Batch @argsCommon '--algorithm' $pair[0] '--output-mode' 'detailed' '--output' $pair[1]
  if ($LASTEXITCODE -ne 0) {throw "v10 $($pair[0]) failed"}
}
$files = Get-ChildItem $old -Recurse -Filter '*_frequency.csv' | Where-Object {$_.FullName -match '[\\/]trial_\d+[\\/]final[\\/]'}
foreach($f in $files) {
  $relative = $f.FullName.Substring($old.Length+1)
  foreach($candidate in @($active,$reference)) {
    $path = Join-Path $candidate $relative
    if (!(Test-Path $path)) {throw "Missing: $path"}
    if ((Get-FileHash $f.FullName -Algorithm SHA256).Hash -ne (Get-FileHash $path -Algorithm SHA256).Hash) {
      throw "Mismatch: $relative in $candidate"
    }
  }
}
Write-Host "PASS: $($files.Count) v9 trial frequency files match both v10 algorithms byte-for-byte."
Write-Host "Outputs preserved at $root"
