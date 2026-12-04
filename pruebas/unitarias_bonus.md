# Pruebas unitarias en PC

El ejecutable de pruebas usa el mismo código de interpretación de comandos y cálculo de distancia que el firmware. Se prueban comandos válidos, desconocidos y con argumentos inválidos, límites de ángulo y calibración, compensación de temperatura, redondeo y descarte de ecos fuera de rango.

Desde la raíz del repositorio en PowerShell, con GCC para Windows instalado:

```powershell
$testExe = Join-Path ([IO.Path]::GetTempPath()) ('sonarstep-unitarias-' + [guid]::NewGuid() + '.exe')
gcc -std=c99 -Wall -Wextra -Werror -I. -Ifrdmmcxa156/board sonarstep_protocol.c pruebas/unitarias_bonus.c -o $testExe
if ($LASTEXITCODE -ne 0) { throw 'No se pudieron compilar las pruebas.' }
& $testExe
if ($LASTEXITCODE -ne 0) { throw 'Falló una prueba unitaria.' }
```

La suite contiene 32 casos de comandos, 15 de distancia y 2 de velocidad del sonido. Los efectos de los comandos sobre el motor y la placa se validan en las pruebas de integración.

## Resultados del 4 de diciembre de 2026

Los 49 casos pasaron con GCC 6.3.0, con `-O0` y con `-O2`. Ambas ejecuciones terminaron con código de salida 0. El firmware completo enlazó para la FRDM-MCXA156 y sus 18 archivos C pasaron `-Wall -Wextra -Werror`.

| Comprobación en placa por UART | Resultado |
| --- | --- |
| TEMP, STATUS y CAL GET | OK y sus líneas de datos |
| GOTO -1 y GOTO 181 | ERR 2 |
| MODE AUTO | ERR 1 |

[Salida de las pruebas en PC](traza_unitarias_bonus.txt) · [Traza de la comprobación en placa](traza_uart_unitarias_bonus.txt).
