# 警報狀態機

## 規格

- 溫度**升到**門檻 → 燈亮、蜂鳴器叫。
- 叫的時候按一下確認 → 蜂鳴器停、燈繼續亮。
- 已確認後溫度**降到**「門檻 − 遲滯」→ 燈自動熄、回到正常；之後再升溫會重新叫。
- 還沒確認就降溫 → **繼續叫**，按一下燈與蜂鳴器一起清。（警報不會因為溫度回落而被悄悄吃掉，一定要有人看到。）

門檻 ON、遲滯在 `temp_alarm.h`，單位 0.01 °C；OFF = ON − 遲滯。遲滯避免溫度在門檻附近抖動時一直切換。

## 狀態圖

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> ALARM : 量測 t ≥ ON
    ALARM --> ACKED : 按下，且最近 t > OFF
    ALARM --> NORMAL : 按下，且最近 t ≤ OFF
    ACKED --> NORMAL : 量測 t ≤ OFF
    NORMAL : NORMAL（燈滅、不叫）
    ALARM : ALARM（燈亮、叫）
    ACKED : ACKED（燈亮、不叫）
```

## 轉移表

會改變狀態的事件只有兩種：每 2 s 一次的**量測成功**（帶這次的溫度）和**按下**（防彈跳後的一次按鍵，用最近一次成功量測的溫度）。量測失敗不產生事件。

| 狀態 ＼ 輸入 | 量測 t ≥ ON | 量測 OFF < t < ON | 量測 t ≤ OFF | 按下，t > OFF | 按下，t ≤ OFF |
|---|---|---|---|---|---|
| **NORMAL** | ALARM | NORMAL | NORMAL | NORMAL | NORMAL |
| **ALARM** | ALARM | ALARM | ALARM（繼續叫） | ACKED | NORMAL |
| **ACKED** | ACKED | ACKED | NORMAL | ACKED | ACKED |

規格沒寫、自己決定的格子：

- **NORMAL 時按下**：不做事。沒有警報可以確認。
- **ALARM、溫度在中間區時按下**：進 ACKED，不是 NORMAL。溫度還沒降到 OFF，還不算解除，燈要繼續亮。
- **ACKED 時又升到 ON 以上**：維持 ACKED，不重新叫。同一次事件已經有人確認過；降到 OFF 以下再升上來才是新的一次。
- **ACKED 時再按**：不做事。不做成「再按取消靜音」的切換，切換式對按鍵彈跳很敏感（多算一次就等於沒按）。

## 為什麼用一個 enum，不用兩個 bool

`alarm_on`、`muted` 兩個 bool 有 4 種組合，其中「沒警報但已靜音」不應該出現：一旦出現，下一次升溫會直接進入靜音、不叫。一個三值的 `enum` 根本寫不出這種狀態。

## 輸出

燈 = 狀態是 ALARM 或 ACKED；蜂鳴器 = 狀態是 ALARM。輸出由狀態推出，只在狀態改變時寫腳位；開機時腳位初始 Low，與 NORMAL 一致。

## 測試

`alarm_fsm_next()` 是純函式，在電腦上跑表格測試（`firmware/stm32/test/test_alarm_fsm.c`）：轉移表 15 格各至少一筆、兩條門檻剛好等於與差 0.01 °C、負溫度；一段 10 個事件的情境；燈與蜂鳴器輸出 6 筆。共 36 筆 PASS。故意把一格改錯，測試會指出是哪一筆。
