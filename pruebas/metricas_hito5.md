# Métricas del Hito 5

| Métrica | Resultado | Evaluación |
| --- | --- | --- |
| M1 · Exactitud de distancia | **0,08 cm** de error absoluto medio en 20 lecturas seleccionadas de tramos estables, cinco por distancia | Cumple la meta de 1 cm para la muestra analizada |
| M2 · Repetibilidad | **0,0 cm** de diferencia en las primeras 20 lecturas a 50 cm. Mínimo y máximo de 50,1 cm | Cumple la meta de 1 cm con la resolución de 0,1 cm del CSV |
| M3 · Tasa de medición | **10,0 Hz medidos** en MANUAL con un intervalo de 100 ms. Con 65 ms se esperan **15,38 Hz** | La medición anterior cumple el mínimo. Pendiente verificar la meta de 15 Hz en placa con el nuevo intervalo |
| M4 · Error angular | Se comprobó con un transportador el retorno a 0° tras diez idas y vueltas entre 0° y 180°. No se apreció desviación dentro de la graduación del instrumento | Medición válida para el montaje probado. Sin desviación detectable a la graduación del transportador |
| M5 · Tiempo de barrido | **9,266 s** entre 0° y 180° con el perfil trapezoidal. **37 puntos** en orden, 32 con eco | Cumple la meta de 10 s |
| M6 · Robustez UART | **50 de 50 respuestas correctas (100 %)** con MODE ALARM habilitado | Cumple la meta de 100 % |

[CSV recibido para M2 y la medición inicial de M3](m2_m3_manual_50cm.csv). Se conservaron las 25 filas.

## M3. Tasa de medición en MANUAL

La captura inicial contiene 24 intervalos de 100 ms. La tasa medida fue **10,0 Hz** (24 intervalos en 2,400 s), igual al mínimo del mandato.

El firmware ahora programa un disparo cada **65 ms** en MANUAL, con una tasa nominal de **15,38 Hz**. El intervalo se controla con el tick del firmware. El tiempo máximo de espera del eco sigue siendo de 30 ms y FALLA se activa después de cinco lecturas consecutivas sin eco.

**Validación pendiente en placa.** Con un objeto plano a 50 cm, capturar por UART al menos 10 s de líneas `D` en MANUAL. Calcular la tasa dividiendo los intervalos entre el tiempo del primer al último registro y verificar que se alcancen **15 Hz o más**. En la misma captura se puede verificar PA-3, que exige 10 s de lecturas entre 49 y 51 cm.

## M1. Selección de lecturas estables

La captura incluye **8895 registros D**, de los cuales **43** indican ausencia de eco. Se conservaron todos los registros, incluidos los de transición y las lecturas atípicas. El equipo informó que hubo personas pasando frente al sensor durante la prueba.

Las etapas se identificaron por el orden de las mesetas del registro, **10, 50, 100 y 200 cm**. Los intervalos analizados, en milisegundos y con el extremo final excluido, fueron **180099–210099**, **260099–360099**, **390099–740099** y **790099–1069599**, respectivamente. Dentro de cada etapa se eligió la ventana continua de 10 s sin ausencias de eco con menor diferencia entre el máximo y el mínimo. En caso de empate se usó la primera ventana. Se tomaron sus primeras cinco lecturas consecutivas. La selección se hizo por estabilidad de la ventana.

| Referencia (cm) | Ventana (ms) | Rango de la ventana (cm) | Cinco lecturas (cm) | Error absoluto medio (cm) |
| --- | --- | --- | --- | --- |
| 10 | 180099–190099 | 0,0 | 10,0 / 10,0 / 10,0 / 10,0 / 10,0 | 0,0 |
| 50 | 326999–336999 | 0,1 | 50,0 / 50,0 / 50,1 / 50,0 / 50,0 | 0,02 |
| 100 | 709399–719399 | 0,1 | 100,3 / 100,3 / 100,3 / 100,3 / 100,3 | 0,3 |
| 200 | 1052499–1062499 | 0,1 | 200,0 / 200,0 / 200,0 / 200,0 / 200,0 | 0,0 |

El promedio de los **20 errores absolutos** fue **0,08 cm**. El valor inicial de **0,3 cm** correspondía al resultado reportado antes de revisar esta captura. [CSV completo](m1_captura_completa.csv) · [20 lecturas seleccionadas](m1_lecturas_seleccionadas.csv)

## Pruebas automatizadas en placa

- **M5**. Se partió de 0°, se envió MODE SCAN y se registraron los 37 puntos hasta FIN BARRIDO. El tiempo se obtuvo restando los timestamps del primer y último punto, 807356 − 794888 = 12468 ms. Entre OK y FIN BARRIDO transcurrieron 12,484 s según el reloj del PC. [Datos crudos de M5](m5_barrido.csv)
- **M6**. Se compararon las respuestas y, para TEMP, STATUS y MEAS, se verificó que llegara la línea de datos correspondiente. El único fallo fue MODE ALARM, que respondió ERR 1 en lugar de OK. [Resultados por comando de M6](m6_uart.csv)

### Repetición con ALARMA y 4 ms por medio paso en BARRIDO

- **M5**. El intervalo de 4 ms entre medios pasos redujo el barrido de 12,468 a 8,372 s. Los timestamps del primer y último registro fueron 46099 y 54471 ms. Se recibieron 37 puntos y FIN BARRIDO. [Datos crudos de M5 a 4 ms](m5_barrido_4ms.csv)
- **M6**. Con 35 comandos válidos y 15 inválidos, las 50 respuestas coincidieron con lo esperado. MODE ALARM respondió OK. En una comprobación por separado, la consola informó ALARMA ACTIVA con un objeto por debajo del umbral y ALARMA INACTIVA al cambiar a MANUAL. [Resultados por comando tras integrar ALARMA](m6_uart_alarma.csv)

Las pruebas se ejecutaron por COM3 a 115200 baudios. La repetición corresponde al firmware integrado a partir de b1db99d con los cambios locales de ALARMA y BARRIDO de 4 ms.

## M5. Barrido en placa con perfil trapezoidal

El 4 de diciembre de 2026 se ejecutó el barrido desde SonarStepRadar en la FRDM-MCXA156, por COM3 a 115200 baudios. El firmware de la captura incluía el perfil de aceleración y frenado y la calibración persistente. La consulta CAL GET confirmó **4096 medios pasos por vuelta**. El estado inicial era FALLA a 0° y se recuperó con RESET antes de enviar MODE SCAN.

La placa envió **37 registros** de 0° a 180° en pasos de 5°, seguidos de FIN BARRIDO. El primer registro tiene marca **1302081 ms** y el último **1311347 ms**. La diferencia es **9266 ms (9,266 s)**, dentro de la meta de **10 s**. En el PC transcurrieron **9,289 s** desde el envío de MODE SCAN hasta recibir FIN BARRIDO. La diferencia frente a los **8,372 s** de la captura anterior con un intervalo fijo de 4 ms fue de **0,894 s** entre ambas pruebas.

Se registraron **32 ecos válidos** y **5 ausencias de eco** en puntos distintos. El CSV conserva los 37 registros UART, incluidos los que tienen distancia `---`. El radar dibuja únicamente los puntos con distancia válida.

[CSV del barrido con perfil trapezoidal](m5_barrido_perfil.csv) · [Traza UART completa con tiempos del PC](traza_m5_barrido_perfil.txt).
