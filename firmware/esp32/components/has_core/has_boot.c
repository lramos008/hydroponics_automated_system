#include "has_boot.h"

#include <string.h>

#define ACK 0x79
#define NACK 0x1F
#define BLOCK 256
#define SHORT_MS 2000
#define ERASE_MS 30000  // borrar sectores de 128 KB tarda varios segundos

int has_boot_sectors(size_t size)
{
    // F401: 4 sectores de 16 KB, 1 de 64 KB y el resto de 128 KB.
    static const size_t END[] = {16, 32, 48, 64, 128, 256, 384, 512};
    for (int i = 0; i < 8; i++) {
        if (size <= END[i] * 1024) return i + 1;
    }
    return 0;
}

static uint8_t xor_of(const uint8_t *data, size_t len, uint8_t seed)
{
    while (len--) seed ^= *data++;
    return seed;
}

static bool wait_ack(const has_boot_io_t *io, int timeout_ms)
{
    uint8_t b;
    return io->read(&b, 1, timeout_ms, io->ctx) == 1 && b == ACK;
}

static bool command(const has_boot_io_t *io, uint8_t code)
{
    uint8_t frame[2] = {code, (uint8_t)~code};
    io->write(frame, 2, io->ctx);
    return wait_ack(io, SHORT_MS);
}

static bool address(const has_boot_io_t *io, uint32_t addr)
{
    uint8_t frame[5] = {addr >> 24, addr >> 16, addr >> 8, addr};
    frame[4] = xor_of(frame, 4, 0);
    io->write(frame, 5, io->ctx);
    return wait_ack(io, SHORT_MS);
}

static bool sync_chip(const has_boot_io_t *io)
{
    for (int i = 0; i < 3; i++) {
        uint8_t b = 0x7F;
        io->write(&b, 1, io->ctx);
        // NACK: ya estaba sincronizado.
        if (io->read(&b, 1, SHORT_MS, io->ctx) == 1 && (b == ACK || b == NACK)) return true;
    }
    return false;
}

static const char *check_chip(const has_boot_io_t *io)
{
    uint8_t r[4];
    if (!command(io, 0x02) || io->read(r, 4, SHORT_MS, io->ctx) != 4 || r[3] != ACK) {
        return "No se pudo leer el modelo del chip";
    }
    int pid = r[1] << 8 | r[2];
    // 0x433: F401xD/E; 0x423: F401xB/C.
    return pid == 0x433 || pid == 0x423 ? NULL : "El chip no es un STM32F401";
}

static bool erase(const has_boot_io_t *io, int sectors)
{
    if (!command(io, 0x44)) return false;
    uint8_t frame[2 + 2 * 8 + 1];
    int n = 0;
    frame[n++] = 0;
    frame[n++] = (uint8_t)(sectors - 1);
    for (int i = 0; i < sectors; i++) {
        frame[n++] = 0;
        frame[n++] = (uint8_t)i;
    }
    frame[n] = xor_of(frame, n, 0);
    io->write(frame, n + 1, io->ctx);
    return wait_ack(io, ERASE_MS);
}

// Lee el bloque de la imagen, completado con 0xFF hasta múltiplo de 4.
static int load_block(const has_boot_io_t *io, size_t offset, size_t size, uint8_t *data)
{
    size_t len = size - offset < BLOCK ? size - offset : BLOCK;
    if (!io->image(offset, data, len, io->ctx)) return 0;
    while (len % 4) data[len++] = 0xFF;
    return (int)len;
}

static bool write_block(const has_boot_io_t *io, uint32_t addr, const uint8_t *data, int len)
{
    if (!command(io, 0x31) || !address(io, addr)) return false;
    uint8_t frame[BLOCK + 2];
    frame[0] = (uint8_t)(len - 1);
    memcpy(frame + 1, data, len);
    frame[len + 1] = xor_of(frame, len + 1, 0);
    io->write(frame, len + 2, io->ctx);
    return wait_ack(io, SHORT_MS);
}

static bool read_block(const has_boot_io_t *io, uint32_t addr, uint8_t *data, int len)
{
    if (!command(io, 0x11) || !address(io, addr)) return false;
    uint8_t frame[2] = {(uint8_t)(len - 1), (uint8_t)~(len - 1)};
    io->write(frame, 2, io->ctx);
    return wait_ack(io, SHORT_MS) && io->read(data, len, SHORT_MS, io->ctx) == (size_t)len;
}

const char *has_boot_flash(const has_boot_io_t *io, size_t size)
{
    if (!size || size > HAS_BOOT_MAX_IMAGE) return "Tamaño de firmware inválido";
    // Primeras dos palabras: tope de la pila (en RAM) y arranque (en flash).
    uint8_t head[8];
    if (size < sizeof(head) || !io->image(0, head, sizeof(head), io->ctx)) return "No se pudo leer el archivo guardado";
    uint32_t sp = head[0] | head[1] << 8 | head[2] << 16 | (uint32_t)head[3] << 24;
    uint32_t pc = head[4] | head[5] << 8 | head[6] << 16 | (uint32_t)head[7] << 24;
    if (sp <= 0x20000000 || sp > 0x20018000 || pc < HAS_BOOT_BASE || pc >= HAS_BOOT_BASE + HAS_BOOT_MAX_IMAGE) {
        return "El archivo no parece un firmware para el STM32F401";
    }
    if (!sync_chip(io)) return "El bootloader no responde";
    const char *error = check_chip(io);
    if (error) return error;

    io->progress("borrando", 0, io->ctx);
    if (!erase(io, has_boot_sectors(size))) return "Falló el borrado";

    uint8_t data[BLOCK], back[BLOCK];
    for (int pass = 0; pass < 2; pass++) {  // 0: grabar; 1: verificar
        int last = -1;
        for (size_t offset = 0; offset < size; offset += BLOCK) {
            int len = load_block(io, offset, size, data);
            if (!len) return "No se pudo leer el archivo guardado";
            if (!pass && !write_block(io, HAS_BOOT_BASE + offset, data, len)) return "Falló la grabación";
            if (pass && !read_block(io, HAS_BOOT_BASE + offset, back, len)) return "Falló la lectura";
            if (pass && memcmp(data, back, len)) return "La verificación no coincide";
            int percent = (int)((offset + len) * 100 / size);
            if (percent > 100) percent = 100;
            if (percent / 5 != last / 5) io->progress(pass ? "verificando" : "grabando", percent, io->ctx);
            last = percent;
        }
    }
    return NULL;
}
