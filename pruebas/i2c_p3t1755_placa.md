# I2C-01 · Respaldo de temperatura en placa

Prueba ejecutada el 4 de diciembre de 2026 en la FRDM-MCXA156, con telemetría UART a 115200 baudios. El requisito I2C-01 pide usar 20 °C y emitir un aviso por UART si falla la lectura del P3T1755.

## Procedimiento

1. Se cargó un firmware de diagnóstico temporal y se comprobó la lectura habitual del P3T1755 en la dirección I2C de 7 bits 0x48.
2. Se dirigieron temporalmente las peticiones a 0x49, una dirección sin dispositivo en este montaje. El controlador I2C de la placa devolvió un NACK y el firmware siguió su ruta habitual de respaldo.
3. Se envió el comando `TEMP` durante el fallo y se repitió cuando el diagnóstico volvió automáticamente a consultar 0x48. El sensor permaneció conectado durante todo el ensayo.
4. Se restauró el firmware habitual y se verificó de nuevo la telemetría, que reportó 30,4 °C.

## Resultados

| Fase | Evidencia por UART | Resultado |
| --- | --- | --- |
| Lectura inicial | `D,3899,0.0,60.9,30.4` | Temperatura del sensor de 30,4 °C |
| Fallo inducido | `PRUEBA I2C: NACK REAL EN 0x49` y `AVISO:I2C;20C` | El firmware avisó del error y activó el respaldo |
| Medición durante el fallo | `D,3999,0.0,57.1,20.0` y `TEMP,20.0,343.4` | Continuó la medición de distancia con una temperatura de respaldo de 20,0 °C |
| Recuperación | `D,7599,0.0,127.6,30.4` y `TEMP,30.4,349.7` | La aplicación volvió a usar la temperatura del sensor |

**Resultado de I2C-01.** Se comprobaron en placa el aviso UART y el respaldo de 20 °C ante el fallo de lectura, además de la recuperación.

[Traza UART de la prueba en placa](traza_i2c_p3t1755_placa.txt).
