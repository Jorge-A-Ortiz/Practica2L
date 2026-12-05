# Prueba en placa del teclado y las bobinas

## GPIO-01. Teclado 4×4

Se pulsaron las 16 teclas de la matriz. En una captura posterior se mantuvo pulsada la tecla 5 y se pulsó dos veces la tecla 8, soltándola entre pulsaciones. UART registró 19 eventos esperados, uno por pulsación efectiva. Una pulsación de 6 al iniciar el primer intento de repeticiones interrumpió esa secuencia y se repitió la etapa.

La traza incluye las 16 teclas y las tres pulsaciones adicionales. Cada etapa usa su propio reloj de captura.

```text
  15.062 RX TECLA,1
  19.671 RX TECLA,2
  24.296 RX TECLA,3
  25.765 RX TECLA,A
  28.000 RX TECLA,4
  29.359 RX TECLA,5
  30.171 RX TECLA,6
  32.203 RX TECLA,B
  35.609 RX TECLA,7
  36.625 RX TECLA,8
  37.562 RX TECLA,9
  38.734 RX TECLA,C
  39.796 RX TECLA,*
  40.359 RX TECLA,0
  40.890 RX TECLA,#
  42.156 RX TECLA,D

   9.344 RX TECLA,5
  14.375 RX TECLA,8
  15.969 RX TECLA,8
```

## GPIO-03. Apagado de bobinas al terminar el giro

La placa ejecutó GOTO 15 y GOTO 0 en MANUAL. Se muestreó el registro de salida del MCU en el orden IN1, IN2, IN3, IN4. Las fases cambiaron durante ambos movimientos. Una vez alcanzada cada posición, las cuatro salidas permanecieron bajas durante la ventana de comprobación de al menos 350 ms.

Extracto de UART con los comandos, cambios de fase y confirmaciones de reposo.

```text
  40.656 RX D,263895,0.0,58.5,30.2
  40.656 RX OK
  40.656 RX STATUS,MANUAL,0.0,200,30.2
  40.656 TX GOTO 15
  40.719 RX BOBINAS,0010
  40.719 RX D,263960,0.0,55.4,30.2
  40.719 RX BOBINAS,1001
  40.750 RX BOBINAS,0110
  40.781 RX BOBINAS,0001
  40.781 RX D,264025,1.0,48.6,30.2
  40.781 RX BOBINAS,1100
  41.719 RX BOBINAS,0100
  41.719 RX BOBINAS,0000
  41.750 RX D,265000,15.0,51.0,30.2
  42.141 RX D,265390,15.0,48.0,30.2
  42.141 REPOSO CONFIRMADO A 15 GRADOS: 0000
  42.141 TX GOTO 0
  42.281 RX D,265520,14.0,48.0,30.2
  42.281 RX BOBINAS,1000
  43.219 RX BOBINAS,0000
  43.641 RX D,266885,0.0,51.6,30.2
  43.641 REPOSO CONFIRMADO A 0 GRADOS: 0000
  43.641 Teclado 19/19 y bobinas 0000 en reposo a 15° y 0°. Prueba física completada.
```

Se utilizó un firmware temporal que imprimía las teclas por UART sin ejecutar sus acciones y registraba las salidas de las bobinas. También conservaba una prueba de I²C que terminó durante el arranque, antes de capturar las teclas. Al finalizar se restauró el firmware de entrega y se confirmó por UART que el LCD inició y el equipo respondió en MANUAL.
