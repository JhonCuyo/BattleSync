# Verificación reproducible de BattleSync V3.0.
# Uso: powershell -ExecutionPolicy Bypass -File scripts/verify_v3.ps1
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
Set-Location $root

$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$logDir = Join-Path $root 'docs\verification'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null

function Write-Result($name, $ok, $detail) {
    $state = if ($ok) { 'OK' } else { 'FALLO' }
    Write-Host ("[{0}] {1}: {2}" -f $state, $name, $detail)
    Add-Content -LiteralPath (Join-Path $logDir 'summary.txt') -Value ("$state|$name|$detail")
}

Set-Content -LiteralPath (Join-Path $logDir 'summary.txt') -Value 'estado|paso|detalle'

# Debug
& cmake --build 'build/Debug' -j 4 *>&1 | Tee-Object -FilePath (Join-Path $logDir 'debug_build.log')
$debugBuild = $LASTEXITCODE -eq 0
Write-Result 'Debug build' $debugBuild "exit=$LASTEXITCODE"
if ($debugBuild) {
    & ctest --test-dir 'build/Debug' --output-on-failure *>&1 | Tee-Object -FilePath (Join-Path $logDir 'debug_ctest.log')
    Write-Result 'Debug CTest' ($LASTEXITCODE -eq 0) "exit=$LASTEXITCODE"
}

# Release
& cmake --build 'build-release' -j 4 *>&1 | Tee-Object -FilePath (Join-Path $logDir 'release_build.log')
$releaseBuild = $LASTEXITCODE -eq 0
Write-Result 'Release build' $releaseBuild "exit=$LASTEXITCODE"
if ($releaseBuild) {
    & ctest --test-dir 'build-release' --output-on-failure *>&1 | Tee-Object -FilePath (Join-Path $logDir 'release_ctest.log')
    Write-Result 'Release CTest' ($LASTEXITCODE -eq 0) "exit=$LASTEXITCODE"
}

# Capturas a resoluciones representativas
$shots = Join-Path $root 'build\Debug\bin\BattleSyncScreenshots.exe'
if (Test-Path $shots) {
    $resolutions = @(
        @{ w = 1280; h = 720; out = 'docs\screenshots\after\1280x720' },
        @{ w = 1366; h = 768; out = 'docs\screenshots\after\1366x768' },
        @{ w = 1600; h = 900; out = 'docs\screenshots\after\1600x900' },
        @{ w = 1920; h = 1080; out = 'docs\screenshots\after\1920x1080' },
        @{ w = 2560; h = 1440; out = 'docs\screenshots\after\2560x1440' }
    )
    foreach ($r in $resolutions) {
        New-Item -ItemType Directory -Force -Path (Join-Path $root $r.out) | Out-Null
        # offscreen evita que el escritorio virtual recorte ventanas grandes.
        $env:QT_QPA_PLATFORM = 'offscreen'
        & $shots --out (Join-Path $root $r.out) --width $r.w --height $r.h 2>&1 |
            Tee-Object -FilePath (Join-Path $logDir ("shots_{0}x{1}.log" -f $r.w, $r.h))
        $shotCode = $LASTEXITCODE
        Remove-Item Env:QT_QPA_PLATFORM -ErrorAction SilentlyContinue
        Write-Result ("Capturas {0}x{1}" -f $r.w, $r.h) ($shotCode -eq 0) "exit=$shotCode"
    }
    & $shots --out (Join-Path $root 'docs\screenshots\after\fullscreen') --fullscreen *>&1 |
        Tee-Object -FilePath (Join-Path $logDir 'shots_fullscreen.log')
    Write-Result 'Capturas fullscreen' ($LASTEXITCODE -eq 0) "exit=$LASTEXITCODE"
} else {
    Write-Result 'Herramienta de capturas' $false "No existe $shots"
}

# Redistribuible Release
$dist = Join-Path $root 'dist\BattleSync'
$releaseExe = Join-Path $root 'build-release\bin\BattleSync.exe'
if (Test-Path $releaseExe) {
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Copy-Item -LiteralPath $releaseExe -Destination (Join-Path $dist 'BattleSync.exe') -Force
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'  # windeployqt escribe avisos no fatales en stderr.
    & windeployqt --release --no-translations (Join-Path $dist 'BattleSync.exe') 2>&1 |
        Tee-Object -FilePath (Join-Path $logDir 'windeployqt.log')
    $deployCode = $LASTEXITCODE
    $ErrorActionPreference = $previousPreference
    Write-Result 'windeployqt' ($deployCode -eq 0) "exit=$deployCode"
} else {
    Write-Result 'Redistribuible' $false "No existe $releaseExe"
}
