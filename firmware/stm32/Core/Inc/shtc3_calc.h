#ifndef SHTC3_CALC_H
#define SHTC3_CALC_H
#include <stdint.h>
#include <stddef.h>

uint8_t shtc3_crc8(const uint8_t *data, size_t len);
uint16_t rh_100(uint16_t raw);
int16_t temp_100(uint16_t raw);
int format_rh_temp(char *buf, size_t size,
                   uint16_t rh, int16_t temp);

#endif