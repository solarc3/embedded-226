# embebidos — sintetizador / procesador de audio en STM32F407

Proyecto de Sistemas Embebidos sobre la **STM32F4-Discovery (STM32F407VGTx)**.
Un generador de señales **AD9833** produce la onda (seno / triangular / cuadrada),
el MCU la digitaliza con el **ADC2** sincronizado con el reloj de audio, la procesa con un
**filtro ladder de 4 polos** (estilo Moog) y la saca por el códec **CS43L22** de la placa
vía **I2S3 + DMA**. Los parámetros se controlan con 4 potenciómetros y un encoder rotatorio,
y hay una pantalla **OLED I2C** en integración.

El PCB/esquemático del hardware externo está en [hardware/moogerfaker/](hardware/moogerfaker/) (KiCad).

---

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `embebidos.ioc` | Proyecto STM32CubeMX (pines, periféricos, relojes, FreeRTOS). **Fuente de verdad de la configuración.** |
| `Core/Src/main.c` | Aplicación: drivers AD9833 y CS43L22, cadena de audio, filtro ladder, tarea de control. |
| `Core/Src/freertos.c`, `Core/Inc/FreeRTOSConfig.h` | Configuración de FreeRTOS (CMSIS-RTOS v2). |
| `Drivers/`, `Middlewares/` | HAL de ST, CMSIS y FreeRTOS (generados por CubeMX). |
| `CMakeLists.txt`, `CMakePresets.json`, `cmake/` | Build con CMake + Ninja + `arm-none-eabi-gcc`. |
| `STM32F407xx_FLASH.ld`, `startup_stm32f407xx.s` | Linker script y startup. |
| `STM32F407.svd` | Descripción de registros para ver periféricos en el depurador. |
| `.vscode/` | Tarea de build y configuración de depuración (Cortex-Debug + OpenOCD). |
| `hardware/moogerfaker/` | Esquemático y PCB en KiCad. |

---

## Requisitos

- **STM32CubeMX** (paquete de firmware **STM32Cube FW_F4 V1.28.3**) — solo si se va a regenerar código.
- **CMake ≥ 3.22** y **Ninja**.
- **GNU Arm Embedded Toolchain** (`arm-none-eabi-gcc`) en el `PATH`.
- Para flashear/depurar, alguno de:
  - **OpenOCD** (recomendado; es lo que usa `.vscode/launch.json`), o
  - **STM32CubeProgrammer** (`STM32_Programmer_CLI`), o
  - **stlink-tools** (`st-flash`).
- Opcional: VS Code con las extensiones **CMake Tools** y **Cortex-Debug**.

En Debian/Ubuntu:

```bash
sudo apt install cmake ninja-build gcc-arm-none-eabi openocd stlink-tools
```

---

## Regenerar código con CubeMX

1. Abrir `embebidos.ioc` con STM32CubeMX.
2. Modificar la configuración necesaria.
3. *Project Manager → Toolchain/IDE* debe quedar en **CMake**.
4. **Generate Code**.

CubeMX solo sobrescribe lo que está **fuera** de los bloques `/* USER CODE BEGIN ... */ ... /* USER CODE END ... */`.
Todo el código propio debe ir dentro de esos bloques o se pierde al regenerar.
Las fuentes de CubeMX se listan en `cmake/stm32cubemx/CMakeLists.txt` (se regenera); las fuentes propias
se agregan en el `CMakeLists.txt` raíz (`target_sources`, `target_include_directories`).

---

## Compilar

Desde la raíz del repo:

```bash
cmake --preset Debug          # configura en build/Debug (usa cmake/gcc-arm-none-eabi.cmake)
cmake --build --preset Debug  # genera build/Debug/embebidos.elf
```

Para Release, reemplazar `Debug` por `Release` (salida en `build/Release/`).

En VS Code: `Ctrl+Shift+B` ejecuta la tarea `build` (equivale a `cmake --build --preset Debug`).

Si se necesita `.bin` o `.hex`:

```bash
arm-none-eabi-objcopy -O binary build/Debug/embebidos.elf build/Debug/embebidos.bin
arm-none-eabi-objcopy -O ihex   build/Debug/embebidos.elf build/Debug/embebidos.hex
```

---

## Flashear

Conectar la Discovery por el USB del ST-LINK (CN1, mini-USB).

**OpenOCD:**

```bash
openocd -f board/stm32f4discovery.cfg \
        -c "program build/Debug/embebidos.elf verify reset exit"
```

**STM32CubeProgrammer:**

```bash
STM32_Programmer_CLI -c port=SWD -w build/Debug/embebidos.elf -v -rst
```

**stlink-tools:**

```bash
st-flash --reset write build/Debug/embebidos.bin 0x08000000
```

## Depurar

En VS Code con Cortex-Debug: **Run → Start Debugging (F5)** usando la configuración `Debug`.
Compila, flashea vía OpenOCD, se detiene en `main` y carga `STM32F407.svd` para inspeccionar periféricos.
Variables útiles en el *Watch*: `pots`, `flt_g`, `flt_k`, `audio_freq`, `oled_detectado`.

---

## Hardware y conexiones

| Función | Periférico | Pines |
|---|---|---|
| Códec de audio CS43L22 (control) | I2C1 | PB6 SCL, PB9 SDA, PD4 RESET |
| Códec de audio CS43L22 (datos) | I2S3 maestro, 48 kHz, DMA circular | PA4 WS, PC10 SCK, PC12 SD, PC7 MCK |
| Generador AD9833 | SPI2 (16 bit, CPOL=1) | PB13 SCK, PB15 MOSI, PB12 FSYNC |
| Entrada de audio (salida del AD9833) | ADC2 canal 11, disparo externo EXTI11, DMA circular | PC1 (señal), **PB11 (disparo)** |
| Potenciómetros 1–4 | ADC1 scan continuo + DMA circular | PA1, PA2, PA3, PB0 |
| Encoder rotatorio | TIM3 modo encoder | PB4 (A), PB5 (B), PB7 (pulsador) |
| Pantalla OLED (SSD1306, 0x3C/0x3D) | I2C3 (fast mode) | PA8 SCL, PC9 SDA |
| Salida de audio | Jack de audífonos de la Discovery | — |

> **Puente obligatorio:** unir **PA4 (I2S3_WS) con PB11**. El flanco de subida de WS dispara cada
> conversión de ADC2 por EXTI11, así la entrada queda sincronizada con la frecuencia de muestreo del I2S.

### Mapeo de controles

| Control | Parámetro |
|---|---|
| Pot 1 (`pots[0]`) | Frecuencia del AD9833, 20 Hz – 2 kHz (curva exponencial) |
| Pot 2 (`pots[1]`) | Frecuencia de corte del filtro, ~30 Hz – 12 kHz (exponencial) |
| Pot 3 (`pots[2]`) | Resonancia — reservado (por ahora fija en `k = 2.5`) |
| Pot 4 (`pots[3]`) | Mezcla dry/wet de delay — reservado |
| Encoder | Forma de onda: seno → triangular → cuadrada |

---

## Arquitectura de software

- **Interrupciones de DMA del I2S** (`HAL_I2S_TxHalfCpltCallback` / `HAL_I2S_TxCpltCallback`):
  doble buffer de 2 × 128 frames estéreo. Cada vez que se vacía una mitad, `audio_from_adc()` toma el
  último bloque de ADC2, quita el DC, aplica el filtro ladder (4 etapas de un polo, realimentación con
  *soft clip*) y llena esa mitad.
- **Tarea FreeRTOS `defaultTask`** (cada 20 ms): lee los pots (filtro EMA + histéresis), actualiza la
  frecuencia del AD9833 por SPI y el coeficiente del filtro `flt_g`, y lee el encoder para cambiar la forma de onda.
- **ADC1 + DMA**: los 4 pots se copian continuamente a `pots[]` sin intervención de la CPU.

---

## Estado actual del proyecto

**Funcionando:**

- [x] Comunicación I2C1 con los periféricos de la placa (lectura de registros / ID del CS43L22).
- [x] AD9833 por SPI2: frecuencia y forma de onda (seno, triangular, cuadrada).
- [x] Lectura de 4 potenciómetros con ADC1 + DMA.
- [x] Encoder rotatorio con TIM3 en modo encoder.
- [x] Salida de audio por CS43L22 con I2S3 + DMA (probado con parlante/amplificador y audífonos).
- [x] Entrada del AD9833 por ADC2, sincronizada con WS del I2S; la señal pasa por el MCU antes de salir.
- [x] Filtro ladder de 4 polos con corte controlado por el pot 2.
- [x] OLED detectada por I2C3 (la soldadura se corrigió).

**Pendiente / en desarrollo:**

- [ ] Driver y menú en la OLED (hoy solo se detecta su dirección).
- [ ] Resonancia del filtro con el pot 3.
- [ ] Efecto delay con mezcla dry/wet en el pot 4.
- [ ] Uso del pulsador del encoder para navegar el menú.
- [ ] Separar el código de `main.c` en módulos (`ad9833.c`, `cs43l22.c`, `dsp.c`, ...) y en más tareas FreeRTOS.
- [ ] Limpiar el código de prueba del escaneo I2C al inicio de `StartDefaultTask`.
- [ ] Terminar el PCB en `hardware/moogerfaker/`.

**Problemas conocidos:**

- La onda cuadrada del AD9833 tiene más amplitud que el seno y la triangular, así que suena más fuerte.
- La frecuencia real del I2S es 46,875 kHz (−2,34 % respecto de 48 kHz) por la configuración del PLLI2S;
  las constantes del filtro asumen 48 kHz.
