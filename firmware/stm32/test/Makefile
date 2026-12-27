# 電腦上的單元測試（不需要板子）。在 firmware/stm32/test/ 執行 make。
CC      ?= gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wconversion -fsanitize=address,undefined
INC     := -I../Core/Inc
SRC     := ../Core/Src
OUT     := build

.PHONY: all clean
all: $(OUT)/test_shtc3_calc $(OUT)/test_alarm_fsm $(OUT)/test_shtc3_driver
	./$(OUT)/test_shtc3_calc
	./$(OUT)/test_alarm_fsm
	./$(OUT)/test_shtc3_driver

$(OUT):
	mkdir -p $(OUT)

$(OUT)/test_shtc3_calc: test_shtc3_calc.c $(SRC)/shtc3_calc.c | $(OUT)
	$(CC) $(CFLAGS) $(INC) $^ -o $@

# 測資照 ON 28.00 °C、遲滯 0.10 °C 寫，跟韌體目前的門檻無關
$(OUT)/test_alarm_fsm: test_alarm_fsm.c $(SRC)/alarm_fsm.c | $(OUT)
	$(CC) $(CFLAGS) -DTEMP_ALARM_ON_C100=2800 -DTEMP_ALARM_HYST_C100=10 $(INC) $^ -o $@

# fake_hal/ 取代真的 HAL，讓驅動在電腦上跑
$(OUT)/test_shtc3_driver: test_shtc3_driver.c $(SRC)/shtc3.c $(SRC)/shtc3_calc.c | $(OUT)
	$(CC) $(CFLAGS) -Ifake_hal $(INC) $^ -o $@

clean:
	rm -rf $(OUT)
