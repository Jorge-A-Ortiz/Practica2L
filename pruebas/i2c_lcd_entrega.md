# Comprobación del I²C y del LCD

Se ejecutó un firmware de diagnóstico en la FRDM-MCXA156 a 115200 baudios. Se mantuvo el LCD conectado y se habilitó el drenador abierto para SDA (P3_28) y SCL (P3_27) del bus LPI2C3. La inicialización reportó `LCD: OK`, lo que confirma la comunicación con el expansor y el envío de la secuencia de arranque.

La lectura del P3T1755 usa transferencias por interrupción en LPI2C0. El programa consulta el resultado de cada transferencia y la cancela si pasan 3 ms sin completar. El bucle principal sigue ejecutándose mientras la operación I²C está pendiente.

| Caso de prueba | Resultado observado en placa |
| --- | --- |
| Dirección 0x49 sin dispositivo | NACK, aviso `AVISO:I2C;20C` y telemetría con 20,0 °C |
| Interrupción de LPI2C0 inhibida temporalmente durante la transferencia | Venció el plazo de 3 ms. Se publicó el aviso y la telemetría siguió a 20,0 °C |
| Restablecimiento de la comunicación en ambos casos | Volvieron las lecturas de temperatura del sensor sin reiniciar la aplicación |

La versión de diagnóstico indujo los fallos del bus y mantuvo desactivado el indicador verde durante la prueba. La confirmación visual del texto y de los colores del LED corresponde a la demostración con el montaje final.

[Traza UART del diagnóstico](traza_i2c_lcd_entrega.txt).
