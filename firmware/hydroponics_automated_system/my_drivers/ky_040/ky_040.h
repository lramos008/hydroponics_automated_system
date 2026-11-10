#pragma once

/*Includes*/
#include <stdint.h>
#include <stdbool.h>
#include "stm32f4xx_hal.h"

/*Public enums*/
typedef enum{
	KY_040_STATUS_OK,
	KY_040_STATUS_ERR_NULL_POINTER,
	KY_040_STATUS_ERR_NOT_INITIALIZED,
	KY_040_STATUS_ERR_READING_PIN,
	KY_040_STATUS_ERROR
}ky_040_status_t;

typedef enum{
	KY_040_GRAY_STATE_00,
	KY_040_GRAY_STATE_01,
	KY_040_GRAY_STATE_11,
	KY_040_GRAY_STATE_10
}ky_040_gray_state_t;

typedef enum{
	KY_040_EVENT_NONE,
	KY_040_EVENT_CW,
	KY_040_EVENT_CCW
}ky_040_debug_event_t;

/*Public structs*/
typedef struct{
	GPIO_TypeDef *port;
	uint16_t pin;
}ky_040_pin_t;

typedef struct{
	ky_040_pin_t clk;
	ky_040_pin_t dt;
}ky_040_config_t;

typedef struct{
	ky_040_config_t cfg;
	ky_040_debug_event_t event;
	ky_040_gray_state_t previous_state;
	int8_t accumulator;
	int16_t pending_steps;
	bool is_initialized;
}ky_040_t;

/*API*/
ky_040_status_t ky_040_init(ky_040_t *dev, ky_040_config_t *cfg);
ky_040_status_t ky_040_process(ky_040_t *dev);
int16_t 		ky_040_get_delta_steps(ky_040_t *dev);



