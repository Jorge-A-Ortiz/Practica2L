# Verificación de advertencias del Hito 1

**Resultado verificado:** se compilaron los 10 archivos C del proyecto en la revisión `05b5fbf` con `-Wall -Wextra -Werror`. La comprobación terminó con **0 advertencias y 0 errores** en esos archivos.

Para repetir la comprobación sobre los archivos del proyecto desde PowerShell:

```powershell
$build = 'build/revision-hito1'
cmake --preset debug -B $build "-DEXTRA_CFLAGS=-Wall -Wextra"
$objects = ninja -C $build -t targets all | ForEach-Object {
    if ($_ -match '^(CMakeFiles/Practica2L\.dir/(?:frdmmcxa156/|led_blinky\.c)[^:]*\.obj):') {
        $Matches[1]
    }
}
Push-Location $build
try {
    ninja $objects
    Write-Output "Código de salida: $LASTEXITCODE"
} finally {
    Pop-Location
}
```

La [traza de compilación](traza_compilacion_hito1.txt) contiene la salida completa de Ninja al generar los 10 objetos. El comando terminó con código de salida `0`.
