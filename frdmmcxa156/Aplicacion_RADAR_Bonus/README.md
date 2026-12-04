# Visualizador de radar UART

Aplicación de escritorio para el firmware SonarStep. Lee telemetría CSV por UART a 115200 baudios y dibuja el barrido de 0° a 180°.

## Ejecutable de Windows

Abre `SonarStepRadar.exe`, selecciona el puerto MCU-Link VCOM y pulsa **Conectar**. Cierra previamente el monitor serial que esté usando ese puerto. Pulsa **B** en el teclado de la placa para iniciar el barrido.

## Ejecutar desde el código fuente

1. Instala Python 3.10 o posterior.
2. Abre PowerShell en esta carpeta y ejecuta:

   ```powershell
   py -m pip install -r requirements.txt
   py radar_uart.py
   ```

3. Selecciona/escribe el puerto del MCU-Link VCOM (por ejemplo, `COM12`) y pulsa **Conectar**. El puerto serial debe estar libre; cierra el Serial Monitor de MCUXpresso antes de conectar.
4. Inicia el modo `BARRIDO` del firmware. El monitor acepta líneas `D,t_ms,ang_deg,dist_cm,temp_c`.

Cada lectura válida añade un punto ámbar a la distancia y ángulo recibidos; la línea verde marca el último ángulo de barrido. Cuando la distancia es `---`, se actualizan ángulo/temperatura y el indicador, pero no se añade un objeto.

El radio representa 0–300 cm y los puntos quedan visibles durante las últimas 500 mediciones.