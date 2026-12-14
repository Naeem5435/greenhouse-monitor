/*
 * stm32f4xx_hal_msp.c - clocks and pins for the two UARTs. The screen, SDRAM
 * and touch pins are set up by ST's BSP code itself.
 */
#include "main.h"
#include "board.h"

#include <string.h>

void HAL_MspInit(void)
{
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();
}

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef g;
    memset(&g, 0, sizeof g);

    if (huart->Instance == LINK_UART) {
        __HAL_RCC_UART5_CLK_ENABLE();
        __HAL_RCC_GPIOC_CLK_ENABLE();
        __HAL_RCC_GPIOD_CLK_ENABLE();

        g.Mode = GPIO_MODE_AF_PP;
        g.Speed = GPIO_SPEED_FREQ_LOW;
        g.Alternate = LINK_AF;

        g.Pin = LINK_RX_PIN;
        g.Pull = GPIO_PULLUP;           /* idle high if the wire comes loose */
        HAL_GPIO_Init(LINK_RX_PORT, &g);

        g.Pin = LINK_TX_PIN;
        g.Pull = GPIO_NOPULL;
        HAL_GPIO_Init(LINK_TX_PORT, &g);
    } else if (huart->Instance == LOG_UART) {
        __HAL_RCC_USART1_CLK_ENABLE();
        __HAL_RCC_GPIOA_CLK_ENABLE();

        g.Pin = LOG_TX_PIN;
        g.Mode = GPIO_MODE_AF_PP;
        g.Pull = GPIO_NOPULL;
        g.Speed = GPIO_SPEED_FREQ_LOW;
        g.Alternate = LOG_AF;
        HAL_GPIO_Init(LOG_TX_PORT, &g);
    }
}
