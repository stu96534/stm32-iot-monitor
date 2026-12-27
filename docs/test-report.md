# 測試報告

日期：2026-12（M1 本機量測與警報）。上板證據的原始截圖與 log 在 [`assets/`](../assets/)。

## 1. 電腦上的單元測試

編譯：`gcc -std=c11 -Wall -Wextra -Wconversion -fsanitize=address,undefined`，在 `firmware/stm32/test/` 執行 `make`。

| 測試 | 內容 | 結果 |
|---|---|---|
| `test_alarm_fsm.c` | 轉移表 15 格＋門檻邊界（2800、2799、2790、2791）＋負溫度，共 20 筆；10 步情境；燈與蜂鳴器輸出 6 筆 | PASS |
| `test_shtc3_driver.c` | 假的 I²C 匯流排照劇本回應：正常、喚醒 NACK、CRC 三次錯、只有溫度 CRC 錯、錯一次後成功、逾時、BUSY、其他匯流排錯、睡眠失敗、讀 ID、沒初始化與 NULL。每筆檢查狀態碼、輸出有沒有被動到、送出的命令順序 | 38 項 PASS |
| `test_shtc3_calc.c` | CRC-8 用 datasheet 的已知值（`0xBEEF` → `0x92`）、換算的邊界 | PASS |

確認測試抓得到錯：把驅動改壞 3 種（重試少一次、拿掉溫度 CRC 檢查、拿掉睡眠命令），測試都 FAIL；狀態機的門檻比較符號改錯，測試指出是哪一筆。

韌體：arm-none-eabi-gcc 13.2，`-Wall -Wextra` 0 警告。SHTC3 拆成驅動前後（Release）：text 14732 → 15040 byte、bss 2148 → 2164 byte。

## 2. 上板功能

| 情境 | 操作 | 結果 | 證據 |
|---|---|---|---|
| A：確認後自動解除 | 升溫到叫 → 按一下 → 降溫 → 再升溫 | `NORMAL → ALARM`（26.51 °C）→ 按下 `→ ACKED` → `→ NORMAL by TEMP`（25.98 °C）→ `→ ALARM`（26.60 °C） | [log](../assets/log-scenario-a-b-part1.log) |
| B：沒確認就降溫 | 升溫到叫 → 不按、降溫 → 按一下 | 降到 25.93 °C（低於 OFF）仍是 ALARM → 按下 `→ NORMAL by BTN` | [log](../assets/log-scenario-b-part2.log) |
| OLED 顯示 ACKED | — | 溫度、濕度、`ACKED`，警示燈亮 | [照片](../assets/photo-board-acked.jpg) |

情境 A、B 為了在桌上測，門檻暫時設成 ON 26.50 °C、遲滯 0.50 °C。燈與蜂鳴器由人確認。這兩段 log 是 SHTC3 拆成驅動之前的韌體（逐筆印 I²C 命令的狀態）。

## 3. 時序量測

| 項目 | 結果 | 證據 |
|---|---|---|
| SHTC3 clock stretching | 量測命令後讀取時，SHTC3 拉住 SCL 約 7.78 ms；整次量測 `dt=26 ms` | [截圖](../assets/la-shtc3-clock-stretching.jpg) |
| OLED 整張清除＋畫字 | 100 kHz：150.6 ms；400 kHz：38.7 ms（byte 之間有 CPU 等待，所以不到 4 倍） | [100 kHz](../assets/la-oled-refresh-100khz.jpg)、[400 kHz](../assets/la-oled-refresh-400khz.jpg) |
| 平常的 OLED 更新 | 只改文字，`oled=53ms` | log |
| 按鍵放開彈跳 | 第一次到最後一次轉換 173.8 µs，中間一個 6.75 µs 的窄脈衝 | [截圖](../assets/la-button-release-bounce.jpg) |
| 量測途中按下 | 按鍵在 OLED 更新途中按下，量測結束後緊接著處理，不漏 | [截圖](../assets/la-press-during-measurement.jpg) |
| NVIC 設定 | J-Link 讀 `NVIC->ISER[0]` = `0x00000040`（EXTI0 = IRQ 6）；`IP[6]` 寫入 `0x55` 讀回 `0x50`，F103 只實作優先權的高 4 bit | [截圖](../assets/jlink-nvic-registers.png) |

按鍵事件：穩穩按 10 下得到 10 個事件；按住 5 秒只算 1 次；在量測進行中連按，事件最晚約 85 ms 被處理。

## 4. 故障注入

每一種故障都在獨立的 git 分支上套用，做完刪掉。

| 故障 | 現象 | 原因 | 設計上的防法 |
|---|---|---|---|
| 拿掉防彈跳（每個下降緣都算按下） | 按 10 下 → `press_cnt` = 49、ISR 進入 121 次；狀態只轉移一次 | 按下與放開的彈跳每個下降緣都進中斷；狀態機在 ACKED 收到多餘的按下不動作，所以剛好沒出事 | 按鍵層防彈跳（等 20 ms 再讀一次電位），不依賴狀態機剛好能忽略多按；規格若改成「再按取消靜音」，沒有按鍵層防彈跳就會按了沒反應。[log](../assets/log-fault-no-debounce.log)、[波形](../assets/la-fault-no-debounce.jpg) |
| 按鍵卡住（用電位當事件） | 按住不放時，下一次升溫一叫就被自動確認，使用者只聽到很短一聲 | 「PA0 是 Low」每一圈都被當成一次按下 | 用邊緣觸發＋一次按下只產生一個事件；可再加卡鍵偵測（Low 超過數秒就忽略並告警），壞掉時寧可多叫。[log](../assets/log-fault-button-stuck.log) |
| OLED 斷線 | 進行中 | | |
| SHTC3 斷線（NACK） | 進行中 | | |
| CRC 損毀 | 進行中 | | |

## 5. 還沒驗證的

- 長時間（1 小時以上）連續運作與錯誤統計。
- 感測器、OLED 在運轉中斷線再接回（目前的故障測試是斷電後拔線）。
- SHTC3 拆成驅動後的上板 log（電腦測試與建置已完成）。
