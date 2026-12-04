# Simulación de I2C-01 y GPIO-01

Se ejecutaron en PC las rutas del firmware de Temp_H5_Integrada. GCC compiló los casos con -Wall -Wextra -Werror. Se usaron respuestas simuladas para el bus I2C y las entradas GPIO. El código de prueba se ejecutó fuera del repositorio.

| Requisito | Prueba simulada | Resultado |
| --- | --- | --- |
| I2C-01 · Respaldo de temperatura | Se ejecutaron el driver P3T1755 y el bucle de medición. Se inyectaron un rechazo sin ACK y un timeout en dos transacciones a 0x48 | Ambas emitieron AVISO:I2C;20C, reportaron 20,0 °C en las mediciones y mantuvieron la respuesta a STATUS. Tras restablecer I2C, el sistema volvió a reportar la temperatura del sensor |
| GPIO-01 · Teclado 4×4 | Se ejecutó el driver con un modelo del cableado de la matriz y escaneo cada 1 ms. Por cada tecla se probó un rebote de 8 ms, una pulsación sostenida de 120 ms y otra pulsación tras soltarla | Pasaron las 16 teclas. Se observaron 32 eventos de 32 esperados, con uno por pulsación efectiva. El tiempo desde el cierre estable hasta el evento fue de 21 a 27 ms, según la posición en el ciclo de escaneo. La pulsación simultánea simulada se descartó |

Para la prueba de temperatura se mantuvo fijo el eco simulado en 10000 µs. El firmware calculó 174,7 cm con 30,0 °C, 171,7 cm en los dos fallos con el respaldo de 20,0 °C y 173,2 cm al recuperarse con 25,0 °C. También se comprobó que se solicitara al LCD mostrar 20,00 °C en los casos de fallo.

**Alcance de la evidencia.** Se validó el comportamiento del código con entradas simuladas en PC. Las mediciones de señal y temporización eléctrica corresponden a una prueba en la placa.

[Salida de ambas simulaciones](traza_simulacion_perifericos_hito5.txt).
