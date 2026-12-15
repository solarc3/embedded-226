// SSD1306 de 128 x 64, conectado a PA8 (SCL) y PC9 (SDA).
#include "oled.h"
#include "main.h"
#include <string.h>

extern I2C_HandleTypeDef hi2c3;

#define OLED_DIRECCION  0x3C
#define OLED_COMANDOS   0x00
#define OLED_DATOS      0x40
#define TIMEOUT_MS      20
#define PAGINAS         (OLED_ALTO / 8)

// Cada byte representa 8 pixeles verticales de una columna.
// 8 paginas x 128 columnas = 1024 bytes para toda la pantalla.
static uint8_t imagen[PAGINAS][OLED_ANCHO];

void oled_limpiar(void)
{
    memset(imagen, 0, sizeof(imagen));
}

void oled_pixel(int x, int y)
{
    if (x < 0 || x >= OLED_ANCHO || y < 0 || y >= OLED_ALTO) {
        return;
    }

    // Ejemplo: (10, 19) pertenece a la pagina 2 (filas 16 a 23).
    // Dentro de esa pagina, la fila 19 corresponde al bit 3.
    int pagina = y / 8;
    int bit = y % 8;
    uint8_t mascara = 1u << bit;

    // OR conserva los otros siete pixeles de la misma columna.
    imagen[pagina][x] |= mascara;
}

static bool enviar(uint8_t control, uint8_t *bytes, uint16_t cantidad)
{
    // La HAL pide la direccion de 7 bits desplazada una posicion.
    // Usamos el campo MemAddress para enviar el byte de control del OLED.
    // 0x00 indica comandos y 0x40 indica datos de la imagen.
    HAL_StatusTypeDef estado = HAL_I2C_Mem_Write(
        &hi2c3,
        OLED_DIRECCION << 1,
        control,
        I2C_MEMADD_SIZE_8BIT,
        bytes,
        cantidad,
        TIMEOUT_MS
    );

    return estado == HAL_OK;
}

bool oled_actualizar(void)
{
    for (int pagina = 0; pagina < PAGINAS; pagina++) {
        // El cursor vuelve a la columna cero en cada pagina.
        uint8_t posicion[] = {
            0xB0 + pagina,  // Seleccionar pagina de 0 a 7.
            0x00,           // Cuatro bits bajos de la columna.
            0x10            // Cuatro bits altos de la columna.
        };

        if (!enviar(OLED_COMANDOS, posicion, sizeof(posicion))) {
            return false;
        }

        if (!enviar(OLED_DATOS, imagen[pagina], OLED_ANCHO)) {
            return false;
        }
    }

    return true;
}

bool oled_iniciar(void)
{
    // SSD1306, hoja de datos, seccion 9. Cada linea es un comando
    // junto a su parametro, si lo requiere. Valores del modulo probado.
    uint8_t configuracion[] = {
        0xAE,        // Apagar el panel mientras lo configuramos.
        0xD5, 0x80,  // Reloj interno y divisor.
        0xA8, 0x3F,  // Multiplexar 64 filas (64 - 1).
        0xD3, 0x00,  // Sin desplazamiento vertical.
        0x40,        // Empezar en la fila 0.
        0x8D, 0x14,  // Activar la bomba de carga interna.
        0x20, 0x02,  // Direccionamiento por paginas.
        0xA1,        // Invertir el orden de las columnas.
        0xC8,        // Invertir el recorrido de las filas.
        0xDA, 0x12,  // Conexion de pines COM para este panel.
        0x81, 0x88,  // Contraste.
        0xD9, 0xF1,  // Tiempo de precarga.
        0xDB, 0x40,  // Nivel de VCOMH.
        0xA4,        // Mostrar el contenido de la memoria grafica.
        0xA6,        // Un bit en 1 enciende el pixel.
        0x2E         // Desactivar el desplazamiento automatico.
    };

    if (!enviar(OLED_COMANDOS, configuracion, sizeof(configuracion))) {
        return false;
    }

    // Evitar que aparezca basura al encender el panel.
    oled_limpiar();
    if (!oled_actualizar()) {
        return false;
    }

    uint8_t encender = 0xAF;
    return enviar(OLED_COMANDOS, &encender, 1);
}
