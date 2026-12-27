#include "uart_log.h"
#include "usart.h"
#include <stdio.h>

volatile uint32_t uart_err_cnt = 0U;

void uart_trans(const char *buf, size_t size, int len)
{
    if (buf != NULL && len > 0 && (size_t)len < size && len <= UINT16_MAX)
    {
        if (HAL_UART_Transmit(&huart1, (const uint8_t *)buf,
                              (uint16_t)len, 100U) != HAL_OK)
        {
            uart_err_cnt++;
        }
    }
}

void uart_status(const char *name, HAL_StatusTypeDef status, uint32_t error)
{
    char status_buf[64];
    int len = snprintf(status_buf, sizeof(status_buf),
                       "%s HAL=%d err=0x%08lX\r\n",
                       name, (int)status, (unsigned long)error);
    uart_trans(status_buf, sizeof(status_buf), len);
}
