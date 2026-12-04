# Verificación del ADC y del DAC

## ADC-01. Umbral del potenciómetro

Se probó el potenciómetro en MANUAL en una posición intermedia y en ambos extremos. El campo de umbral de STATUS confirmó el rango de **5 a 200 cm**. El firmware promedia ocho conversiones para calcular cada umbral. [Configuración y promediado del ADC](../frdmmcxa156/board/adc_threshold.c).

| Posición | Umbral medido |
| --- | ---: |
| Extremo mínimo | 5 cm |
| Posición intermedia | 151 cm |
| Extremo máximo | 200 cm |

Traza UART suministrada por el equipo.

```text
---- Sent utf8 encoded message: "STATUS\r" ----
OK
STATUS,MANUAL,0.0,151,31.3
---- Sent utf8 encoded message: "STATUS\r" ----
OK
STATUS,MANUAL,0.0,5,31.0
---- Sent utf8 encoded message: "STATUS\r" ----
OK
STATUS,MANUAL,0.0,200,31.1
```

## DAC-01. Salida proporcional

Medir tensión continua entre J2-9 (DAC0_OUT) y GND en MANUAL. Registrar la distancia que indique el CSV y el valor observado en el multímetro.

| Punto de referencia | Distancia observada en UART | Voltaje nominal | Voltaje medido |
| --- | --- | ---: | --- |
| 150 cm | Cerca de 150 cm | 1,50 V | **1,50 V** |
| 300 cm | Cerca de 300 cm | 3,00 V | **3,00 V** |
| Sin eco | Ausencia de eco | ≈ 0 V | **0,00 V** |

Las tres lecturas corresponden a pruebas físicas en placa reportadas por el equipo. El multímetro mostró dos decimales, por lo que 0,00 V es la indicación del instrumento en el punto sin eco.

La generación y el apagado del tono se comprobaron en [PA-6](uart_hito5.md).
