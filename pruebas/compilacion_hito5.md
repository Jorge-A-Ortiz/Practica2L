# Verificación de advertencias del Hito 5

Los **16 archivos C del proyecto** de la rama de trabajo Temp_H5_Integrada compilaron con **-Wall -Wextra -Werror** en un directorio de compilación nuevo. El resultado fue **0 advertencias**, **0 errores** y código de salida **0**. Se comprobaron las opciones efectivas en compile_commands.json. El alcance corresponde al código del repositorio.

## Cómo repetir la comprobación

Desde la raíz del repositorio, con MCUXpresso y la cadena ARM GCC configurados, ejecutar en PowerShell.

```powershell
$build = Join-Path ([System.IO.Path]::GetTempPath()) ('sonarstep-hito5-' + [guid]::NewGuid().ToString('N'))
cmake --preset debug -B $build "-DEXTRA_CFLAGS=-Wall -Wextra"
if ($LASTEXITCODE -ne 0) { throw 'Falló la configuración de CMake.' }

$objects = @(ninja -C $build -t targets all | ForEach-Object {
    if ($_ -match '^(CMakeFiles/Practica2L\.dir/(?:frdmmcxa156/|led_blinky\.c)[^:]*\.obj):') {
        $Matches[1]
    }
})
if ($LASTEXITCODE -ne 0 -or $objects.Count -eq 0) { throw 'No se encontraron los objetos del proyecto.' }

Push-Location $build
try {
    ninja @objects
    Write-Output "Código de salida: $LASTEXITCODE"
} finally {
    Pop-Location
}
```

[Salida completa de Ninja](traza_compilacion_hito5.txt).

## Verificación del firmware de entrega

Se compilaron los 18 archivos C del proyecto a objetos con ARM GCC 14.2.1, usando -Wall -Wextra -Werror en cada invocación. Se generaron 18 objetos, con cero advertencias y cero errores. Se usaron las rutas de inclusión y las opciones de la configuración debug de MCUXpresso. La verificación cubre la fase de compilación del código del proyecto.

[Salida de ARM GCC para los 18 archivos](traza_compilacion_entrega.txt).
