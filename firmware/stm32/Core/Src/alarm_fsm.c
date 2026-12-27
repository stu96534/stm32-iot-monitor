#include "alarm_fsm.h"
#include "temp_alarm.h"

#define ALARM_OFF_C100  (TEMP_ALARM_ON_C100 - TEMP_ALARM_HYST_C100)

alarm_state_t alarm_fsm_next(alarm_state_t s, alarm_event_t ev, int16_t t100)
{
    switch (s) {
    case ALARM_ST_NORMAL:
        if ((ev == ALARM_EV_TEMP) && (t100 >= TEMP_ALARM_ON_C100)) {
            return ALARM_ST_ALARM;
        }
        return s;

    case ALARM_ST_ALARM:
        /* 沒按確認就不離開，降溫也一樣 */
        if (ev == ALARM_EV_BUTTON) {
            return (t100 <= ALARM_OFF_C100) ? ALARM_ST_NORMAL : ALARM_ST_ACKED;
        }
        return s;

    case ALARM_ST_ACKED:
        if ((ev == ALARM_EV_TEMP) && (t100 <= ALARM_OFF_C100)) {
            return ALARM_ST_NORMAL;
        }
        return s;
    }

    /* 不認得的狀態：回 NORMAL，溫度仍過高的話，下一次量測會重新進 ALARM */
    return ALARM_ST_NORMAL;
}

bool alarm_fsm_led_on(alarm_state_t s)
{
    return (s == ALARM_ST_ALARM) || (s == ALARM_ST_ACKED);
}

bool alarm_fsm_buzzer_on(alarm_state_t s)
{
    return s == ALARM_ST_ALARM;
}
