# Del primer píxel al osciloscopio

Abre [mooger_scope.c](../Core/Src/mooger_scope.c) y busca `tarea_osciloscopio`.
Después de iniciar la pantalla, la tarea repite cuatro operaciones.

1. `oled_limpiar()` borra el dibujo anterior en la RAM del STM32.
2. `dibujar_grilla()` marca unos puntos de referencia.
3. `dibujar_onda()` agrega la curva sobre esos puntos.
4. `oled_actualizar()` manda la imagen completa al OLED por I2C3.

La pantalla conserva el último dibujo recibido mientras preparas el siguiente.
Por eso puedes borrar la imagen en RAM sin que la pantalla parpadee.

## Prueba 1. Encender un punto

En esa tarea, reemplaza temporalmente **solo** las dos llamadas a
`dibujar_grilla()` y `dibujar_onda()` por esta línea.

```c
oled_pixel(10, 19);
```

Conserva la limpieza anterior y el bloque `if (!oled_actualizar())` que viene
después. Ese bloque vuelve a iniciar la pantalla si falla el envío.
La esquina superior izquierda es (0, 0). El punto queda 10 columnas a la derecha
y 19 filas hacia abajo. Es muy pequeño. Para verlo mejor, prueba la línea siguiente.

## Prueba 2. Dibujar una línea

Reemplaza el punto por este ciclo.

```c
for (int x = 0; x < OLED_ANCHO; x++) {
    oled_pixel(x, 32);
}
```

Cada vuelta enciende un punto más a la derecha, siempre a media altura.
¿Qué pasaría si cambiaras 32 por `x / 2`? La fila aumentaría en uno cada dos
columnas. La línea iría desde (0, 0) hasta (127, 63).

## Prueba 3. Dibujar el audio

Vuelve a dejar `dibujar_grilla();` y `dibujar_onda();` en ese orden.
En [main.c](../Core/Src/main.c), `generar_bloque()` produce audio y guarda
una copia de un canal en un historial circular. La tarea de pantalla lo lee
a su propio ritmo. Así la interrupción de audio nunca espera al bus I2C.

La curva usa la misma idea de la línea. Para cada columna, la altura depende
de una muestra. En `fila_de_muestra()` usamos `32 - muestra / 122`.
Una muestra de 0 queda en el centro, 1220 queda en la fila 22 y −1220 en la 42.
El 122 regula la escala vertical del dibujo. Si lo duplicas, la onda se verá
más baja y el volumen seguirá igual.

Dos detalles ayudan a leer la onda. `buscar_inicio()` intenta empezar donde la
señal cruza de negativo a positivo. Así la onda parece quieta. El ciclo interno
de `dibujar_onda()` rellena los puntos entre la altura anterior y la nueva,
para que los saltos de una onda cuadrada se vean completos.

## Cómo cabe un punto en un byte

Abre [oled.c](../Core/Src/oled.c) y busca `oled_pixel()`. El SSD1306 agrupa
las 64 filas en ocho franjas llamadas páginas. En cada página hay 128 bytes,
uno por columna. Cada bit del byte representa uno de ocho puntos verticales.

Para el punto (10, 19), la división entera `19 / 8` da 2. La página 2 contiene
las filas 16 a 23. El resto `19 % 8` da 3. El bit 3 vale `1 << 3`, es decir, 8.

| Acción | Valor de imagen[2][10] en binario |
| --- | --- |
| Limpiar | 00000000 |
| Encender la fila 19 | 00001000 |
| Encender también la fila 20 | 00011000 |

El operador `|=` conserva los puntos que ya estaban encendidos. Con una
asignación simple `=`, el segundo punto apagaría al primero.

## Qué viaja por los cables

En este montaje, PA8 lleva el reloj SCL y PC9 los datos SDA. CubeMX configura
I2C3 a 400 kHz. La dirección de siete bits es `0x3C`. La función de la HAL
recibe `0x3C << 1`, que da `0x78`.

En `enviar()` usamos el argumento MemAddress de `HAL_I2C_Mem_Write` para
mandar un byte de control antes del contenido. El valor `0x00` anuncia comandos
y `0x40` anuncia píxeles. La posición importa. Dentro de la secuencia de
comandos, `0x40` significa que la primera fila visible es la fila cero.

`oled_iniciar()` configura el panel, envía una imagen vacía y lo enciende.
Después, cada llamada a `oled_actualizar()` recorre las ocho páginas. Para
cada una manda primero la posición y después sus 128 bytes. Incluso si solo
cambias un punto, esta implementación manda 1024 bytes de imagen. A 400 kHz
esos datos toman unos 23 ms contando el bit de confirmación de cada byte.
A eso se suman los comandos y las direcciones.

Para consultar los comandos, revisa la sección 9 de la
[hoja de datos del SSD1306](https://www.digikey.com/htmldatasheets/production/2097726/0/0/1/ssd1306.pdf).
