/* 警報狀態機 alarm_fsm_next() 的表格、情境與輸出測試。用 make 執行（門檻 ON 2800、遲滯 10）。
 * 全部對印 PASS、回傳 0；有錯印出那一筆、回傳 1。 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "alarm_fsm.h"

typedef struct {
    alarm_state_t s;
    alarm_event_t ev;
    int16_t t100;
    alarm_state_t expected;
} fsm_case_t;

/* 測資與預期：Jaden，門檻 ON = 2800、遲滯 = 10 */
static const fsm_case_t cases[] = {
    { ALARM_ST_NORMAL, ALARM_EV_TEMP, 2800, ALARM_ST_ALARM },
    { ALARM_ST_NORMAL, ALARM_EV_TEMP, 2795, ALARM_ST_NORMAL },
    { ALARM_ST_NORMAL, ALARM_EV_TEMP, 2790, ALARM_ST_NORMAL },
    { ALARM_ST_NORMAL, ALARM_EV_BUTTON, 2810, ALARM_ST_NORMAL },
    { ALARM_ST_NORMAL, ALARM_EV_BUTTON, 2785, ALARM_ST_NORMAL },
    { ALARM_ST_ALARM, ALARM_EV_TEMP, 2800, ALARM_ST_ALARM },
    { ALARM_ST_ALARM, ALARM_EV_TEMP, 2794, ALARM_ST_ALARM },
    { ALARM_ST_ALARM, ALARM_EV_TEMP, 2780, ALARM_ST_ALARM },
    { ALARM_ST_ALARM, ALARM_EV_BUTTON, 2798, ALARM_ST_ACKED },
    { ALARM_ST_ALARM, ALARM_EV_BUTTON, 2790, ALARM_ST_NORMAL },
    { ALARM_ST_ACKED, ALARM_EV_TEMP, 2800, ALARM_ST_ACKED },
    { ALARM_ST_ACKED, ALARM_EV_TEMP, 2796, ALARM_ST_ACKED },
    { ALARM_ST_ACKED, ALARM_EV_TEMP, 2790, ALARM_ST_NORMAL },
    { ALARM_ST_ACKED, ALARM_EV_BUTTON, 2799, ALARM_ST_ACKED },
    { ALARM_ST_ACKED, ALARM_EV_BUTTON, 2790, ALARM_ST_ACKED },
    { ALARM_ST_NORMAL, ALARM_EV_TEMP, 2799, ALARM_ST_NORMAL },
    { ALARM_ST_ALARM, ALARM_EV_BUTTON, 2799, ALARM_ST_ACKED },
    { ALARM_ST_ACKED, ALARM_EV_TEMP, 2791, ALARM_ST_ACKED },
    { ALARM_ST_ALARM, ALARM_EV_BUTTON, 2791, ALARM_ST_ACKED },
    { ALARM_ST_NORMAL, ALARM_EV_TEMP, -10, ALARM_ST_NORMAL },
};

typedef struct {
    alarm_event_t ev;
    int16_t t100;
    alarm_state_t expected;
} fsm_step_t;

/* 情境：從 NORMAL 開始連續餵；BUTTON 的 t100 是前一次量測的溫度。預期：Jaden */
static const fsm_step_t scenario[] = {
    { ALARM_EV_TEMP,   2700, ALARM_ST_NORMAL },
    { ALARM_EV_TEMP,   2810, ALARM_ST_ALARM },
    { ALARM_EV_BUTTON, 2810, ALARM_ST_ACKED },
    { ALARM_EV_TEMP,   2805, ALARM_ST_ACKED },
    { ALARM_EV_TEMP,   2795, ALARM_ST_ACKED },
    { ALARM_EV_TEMP,   2790, ALARM_ST_NORMAL },
    { ALARM_EV_TEMP,   2820, ALARM_ST_ALARM },
    { ALARM_EV_TEMP,   2780, ALARM_ST_ALARM },
    { ALARM_EV_BUTTON, 2780, ALARM_ST_NORMAL },
    { ALARM_EV_BUTTON, 2780, ALARM_ST_NORMAL },
};

typedef struct {
    alarm_state_t s;
    bool led;
    bool buzzer;
} fsm_output_t;

/* 每個狀態的輸出。預期：Jaden（步驟 1 的輸出表） */
static const fsm_output_t outputs[] = {
    { ALARM_ST_NORMAL, false, false },
    { ALARM_ST_ALARM,  true,  true  },
    { ALARM_ST_ACKED,  true,  false },
};

static const char *state_name(alarm_state_t s)
{
    static const char *const names[] = { "NORMAL", "ALARM", "ACKED" };
    size_t i = (size_t)s;
    return (i < sizeof(names) / sizeof(names[0])) ? names[i] : "?";
}

/* 比對一筆，不合就印出來；回傳 1 = 失敗、0 = 通過 */
static unsigned int check(const char *label, size_t index, alarm_state_t s,
                          alarm_event_t ev, int16_t t100,
                          alarm_state_t got, alarm_state_t expected)
{
    if (got == expected) {
        return 0U;
    }
    printf("FAIL %s #%u: %s + %s t100=%d -> got %s, expected %s\n",
           label, (unsigned int)(index + 1U), state_name(s),
           (ev == ALARM_EV_TEMP) ? "TEMP" : "BUTTON", (int)t100,
           state_name(got), state_name(expected));
    return 1U;
}

/* 比對一個輸出，不合就印出來；回傳 1 = 失敗、0 = 通過 */
static unsigned int check_output(const char *label, alarm_state_t s,
                                 bool got, bool expected)
{
    if (got == expected) {
        return 0U;
    }
    printf("FAIL output: %s in %s -> got %s, expected %s\n", label,
           state_name(s), got ? "on" : "off", expected ? "on" : "off");
    return 1U;
}

int main(void)
{
    const size_t case_count = sizeof(cases) / sizeof(cases[0]);
    const size_t step_count = sizeof(scenario) / sizeof(scenario[0]);
    const size_t output_count = sizeof(outputs) / sizeof(outputs[0]);
    const size_t check_count = case_count + step_count + (2U * output_count);
    unsigned int failed = 0U;

    for (size_t i = 0U; i < case_count; i++) {
        const fsm_case_t *c = &cases[i];
        failed += check("case", i, c->s, c->ev, c->t100,
                        alarm_fsm_next(c->s, c->ev, c->t100), c->expected);
    }

    /* 下一步用程式算出的狀態，不用預期值，錯誤才會像板子上一樣往後傳 */
    alarm_state_t state = ALARM_ST_NORMAL;
    for (size_t i = 0U; i < step_count; i++) {
        const fsm_step_t *p = &scenario[i];
        alarm_state_t next = alarm_fsm_next(state, p->ev, p->t100);
        failed += check("step", i, state, p->ev, p->t100, next, p->expected);
        state = next;
    }

    for (size_t i = 0U; i < output_count; i++) {
        const fsm_output_t *o = &outputs[i];
        failed += check_output("led", o->s, alarm_fsm_led_on(o->s), o->led);
        failed += check_output("buzzer", o->s, alarm_fsm_buzzer_on(o->s), o->buzzer);
    }

    if (failed != 0U) {
        printf("%u of %u FAILED\n", failed, (unsigned int)check_count);
        return 1;
    }
    printf("PASS (%u cases, %u steps, %u outputs)\n", (unsigned int)case_count,
           (unsigned int)step_count, (unsigned int)(2U * output_count));
    return 0;
}
