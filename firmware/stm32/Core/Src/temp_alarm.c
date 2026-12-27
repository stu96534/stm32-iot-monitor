#include "temp_alarm.h"

bool temp_alarm_next(bool on, int16_t t100){
    if ((on == 0) && (t100 >= TEMP_ALARM_ON_C100)) {
       on = 1;
    }

    if ((on == 1) && (t100 <= (TEMP_ALARM_ON_C100 - TEMP_ALARM_HYST_C100))) {
       on = 0;
    }

    return on;
}
