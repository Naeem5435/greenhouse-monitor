/*
 * stm32f4xx_it.c - interrupt handlers used by this project.
 */
#include "main.h"

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    Error_Handler();
}

void MemManage_Handler(void)
{
    Error_Handler();
}

void BusFault_Handler(void)
{
    Error_Handler();
}

void UsageFault_Handler(void)
{
    Error_Handler();
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void UART5_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart_link);
}
