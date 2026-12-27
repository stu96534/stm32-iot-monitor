#ifndef OLED_H
#define OLED_H
#include "stm32f1xx_hal.h"
#include <stdint.h>
#include <stddef.h>

#define OLED_ADDR (0x3C << 1)
#define OLED_TIMEOUT 25U

HAL_StatusTypeDef oled_init(void);
HAL_StatusTypeDef oled_clear(void);
HAL_StatusTypeDef oled_show_string(uint8_t col, uint8_t page, const char *s);

/* scale: 1 (6x8 cell) or 2 (12x16 cell).
 * field_chars includes padding: truncate longer strings, pad shorter ones.
 * Unsupported bytes occupy one blank cell. Coordinates/field must fit.
 * Reuse the same position, scale and field_chars to erase previous text.
 */
HAL_StatusTypeDef oled_show_string_fixed(uint8_t col, uint8_t page,
                                       const char *s, uint8_t field_chars,
                                       uint8_t scale);


#endif
