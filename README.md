# STM32 溫濕度監控與警報器

**STM32F103C8T6 bare-metal firmware: SHTC3 temperature/humidity sensing with CRC check, SSD1306 OLED display, and a 3-state alarm (buzzer + acknowledge button) driven by an interrupt-based, non-blocking main loop.**

![板子實照：OLED 顯示 ACKED、警示燈亮](assets/photo-board-acked.jpg)

> Demo 影片：（錄好後貼連結）

這是「STM32 IoT 溫濕度監控系統」的第一階段（M1，本機量測與警報）。後續會加上 EEPROM 紀錄、UART 封包與 ESP32 上傳雲端，規劃見文末。

## 功能

- **溫濕度量測**：每 2 秒用 I²C 讀一次 SHTC3，兩組資料都檢查 CRC-8，I²C 錯或 CRC 錯最多重試 3 次；失敗時保留上一筆有效值，不把壞資料交出去。
- **OLED 顯示**：SSD1306 128×64 與感測器共用 I²C1，顯示溫度、濕度與警報狀態；OLED 失敗時不擋住量測與警報，下一次更新自動重新初始化。
- **警報狀態機**：正常 → 溫度到門檻（燈亮、蜂鳴器叫）→ 按鍵確認（停叫、燈繼續亮）→ 降到「門檻 − 遲滯」自動解除；沒確認就降溫會繼續叫，避免警報被溫度回落悄悄吃掉。
- **按鍵**：EXTI 中斷只記時間與設旗標，主迴圈等 20 ms 後再讀一次電位才算「按下」，不阻塞、不重複計數，按住不放只算一次。
- **驅動分層**：SHTC3 驅動回傳狀態碼（OK／NACK／TIMEOUT／BUSY／BUS／CRC），`main.c` 只負責排程與把結果交給狀態機。
- **UART log**：115200 8N1 輸出每筆量測、狀態轉移、按鍵事件與錯誤碼，方便用 log 對照波形除錯。

## 硬體

| 項目 | 內容 |
|---|---|
| MCU | STM32F103C8T6（Blue Pill），HSE 8 MHz × 9 = 72 MHz |
| 感測器 | SHTC3（I²C 0x70） |
| 顯示 | SSD1306 OLED 128×64（I²C 0x3C） |
| 警報 | 有源蜂鳴器（2N3904 NPN 驅動）、LED、確認按鍵 |
| 工具 | J-Link（SWD 燒錄與暫存器檢查）、邏輯分析儀、三用電表、CP2102 USB-UART |

<p align="center"><img src="assets/schematic-i2c.svg" width="420" alt="I²C1 匯流排：SHTC3 與 OLED 並接，R4、R5 4.7 kΩ 上拉"> <img src="assets/schematic-gpio.svg" width="440" alt="GPIO：PB0 警示燈、PB1 經 2N3904 驅動蜂鳴器、PA0 確認按鍵"></p>

腳位、電氣模式與設計理由見 [docs/hardware.md](docs/hardware.md)。

## 軟體架構

```mermaid
flowchart TB
    main["main.c<br/>超迴圈排程：量測 2 s、心跳 500 ms、按鍵事件"]
    drv["shtc3.c<br/>喚醒 → 量測 → CRC → 睡眠<br/>回傳狀態碼"]
    calc["shtc3_calc.c<br/>CRC-8、整數換算（純函式）"]
    fsm["alarm_fsm.c<br/>警報狀態機（純函式）"]
    oled["oled.c<br/>SSD1306 顯示"]
    log["uart_log.c"]
    hal["STM32 HAL（I²C、GPIO、UART、EXTI）"]
    isr["EXTI0 ISR<br/>只記時間、設旗標"]
    main --> drv --> calc
    main --> fsm
    main --> oled
    main --> log
    drv --> hal
    oled --> hal
    log --> hal
    isr -. volatile 旗標 .-> main
```

狀態機、感測器換算都寫成**不碰硬體的純函式**，可以在電腦上用 gcc 測試。細節見 [docs/architecture.md](docs/architecture.md)、[docs/alarm-state-machine.md](docs/alarm-state-machine.md)。

## 測試與驗證

| 項目 | 方法 | 結果 |
|---|---|---|
| 警報狀態機 | 電腦上表格測試：15 格轉移表＋邊界、10 步情境、輸出 | 36 筆 PASS（`-Wall -Wextra -Wconversion`、ASan／UBSan） |
| SHTC3 驅動 | 假的 I²C 匯流排照劇本回 ACK／NACK／逾時／CRC 錯 | 38 項檢查 PASS；故意改壞驅動 3 種都抓到 |
| CRC 與換算 | datasheet 的已知測資 | PASS |
| 韌體建置 | arm-none-eabi-gcc 13.2 | 0 警告 |
| 上板情境 | 兩個警報情境跑完整流程，UART log 留存 | 狀態轉移符合需求 |
| 時序 | 邏輯分析儀量 clock stretching、OLED 刷新、按鍵彈跳與反應時間 | 見測試報告 |
| 故障注入 | 拿掉防彈跳、按鍵卡住（已完成）；OLED 斷線、感測器斷線、CRC 損毀（進行中） | 見測試報告 |

幾個量到的數字：

- 一次 SHTC3 量測約 26 ms，其中晶片用 clock stretching 拉住 SCL 約 7.8 ms。
- OLED 整張清除再畫字：100 kHz 150.6 ms、400 kHz 38.7 ms（邏輯分析儀）；平常只更新文字約 53 ms。
- 按鍵放開的彈跳約 174 µs；穩穩按 10 下得到 10 個事件；在量測與 OLED 更新途中按下也不會漏，最晚約 85 ms 處理。
- 拿掉防彈跳時，按 10 下被算成 49 次（ISR 進了 121 次）。

完整資料、截圖與 log：[docs/test-report.md](docs/test-report.md)。

## 建置與測試

```bash
# 韌體（需要 arm-none-eabi-gcc、CMake、Ninja）
cd firmware/stm32
cmake --preset Debug && cmake --build --preset Debug

# 電腦上的單元測試（需要 gcc）
cd firmware/stm32/test && make
```

警報門檻在 `firmware/stm32/Core/Inc/temp_alarm.h`（單位 0.01 °C）。

## 開發方式

需求、狀態圖與轉移表、硬體接線、上板驗證、量測與故障排除由我完成；程式在 AI 輔助下撰寫，每個模組都附電腦測試與上板證據。每個階段都先寫需求與預期，再用 log、邏輯分析儀、J-Link 暫存器確認，最後故意注入故障觀察系統行為。

## 已知限制

- I²C 與 UART 都是阻塞式呼叫，主迴圈最長約 85 ms 才處理一次按鍵；下一階段改成定時狀態機與中斷接收。
- 感測器連續失敗時，畫面維持最後一筆，還沒有「感測器異常」提示。
- 沒有看門狗與錯誤計數統計。

## 下一步

1. 定時採樣、UART 中斷接收＋環形緩衝區、1 小時長時間測試
2. AT24C08 EEPROM 紀錄與斷電恢復
3. 自訂 UART 封包（CRC16、ACK、重送）
4. ESP32（ESP-IDF、FreeRTOS）透過 Wi-Fi 上傳雲端
