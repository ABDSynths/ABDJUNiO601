<#
.SYNOPSIS
    Auditoria de mutacion de los cinco save() de las importaciones CSV de calibracion.

.DESCRIPTION
    Para cada funcion de -Functions (por defecto los cinco import*TableCsv de
    CalibrationSettings.cpp) localiza su unica llamada a `save()` POR FUNCION
    (nunca por numero de linea), la neutraliza (`save()` -> `true`, asi el
    mutante compila aunque el resultado decida un `if`), recompila JunoUnitTests
    en -BuildDir, ejecuta solo la clase -TestClass y exige que falle. Un mutante
    que sobrevive (la clase pasa sin el save()) es un fallo de la auditoria: esa
    persistencia no esta cubierta.

    Antes de mutar se comprueba la linea base: la clase filtrada tiene que pasar
    con el codigo original. Si ya falla, o si el binario esta obsoleto, no se
    muta nada.

    El fichero se restaura SIEMPRE: se reescriben los bytes originales tras cada
    mutacion y otra vez en el finally, con verificacion de SHA-256. Si se aplico
    alguna mutacion se recompila al final para no dejar en el build dir un
    binario mutante.

    Codigos de salida:
      0  linea base verde y los cinco mutantes muertos
      1  algun mutante sobrevivio (o la clase no llego a correr)
      2  error de herramienta (fichero, funcion, build o restauracion)

.PARAMETER Root
    Raiz del repositorio. Por defecto, el directorio padre de scripts\.

.PARAMETER SourceFile
    Fichero con los save(), relativo a la raiz.

.PARAMETER BuildDir
    Build dir de J-106, relativo a la raiz, por defecto build_j106.

.PARAMETER TestClass
    Clase registrada que se ejecuta con --only en cada mutante.

.PARAMETER Functions
    Funciones cuya llamada a save() se neutraliza, una mutacion por funcion.

.PARAMETER SkipFinalRebuild
    No recompila al terminar. Solo para depurar: deja en el build dir un
    binario con el ultimo mutante.

.EXAMPLE
    .\scripts\check_save_mutations.ps1

.EXAMPLE
    .\scripts\check_save_mutations.ps1 -Functions importDacTableCsv
#>
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string]$SourceFile = 'Source/Core/CalibrationSettings.cpp',
    [string]$BuildDir = 'build_j106',
    [string]$TestClass = 'Calibration profile migration',
    [string[]]$Functions = @(
        'importDacTableCsv',
        'importVcaTableCsv',
        'importLfoSpeedTableCsv',
        'importLfoRampTableCsv',
        'importSubLevelTableCsv'
    ),
    [switch]$SkipFinalRebuild
)

$ErrorActionPreference = 'Stop'

function Resolve-FullPath {
    param([string]$Base, [string]$Path)

    if ([System.IO.Path]::IsPathRooted($Path)) {
        return [System.IO.Path]::GetFullPath($Path)
    }
    return [System.IO.Path]::GetFullPath((Join-Path $Base $Path))
}

function Get-Sha256 {
    param([string]$Path)

    return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}

<#
    Localiza la unica llamada a `save()` de una funcion.

    La funcion empieza en su definicion (`... CalibrationSettings::Nombre(`) y
    termina en la siguiente definicion de la clase, asi que el indice no
    depende de ningun numero de linea: mover codigo arriba o abajo no cambia
    que save() se elimina.
#>
function Find-SaveStatement {
    param(
        [string[]]$Lines,
        [string]$FunctionName
    )

    $definition = [regex]('CalibrationSettings::' + [regex]::Escape($FunctionName) + '\s*\(')
    $start = -1

    for ($i = 0; $i -lt $Lines.Count; $i++) {
        if ($Lines[$i] -match '^\S' -and $definition.IsMatch($Lines[$i])) {
            $start = $i
            break
        }
    }

    if ($start -lt 0) {
        throw "No se encontro la definicion de $FunctionName en el fichero de fuentes."
    }

    $end = $Lines.Count
    for ($j = $start + 1; $j -lt $Lines.Count; $j++) {
        if ($Lines[$j] -match '^[A-Za-z_].*CalibrationSettings::[A-Za-z_0-9]+\s*\(') {
            $end = $j
            break
        }
    }

    $savePattern = [regex]'\bsave\s*\(\s*\)'
    $hits = @()
    for ($k = $start; $k -lt $end; $k++) {
        if ($savePattern.IsMatch($Lines[$k])) {
            $hits += $k
        }
    }

    if ($hits.Count -ne 1) {
        throw "${FunctionName}: se esperaba exactamente una llamada a save() entre las lineas $($start + 1)-$end, encontradas $($hits.Count)."
    }

    return $hits[0]
}

<#
    Compila JunoUnitTests en el build dir.

    build_env.bat detecta Visual Studio y CMake y deja las variables en la
    sesion de cmd; por eso el --build va en un .bat temporal y no en un
    `cmd /c` con variables expandidas antes de tiempo.
#>
function Invoke-TestBuild {
    param(
        [string]$RootPath,
        [string]$BuildPath,
        [string]$HelperPath
    )

    $helperText = @"
@echo off
call "$RootPath\scripts\build_env.bat"
if errorlevel 1 exit /b 1
call "%VC_VARS%" x64 >nul
if errorlevel 1 exit /b 1
"%CMAKE_PATH%" --build "$BuildPath" --config Release --target JunoUnitTests
exit /b %ERRORLEVEL%
"@

    [System.IO.File]::WriteAllText($HelperPath, ($helperText -replace "`r?`n", "`r`n"), [System.Text.Encoding]::ASCII)

    $output = (& cmd.exe /c "`"$HelperPath`"" 2>&1 | Out-String)
    return [pscustomobject]@{ ExitCode = $LASTEXITCODE; Output = $output }
}

<#
    Ejecuta la clase filtrada con JUNO_REQUIRE_FRESH=1: si el binario que
    acaba de compilarse no fuese mas nuevo que las fuentes, la suite aborta
    con 3 en vez de medir codigo viejo.
#>
function Invoke-FilteredSuite {
    param(
        [string]$ExePath,
        [string]$RootPath,
        [string]$Class
    )

    $previous = $env:JUNO_REQUIRE_FRESH
    $env:JUNO_REQUIRE_FRESH = '1'

    Push-Location $RootPath
    try {
        $output = (& $ExePath "--only=$Class" 2>&1 | Out-String)
        $exitCode = $LASTEXITCODE
    }
    finally {
        Pop-Location
        $env:JUNO_REQUIRE_FRESH = $previous
    }

    return [pscustomobject]@{ ExitCode = $exitCode; Output = $output }
}

$rootPath    = Resolve-FullPath (Get-Location).Path $Root
$sourcePath  = Resolve-FullPath $rootPath $SourceFile
$buildPath   = Resolve-FullPath $rootPath $BuildDir
$exePath     = Join-Path $buildPath 'JunoUnitTests_artefacts\Release\JunoUnitTests.exe'
$helperPath  = Join-Path ([System.IO.Path]::GetTempPath()) ("juno_save_mutation_$PID.bat")

foreach ($required in @($rootPath, $sourcePath, $buildPath, $exePath)) {
    if (-not (Test-Path -LiteralPath $required)) {
        Write-Host "[ERROR] No existe: $required"
        exit 2
    }
}

$originalBytes = [System.IO.File]::ReadAllBytes($sourcePath)
$originalHash  = Get-Sha256 $sourcePath
$text          = [System.Text.Encoding]::UTF8.GetString($originalBytes)
$newLine       = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }
$lines         = $text -split "`r`n|`n"
$utf8NoBom     = New-Object System.Text.UTF8Encoding($false)

Write-Host "============================================================"
Write-Host "AUDITORIA DE MUTACION: SAVE() DE LAS IMPORTACIONES CSV"
Write-Host "Fuente:  $SourceFile"
Write-Host "Build:   $BuildDir (target JunoUnitTests)"
Write-Host "Clase:   $TestClass"
Write-Host "Original: SHA-256 $originalHash"
Write-Host "============================================================"

# Localizacion previa de las cinco mutaciones: si alguna funcion no tiene
# exactamente un save(), se aborta antes de compilar nada.
$plan = @()
foreach ($functionName in $Functions) {
    try {
        $index = Find-SaveStatement -Lines $lines -FunctionName $functionName
    }
    catch {
        Write-Host "[ERROR] $($_.Exception.Message)"
        exit 2
    }

    $plan += [pscustomobject]@{
        Function = $functionName
        Index    = $index
        Line     = $index + 1
    }

    Write-Host ("[PLAN] {0}: save(); en la linea {1} (localizado por funcion)" -f $functionName, ($index + 1))
}

Write-Host ""
Write-Host "[BASE] Ejecutando la clase sin mutar..."
$baseline = Invoke-FilteredSuite -ExePath $exePath -RootPath $rootPath -Class $TestClass

if ($baseline.ExitCode -eq 3) {
    Write-Host "[ERROR] El binario esta obsoleto respecto a Source/; recompila antes de auditar."
    exit 2
}

if ($baseline.ExitCode -ne 0) {
    Write-Host "[ERROR] La clase ya falla sin mutar (RC $($baseline.ExitCode)); la auditoria no mediria nada."
    Write-Host $baseline.Output.Trim()
    exit 2
}

Write-Host "[BASE] OK: la clase pasa con el codigo original."

$results      = @()
$mutationsRun = 0
$applied      = $false
$aborted      = $false

try {
    foreach ($item in $plan) {
        $mutationsRun++
        $label = "[$mutationsRun/$($plan.Count)] $($item.Function)"

        # Se neutraliza solo la llamada: `save()` pasa a `true`, asi el mutante
        # compila aunque el resultado decida un `if` o un `return`. El comentario
        # que la acompanaba se queda.
        $mutated = $lines.Clone()
        $mutated[$item.Index] = [regex]::Replace($mutated[$item.Index], '\bsave\s*\(\s*\)', 'true')

        [System.IO.File]::WriteAllText($sourcePath, ($mutated -join $newLine), $utf8NoBom)
        $applied = $true

        Write-Host ""
        Write-Host "=== ${label}: save() neutralizado (linea $($item.Line)) ==="

        $timer = [System.Diagnostics.Stopwatch]::StartNew()
        $build = Invoke-TestBuild -RootPath $rootPath -BuildPath $buildPath -HelperPath $helperPath
        $timer.Stop()

        if ($build.ExitCode -ne 0) {
            Write-Host "[ERROR] El build fallo con el mutante (RC $($build.ExitCode))."
            Write-Host $build.Output.Trim()
            $results += [pscustomobject]@{ Function = $item.Function; Outcome = 'BUILD_ERROR'; Detail = "RC $($build.ExitCode)" }
            $aborted = $true
            break
        }

        Write-Host ("    build: OK ({0:N1} s)" -f $timer.Elapsed.TotalSeconds)

        $run = Invoke-FilteredSuite -ExePath $exePath -RootPath $rootPath -Class $TestClass
        $failedChecks = ([regex]::Matches($run.Output, 'FAILED!!')).Count

        if ($run.ExitCode -eq 1 -and $failedChecks -gt 0) {
            Write-Host "    test:  RC 1, $failedChecks check(s) FAILED!! -> MUTANTE MUERTO"
            $results += [pscustomobject]@{ Function = $item.Function; Outcome = 'KILLED'; Detail = "$failedChecks FAILED!!" }
        }
        elseif ($run.ExitCode -eq 0) {
            Write-Host "    test:  RC 0 -> MUTANTE VIVO (la clase pasa sin el save())"
            $results += [pscustomobject]@{ Function = $item.Function; Outcome = 'SURVIVED'; Detail = 'RC 0' }
        }
        else {
            Write-Host "    test:  RC $($run.ExitCode) sin FAILED!! -> resultado no concluyente"
            $results += [pscustomobject]@{ Function = $item.Function; Outcome = 'INCONCLUSIVE'; Detail = "RC $($run.ExitCode)" }
        }

        # Restauracion inmediata: la siguiente mutacion parte del original.
        [System.IO.File]::WriteAllBytes($sourcePath, $originalBytes)
        $applied = $false
        Write-Host "    fuente restaurada (SHA-256 $($originalHash.Substring(0, 12))...)"
    }
}
finally {
    # Pase lo que pase (excepcion, Ctrl+C, build roto) el fichero vuelve a sus
    # bytes originales y no queda un binario mutante en el build dir.
    if ($applied) {
        [System.IO.File]::WriteAllBytes($sourcePath, $originalBytes)
        Write-Host "[RESTORE] Fuente restaurada desde el finally."
    }

    if (Test-Path -LiteralPath $helperPath) {
        Remove-Item -LiteralPath $helperPath -Force -ErrorAction SilentlyContinue
    }

    if ($mutationsRun -gt 0 -and -not $SkipFinalRebuild) {
        Write-Host ""
        Write-Host "[FINAL] Recompilando con el codigo original para no dejar un binario mutante..."
        $finalBuild = Invoke-TestBuild -RootPath $rootPath -BuildPath $buildPath -HelperPath $helperPath
        if ($finalBuild.ExitCode -ne 0) {
            Write-Host "[ERROR] La recompilacion final fallo (RC $($finalBuild.ExitCode))."
            Write-Host $finalBuild.Output.Trim()
            $aborted = $true
        }
        else {
            Write-Host "[FINAL] Binario limpio reconstruido."
        }
        if (Test-Path -LiteralPath $helperPath) {
            Remove-Item -LiteralPath $helperPath -Force -ErrorAction SilentlyContinue
        }
    }

    $restoredHash = Get-Sha256 $sourcePath
    if ($restoredHash -ne $originalHash) {
        Write-Host "[ERROR] El fichero NO coincide con el original: $restoredHash"
        $aborted = $true
    }
    else {
        Write-Host "[RESTORE] SHA-256 identico al original: $restoredHash"
    }
}

Write-Host ""
Write-Host "============================================================"
Write-Host "RESUMEN: $($results.Count) de $($plan.Count) mutantes evaluados"
foreach ($result in $results) {
    Write-Host ("  {0,-24} {1,-14} {2}" -f $result.Function, $result.Outcome, $result.Detail)
}

$survived = @($results | Where-Object { $_.Outcome -eq 'SURVIVED' }).Count
$broken   = @($results | Where-Object { $_.Outcome -ne 'KILLED' -and $_.Outcome -ne 'SURVIVED' }).Count

if ($aborted -or $broken -gt 0 -or $results.Count -ne $plan.Count) {
    Write-Host "[FAILURE] Auditoria incompleta: revisa los errores de arriba."
    Write-Host "============================================================"
    exit 2
}

if ($survived -gt 0) {
    Write-Host "[FAILURE] $survived mutante(s) sobreviven: esa persistencia no esta cubierta."
    Write-Host "============================================================"
    exit 1
}

Write-Host "[SUCCESS] Los cinco save() estan cubiertos: quitarlos rompe la clase."
Write-Host "============================================================"
exit 0
