/* PC stand-in for the few HAL names shtc3.c uses. Test builds only. */
#ifndef FAKE_STM32F1XX_HAL_H
#define FAKE_STM32F1XX_HAL_H
#include <stdint.h>

typedef enum { HAL_OK = 0, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t ErrorCode; } I2C_HandleTypeDef;

#define HAL_I2C_ERROR_NONE     0x00000000U
#define HAL_I2C_ERROR_BERR     0x00000001U
#define HAL_I2C_ERROR_AF       0x00000004U
#define HAL_I2C_ERROR_TIMEOUT  0x00000020U

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t addr,
                                          uint8_t *data, uint16_t size, uint32_t timeout);
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t addr,
                                         uint8_t *data, uint16_t size, uint32_t timeout);
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *h);
void HAL_Delay(uint32_t ms);
#endif
