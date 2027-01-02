#ifndef SHTC3_H
#define SHTC3_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32f1xx_hal.h"

/* SHTC3 temperature / humidity sensor on I2C (7-bit address 0x70).
 * Every call is blocking and runs in main context only (not from an ISR).
 * Worst case of shtc3_measure(): SHTC3_MAX_ATTEMPTS x 2 transfers, each
 * limited by SHTC3_I2C_TIMEOUT_MS, plus the wake-up and sleep commands. */

#define SHTC3_I2C_TIMEOUT_MS  100U
#define SHTC3_MAX_ATTEMPTS    3U

typedef enum {
    SHTC3_OK = 0,
    SHTC3_ERR_NACK,     /* address or data not acknowledged: missing, wrong address */
    SHTC3_ERR_TIMEOUT,  /* a transfer did not finish in SHTC3_I2C_TIMEOUT_MS */
    SHTC3_ERR_BUSY,     /* the bus was still busy before the transfer started */
    SHTC3_ERR_BUS,      /* other I2C errors (bus error, arbitration lost, ...) */
    SHTC3_ERR_CRC,      /* data arrived but the CRC was wrong on every attempt */
    SHTC3_ERR_PARAM     /* NULL pointer, or shtc3_init() not called */
} shtc3_status_t;

typedef struct {
    int16_t  t100;      /* temperature, 0.01 C */
    uint16_t rh100;     /* relative humidity, 0.01 %RH */
    uint16_t raw_t;     /* raw sensor words, for logging */
    uint16_t raw_rh;
    uint8_t  attempts;  /* 1 = first try succeeded */
} shtc3_sample_t;

typedef struct {
    shtc3_status_t status;
    uint32_t i2c_error;  /* HAL_I2C_GetError() of this attempt, 0 for a CRC error */
} shtc3_failure_t;

/* Remember the I2C handle. Sends nothing. */
void shtc3_init(I2C_HandleTypeDef *hi2c);

/* Wake up, read the 16-bit ID register (CRC checked), go back to sleep.
 * *id is written only when the result is SHTC3_OK. */
shtc3_status_t shtc3_read_id(uint16_t *id);

/* true if the ID register matches the SHTC3 bit pattern (datasheet: ID register). */
bool shtc3_id_valid(uint16_t id);

/* Wake up, measure once (retrying I2C and CRC errors up to
 * SHTC3_MAX_ATTEMPTS), go back to sleep. *out is written only on SHTC3_OK.
 * A failed sleep command does not fail a valid measurement; it is counted
 * in shtc3_sleep_fail_count(). */
shtc3_status_t shtc3_measure(shtc3_sample_t *out);

/* HAL_I2C_GetError() of the last failed transfer, 0 if none. */
uint32_t shtc3_last_i2c_error(void);
/* Attempts used by the last shtc3_measure() call, success or not. */
uint8_t shtc3_last_attempts(void);
/* Failed attempts of the last shtc3_measure() call, also when a retry
 * succeeded. Index 0 is attempt 1. A failed wake-up is not an attempt: the
 * count is then 0 and the returned status tells the reason. */
uint8_t shtc3_failure_count(void);
/* false (and *out untouched) if index is out of range or out is NULL. */
bool shtc3_get_failure(uint8_t index, shtc3_failure_t *out);
uint32_t shtc3_sleep_fail_count(void);

/* Short name for logs, e.g. "NACK". */
const char *shtc3_status_str(shtc3_status_t s);

#endif
