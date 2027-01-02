#include "shtc3.h"
#include <stddef.h>
#include "shtc3_calc.h"

#define SHTC3_ADDR         (0x70U << 1)  /* HAL wants the 8-bit form */
#define SHTC3_WAKEUP_MS    1U            /* wake-up ~0.18 ms typ.; HAL_Delay(1) waits 1-2 ms */
#define SHTC3_ID_MASK      0x083FU
#define SHTC3_ID_VALUE     0x0807U

/* 16-bit commands, sent MSB first */
#define SHTC3_CMD_WAKEUP   0x3517U
#define SHTC3_CMD_SLEEP    0xB098U
#define SHTC3_CMD_READ_ID  0xEFC8U
#define SHTC3_CMD_MEASURE  0x5C24U  /* normal mode, clock stretching, RH first */

static I2C_HandleTypeDef *s_hi2c = NULL;
static uint32_t s_last_error = 0U;
static uint8_t s_last_attempts = 0U;
static uint32_t s_sleep_fail = 0U;
static shtc3_failure_t s_failures[SHTC3_MAX_ATTEMPTS];
static uint8_t s_failure_count = 0U;

/* HAL reports a missing ACK as HAL_ERROR with the AF bit, a stuck bus as
 * HAL_BUSY, and a timeout as HAL_TIMEOUT or the TIMEOUT bit. */
static shtc3_status_t from_hal(HAL_StatusTypeDef st, uint32_t err)
{
    if (st == HAL_OK) {
        return SHTC3_OK;
    }
    if (st == HAL_BUSY) {
        return SHTC3_ERR_BUSY;
    }
    if ((err & HAL_I2C_ERROR_AF) != 0U) {
        return SHTC3_ERR_NACK;
    }
    if ((st == HAL_TIMEOUT) || ((err & HAL_I2C_ERROR_TIMEOUT) != 0U)) {
        return SHTC3_ERR_TIMEOUT;
    }
    return SHTC3_ERR_BUS;
}

static shtc3_status_t send_cmd(uint16_t cmd)
{
    uint8_t tx[2] = {(uint8_t)(cmd >> 8), (uint8_t)(cmd & 0xFFU)};
    HAL_StatusTypeDef st = HAL_I2C_Master_Transmit(s_hi2c, SHTC3_ADDR, tx,
                                                   sizeof(tx), SHTC3_I2C_TIMEOUT_MS);
    if (st != HAL_OK) {
        s_last_error = HAL_I2C_GetError(s_hi2c);
    }
    return from_hal(st, s_last_error);
}

static shtc3_status_t receive(uint8_t *buf, uint16_t size)
{
    HAL_StatusTypeDef st = HAL_I2C_Master_Receive(s_hi2c, SHTC3_ADDR, buf, size,
                                                  SHTC3_I2C_TIMEOUT_MS);
    if (st != HAL_OK) {
        s_last_error = HAL_I2C_GetError(s_hi2c);
    }
    return from_hal(st, s_last_error);
}

static void record_failure(shtc3_status_t st, uint32_t err)
{
    if (s_failure_count < SHTC3_MAX_ATTEMPTS) {
        s_failures[s_failure_count].status = st;
        s_failures[s_failure_count].i2c_error = err;
        s_failure_count++;
    }
}

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static shtc3_status_t wakeup(void)
{
    shtc3_status_t st = send_cmd(SHTC3_CMD_WAKEUP);
    if (st == SHTC3_OK) {
        HAL_Delay(SHTC3_WAKEUP_MS);
    }
    return st;
}

/* A failed sleep only costs power. Keep the error of the real failure. */
static void go_sleep(void)
{
    uint32_t keep = s_last_error;
    if (send_cmd(SHTC3_CMD_SLEEP) != SHTC3_OK) {
        s_sleep_fail++;
    }
    s_last_error = keep;
}

void shtc3_init(I2C_HandleTypeDef *hi2c)
{
    s_hi2c = hi2c;
    s_last_error = 0U;
    s_last_attempts = 0U;
    s_sleep_fail = 0U;
    s_failure_count = 0U;
}

shtc3_status_t shtc3_read_id(uint16_t *id)
{
    if ((s_hi2c == NULL) || (id == NULL)) {
        return SHTC3_ERR_PARAM;
    }
    s_last_error = 0U;

    shtc3_status_t st = wakeup();
    if (st != SHTC3_OK) {
        return st;  /* asleep or missing: nothing to put back to sleep */
    }

    uint8_t rx[3];
    st = send_cmd(SHTC3_CMD_READ_ID);
    if (st == SHTC3_OK) {
        st = receive(rx, sizeof(rx));
    }
    /* Check the CRC first: a corrupted transfer says nothing about the chip. */
    if ((st == SHTC3_OK) && (shtc3_crc8(&rx[0], 2U) != rx[2])) {
        st = SHTC3_ERR_CRC;
    }
    if (st == SHTC3_OK) {
        *id = be16(&rx[0]);
    }
    go_sleep();
    return st;
}

bool shtc3_id_valid(uint16_t id)
{
    return (id & SHTC3_ID_MASK) == SHTC3_ID_VALUE;
}

shtc3_status_t shtc3_measure(shtc3_sample_t *out)
{
    if ((s_hi2c == NULL) || (out == NULL)) {
        return SHTC3_ERR_PARAM;
    }
    s_last_error = 0U;
    s_last_attempts = 0U;
    s_failure_count = 0U;

    shtc3_status_t st = wakeup();
    if (st != SHTC3_OK) {
        return st;
    }

    uint8_t rx[6];  /* RH MSB, RH LSB, RH CRC, T MSB, T LSB, T CRC */
    for (uint8_t attempt = 1U; attempt <= SHTC3_MAX_ATTEMPTS; attempt++) {
        s_last_attempts = attempt;
        st = send_cmd(SHTC3_CMD_MEASURE);
        if (st == SHTC3_OK) {
            st = receive(rx, sizeof(rx));
        }
        if (st != SHTC3_OK) {
            record_failure(st, s_last_error);
            continue;
        }
        if ((shtc3_crc8(&rx[0], 2U) != rx[2]) || (shtc3_crc8(&rx[3], 2U) != rx[5])) {
            st = SHTC3_ERR_CRC;
            record_failure(st, 0U);  /* the transfer itself was fine */
            continue;
        }

        out->raw_rh = be16(&rx[0]);
        out->raw_t = be16(&rx[3]);
        out->rh100 = rh_100(out->raw_rh);
        out->t100 = temp_100(out->raw_t);
        out->attempts = attempt;
        break;
    }

    go_sleep();
    return st;
}

uint32_t shtc3_last_i2c_error(void)
{
    return s_last_error;
}

uint8_t shtc3_last_attempts(void)
{
    return s_last_attempts;
}

uint8_t shtc3_failure_count(void)
{
    return s_failure_count;
}

bool shtc3_get_failure(uint8_t index, shtc3_failure_t *out)
{
    if ((out == NULL) || (index >= s_failure_count)) {
        return false;
    }
    *out = s_failures[index];
    return true;
}

uint32_t shtc3_sleep_fail_count(void)
{
    return s_sleep_fail;
}

const char *shtc3_status_str(shtc3_status_t s)
{
    switch (s) {
    case SHTC3_OK:          return "OK";
    case SHTC3_ERR_NACK:    return "NACK";
    case SHTC3_ERR_TIMEOUT: return "TIMEOUT";
    case SHTC3_ERR_BUSY:    return "BUSY";
    case SHTC3_ERR_BUS:     return "BUS";
    case SHTC3_ERR_CRC:     return "CRC";
    case SHTC3_ERR_PARAM:   return "PARAM";
    }
    return "?";
}
