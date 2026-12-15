#pragma once

#include <stdint.h>

#define AUDIO_BLOCK 128  // Pares de muestras por mitad del buffer DMA.

void sintetizador_iniciar(void);
void sintetizador_generar(int16_t *salida);
float sintetizador_frecuencia(void);
void leer_controles(void);
