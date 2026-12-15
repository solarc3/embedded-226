#pragma once

#include <stdint.h>

// El audio publica un bloque de muestras estereo (izquierda, derecha).
void osciloscopio_guardar(const int16_t *audio, unsigned pares);

// FreeRTOS ejecuta esta tarea de baja prioridad.
void tarea_osciloscopio(void *argumento);
