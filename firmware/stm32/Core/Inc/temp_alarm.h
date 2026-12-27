#ifndef TEMP_ALARM_H
#define TEMP_ALARM_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/* temp_alarm.h：單位 0.01 °C */
#ifndef TEMP_ALARM_ON_C100
#define TEMP_ALARM_ON_C100    2450
#endif
#ifndef TEMP_ALARM_HYST_C100
#define TEMP_ALARM_HYST_C100  50
#endif

bool temp_alarm_next(bool on, int16_t t100);   /* 現在狀態＋這次溫度 → 下一個狀態 */

#endif
