# 硬體與腳位

## 電路圖

![I²C1 匯流排](../assets/schematic-i2c.svg)

![GPIO：警示燈、蜂鳴器、確認按鍵](../assets/schematic-gpio.svg)

## 腳位配置

| 腳位 | 功能 | 方向 | 電氣模式 | 接到 | 備註 |
|---|---|---|---|---|---|
| PB6 | I2C1_SCL | 雙向 | AF 開汲極 | R4 4.7 kΩ 上拉、SHTC3、OLED | 100 kHz；SHTC3 量測時用 clock stretching 拉住 SCL |
| PB7 | I2C1_SDA | 雙向 | AF 開汲極 | R5 4.7 kΩ 上拉、SHTC3、OLED | |
| PA9 | USART1_TX | 輸出 | AF 推挽 | CP2102 RXD | 115200 8N1 log |
| PA10 | USART1_RX | 輸入 | 浮接輸入 | CP2102 TXD | 預留給下一階段的指令接收 |
| PB0 | LED_ALARM | 輸出 | 推挽，初始 Low | R6 220 Ω → LED → GND | High 亮 |
| PB1 | BUZZER | 輸出 | 推挽，初始 Low | R9 4.7 kΩ × 2 並聯 → 2N3904 基極（R10 10 kΩ 下拉） | High 叫；上電與重置時不會叫 |
| PA0 | BTN_ACK | 輸入 | EXTI0 下降緣，無內部上下拉 | R7 10 kΩ 上拉、按鍵到 GND | 按下 = Low |
| PC13 | LED_HB | 輸出 | 推挽 | 板載 LED | Active Low，每 500 ms 翻轉（心跳） |
| PA13／PA14 | SWDIO／SWCLK | — | SWD | J-Link | 保留燒錄與除錯 |
| PD0／PD1 | HSE | — | — | 板載 8 MHz 晶振 | PLL × 9 → 72 MHz |

## 設計重點

- **I²C 開汲極＋外部上拉**：多個裝置共用 SDA、SCL，任何一個都能拉 Low；上拉電阻決定上升時間。
- **蜂鳴器用電晶體驅動**：蜂鳴器電流從 3V3 經 2N3904 集極到 GND，不經過 GPIO；PB1 只推約 1.1 mA（推算值：R9 為 4.7 kΩ × 2 並聯＝2.35 kΩ，其中約 1.0 mA 進基極，其餘經 R10）。直接接在 GPIO 上會超出腳位的電流規格。R10 讓 PB1 還沒初始化（浮接）時基極保持 Low，上電不會叫。
- **初始電位**：PB0、PB1 在初始化時先寫 Low，再設成輸出，避免開機瞬間燈亮或蜂鳴器叫一聲。
- **按鍵外部上拉**：按鍵接 GND，沒按時由 R7 拉到 3.3 V；選下降緣中斷抓「按下」。軟體防彈跳，不加 RC。

## 電源

單一 3.3 V 電源（J-Link 供電），板子的 USB 不插；CP2102 只接 TX、RX、GND，三者共地。模組 VCC 一律接 3.3 V。

## 零件

STM32F103C8T6 Blue Pill、SHTC3 模組、SSD1306 0.96" OLED（I²C）、3.3 V 有源蜂鳴器、2N3904、LED、6×6 按鍵、電阻 220 Ω × 1、4.7 kΩ × 4、10 kΩ × 2、麵包板、J-Link、CP2102。
