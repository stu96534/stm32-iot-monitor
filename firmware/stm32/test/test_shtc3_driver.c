/* PC test for Core/Src/shtc3.c with a scripted fake I2C bus.
 * Build and run with make in this folder, or (from firmware/stm32/):
 *   gcc -std=c11 -Wall -Wextra -Wconversion -fsanitize=address,undefined \
 *       -Itest/fake_hal -ICore/Inc test/test_shtc3_driver.c \
 *       Core/Src/shtc3.c Core/Src/shtc3_calc.c -o /tmp/t && /tmp/t
 * Exit code 0 and "PASS" means every case matched. */
#include <stdio.h>
#include <string.h>
#include "shtc3.h"
#include "shtc3_calc.h"

/* ---- fake bus: each transfer pops one scripted step ---- */
typedef struct {
    char dir;                 /* 'T' transmit, 'R' receive */
    HAL_StatusTypeDef st;
    uint32_t err;
    uint8_t rx[6];            /* bytes returned by a receive */
} step_t;

static step_t script[16];
static int n_steps, pos;
static uint16_t sent_cmd[16];
static int n_sent;
static I2C_HandleTypeDef bus;
static int fails;

static void load(const step_t *s, int n)
{
    memcpy(script, s, (size_t)n * sizeof(step_t));
    n_steps = n; pos = 0; n_sent = 0;
}

static step_t *next(char dir)
{
    if (pos >= n_steps || script[pos].dir != dir) {
        printf("  unexpected %c at step %d\n", dir, pos);
        fails++;
        static step_t bad = {'?', HAL_ERROR, HAL_I2C_ERROR_BERR, {0}};
        return &bad;
    }
    return &script[pos++];
}

HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *h, uint16_t addr,
                                          uint8_t *data, uint16_t size, uint32_t t)
{
    (void)addr; (void)t;
    if (size == 2U && n_sent < 16) {
        sent_cmd[n_sent++] = (uint16_t)((data[0] << 8) | data[1]);
    }
    step_t *s = next('T');
    h->ErrorCode = s->err;
    return s->st;
}

HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *h, uint16_t addr,
                                         uint8_t *data, uint16_t size, uint32_t t)
{
    (void)addr; (void)t;
    step_t *s = next('R');
    h->ErrorCode = s->err;
    if (s->st == HAL_OK) {
        memcpy(data, s->rx, size);
    }
    return s->st;
}

uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *h) { return h->ErrorCode; }
void HAL_Delay(uint32_t ms) { (void)ms; }

/* ---- helpers ---- */
#define T_OK        {'T', HAL_OK, 0U, {0}}
#define T_NACK      {'T', HAL_ERROR, HAL_I2C_ERROR_AF, {0}}
#define T_TIMEOUT   {'T', HAL_TIMEOUT, HAL_I2C_ERROR_TIMEOUT, {0}}
#define T_BUSY      {'T', HAL_BUSY, HAL_I2C_ERROR_TIMEOUT, {0}}
#define T_BERR      {'T', HAL_ERROR, HAL_I2C_ERROR_BERR, {0}}
/* Datasheet checksum example: 0xBEEF -> 0x92. RH 0xBEEF, T 0x6693 (crc calc). */
#define R_GOOD      {'R', HAL_OK, 0U, {0xBE, 0xEF, 0x92, 0x66, 0x93, 0x00}}
#define R_BAD_CRC   {'R', HAL_OK, 0U, {0xBE, 0xEF, 0x93, 0x66, 0x93, 0x00}}

static void check(const char *name, int ok)
{
    if (!ok) { printf("FAIL %s\n", name); fails++; }
}

static void fix_t_crc(step_t *s, int n)
{
    for (int i = 0; i < n; i++) {
        if (s[i].dir == 'R' && s[i].rx[0] == 0xBE && s[i].rx[2] == 0x92) {
            s[i].rx[5] = shtc3_crc8(&s[i].rx[3], 2U);
        }
    }
}

static int failure_is(uint8_t index, shtc3_status_t st, uint32_t err)
{
    shtc3_failure_t f;
    return shtc3_get_failure(index, &f) && f.status == st && f.i2c_error == err;
}

static shtc3_status_t run_measure(step_t *s, int n, shtc3_sample_t *out)
{
    fix_t_crc(s, n);
    load(s, n);
    shtc3_status_t st = shtc3_measure(out);
    check("all scripted steps used", pos == n_steps);
    return st;
}

int main(void)
{
    shtc3_sample_t out;
    const shtc3_sample_t untouched = {12345, 54321U, 1U, 2U, 9U};

    /* not initialised */
    check("PARAM before init", shtc3_measure(&out) == SHTC3_ERR_PARAM);
    shtc3_init(&bus);
    check("PARAM null out", shtc3_measure(NULL) == SHTC3_ERR_PARAM);

    { /* 1. normal: wake, measure, read, sleep */
        step_t s[] = {T_OK, T_OK, R_GOOD, T_OK};
        out = untouched;
        check("normal OK", run_measure(s, 4, &out) == SHTC3_OK);
        check("normal raw", out.raw_rh == 0xBEEFU && out.raw_t == 0x6693U);
        check("normal values", out.t100 == temp_100(0x6693U) && out.rh100 == rh_100(0xBEEFU));
        check("normal attempts", out.attempts == 1U);
        check("normal commands", n_sent == 3 && sent_cmd[0] == 0x3517U &&
              sent_cmd[1] == 0x5C24U && sent_cmd[2] == 0xB098U);
    }
    { /* 2. sensor missing: NACK on wake-up, no measure, no sleep */
        step_t s[] = {T_NACK};
        out = untouched;
        check("missing NACK", run_measure(s, 1, &out) == SHTC3_ERR_NACK);
        check("missing out untouched", memcmp(&out, &untouched, sizeof(out)) == 0);
        check("missing err AF", shtc3_last_i2c_error() == HAL_I2C_ERROR_AF);
        check("missing attempts 0", shtc3_last_attempts() == 0U);
    }
    { /* 3. CRC wrong every time -> CRC after 3 attempts, out untouched, still sleeps */
        step_t s[] = {T_OK, T_OK, R_BAD_CRC, T_OK, R_BAD_CRC, T_OK, R_BAD_CRC, T_OK};
        out = untouched;
        check("CRC x3", run_measure(s, 8, &out) == SHTC3_ERR_CRC);
        check("CRC out untouched", memcmp(&out, &untouched, sizeof(out)) == 0);
        check("CRC attempts 3", shtc3_last_attempts() == 3U);
        check("CRC sleep sent", sent_cmd[n_sent - 1] == 0xB098U);
    }
    { /* 3b. only the temperature CRC is wrong (RH word fine) */
        step_t s[] = {T_OK, T_OK, R_GOOD, T_OK, R_GOOD, T_OK, R_GOOD, T_OK};
        fix_t_crc(s, 8);
        s[2].rx[5] ^= 0x01U; s[4].rx[5] ^= 0x01U; s[6].rx[5] ^= 0x01U;
        load(s, 8);
        check("T CRC x3", shtc3_measure(&out) == SHTC3_ERR_CRC);
    }
    { /* 4. one CRC error then good -> OK, attempts 2 */
        step_t s[] = {T_OK, T_OK, R_BAD_CRC, T_OK, R_GOOD, T_OK};
        check("CRC once then OK", run_measure(s, 6, &out) == SHTC3_OK);
        check("retry attempts 2", out.attempts == 2U);
        check("retry failure kept", shtc3_failure_count() == 1U &&
              failure_is(0U, SHTC3_ERR_CRC, 0U));
    }
    { /* 5. timeout on every read */
        step_t s[] = {T_OK, T_OK, {'R', HAL_TIMEOUT, HAL_I2C_ERROR_TIMEOUT, {0}},
                      T_OK, {'R', HAL_TIMEOUT, HAL_I2C_ERROR_TIMEOUT, {0}},
                      T_OK, {'R', HAL_TIMEOUT, HAL_I2C_ERROR_TIMEOUT, {0}}, T_OK};
        check("TIMEOUT", run_measure(s, 8, &out) == SHTC3_ERR_TIMEOUT);
    }
    { /* 6. bus stuck busy on wake-up */
        step_t s[] = {T_BUSY};
        check("BUSY", run_measure(s, 1, &out) == SHTC3_ERR_BUSY);
    }
    { /* 7. other bus error */
        step_t s[] = {T_BERR};
        check("BUS", run_measure(s, 1, &out) == SHTC3_ERR_BUS);
    }
    { /* 8. sleep fails after a good sample: still OK, counted, error kept clean */
        uint32_t before = shtc3_sleep_fail_count();
        step_t s[] = {T_OK, T_OK, R_GOOD, T_NACK};
        check("sleep fail still OK", run_measure(s, 4, &out) == SHTC3_OK);
        check("sleep fail counted", shtc3_sleep_fail_count() == before + 1U);
    }
    { /* 9. CRC x3 and the sleep NACKs: status CRC, last error not overwritten */
        step_t s[] = {T_OK, T_OK, R_BAD_CRC, T_OK, R_BAD_CRC, T_OK, R_BAD_CRC, T_NACK};
        check("CRC + sleep fail", run_measure(s, 8, &out) == SHTC3_ERR_CRC);
        check("sleep does not overwrite error", shtc3_last_i2c_error() == 0U);
    }
    { /* 10. read ID: good, CRC bad */
        uint16_t id = 0U;
        step_t s[] = {T_OK, T_OK, {'R', HAL_OK, 0U, {0x08, 0x87, 0x00}}, T_OK};
        s[2].rx[2] = shtc3_crc8(s[2].rx, 2U);
        load(s, 4);
        check("ID OK", shtc3_read_id(&id) == SHTC3_OK && id == 0x0887U);
        check("ID valid", shtc3_id_valid(id) && !shtc3_id_valid(0x1234U));
        s[2].rx[2] ^= 0x01U;
        id = 0U;
        load(s, 4);
        check("ID CRC", shtc3_read_id(&id) == SHTC3_ERR_CRC && id == 0U);
    }
    { /* 11. a different reason each time, then good: every reason is kept */
        step_t s[] = {T_OK, T_NACK, T_OK, R_BAD_CRC, T_OK, R_GOOD, T_OK};
        check("NACK, CRC, OK", run_measure(s, 7, &out) == SHTC3_OK && out.attempts == 3U);
        check("mixed count", shtc3_failure_count() == 2U);
        check("mixed 1 NACK", failure_is(0U, SHTC3_ERR_NACK, HAL_I2C_ERROR_AF));
        check("mixed 2 CRC, err 0", failure_is(1U, SHTC3_ERR_CRC, 0U));
        shtc3_failure_t f = {SHTC3_ERR_BUS, 7U};
        check("index out of range", !shtc3_get_failure(2U, &f) &&
              f.status == SHTC3_ERR_BUS && f.i2c_error == 7U);
        check("null failure out", !shtc3_get_failure(0U, NULL));
    }
    { /* 12. all three fail, sleep fails too: three entries, sleep not listed */
        step_t s[] = {T_OK, T_TIMEOUT, T_OK, R_BAD_CRC, T_NACK, T_NACK};
        check("TIMEOUT, CRC, NACK", run_measure(s, 6, &out) == SHTC3_ERR_NACK);
        check("three failures", shtc3_failure_count() == 3U &&
              failure_is(0U, SHTC3_ERR_TIMEOUT, HAL_I2C_ERROR_TIMEOUT) &&
              failure_is(1U, SHTC3_ERR_CRC, 0U) &&
              failure_is(2U, SHTC3_ERR_NACK, HAL_I2C_ERROR_AF));
    }
    { /* 13. old failures do not leak into the next measurement */
        step_t good[] = {T_OK, T_OK, R_GOOD, T_OK};
        check("good after failures", run_measure(good, 4, &out) == SHTC3_OK);
        check("failures cleared", shtc3_failure_count() == 0U);
        step_t missing[] = {T_NACK};
        check("wake-up NACK", run_measure(missing, 1, &out) == SHTC3_ERR_NACK);
        check("wake-up is not an attempt", shtc3_failure_count() == 0U);
    }
    check("status names", strcmp(shtc3_status_str(SHTC3_ERR_TIMEOUT), "TIMEOUT") == 0);

    if (fails == 0) { printf("PASS\n"); return 0; }
    printf("%d check(s) failed\n", fails);
    return 1;
}
