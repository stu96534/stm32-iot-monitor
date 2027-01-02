/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "shtc3_calc.h"
#include "shtc3.h"
#include "uart_log.h"
#include "oled.h"
#include "temp_alarm.h"
#include "alarm_fsm.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MEASURE_PERIOD_MS    2000U
#define HEARTBEAT_PERIOD_MS  500U
#define BTN_DEBOUNCE_MS      20U

#define I2C_SCAN_TIMEOUT_MS  5U
#define I2C_SCAN_FIRST       0x08U
#define I2C_SCAN_LAST        0x77U

#define OLED_FIELD_CHARS     10U  /* 10 cells x 12 columns fit in 128 */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static int16_t t100 = 0;          /* last valid temperature, 0.01 C */
static uint16_t rh100 = 0U;       /* last valid humidity, 0.01 %RH */
static alarm_state_t alarm_state = ALARM_ST_NORMAL;
static bool oled_ready = false;   /* false: re-init the OLED on next update */

/* Button: written by the EXTI0 callback */
static volatile uint8_t btn_flag = 0U;   /* 1: an edge is waiting to be judged */
static volatile uint32_t btn_time = 0U;  /* tick of the latest edge, ms */
static uint32_t isr_cnt = 0U;            /* callback entries, read with J-Link only */
static uint32_t press_cnt = 0U;          /* debounced presses, main loop only */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void log_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static uint32_t abs_c100(int16_t c100);
static void heartbeat_toggle(void);
static bool button_poll(void);
static const char *alarm_state_name(alarm_state_t s);
static bool alarm_handle_event(alarm_event_t ev);
static void i2c_scan(void);
static void sensor_read_id(void);
static void log_sensor_failures(void);
static void sensor_measure(void);
static HAL_StatusTypeDef oled_show_alarm_state(void);
static void oled_update_alarm_state(void);
static void oled_update_measurement(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
  log_printf("m1_sensor boot\r\n");

  i2c_scan();
  shtc3_init(&hi2c1);
  sensor_read_id();
  sensor_measure();

  uint32_t last_measure = 0U;
  uint32_t last_heartbeat = 0U;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    /* The buzzer and LED change first; the slow OLED write comes last. */
    if (button_poll() && alarm_handle_event(ALARM_EV_BUTTON)) {
      oled_update_alarm_state();
    }

    uint32_t now = HAL_GetTick();

    if ((now - last_measure) >= MEASURE_PERIOD_MS) {
      last_measure += MEASURE_PERIOD_MS;
      sensor_measure();
      log_printf("timestamp=%lu\r\n", (unsigned long)HAL_GetTick());
    }

    if ((now - last_heartbeat) >= HEARTBEAT_PERIOD_MS) {
      last_heartbeat += HEARTBEAT_PERIOD_MS;
      heartbeat_toggle();
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
/* Format and send one log line. Uses a shared static buffer and a blocking
 * UART transmit: call from main context only, never from an ISR.
 * Lines longer than the buffer are dropped by uart_trans(). */
static void log_printf(const char *fmt, ...)
{
  static char tx_buf[64];
  va_list args;

  va_start(args, fmt);
  int len = vsnprintf(tx_buf, sizeof(tx_buf), fmt, args);
  va_end(args);
  uart_trans(tx_buf, sizeof(tx_buf), len);
}

/* Magnitude only: "%d.%02d" would lose the sign between -0.99 and -0.01. */
static uint32_t abs_c100(int16_t c100)
{
  return (c100 < 0) ? (uint32_t)(-(int32_t)c100) : (uint32_t)c100;
}

static void heartbeat_toggle(void)
{
  HAL_GPIO_TogglePin(LED_HB_GPIO_Port, LED_HB_Pin);
  uint32_t tick = HAL_GetTick();
  /* PC13 LED is active low. */
  bool led_on = HAL_GPIO_ReadPin(LED_HB_GPIO_Port, LED_HB_Pin) == GPIO_PIN_RESET;
  log_printf("PC13: t=%lu led=%d\r\n", (unsigned long)tick, (int)led_on);
}

/* EXTI ISR context: record the edge only, no waiting and no logging. */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == BTN_ACK_Pin) {
    isr_cnt++;
    btn_time = HAL_GetTick();
    btn_flag = 1U;
  }
}

/* Turn the edges of one press into one event, without blocking.
 * Returns true once per debounced press. */
static bool button_poll(void)
{
  if (btn_flag == 0U) {
    return false;
  }

  /* Copy btn_time before reading the tick: the other order could give a
   * negative (huge unsigned) difference if an edge arrives in between. */
  uint32_t edge_time = btn_time;
  uint32_t now = HAL_GetTick();
  if ((now - edge_time) < BTN_DEBOUNCE_MS) {
    return false;
  }

  btn_flag = 0U;
  /* Active low. High here means the edge came from a release bounce. */
  if (HAL_GPIO_ReadPin(BTN_ACK_GPIO_Port, BTN_ACK_Pin) != GPIO_PIN_RESET) {
    return false;
  }
  press_cnt++;
  log_printf("btn: press #%lu t=%lu ms\r\n", (unsigned long)press_cnt,
             (unsigned long)now);
  return true;
}

static const char *alarm_state_name(alarm_state_t s)
{
  switch (s) {
  case ALARM_ST_NORMAL: return "NORMAL";
  case ALARM_ST_ALARM:  return "ALARM";
  case ALARM_ST_ACKED:  return "ACKED";
  }
  return "?";
}

/* Feed one event, with the last valid temperature, to the state machine.
 * The LED and buzzer pins are written only when the state changes; they start
 * low in MX_GPIO_Init(), which matches ALARM_ST_NORMAL.
 * Returns true when the state changed. */
static bool alarm_handle_event(alarm_event_t ev)
{
  alarm_state_t old_state = alarm_state;

  alarm_state = alarm_fsm_next(old_state, ev, t100);
  if (alarm_state == old_state) {
    return false;
  }

  HAL_GPIO_WritePin(LED_ALARM_GPIO_Port, LED_ALARM_Pin,
                    alarm_fsm_led_on(alarm_state) ? GPIO_PIN_SET : GPIO_PIN_RESET);
  HAL_GPIO_WritePin(BUZZER_GPIO_Port, BUZZER_Pin,
                    alarm_fsm_buzzer_on(alarm_state) ? GPIO_PIN_SET : GPIO_PIN_RESET);

  uint32_t magnitude = abs_c100(t100);
  log_printf("fsm: %s -> %s by %s T=%c%lu.%02lu C\r\n",
             alarm_state_name(old_state), alarm_state_name(alarm_state),
             (ev == ALARM_EV_BUTTON) ? "BTN" : "TEMP",
             (t100 < 0) ? '-' : '+',
             (unsigned long)(magnitude / 100U),
             (unsigned long)(magnitude % 100U));
  return true;
}

static void i2c_scan(void)
{
  uint32_t found = 0U;
  uint32_t start = HAL_GetTick();

  for (uint8_t addr = I2C_SCAN_FIRST; addr <= I2C_SCAN_LAST; addr++) {
    if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr << 1), 1U,
                              I2C_SCAN_TIMEOUT_MS) == HAL_OK) {
      found++;
      log_printf("found 0x%02X\r\n", (unsigned int)addr);
    }
  }
  log_printf("scan: %lu device(s), %lu ms\r\n", (unsigned long)found,
             (unsigned long)(HAL_GetTick() - start));
}

static void sensor_read_id(void)
{
  uint16_t id = 0U;
  shtc3_status_t st = shtc3_read_id(&id);
  if (st != SHTC3_OK) {
    log_printf("SHTC3 id: %s err=0x%08lX\r\n", shtc3_status_str(st),
               (unsigned long)shtc3_last_i2c_error());
    return;
  }
  log_printf("SHTC3 id=0x%04X %s\r\n", (unsigned int)id,
             shtc3_id_valid(id) ? "ID OK" : "ID BAD");
}

/* One line per failed attempt of the last measurement, also when a retry
 * succeeded, so the log tells why the earlier attempts failed. */
static void log_sensor_failures(void)
{
  shtc3_failure_t failure;
  for (uint8_t i = 0U; shtc3_get_failure(i, &failure); i++) {
    log_printf("shtc3: try %u/%u %s err=0x%08lX\r\n", (unsigned int)i + 1U,
               (unsigned int)SHTC3_MAX_ATTEMPTS,
               shtc3_status_str(failure.status),
               (unsigned long)failure.i2c_error);
  }
}

/* One scheduled measurement. Only a CRC-checked sample may change the alarm
 * state; on failure t100/rh100, the alarm state and the OLED keep their last
 * values and the next period simply tries again. */
static void sensor_measure(void)
{
  shtc3_sample_t sample;
  char text[32];

  uint32_t start = HAL_GetTick();
  shtc3_status_t st = shtc3_measure(&sample);
  uint32_t elapsed = HAL_GetTick() - start;
  log_sensor_failures();
  if (st != SHTC3_OK) {
    log_printf("shtc3: %s err=0x%08lX attempts=%u dt=%lu ms\r\n",
               shtc3_status_str(st), (unsigned long)shtc3_last_i2c_error(),
               (unsigned int)shtc3_last_attempts(), (unsigned long)elapsed);
    return;
  }
  if (sample.attempts > 1U) {
    log_printf("shtc3: OK after %u attempts\r\n", (unsigned int)sample.attempts);
  }

  t100 = sample.t100;
  rh100 = sample.rh100;
  (void)alarm_handle_event(ALARM_EV_TEMP);
  uint32_t magnitude = abs_c100(t100);
  log_printf("T=%c%lu.%02lu C state=%s on=%d hyst=%d\r\n",
             (t100 < 0) ? '-' : '+',
             (unsigned long)(magnitude / 100U),
             (unsigned long)(magnitude % 100U),
             alarm_state_name(alarm_state),
             (int)TEMP_ALARM_ON_C100,
             (int)TEMP_ALARM_HYST_C100);

  format_rh_temp(text, sizeof(text), rh100, t100);
  log_printf("%s raw_t=0x%04X raw_rh=0x%04X dt=%lu ms\r\n", text,
             (unsigned int)sample.raw_t, (unsigned int)sample.raw_rh,
             (unsigned long)elapsed);
  oled_update_measurement();
}

static HAL_StatusTypeDef oled_show_alarm_state(void)
{
  return oled_show_string_fixed(0U, 6U, alarm_state_name(alarm_state),
                                OLED_FIELD_CHARS, 1U);
}

/* Redraw only the state line, right after a button press. If the OLED is not
 * ready, the next measurement re-initializes it and redraws every line. */
static void oled_update_alarm_state(void)
{
  if (!oled_ready) {
    return;
  }
  HAL_StatusTypeDef status = oled_show_alarm_state();
  if (status != HAL_OK) {
    uint32_t error = HAL_I2C_GetError(&hi2c1);
    oled_ready = false;
    uart_status("oled", status, error);
  }
}

static void oled_update_measurement(void)
{
  char temp_line[16];
  char rh_line[16];
  uint32_t magnitude = abs_c100(t100);
  int temp_len = snprintf(temp_line, sizeof(temp_line), "T=%c%02lu.%02lu C",
                          (t100 < 0) ? '-' : '+',
                          (unsigned long)(magnitude / 100U),
                          (unsigned long)(magnitude % 100U));
  int rh_len = snprintf(rh_line, sizeof(rh_line), "RH=%02lu.%02lu %%",
                        (unsigned long)(rh100 / 100U),
                        (unsigned long)(rh100 % 100U));

  if (temp_len <= 0 || temp_len > (int)OLED_FIELD_CHARS ||
      rh_len <= 0 || rh_len > (int)OLED_FIELD_CHARS) {
    uart_status("oled format", HAL_ERROR, 0U);
    return;
  }

  uint32_t start = HAL_GetTick();
  HAL_StatusTypeDef status = HAL_OK;
  if (!oled_ready) {
    status = oled_init();
    if (status == HAL_OK) {
      status = oled_clear();
    }
  }
  if (status == HAL_OK) {
    status = oled_show_string_fixed(0U, 0U, temp_line, OLED_FIELD_CHARS, 2U);
  }
  if (status == HAL_OK) {
    status = oled_show_string_fixed(0U, 3U, rh_line, OLED_FIELD_CHARS, 2U);
  }
  if (status == HAL_OK) {
    status = oled_show_alarm_state();
  }
  uint32_t error = HAL_I2C_GetError(&hi2c1);
  uint32_t oled_ms = HAL_GetTick() - start;
  oled_ready = (status == HAL_OK);

  if (status != HAL_OK) {
    uart_status("oled", status, error);
  }
  log_printf("oled=%lums\r\n", (unsigned long)oled_ms);
  /* OLED failure never stops the next scheduled sensor measurement. */
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
