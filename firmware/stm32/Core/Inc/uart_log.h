#ifndef UART_LOG_H
#define UART_LOG_H

#include "stm32f1xx_hal.h"
#include <stddef.h>
#include <stdint.h>

/* Blocking logs: call after MX_USART1_UART_Init(), from main context. */
extern volatile uint32_t uart_err_cnt;
void uart_trans(const char *buf, size_t size, int len);
void uart_status(const char *name, HAL_StatusTypeDef status, uint32_t error);

#endif
