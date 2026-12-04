# Bonus de calibración persistente en Flash

Prueba ejecutada el 4 de diciembre de 2026 en la FRDM-MCXA156. Se compiló el firmware del commit de calibración por separado y se usó COM3 a 115200 baudios. Se enviaron los comandos de guardado durante el arranque por UART, con el motor detenido.

| Comprobación física | Resultado |
| --- | --- |
| Consultar el valor inicial | CAL GET devolvió 4096 medios pasos por vuelta |
| Guardar 4100 en MANUAL | ERR 2 y aviso CAL: SOLO EN ARRANQUE. El valor siguió en 4096 |
| Guardar 511 y 16385 durante el arranque | ERR 2 para ambos valores |
| Guardar 4100 durante el arranque | OK, CAL GUARDADA y lectura CAL,4100 |
| Volver a cargar y arrancar el mismo firmware | CAL GET devolvió 4100, sin volver a ejecutar el comando de guardado |
| Restaurar el valor inicial | Se guardó 4096 y la versión integrada volvió a reportar CAL,4096 después de cargarla |

La recarga usada para comprobar la persistencia operó sobre los sectores 0 a 5 del firmware. Los sectores reservados para la calibración empiezan en 0x1E000 y quedan fuera de esa operación. El intento de reinicio directo por depurador no produjo el mensaje de arranque esperado. La evidencia física de persistencia corresponde a la recarga y reinicio con LinkServer.

Durante la prueba UART apareció un aviso de inicialización del LCD. La consola siguió respondiendo y la calibración se leyó y guardó correctamente.

## Simulación en PC

Se compiló el módulo de calibración del firmware con GCC y un modelo de los dos sectores de Flash. Se comprobaron los sectores vacíos, la omisión de escrituras repetidas y la recuperación del valor anterior ante un fallo de borrado, una escritura parcial, una verificación fallida o un registro corrupto. Los fallos de escritura se simularon en PC.

[Traza UART de la prueba en placa](traza_calibracion_flash_bonus.txt) · [Resultados de la simulación](traza_simulacion_flash_bonus.txt).
