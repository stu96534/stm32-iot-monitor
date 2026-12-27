#include "shtc3_calc.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

uint8_t shtc3_crc8(const uint8_t *data, size_t len) {
            uint8_t crc = 0xFFU;
            for(uint32_t i = 0; i < len; i++){
                crc ^= data[i];
                for(uint8_t j = 0; j < 8U; j++){
                    if ((crc & (1U << 7)) != 0U) {
                          crc = (uint8_t)((uint32_t)(crc << 1) ^ 0x31U);
                    }else{
                        crc = (uint8_t)(crc << 1);
                    }
                }
            }
            return crc;
    }

uint16_t rh_100(uint16_t raw) { return (uint16_t)(10000 * raw / 65536); }

int16_t temp_100(uint16_t raw) { return (int16_t)(-4500 + 17500 * raw / 65536); }

int format_rh_temp(char *buf, size_t size,
                   uint16_t rh, int16_t temp)
{
    const char *sign = (temp < 0) ? "-" : "+";

    uint32_t a = (temp < 0)
        ? (uint32_t)(-(int32_t)temp)
        : (uint32_t)temp;

    return snprintf(
        buf,
        size,
        "T=%s%lu.%02lu C RH=%lu.%02lu %%",
        sign,
        (unsigned long)(a / 100U),
        (unsigned long)(a % 100U),
        (unsigned long)(rh / 100U),
        (unsigned long)(rh % 100U)
    );
}

