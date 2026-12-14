/*
 * main.c - greenhouse display and relay board (STM32F429I-DISC1).
 *
 * The ESP8266 reads the sensors, decides what the pump, fan and bulb should do
 * and sends one text frame every 2 s (format: link_parser.h). This board:
 *   - receives the frames on UART5 (PD2) with an interrupt, one byte at a time
 *   - checks each frame and drives the three relays from it
 *   - shows temperature, humidity, soil moisture, light and P/B/F on the screen
 *   - switches every relay off if no valid frame arrives for 6 s
 *   - logs each frame to the PC over the ST-LINK USB cable (115200 baud)
 *
 * LEDs: green (LD3) blinks on every good frame, red (LD4) is on while there is
 * no data. A fast red blink means something failed at start-up.
 */
#include "main.h"
#include "board.h"
#include "display.h"
#include "link_parser.h"
#include "stm32f429i_discovery.h"

#include <stdio.h>
#include <string.h>

UART_HandleTypeDef huart_link;
UART_HandleTypeDef huart_log;

/* bytes from the UART interrupt to the main loop */
static volatile uint8_t rx_ring[256];
static volatile uint8_t rx_head, rx_tail;
static volatile uint32_t rx_overflow;
static uint8_t rx_byte;

static void clock_init(void);
static void relays_init(void);
static void relays_set(uint8_t pump, uint8_t fan, uint8_t bulb);
static void link_uart_init(void);
static void log_uart_init(void);
static void log_text(const char *s);

int main(void)
{
    gh_parser_t parser;
    gh_frame_t frame, last;
    int have_data = 0, stale = 0;
    uint32_t last_rx = 0, last_status = 0;

    HAL_Init();
    clock_init();

    BSP_LED_Init(LED3);
    BSP_LED_Init(LED4);
    relays_init();              /* relays off before anything else */
    log_uart_init();
    log_text("\r\ngreenhouse display starting\r\n");

    if (display_init() != 0)
        Error_Handler();

    memset(&last, 0, sizeof last);
    gh_parser_init(&parser);
    link_uart_init();
    BSP_LED_On(LED4);

    for (;;) {
        uint32_t now = HAL_GetTick();

        /* everything the interrupt has received since the last pass */
        while (rx_tail != rx_head) {
            uint8_t c = rx_ring[rx_tail];
            rx_tail = (uint8_t)(rx_tail + 1u);

            if (gh_parser_feed(&parser, c, &frame)) {
                char msg[96];

                /* the old $ACT frame has no readings: keep the last ones */
                if ((frame.valid & (GH_HAS_TEMP | GH_HAS_HUM | GH_HAS_MOIST | GH_HAS_LIGHT)) == 0) {
                    last.pump = frame.pump;
                    last.fan = frame.fan;
                    last.bulb = frame.bulb;
                } else {
                    last = frame;
                }
                relays_set(last.pump, last.fan, last.bulb);
                display_show(&last, 0);

                have_data = 1;
                stale = 0;
                last_rx = now;
                last_status = 0;        /* redraw the footer now */
                BSP_LED_Toggle(LED3);
                BSP_LED_Off(LED4);

                {
                    int t = last.temp_x10 < 0 ? -last.temp_x10 : last.temp_x10;
                    snprintf(msg, sizeof msg,
                             "frame ok  T=%s%d.%d H=%d S=%d D=%u  P=%u F=%u B=%u\r\n",
                             last.temp_x10 < 0 ? "-" : "", t / 10, t % 10,
                             last.humidity, last.moisture, last.dark,
                             last.pump, last.fan, last.bulb);
                }
                log_text(msg);
            }
        }

        /* no data for too long: everything off, say so on the screen */
        if (have_data && !stale && now - last_rx > LINK_TIMEOUT_MS) {
            stale = 1;
            last.pump = last.fan = last.bulb = 0;
            relays_set(0, 0, 0);
            display_show(&last, 1);
            BSP_LED_On(LED4);
            log_text("no data from ESP8266: relays off\r\n");
        }

        if (last_status == 0 || now - last_status >= 250u) {
            display_status(have_data, stale, have_data ? now - last_rx : 0,
                           parser.good, parser.bad);
            last_status = now ? now : 1u;
        }
    }
}

/* ---------- UART receive ---------- */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == LINK_UART) {
        uint8_t next = (uint8_t)(rx_head + 1u);
        if (next != rx_tail) {
            rx_ring[rx_head] = rx_byte;
            rx_head = next;
        } else {
            rx_overflow++;
        }
        HAL_UART_Receive_IT(&huart_link, &rx_byte, 1);
    }
}

/* a noise or overrun error stops reception in HAL: start it again */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == LINK_UART)
        HAL_UART_Receive_IT(&huart_link, &rx_byte, 1);
}

static void link_uart_init(void)
{
    huart_link.Instance = LINK_UART;
    huart_link.Init.BaudRate = LINK_BAUD;
    huart_link.Init.WordLength = UART_WORDLENGTH_8B;
    huart_link.Init.StopBits = UART_STOPBITS_1;
    huart_link.Init.Parity = UART_PARITY_NONE;
    huart_link.Init.Mode = UART_MODE_TX_RX;
    huart_link.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart_link.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart_link) != HAL_OK)
        Error_Handler();
    HAL_NVIC_SetPriority(LINK_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(LINK_IRQn);
    if (HAL_UART_Receive_IT(&huart_link, &rx_byte, 1) != HAL_OK)
        Error_Handler();
}

static void log_uart_init(void)
{
    huart_log.Instance = LOG_UART;
    huart_log.Init.BaudRate = LOG_BAUD;
    huart_log.Init.WordLength = UART_WORDLENGTH_8B;
    huart_log.Init.StopBits = UART_STOPBITS_1;
    huart_log.Init.Parity = UART_PARITY_NONE;
    huart_log.Init.Mode = UART_MODE_TX;
    huart_log.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart_log.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart_log) != HAL_OK)
        Error_Handler();
}

static void log_text(const char *s)
{
    HAL_UART_Transmit(&huart_log, (uint8_t *)s, (uint16_t)strlen(s), 50);
}

/* ---------- relays ---------- */

static GPIO_PinState relay_level(uint8_t on)
{
#if RELAY_ACTIVE_LOW
    return on ? GPIO_PIN_RESET : GPIO_PIN_SET;
#else
    return on ? GPIO_PIN_SET : GPIO_PIN_RESET;
#endif
}

static void relays_set(uint8_t pump, uint8_t fan, uint8_t bulb)
{
    HAL_GPIO_WritePin(RELAY_PORT, RELAY_PUMP_PIN, relay_level(pump));
    HAL_GPIO_WritePin(RELAY_PORT, RELAY_FAN_PIN, relay_level(fan));
    HAL_GPIO_WritePin(RELAY_PORT, RELAY_BULB_PIN, relay_level(bulb));
}

static void relays_init(void)
{
    GPIO_InitTypeDef g;

    __HAL_RCC_GPIOE_CLK_ENABLE();
    relays_set(0, 0, 0);        /* set the "off" level before the pins drive */

    memset(&g, 0, sizeof g);
    g.Pin = RELAY_PUMP_PIN | RELAY_FAN_PIN | RELAY_BULB_PIN;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(RELAY_PORT, &g);
}

/* ---------- clock: 180 MHz ---------- */

/* PLL input is 1 MHz either way (8 MHz / 8 or 16 MHz / 16); the BSP's screen
 * clock setup relies on that. */
static int clock_from(uint32_t source)
{
    RCC_OscInitTypeDef osc;
    RCC_ClkInitTypeDef clk;

    memset(&osc, 0, sizeof osc);
    memset(&clk, 0, sizeof clk);

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    if (source == RCC_PLLSOURCE_HSE) {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        osc.HSEState = RCC_HSE_ON;
        osc.PLL.PLLM = 8;
    } else {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLM = 16;
    }
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = source;
    osc.PLL.PLLN = 360;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 7;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK)
        return -1;
    if (HAL_PWREx_EnableOverDrive() != HAL_OK)
        return -1;

    clk.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV4;     /* 45 MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV2;     /* 90 MHz */
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK)
        return -1;
    return 0;
}

static void clock_init(void)
{
    /* the 8 MHz crystal first; the internal oscillator if it does not start */
    if (clock_from(RCC_PLLSOURCE_HSE) != 0 && clock_from(RCC_PLLSOURCE_HSI) != 0)
        Error_Handler();
}

void Error_Handler(void)
{
    __disable_irq();
    relays_set(0, 0, 0);
    BSP_LED_Init(LED4);
    for (;;) {
        BSP_LED_Toggle(LED4);
        for (volatile uint32_t i = 0; i < 2000000u; i++) {
        }
    }
}
