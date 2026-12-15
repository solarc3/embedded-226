#include "mooger_scope.h"
#include "oled.h"
#include "sintetizador.h"
#include "cmsis_os.h"
#include <stdbool.h>

#define CAPACIDAD          4096u
#define CENTRO_Y           (OLED_ALTO / 2)
#define CUENTAS_POR_PIXEL  122
#define PERIODO_TICKS      34u  // FreeRTOS usa 1000 ticks por segundo.

static volatile int16_t historial[CAPACIDAD];
static volatile uint32_t siguiente;
static volatile uint32_t mf_frames;
static volatile uint32_t mf_errors;

// Se ejecuta desde la interrupcion de audio. No espera al OLED.
// Ambos canales llevan la misma onda, asi que guardamos solo el izquierdo.
void osciloscopio_guardar(const int16_t *audio, unsigned pares)
{
    uint32_t indice = siguiente;

    for (unsigned i = 0; i < pares; i++) {
        historial[indice % CAPACIDAD] = audio[2 * i];
        indice++;
    }

    // Publicar la posicion solo despues de copiar el bloque completo.
    siguiente = indice;
}

static void dibujar_grilla(void)
{
    for (int y = 8; y < OLED_ALTO; y += 8) {
        int separacion = 16;

        if (y == CENTRO_Y) {
            separacion = 4;
        }

        for (int x = 0; x < OLED_ANCHO; x += separacion) {
            oled_pixel(x, y);
        }
    }

    for (int y = 0; y < OLED_ALTO; y += 4) {
        oled_pixel(OLED_ANCHO / 2, y);
    }
}

// Para las notas graves hay que mostrar mas tiempo en los mismos 128 pixeles.
static unsigned muestras_por_columna(float frecuencia)
{
    if (frecuencia < 100) {
        return 12;
    }
    if (frecuencia < 350) {
        return 5;
    }
    if (frecuencia < 850) {
        return 2;
    }
    return 1;
}

static uint32_t buscar_inicio(unsigned paso)
{
    // El contador sin signo puede dar la vuelta. CAPACIDAD divide a 2^32
    // y el modulo mantiene las lecturas dentro del historial circular.
    uint32_t inicio = siguiente - OLED_ANCHO * paso;

    // Alinear cada cuadro con un cruce ascendente por cero evita que
    // la onda se desplace horizontalmente aunque el tono sea constante.
    for (unsigned i = 0; i < 1200; i++) {
        uint32_t posicion = inicio - i;
        int16_t anterior = historial[(posicion - 1) % CAPACIDAD];
        int16_t actual = historial[posicion % CAPACIDAD];

        if (anterior <= 0 && actual > 0) {
            return posicion;
        }
    }

    return inicio;
}

static int fila_de_muestra(int16_t muestra)
{
    // El origen de la pantalla esta arriba. Un valor positivo sube la curva.
    int fila = CENTRO_Y - muestra / CUENTAS_POR_PIXEL;

    if (fila < 0) {
        return 0;
    }
    if (fila >= OLED_ALTO) {
        return OLED_ALTO - 1;
    }
    return fila;
}

static void dibujar_onda(void)
{
    unsigned paso = muestras_por_columna(sintetizador_frecuencia());
    uint32_t indice = buscar_inicio(paso);
    int anterior = fila_de_muestra(historial[indice % CAPACIDAD]);

    for (int x = 0; x < OLED_ANCHO; x++) {
        int fila = fila_de_muestra(historial[indice % CAPACIDAD]);

        // Unir alturas consecutivas para que los flancos no queden cortados.
        int arriba = anterior < fila ? anterior : fila;
        int abajo = anterior > fila ? anterior : fila;

        for (int y = arriba; y <= abajo; y++) {
            oled_pixel(x, y);
        }

        anterior = fila;
        indice += paso;
    }
}

void tarea_osciloscopio(void *argumento)
{
    (void)argumento;
    bool lista = false;

    osDelay(120);

    for (;;) {
        if (!lista) {
            lista = oled_iniciar();
            if (!lista) {
                mf_errors++;
                osDelay(500);
                continue;
            }
        }

        uint32_t inicio = osKernelGetTickCount();

        oled_limpiar();
        dibujar_grilla();
        dibujar_onda();

        if (!oled_actualizar()) {
            mf_errors++;
            lista = false;
            osDelay(500);
            continue;
        }
        mf_frames++;

        // Descontar el tiempo de dibujo y transferencia del periodo.
        uint32_t usados = osKernelGetTickCount() - inicio;
        if (usados < PERIODO_TICKS) {
            osDelay(PERIODO_TICKS - usados);
        } else {
            osDelay(1);
        }
    }
}
