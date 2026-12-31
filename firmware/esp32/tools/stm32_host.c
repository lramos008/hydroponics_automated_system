// El STM32 simulado como programa de PC (lo usa stm32_simulado.py).
// Entrada: líneas del protocolo, o "#paso" para avanzar 1 s. Salida: líneas del protocolo.
#include <stdio.h>
#include <string.h>

#include "has_proto.h"
#include "has_sim.h"

static void tx(const char *line, void *ctx)
{
    puts(line);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    char line[HAS_LINE_MAX + 2];
    has_sim_init(tx, NULL);
    if (argc > 1) has_sim_set_version(argv[1]);
    // Al arrancar pide la hora y el estado del enlace.
    if (has_frame_encode(line, sizeof(line), "hola", "{}") > 0) tx(line, NULL);
    while (fgets(line, sizeof(line), stdin)) {
        line[strcspn(line, "\r\n")] = '\0';
        if (!strcmp(line, "#paso")) has_sim_step(1);
        else has_sim_rx(line);
    }
    return 0;
}
