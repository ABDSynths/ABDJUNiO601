<#
.SYNOPSIS
    Lista los binarios (.exe/.dll) de los build dirs que son anteriores al
    fichero mas reciente de Source\. Solo lectura: no borra ni recompila nada.

.DESCRIPTION
    Recorre build, build-ci, build_j6, build_verify, build_supersix y
    build_j106 (configurable con -BuildDirs) y compara la fecha de cada
    binario con la del fichero mas nuevo de Source\/-SourceDir. Un binario mas
    antiguo que esa referencia no puede reflejar el codigo actual.

    Codigos de salida:
      0  todos los binarios son posteriores a la referencia
      1  hay al menos un binario obsoleto
      2  no se puede auditar (falta Source\ o la raiz)

.PARAMETER Root
    Raiz del repositorio. Por defecto, el directorio padre de scripts\.

.PARAMETER BuildDirs
    Directorios a auditar, relativos a la raiz.

.PARAMETER SourceDir
    Directorio de referencia, relativo a la raiz, por defecto Source.

.PARAMETER Extensions
    Extensiones consideradas binarios, por defecto .exe y .dll.

.EXAMPLE
    .\check_stale_builds.ps1

.EXAMPLE
    .\check_stale_builds.ps1 -BuildDirs build_j106 -SourceDir Tests\fixtures
#>
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string[]]$BuildDirs = @('build', 'build-ci', 'build_j6', 'build_verify', 'build_supersix', 'build_j106'),
    [string]$SourceDir = 'Source',
    [string[]]$Extensions = @('.exe', '.dll')
)

$ErrorActionPreference = 'Stop'

function Resolve-FullPath {
    param([string]$Base, [string]$Path)

    if ([System.IO.Path]::IsPathRooted($Path)) {
        return [System.IO.Path]::GetFullPath($Path)
    }
    return [System.IO.Path]::GetFullPath((Join-Path $Base $Path))
}

function Get-RelativePath {
    param([string]$Base, [string]$Path)

    return $Path.Substring($Base.Length).TrimStart([char[]]@('\', '/'))
}

$rootPath = Resolve-FullPath (Get-Location).Path $Root
if (-not (Test-Path -LiteralPath $rootPath -PathType Container)) {
    Write-Host "[ERROR] No existe la raiz del repositorio: $rootPath"
    exit 2
}

$sourcePath = Resolve-FullPath $rootPath $SourceDir
if (-not (Test-Path -LiteralPath $sourcePath -PathType Container)) {
    Write-Host "[ERROR] No existe el directorio de referencia: $sourcePath"
    Write-Host "        Sin fuentes no hay fecha contra la que comparar los binarios."
    exit 2
}

$sourceFiles = @(Get-ChildItem -LiteralPath $sourcePath -Recurse -File -ErrorAction SilentlyContinue)
if ($sourceFiles.Count -eq 0) {
    Write-Host "[ERROR] No hay ficheros en $sourcePath; no hay referencia de frescura."
    exit 2
}

$newestSource = $sourceFiles | Sort-Object LastWriteTime | Select-Object -Last 1
$cutoff = $newestSource.LastWriteTime

Write-Host "============================================================"
Write-Host "AUDITORIA DE BUILD DIRS OBSOLETOS"
Write-Host "Referencia: $(Get-RelativePath $rootPath $newestSource.FullName) ($($cutoff.ToString('yyyy-MM-dd HH:mm:ss')))"
Write-Host "Solo lectura: no se borra ni se recompila nada."
Write-Host "============================================================"

$totalBinaries = 0
$totalStale = 0
$checkedDirs = 0

foreach ($dirName in $BuildDirs) {
    $dirPath = Resolve-FullPath $rootPath $dirName
    if (-not (Test-Path -LiteralPath $dirPath -PathType Container)) {
        Write-Host "[SKIP] $dirName : no existe (nada que auditar)"
        continue
    }

    # -Filter filtra al listar, sin materializar todos los objetos intermedios
    # del build dir (hay miles y solo interesan los .exe/.dll).
    $binaries = @(
        foreach ($ext in $Extensions) {
            Get-ChildItem -LiteralPath $dirPath -Recurse -File -Filter "*$ext" -ErrorAction SilentlyContinue
        }
    )

    $checkedDirs++

    if ($binaries.Count -eq 0) {
        Write-Host "[OK]   $dirName : sin binarios ($($Extensions -join ', '))"
        continue
    }

    $stale = @($binaries | Where-Object { $_.LastWriteTime -lt $cutoff } | Sort-Object LastWriteTime)
    $totalBinaries += $binaries.Count
    $totalStale += $stale.Count

    if ($stale.Count -eq 0) {
        Write-Host "[OK]   $dirName : $($binaries.Count) binarios, todos posteriores a la referencia"
        continue
    }

    Write-Host "[STALE] $dirName : $($stale.Count) de $($binaries.Count) binarios anteriores a la referencia"
    foreach ($file in $stale) {
        Write-Host ("         {0}  (modificado {1})" -f (Get-RelativePath $rootPath $file.FullName), $file.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))
    }
}

Write-Host ""
Write-Host "============================================================"
Write-Host ("Binarios revisados: {0} en {1} build dirs." -f $totalBinaries, $checkedDirs)

if ($totalStale -gt 0) {
    Write-Host "[FAILURE] $totalStale binarios anteriores a $SourceDir\; reconstruye el build dir afectado."
    Write-Host "          No se ha borrado nada."
    exit 1
}

Write-Host "[SUCCESS] Ningun binario anterior a $SourceDir\."
exit 0
