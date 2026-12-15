#pragma once

#include <stdbool.h>
#include <stdint.h>

#define OLED_ANCHO 128
#define OLED_ALTO   64

// Solo la tarea de pantalla usa estas funciones.
// iniciar y actualizar se comunican con la pantalla por I2C3.
bool oled_iniciar(void);
bool oled_actualizar(void);

// Estas dos funciones solo cambian el dibujo en la RAM del STM32.
void oled_limpiar(void);
void oled_pixel(int x, int y);
