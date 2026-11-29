<#
.SYNOPSIS
    Configura, compila, prueba y empaqueta BattleSync.

.EXAMPLE
    .\scripts\build.ps1 -Configuration Debug -Test

.EXAMPLE
    .\scripts\build.ps1 -Configuration Release -Test -Package
#>
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug',

    [switch]$Clean,
    [switch]$Test,
    [switch]$Package
)

$ErrorActionPreference = 'Stop'

$QtRoot   = 'C:\Qt\6.12.0\mingw_64'
$ToolsRoot = 'C:\Qt\Tools\mingw1310_64\bin'
$Root     = Split-Path -Parent $PSScriptRoot

$env:PATH = "$ToolsRoot;$QtRoot\bin;$env:PATH"

if (-not (Test-Path (Join-Path $ToolsRoot 'g++.exe'))) {
    throw "No se encontró g++ en $ToolsRoot"
}
if (-not (Test-Path (Join-Path $QtRoot 'bin\windeployqt.exe'))) {
    throw "No se encontró windeployqt en $QtRoot\bin"
}

$buildDir = if ($Configuration -eq 'Debug') {
    Join-Path $Root 'build\Debug'
} else {
    Join-Path $Root 'build-release'
}

$generator = if ($Configuration -eq 'Debug') { 'MinGW Makefiles' } else { 'Ninja' }

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Limpiando $buildDir"
    Remove-Item -Recurse -Force $buildDir
}

if (-not (Test-Path $buildDir)) {
    Write-Host "Configurando $Configuration ($generator)"
    cmake -S $Root -B $buildDir -G $generator `
        "-DCMAKE_BUILD_TYPE=$Configuration" `
        "-DCMAKE_PREFIX_PATH=$QtRoot" `
        "-DCMAKE_CXX_COMPILER=$ToolsRoot\g++.exe"
}

Write-Host "Compilando $Configuration"
cmake --build $buildDir -j 4

if ($Test) {
    Write-Host "Ejecutando CTest ($Configuration)"
    ctest --test-dir $buildDir --output-on-failure
}

if ($Package) {
    if ($Configuration -ne 'Release') {
        throw '-Package requiere -Configuration Release'
    }
    $dist = Join-Path $Root 'dist\BattleSync'
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    $exe = Join-Path $buildDir 'bin\BattleSync.exe'
    if (-not (Test-Path $exe)) { throw "No se encontró $exe" }
    Copy-Item -Force $exe (Join-Path $dist 'BattleSync.exe')
    & (Join-Path $QtRoot 'bin\windeployqt.exe') --release --no-translations `
        (Join-Path $dist 'BattleSync.exe')
    Write-Host "Distribución lista en $dist"
}
