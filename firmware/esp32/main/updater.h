// Actualización del firmware del STM32: recibe el archivo por MQTT, lo guarda
// en la flash y lo graba con el bootloader de fábrica.
#pragma once
#include "cJSON.h"

// Objeto "fw" recibido por has/cmd. No llega al STM32.
void updater_command(const cJSON *fw);
// Respuesta del STM32 al pedido de prepararse.
void updater_stm32_reply(const char *payload);
// Llamar desde el lazo principal: graba cuando corresponde.
void updater_poll(void);
