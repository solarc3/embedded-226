# Moogerfaker · revisión H

Abrir `moogerfaker.kicad_pro` en KiCad 10 y seleccionar el editor de esquemas. La hoja A3 incluye 35 componentes. Mantener las carpetas de bibliotecas y las tablas junto al proyecto. El PCB está vacío y faltan huellas. Antes de actualizar el PCB desde el esquema, confirmar las dimensiones de los componentes y asignar las huellas correspondientes.

## Sintetizador

El STM32 genera las ondas y transmite el audio por I2S3 al CS43L22 de la Discovery. El OLED muestra las muestras de salida. Esta revisión reemplaza las indicaciones antiguas del README sobre el generador externo. Dejar PA4 y PB11 sin puente. PA4 sigue funcionando como WS dentro de la placa.

| Componente | Señal en la Discovery | Función |
|---|---|---|
| RV1 | PA1 · P1_11 | Frecuencia |
| RV2 | PA2 · P1_14 | Corte |
| RV3 | PA3 · P1_13 | Resonancia |
| RV4 | PB0 · P1_22 | Volumen |
| SW1 | PB4 y PB5 · P2_25 y P2_26 | Afinación por pasos con TIM3 |
| SW1 pulsador | PB7 · P2_24 | Cambio de onda al conectar a GND |
| DS1 | PA8 y PC9 · P2_43 y P2_46 | SCL y SDA de I2C3 a 400 kHz, dirección 0x3C |
| SW2 y SW3 | PE7 y PE9 · P1_25 y P1_27 | Reservados, falta configurar entradas con pull-up en firmware |

Usar masa común. Verificar tensión y orden de los pines del OLED antes de alimentarlo. Las dos entradas del encoder y el pulsador usan pull-up interno. Comprobar continuidad entre PB7 y GND solamente al presionar el encoder, con la alimentación desconectada.

## Entrada de línea opcional

J2, el MCP6004 y su red de acondicionamiento quedan previstos para una versión futura. PC1 está reservado. El firmware actual no habilita ADC2. Probar la etapa antes de conectar PC1 y verificar que la tensión permanezca dentro del rango del ADC.

## Salida

Conectar el jack de la Discovery a J1 mediante cable TRS. J3 alimenta el PAM8403 a 5 V externos con masa común. El parlante va entre ROUT+ y ROUT−, dejando ambos terminales separados de GND.
