#ifndef ALARM_FSM_H
#define ALARM_FSM_H
#include <stdbool.h>
#include <stdint.h>

/* 門檻沿用 temp_alarm.h：ON = TEMP_ALARM_ON_C100，OFF = ON - TEMP_ALARM_HYST_C100 */
typedef enum { ALARM_ST_NORMAL = 0, ALARM_ST_ALARM, ALARM_ST_ACKED } alarm_state_t;
typedef enum { ALARM_EV_TEMP = 0, ALARM_EV_BUTTON } alarm_event_t;

/* ev = ALARM_EV_TEMP：t100 是這次量到的溫度
   ev = ALARM_EV_BUTTON：t100 是最近一次量測成功的溫度    單位 0.01 °C
   只回傳下一個狀態，不碰硬體。不認得的事件：狀態不變；不認得的狀態：回到 NORMAL。 */
alarm_state_t alarm_fsm_next(alarm_state_t s, alarm_event_t ev, int16_t t100);

/* 狀態 → 輸出，true = 燈亮／蜂鳴器響 */
bool alarm_fsm_led_on(alarm_state_t s);
bool alarm_fsm_buzzer_on(alarm_state_t s);

#endif
