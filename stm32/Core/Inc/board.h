/*
 * board.h - every pin and setting that depends on the wiring, in one place.
 * Board: STM32F429I-DISC1. The pins below are free on that board (not used by
 * its screen, SDRAM, gyroscope or touch controller) and are on the long headers.
 */
#ifndef BOARD_H
#define BOARD_H

/* Link from the ESP8266: its Serial1 TX (D4 / GPIO2) goes to PD2.
 * Only receive is used. PC12 is UART5 TX and stays unconnected. */
#define LINK_UART            UART5
#define LINK_BAUD            9600u
#define LINK_RX_PORT         GPIOD
#define LINK_RX_PIN          GPIO_PIN_2
#define LINK_TX_PORT         GPIOC
#define LINK_TX_PIN          GPIO_PIN_12
#define LINK_AF              GPIO_AF8_UART5
#define LINK_IRQn            UART5_IRQn

/* Debug log to the PC over the ST-LINK USB cable (virtual COM port).
 * Open the "STMicroelectronics STLink Virtual COM Port" at 115200 baud. */
#define LOG_UART             USART1
#define LOG_BAUD             115200u
#define LOG_TX_PORT          GPIOA
#define LOG_TX_PIN           GPIO_PIN_9
#define LOG_AF               GPIO_AF7_USART1

/* Relay inputs. Most blue relay modules switch on when IN is pulled low;
 * set RELAY_ACTIVE_LOW to 0 if yours switches on when IN is high. */
#define RELAY_PORT           GPIOE
#define RELAY_PUMP_PIN       GPIO_PIN_2
#define RELAY_FAN_PIN        GPIO_PIN_3
#define RELAY_BULB_PIN       GPIO_PIN_4
#define RELAY_ACTIVE_LOW     1

/* If no valid frame arrives for this long, every relay is switched off and the
 * screen shows that the data is old. Frames normally arrive every 2 s. */
#define LINK_TIMEOUT_MS      6000u

#endif
