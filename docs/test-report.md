# 測試報告

日期：2026-12～2027-01（M1 本機量測與警報）。上板證據的原始截圖與 log 在 [`assets/`](../assets/)。

## 1. 電腦上的單元測試

編譯：`gcc -std=c11 -Wall -Wextra -Wconversion -fsanitize=address,undefined`，在 `firmware/stm32/test/` 執行 `make`。

| 測試 | 內容 | 結果 |
|---|---|---|
| `test_alarm_fsm.c` | 轉移表 15 格＋門檻邊界（2800、2799、2790、2791）＋負溫度，共 20 筆；10 步情境；燈與蜂鳴器輸出 6 筆 | PASS |
| `test_shtc3_driver.c` | 假的 I²C 匯流排照劇本回應：正常、喚醒 NACK、CRC 三次錯、只有溫度 CRC 錯、錯一次後成功、逾時、BUSY、其他匯流排錯、睡眠失敗、讀 ID、沒初始化與 NULL；每次失敗原因不同（NACK → CRC → 成功、逾時 → CRC → NACK）、舊的失敗紀錄有沒有清掉。檢查狀態碼、輸出有沒有被動到、送出的命令順序、每次失敗的原因 | 55 項 PASS |
| `test_shtc3_calc.c` | CRC-8 用 datasheet 的已知值（`0xBEEF` → `0x92`）、換算的邊界 | PASS |

確認測試抓得到錯：把驅動改壞 5 種（重試少一次、拿掉溫度 CRC 檢查、拿掉睡眠命令、CRC 錯沿用上一次的 I²C 錯誤碼、舊的失敗紀錄沒清掉），測試都 FAIL；狀態機的門檻比較符號改錯，測試指出是哪一筆。

韌體：arm-none-eabi-gcc 13.2，`-Wall -Wextra` 0 警告。SHTC3 拆成驅動前後（Release）：text 14732 → 15040 byte、bss 2148 → 2164 byte。

## 2. 上板功能

| 情境 | 操作 | 結果 | 證據 |
|---|---|---|---|
| A：確認後自動解除 | 升溫到叫 → 按一下 → 降溫 → 再升溫 | `NORMAL → ALARM`（26.51 °C）→ 按下 `→ ACKED` → `→ NORMAL by TEMP`（25.98 °C）→ `→ ALARM`（26.60 °C） | [log](../assets/log-scenario-a-b-part1.log) |
| B：沒確認就降溫 | 升溫到叫 → 不按、降溫 → 按一下 | 降到 25.93 °C（低於 OFF）仍是 ALARM → 按下 `→ NORMAL by BTN` | [log](../assets/log-scenario-b-part2.log) |
| OLED 顯示 ACKED | — | 溫度、濕度、`ACKED`，警示燈亮 | [照片](../assets/photo-board-acked.jpg) |

情境 A、B 為了在桌上測，門檻暫時設成 ON 26.50 °C、遲滯 0.50 °C。燈與蜂鳴器由人確認。這兩段 log 是 SHTC3 拆成驅動之前的韌體（逐筆印 I²C 命令的狀態）。拆成驅動後上板重跑情境 A，行為相同；一次量測的 `dt` 從 26 ms 降到 14 ms，因為舊版把逐筆印出的 UART log 算進了量測時間（[開機 log](../assets/log-driver-boot.log)）。

## 3. 時序量測

| 項目 | 結果 | 證據 |
|---|---|---|
| SHTC3 clock stretching | 量測命令後讀取時，SHTC3 拉住 SCL 約 7.78 ms；整次量測 `dt=14 ms`（驅動化前把 UART log 算進去是 26 ms） | [截圖](../assets/la-shtc3-clock-stretching.jpg) |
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
| SHTC3 斷線（拔 SDA） | 開機掃描只剩 OLED；`SHTC3 id: NACK err=0x00000004`；每 2 s `shtc3: NACK … attempts=0 dt=0 ms`；心跳、按鍵照常；OLED 全黑；警報不會叫 | 位址沒人 ACK（AF），驅動喚醒失敗不重試、立刻回報；OLED 只在量測成功後更新 | 連續失敗時在 OLED 顯示感測器異常、顯示與量測解耦（下一階段）。[log](../assets/log-fault-shtc3-unplugged.log) |
| CRC 損毀（每 5 次量測翻 1 個 bit） | 只壞第一次：`shtc3: OK after 2 attempts`，溫度正常；三次全壞：`shtc3: CRC err=0x00000000 attempts=3 dt=37 ms`，那一期沒有新溫度，警報與 OLED 維持上一筆 | 驅動檢查兩組 CRC、最多重試 3 次，失敗時不寫輸出，狀態機沒收到事件 | 沒有 CRC 時錯的值會直接進狀態機。當時的 log 看不出第一次為什麼失敗，之後改成每次失敗都印一行 `shtc3: try 1/3 CRC err=0x00000000`，重試成功也印；改完重套「只壞第一次」上板確認（[改版後](../assets/log-fault-crc-retry-reason.log)）。改版前的 log：[重試](../assets/log-fault-crc-retry.log)、[失敗](../assets/log-fault-crc-fail.log) |

## 5. 還沒驗證的

- 長時間（1 小時以上）連續運作與錯誤統計。
- 感測器、OLED 在運轉中斷線再接回（目前的故障測試是斷電後拔線）。
