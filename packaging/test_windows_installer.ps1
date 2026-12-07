# Installs, updates and uninstalls Harmonia for real, on a CI machine (administrator), and checks every file's place.
#
#   pwsh packaging/test_windows_installer.ps1 <build>\Harmonia_artefacts\Release [-Sounds <folder of fetch_sounds.py>]
#
# Without -Sounds, a tiny library stands in for the real one (1.3 GB).
param([Parameter(Mandatory)][string]$BuildDir, [string]$Sounds = "", [string]$Out = "build\installer-test")
$ErrorActionPreference = "Stop"

$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
$app = "$env:ProgramFiles\Harmonia\Harmonia.exe"
$vst3 = "$env:CommonProgramFiles\VST3\Harmonia.vst3"
$samples = "$env:ProgramData\Harmonia\Samples"

function Check([string]$what, [bool]$ok) { if (-not $ok) { throw "FAILED: $what" }; Write-Host "ok   $what" }
function Run([string]$exe) {
  $p = Start-Process -FilePath $exe -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/LOG=$Out\run.log" -Wait -PassThru
  if ($p.ExitCode -ne 0) { Get-Content "$Out\run.log" -Tail 40; throw "$exe exit code $($p.ExitCode)" }
}

$BuildDir = (Resolve-Path $BuildDir).Path
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
if (-not $Sounds) {
  $Sounds = "$Out\sounds"
  New-Item -ItemType Directory -Force "$Sounds\vcsl\Free Aerophones" | Out-Null
  Set-Content "$Sounds\catalog.json" '{"version": 1, "instruments": []}'
  Set-Content "$Sounds\CREDITS.md" "test"
  Set-Content "$Sounds\VERSION.txt" "1.0.0"
  Set-Content "$Sounds\vcsl\Free Aerophones\a_C4.flac" "test"
}
$Sounds = (Resolve-Path $Sounds).Path
$count = (Get-ChildItem $Sounds -Recurse -File).Count

& $iscc /Q "/DAppVersion=9.0.0" "/DBuildDir=$BuildDir" "/DSoundsDir=$Sounds" "/O$Out" installer\Harmonia.iss
if ($LASTEXITCODE -ne 0) { throw "ISCC (full) failed" }
& $iscc /Q "/DAppVersion=9.0.1" "/DBuildDir=$BuildDir" "/O$Out" installer\Harmonia.iss
if ($LASTEXITCODE -ne 0) { throw "ISCC (update) failed" }
$full = Get-Item "$Out\HarmoniaSetup.exe"; $light = Get-Item "$Out\HarmoniaUpdate.exe"
Write-Host ("HarmoniaSetup.exe {0:N1} MB, HarmoniaUpdate.exe {1:N1} MB" -f ($full.Length / 1MB), ($light.Length / 1MB))
Check "the update stays light" ($light.Length -lt 60MB)

Run $full.FullName
Check "the standalone app is installed" (Test-Path $app)
Check "the VST3 plugin is installed" ((Get-ChildItem "$vst3\Contents" -Recurse -Filter Harmonia.vst3).Count -ge 1)
Check "every sound is installed ($count files)" ((Get-ChildItem $samples -Recurse -File).Count -eq $count)
Check "the sounds say their version" ((Get-Content "$samples\VERSION.txt" -Raw).Trim() -eq "1.0.0")
$a = (Get-Item $app).VersionInfo.FileVersion
$p = (Get-ChildItem "$vst3\Contents" -Recurse -Filter Harmonia.vst3 | Select-Object -First 1).VersionInfo.FileVersion
Check "the app and the plugin have the same version ($a)" ($a -and $a -eq $p)

$running = Start-Process -FilePath $app -PassThru
Start-Sleep -Seconds 8
Check "the standalone app starts and stays open" (-not $running.HasExited)
Stop-Process -Id $running.Id -Force
Start-Sleep -Seconds 2

Run $light.FullName
Check "a light update keeps the sounds" ((Get-ChildItem $samples -Recurse -File).Count -eq $count)
Check "a light update keeps the app" (Test-Path $app)

Run "$env:ProgramFiles\Harmonia\unins000.exe"
Start-Sleep -Seconds 5   # the uninstaller finishes from a copy of itself
Check "uninstalling removes the app" (-not (Test-Path $app))
Check "uninstalling removes the plugin" (-not (Test-Path $vst3))
Check "uninstalling removes the sounds" (-not (Test-Path "$samples\catalog.json"))
Write-Host "installer ok"
