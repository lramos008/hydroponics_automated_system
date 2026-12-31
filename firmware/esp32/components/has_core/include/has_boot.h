// Cliente del bootloader de fábrica del STM32 por UART (AN3155). No conoce la
// UART ni los pines: se los pasan como funciones, así se prueba en la PC.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HAS_BOOT_BASE 0x08000000u
// El último sector de 128 KB queda para calibración y perfil: no se borra.
#define HAS_BOOT_MAX_IMAGE (384u * 1024)

typedef struct {
    void (*write)(const uint8_t *data, size_t len, void *ctx);
    // Devuelve los bytes leídos (len) o menos si venció el tiempo.
    size_t (*read)(uint8_t *data, size_t len, int timeout_ms, void *ctx);
    // Copia un pedazo de la imagen guardada.
    bool (*image)(size_t offset, uint8_t *data, size_t len, void *ctx);
    void (*progress)(const char *phase, int percent, void *ctx);
    void *ctx;
} has_boot_io_t;

// Borra, graba y verifica. El STM32 ya tiene que estar en el bootloader.
// Devuelve NULL si salió bien, o el motivo del error.
const char *has_boot_flash(const has_boot_io_t *io, size_t size);

// Cantidad de sectores (desde el 0) que ocupa una imagen en el STM32F401.
int has_boot_sectors(size_t size);
