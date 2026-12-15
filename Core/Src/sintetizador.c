#include "sintetizador.h"
#include "main.h"
#include "cmsis_os.h"
#include <math.h>
#include <stdbool.h>

extern TIM_HandleTypeDef htim3;
extern volatile uint16_t pots[4];

// PLLI2S a 96 MHz dividido por (256 * 8).
#define MUESTREO_HZ 46875.0f
#define DOS_PI 6.28318530718f
#define CUENTAS_POR_PASO 4

enum onda { SENO, TRIANGULO, CUADRADA };
static float tabla_seno[257];

// La tarea de controles escribe estos valores y el audio los lee por bloque.
static volatile float mf_hz = 220;
static volatile unsigned mf_wave;
static volatile float ganancia;
static volatile float coeficiente = 0.4f;
static volatile float resonancia;

float sintetizador_frecuencia(void)
{
    return mf_hz;
}

void sintetizador_iniciar(void)
{
    // La ultima entrada repite el inicio del ciclo para interpolar al final.
    for (int i = 0; i <= 256; i++) {
        tabla_seno[i] = sinf(DOS_PI * i / 256);
    }
}

static float seno(float fase)
{
    float posicion = fase * 256;
    int indice = (int)posicion;
    float fraccion = posicion - indice;
    float actual = tabla_seno[indice];
    float siguiente = tabla_seno[indice + 1];

    return actual + fraccion * (siguiente - actual);
}

static float cuadrada(float fase, float paso)
{
    float valor = fase < 0.5f ? 1.f : -1.f;
    float distancia = fabsf(fase - 0.5f);

    // PolyBLEP suaviza los saltos al inicio y a la mitad del ciclo.
    if (fase < paso) {
        float t = 1 - fase / paso;
        valor -= t * t;
    } else if (fase > 1 - paso) {
        float t = 1 - (1 - fase) / paso;
        valor += t * t;
    } else if (distancia < paso) {
        float t = 1 - distancia / paso;
        valor += fase < 0.5f ? -t * t : t * t;
    }

    return valor;
}

static float filtrar(float entrada, float corte, float realimentacion)
{
    static float etapa1, etapa2, etapa3, etapa4;

    float valor = entrada - realimentacion * etapa4;
    valor /= 1 + fabsf(valor);

    etapa1 += corte * (valor - etapa1);
    etapa2 += corte * (etapa1 - etapa2);
    etapa3 += corte * (etapa2 - etapa3);
    etapa4 += corte * (etapa3 - etapa4);

    return etapa4;
}

// Se llama desde la interrupcion de I2S, sin esperas ni operaciones I2C.
void sintetizador_generar(int16_t *salida)
{
    static float fase, nivel;
    float paso = mf_hz / MUESTREO_HZ;
    float objetivo = ganancia;
    float corte = coeficiente;
    float realimentacion = resonancia;
    unsigned tipo = mf_wave;

    for (unsigned i = 0; i < AUDIO_BLOCK; i++) {
        float valor;
        if (tipo == SENO) {
            valor = seno(fase);
        } else if (tipo == TRIANGULO) {
            valor = 1 - 4 * fabsf(fase - 0.5f);
        } else {
            valor = cuadrada(fase, paso);
        }

        fase += paso;
        if (fase >= 1) {
            fase -= 1;
        }

        float filtrada = filtrar(valor, corte, realimentacion);
        nivel += 0.002f * (objetivo - nivel);
        int16_t muestra = (int16_t)(filtrada * (1 + 0.35f * realimentacion) * nivel * 6000);

        salida[2 * i] = muestra;
        salida[2 * i + 1] = muestra;
    }
}

static void leer_pulsador(void)
{
    static unsigned lecturas;
    static bool presionado;
    bool actual = HAL_GPIO_ReadPin(ENC_SW_GPIO_Port, ENC_SW_Pin) == GPIO_PIN_RESET;

    // PB7 activo en bajo. Confirmar cuatro lecturas seguidas antes de cambiar.
    if (actual == presionado) {
        lecturas = 0;
        return;
    }

    lecturas++;
    if (lecturas == 4) {
        lecturas = 0;
        presionado = actual;
        if (presionado) {
            mf_wave = (mf_wave + 1) % 3;
        }
    }
}

void leer_controles(void)
{
    uint16_t anterior = __HAL_TIM_GET_COUNTER(&htim3);
    int pendientes = 0;
    float ajuste = 0;
    const float rango = 12.f * log2f(1600.f / 40.f);
    float pot[4];

    for (int i = 0; i < 4; i++) {
        pot[i] = pots[i];
    }

    for (;;) {
        for (int i = 0; i < 4; i++) {
            pot[i] += 0.24f * (pots[i] - pot[i]);
        }

        // El contador de TIM3 vuelve a cero despues de 65535.
        uint16_t actual = __HAL_TIM_GET_COUNTER(&htim3);
        pendientes += (int16_t)(actual - anterior);
        anterior = actual;
        int pasos = pendientes / CUENTAS_POR_PASO;
        pendientes -= pasos * CUENTAS_POR_PASO;

        // El primer pot fija la nota base. El encoder ajusta por semitonos.
        float base = rango * pot[0] / 4095.f;
        ajuste += pasos;
        if (ajuste < -base) {
            ajuste = -base;
        }
        if (ajuste > rango - base) {
            ajuste = rango - base;
        }
        mf_hz = 40.f * exp2f((base + ajuste) / 12.f);

        // Los otros tres pots controlan corte, resonancia y volumen.
        float corte_hz = 80 * powf(125, pot[1] / 4095);
        coeficiente = 1 - expf(-DOS_PI * corte_hz / MUESTREO_HZ);
        resonancia = 3.6f * pot[2] / 4095;
        ganancia = pot[3] < 20 ? 0 : pot[3] / 4095;

        leer_pulsador();
        osDelay(5);
    }
}
