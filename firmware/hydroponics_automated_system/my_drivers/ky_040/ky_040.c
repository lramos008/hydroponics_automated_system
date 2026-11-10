#include "ky_040.h"

//00 → 01 → 11 → 10 → 00    (giro horario CW)
//00 → 10 → 11 → 01 → 00    (giro antihorario CCW)

//Transition table format
//				current: 00  01  11  10
//previous 00			  0  +1   0  -1
//previous 01			 -1   0  +1   0
//previous 11			  0  -1   0  +1
//previous 10			 +1   0  -1   0
static const int8_t ky_040_transition_table[16] = { 0, +1,  0, -1,
												   -1,  0, +1,  0,
												    0, -1,  0, +1,
												   +1,  0, -1,  0  };

static uint8_t _ky_040_get_pin_state(ky_040_pin_t pin){
	return (uint8_t)HAL_GPIO_ReadPin(pin.port, pin.pin);
}

static ky_040_gray_state_t _ky_040_get_current_gray_state(uint8_t clk, uint8_t dt){
	ky_040_gray_state_t state;

	switch((clk << 1) | dt){
	case 0b00:
		state = KY_040_GRAY_STATE_00;
		break;
	case 0b01:
		state = KY_040_GRAY_STATE_01;
		break;
	case 0b11:
		state = KY_040_GRAY_STATE_11;
		break;
	case 0b10:
		state = KY_040_GRAY_STATE_10;
		break;
	default:
		state = KY_040_GRAY_STATE_00;
		break;
	}

	return state;
}


ky_040_status_t ky_040_init(ky_040_t *dev, ky_040_config_t *cfg){
	if(dev == NULL)				return KY_040_STATUS_ERR_NULL_POINTER;
	if(cfg == NULL)				return KY_040_STATUS_ERR_NULL_POINTER;
	if(cfg->clk.port == NULL)	return KY_040_STATUS_ERR_NULL_POINTER;
	if(cfg->dt.port == NULL)	return KY_040_STATUS_ERR_NULL_POINTER;

	dev->is_initialized = false;
	dev->cfg.clk 			 = cfg->clk;
	dev->cfg.dt  			 = cfg->dt;
	dev->event   			 = KY_040_EVENT_NONE;
	dev->previous_state 	 = KY_040_GRAY_STATE_00;
	dev->accumulator 		 = 0;
	dev->pending_steps 		 = 0;
	dev->is_initialized		 = true;

	return KY_040_STATUS_OK;
}

ky_040_status_t ky_040_process(ky_040_t *dev){
	if(dev == NULL)				return KY_040_STATUS_ERR_NULL_POINTER;
	if(!dev->is_initialized)	return KY_040_STATUS_ERR_NOT_INITIALIZED;

	//Read CLK and DT pins
	uint8_t clk = _ky_040_get_pin_state(dev->cfg.clk);
	uint8_t dt  = _ky_040_get_pin_state(dev->cfg.dt);
	//Get current gray code state

	ky_040_gray_state_t current_state = _ky_040_get_current_gray_state(clk, dt);
	//Accumulate movement from rotary encoder
	uint8_t index = (uint8_t)((dev->previous_state << 2) | current_state);
	dev->accumulator += ky_040_transition_table[index];

	//Detect complete step
	if(dev->accumulator >= 4){
		dev->pending_steps++;
		dev->accumulator = 0;
	}
	else if(dev->accumulator <= -4){
		dev->pending_steps--;
		dev->accumulator = 0;
	}
	else{
		//Do nothing
	}

	dev->previous_state = current_state;

	return KY_040_STATUS_OK;
}

int16_t ky_040_get_delta_steps(ky_040_t *dev){
	return dev->pending_steps;
}

