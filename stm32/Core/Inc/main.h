#ifndef MAIN_H
#define MAIN_H

#include "stm32f4xx_hal.h"

extern UART_HandleTypeDef huart_link;
extern UART_HandleTypeDef huart_log;

void Error_Handler(void);

#endif
