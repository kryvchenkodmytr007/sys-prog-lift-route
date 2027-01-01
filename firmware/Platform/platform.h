#pragma once
#include "stm32c0xx_hal.h"
extern ADC_HandleTypeDef floor_adc;
extern SPI_HandleTypeDef card_spi;
extern I2C_HandleTypeDef hi2c1;
extern UART_HandleTypeDef huart2;
HAL_StatusTypeDef floor_input_init(void);
HAL_StatusTypeDef journal_port_init(void);
#include "ports.h"
extern const RegisterBus i2c_port;
extern const CardBus spi_port;
int sample_floor(uint16_t *value);
bool reference_down(void);
void route_bus_init(void);
