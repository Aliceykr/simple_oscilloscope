#include "ads_waveform.h"

#include "ads8688.h"
#include "lcd.h"

#define CAPTURE_COUNT          1024U
#define WAVE_X_START           1U
#define WAVE_X_END             (LCD_W - 1U)
#define WAVE_POINT_COUNT       (WAVE_X_END - WAVE_X_START)
#define CH0_Y_TOP              32U
#define CH0_Y_BOTTOM           130U
#define CH1_Y_TOP              141U
#define CH1_Y_BOTTOM           (LCD_H - 2U)
#define GRID_STEP_X            40U
#define TARGET_PERIOD_SAMPLES  120U
#define DISPLAY_PERIODS_X10    25U
#define MIN_SAMPLE_INTERVAL_US 10U
#define MAX_SAMPLE_INTERVAL_US 100000U
#define START_INTERVAL_US      10U
#define MIN_SIGNAL_SPAN        64U
#define ADS_FULL_SCALE_MV      5120U
#define MAX_PERIOD_INTERVALS   32U
#define MAX_CONNECT_DELTA      16U

typedef struct
{
  uint16_t samples;
  uint16_t trigger;
  uint8_t valid;
} PeriodResult;

static uint16_t capture[2][CAPTURE_COUNT];
static uint16_t capture_index;
static uint32_t sample_interval_us;
static uint32_t cycles_per_us;
static uint32_t next_sample_cycle;
static uint32_t last_capture_cycle;
static uint64_t capture_elapsed_cycles;
static uint16_t locked_period;
static uint8_t lock_count;

static uint16_t scale_to_y(uint16_t raw, uint16_t raw_min, uint16_t raw_max,
                           uint16_t y_top, uint16_t y_bottom)
{
  uint32_t span = (uint32_t)raw_max - raw_min;
  uint32_t height = (uint32_t)y_bottom - y_top;

  if (span < MIN_SIGNAL_SPAN)
  {
    return (uint16_t)((y_top + y_bottom) / 2U);
  }

  return (uint16_t)(y_bottom -
      (((uint32_t)(raw - raw_min) * height) / span));
}

static void get_range(uint8_t channel, uint16_t start, uint16_t count,
                      uint16_t *raw_min, uint16_t *raw_max)
{
  uint16_t index;
  uint16_t low = 0xFFFFU;
  uint16_t high = 0U;

  for (index = start; index < (uint16_t)(start + count); ++index)
  {
    uint16_t value = capture[channel][index];
    if (value < low)
    {
      low = value;
    }
    if (value > high)
    {
      high = value;
    }
  }

  if (((uint32_t)high - low) >= MIN_SIGNAL_SPAN)
  {
    uint16_t margin = (uint16_t)(((uint32_t)high - low) / 10U);
    low = (low > margin) ? (uint16_t)(low - margin) : 0U;
    high = ((uint32_t)high + margin < 65535U)
        ? (uint16_t)(high + margin) : 65535U;
  }

  *raw_min = low;
  *raw_max = high;
}

static PeriodResult detect_period(uint8_t channel)
{
  PeriodResult result = {0U, 0U, 0U};
  uint16_t intervals[MAX_PERIOD_INTERVALS];
  uint16_t index;
  uint16_t sort_index;
  uint16_t raw_min;
  uint16_t raw_max;
  uint16_t low_threshold;
  uint16_t high_threshold;
  uint16_t last_crossing = 0U;
  uint8_t interval_count = 0U;
  uint8_t armed = 0U;

  get_range(channel, 0U, CAPTURE_COUNT, &raw_min, &raw_max);
  if (((uint32_t)raw_max - raw_min) < MIN_SIGNAL_SPAN)
  {
    return result;
  }

  low_threshold = (uint16_t)(raw_min +
      (((uint32_t)raw_max - raw_min) * 3U) / 8U);
  high_threshold = (uint16_t)(raw_min +
      (((uint32_t)raw_max - raw_min) * 5U) / 8U);

  for (index = 0U; index < CAPTURE_COUNT; ++index)
  {
    uint16_t value = capture[channel][index];

    if (value <= low_threshold)
    {
      armed = 1U;
    }
    else if ((armed != 0U) && (value >= high_threshold))
    {
      if ((last_crossing != 0U) && (interval_count < MAX_PERIOD_INTERVALS))
      {
        intervals[interval_count++] = (uint16_t)(index - last_crossing);
      }
      last_crossing = index;
      armed = 0U;
    }
  }

  if (interval_count == 0U)
  {
    return result;
  }

  for (index = 1U; index < interval_count; ++index)
  {
    uint16_t value = intervals[index];
    sort_index = index;
    while ((sort_index > 0U) && (intervals[sort_index - 1U] > value))
    {
      intervals[sort_index] = intervals[sort_index - 1U];
      --sort_index;
    }
    intervals[sort_index] = value;
  }

  result.samples = intervals[interval_count / 2U];
  result.trigger = last_crossing;
  result.valid = 1U;
  return result;
}

static void draw_grid_column(uint16_t x, uint16_t y_top, uint16_t y_bottom)
{
  uint16_t center = (uint16_t)((y_top + y_bottom) / 2U);

  LCD_Fill(x, y_top, (uint16_t)(x + 1U), (uint16_t)(y_bottom + 1U), BLACK);
  LCD_DrawPoint(x, center, GRAYBLUE);
  if ((x % GRID_STEP_X) == 0U)
  {
    LCD_Fill(x, y_top, (uint16_t)(x + 1U),
             (uint16_t)(y_bottom + 1U), GRAYBLUE);
  }
}

static void draw_sample_column(uint16_t x, uint16_t old_y, uint16_t new_y,
                               uint16_t color)
{
  uint16_t y_min = (old_y < new_y) ? old_y : new_y;
  uint16_t y_max = (old_y > new_y) ? old_y : new_y;

  if ((uint16_t)(y_max - y_min) > MAX_CONNECT_DELTA)
  {
    LCD_DrawPoint(x, new_y, color);
  }
  else
  {
    LCD_Fill(x, y_min, (uint16_t)(x + 1U), (uint16_t)(y_max + 1U), color);
  }
}

static void show_measurements(uint8_t channel, uint16_t period_samples,
                              uint16_t base_x, uint16_t color)
{
  uint16_t index;
  uint16_t raw_min = 0xFFFFU;
  uint16_t raw_max = 0U;
  uint32_t vpp_mv;
  uint32_t frequency_millihz = 0U;
  uint32_t average_sample_cycles;

  for (index = 0U; index < CAPTURE_COUNT; ++index)
  {
    uint16_t value = capture[channel][index];
    if (value < raw_min)
    {
      raw_min = value;
    }
    if (value > raw_max)
    {
      raw_max = value;
    }
  }

  vpp_mv = (((uint32_t)raw_max - raw_min) * ADS_FULL_SCALE_MV + 32767U) /
           65535U;
  average_sample_cycles = (uint32_t)(capture_elapsed_cycles /
                          (CAPTURE_COUNT - 1U));
  if ((period_samples != 0U) && (average_sample_cycles != 0U))
  {
    frequency_millihz = (uint32_t)(((uint64_t)SystemCoreClock * 1000U) /
        ((uint64_t)period_samples * average_sample_cycles));
  }

  LCD_ShowString(base_x, 1U,
                 (channel == 0U) ? (const uint8_t *)"CH0 VPP:"
                                 : (const uint8_t *)"CH1 VPP:",
                 color, BLACK, 12U, 0U);
  LCD_ShowIntNum((uint16_t)(base_x + 48U), 1U, vpp_mv, 4U,
                 color, BLACK, 12U);
  LCD_ShowString((uint16_t)(base_x + 72U), 1U,
                 (const uint8_t *)"mV", color, BLACK, 12U, 0U);
  LCD_ShowString(base_x, 15U, (const uint8_t *)"F:",
                 color, BLACK, 12U, 0U);

  if (frequency_millihz < 10000000U)
  {
    uint32_t frequency_x10 = (frequency_millihz + 50U) / 100U;
    LCD_ShowIntNum((uint16_t)(base_x + 12U), 15U, frequency_x10 / 10U,
                   4U, color, BLACK, 12U);
    LCD_ShowChar((uint16_t)(base_x + 36U), 15U, '.',
                 color, BLACK, 12U, 0U);
    LCD_ShowIntNum((uint16_t)(base_x + 42U), 15U, frequency_x10 % 10U,
                   1U, color, BLACK, 12U);
    LCD_ShowString((uint16_t)(base_x + 48U), 15U,
                   (const uint8_t *)"Hz", color, BLACK, 12U, 0U);
  }
  else
  {
    LCD_ShowIntNum((uint16_t)(base_x + 12U), 15U,
                   (frequency_millihz + 500U) / 1000U, 6U,
                   color, BLACK, 12U);
    LCD_ShowString((uint16_t)(base_x + 48U), 15U,
                   (const uint8_t *)"Hz", color, BLACK, 12U, 0U);
  }
}

static void draw_waveforms(const PeriodResult *period)
{
  PeriodResult ch0_period;
  uint16_t window_count;
  uint16_t window_start;
  uint16_t maximum_start;
  uint16_t raw_min[2];
  uint16_t raw_max[2];
  uint16_t previous_y[2];
  uint16_t x;

  uint32_t desired = ((uint32_t)period->samples * DISPLAY_PERIODS_X10) / 10U;

  if (desired < 8U)
  {
    desired = 8U;
  }
  if (desired > CAPTURE_COUNT)
  {
    desired = CAPTURE_COUNT;
  }
  window_count = (uint16_t)desired;
  maximum_start = (uint16_t)(CAPTURE_COUNT - window_count);
  window_start = period->trigger;
  while ((window_start > maximum_start) && (window_start >= period->samples))
  {
    window_start = (uint16_t)(window_start - period->samples);
  }
  if (window_start > maximum_start)
  {
    window_start = maximum_start;
  }

  get_range(0U, window_start, window_count, &raw_min[0], &raw_max[0]);
  get_range(1U, window_start, window_count, &raw_min[1], &raw_max[1]);

  previous_y[0] = scale_to_y(capture[0][window_start], raw_min[0], raw_max[0],
                             CH0_Y_TOP, CH0_Y_BOTTOM);
  previous_y[1] = scale_to_y(capture[1][window_start], raw_min[1], raw_max[1],
                             CH1_Y_TOP, CH1_Y_BOTTOM);

  for (x = 0U; x < WAVE_POINT_COUNT; ++x)
  {
    uint16_t screen_x = (uint16_t)(WAVE_X_START + x);
    uint16_t source_index = (uint16_t)(window_start +
        (((uint32_t)x * (window_count - 1U)) / (WAVE_POINT_COUNT - 1U)));
    uint16_t y0 = scale_to_y(capture[0][source_index], raw_min[0], raw_max[0],
                             CH0_Y_TOP, CH0_Y_BOTTOM);
    uint16_t y1 = scale_to_y(capture[1][source_index], raw_min[1], raw_max[1],
                             CH1_Y_TOP, CH1_Y_BOTTOM);

    draw_grid_column(screen_x, CH0_Y_TOP, CH0_Y_BOTTOM);
    draw_grid_column(screen_x, CH1_Y_TOP, CH1_Y_BOTTOM);
    draw_sample_column(screen_x, previous_y[0], y0, YELLOW);
    draw_sample_column(screen_x, previous_y[1], y1, CYAN);
    previous_y[0] = y0;
    previous_y[1] = y1;
  }

  ch0_period = detect_period(0U);
  LCD_Fill(0U, 0U, LCD_W, 28U, BLACK);
  show_measurements(0U, ch0_period.samples, 4U, YELLOW);
  show_measurements(1U, period->samples, 164U, CYAN);
}

static uint8_t adapt_timebase(uint16_t period_samples)
{
  uint32_t old_interval = sample_interval_us;
  uint32_t new_interval;

  if (period_samples == 0U)
  {
    uint16_t index;
    uint16_t raw_min = 0xFFFFU;
    uint16_t raw_max = 0U;

    for (index = 0U; index < CAPTURE_COUNT; ++index)
    {
      uint16_t value = capture[1][index];
      if (value < raw_min)
      {
        raw_min = value;
      }
      if (value > raw_max)
      {
        raw_max = value;
      }
    }

    if (((uint32_t)raw_max - raw_min) < MIN_SIGNAL_SPAN)
    {
      sample_interval_us = START_INTERVAL_US;
      return (uint8_t)(sample_interval_us != old_interval);
    }

    if (sample_interval_us < (MAX_SAMPLE_INTERVAL_US / 2U))
    {
      sample_interval_us *= 2U;
    }
    else
    {
      sample_interval_us = MAX_SAMPLE_INTERVAL_US;
    }
    return 1U;
  }

  new_interval = (sample_interval_us * period_samples) /
                 TARGET_PERIOD_SAMPLES;
  if (new_interval < MIN_SAMPLE_INTERVAL_US)
  {
    new_interval = MIN_SAMPLE_INTERVAL_US;
  }
  else if (new_interval > MAX_SAMPLE_INTERVAL_US)
  {
    new_interval = MAX_SAMPLE_INTERVAL_US;
  }

  if ((new_interval < ((sample_interval_us * 3U) / 4U)) ||
      (new_interval > ((sample_interval_us * 5U) / 4U)))
  {
    sample_interval_us = new_interval;
  }
  return (uint8_t)(sample_interval_us != old_interval);
}

static void draw_static_screen(void)
{
  LCD_Fill(0U, 0U, LCD_W, LCD_H, BLACK);
  LCD_ShowString(4U, 1U, (const uint8_t *)"CH0 VPP:   0mV",
                 YELLOW, BLACK, 12U, 0U);
  LCD_ShowString(4U, 15U, (const uint8_t *)"F:   0.0Hz",
                 YELLOW, BLACK, 12U, 0U);
  LCD_ShowString(164U, 1U, (const uint8_t *)"CH1 VPP:   0mV",
                 CYAN, BLACK, 12U, 0U);
  LCD_ShowString(164U, 15U, (const uint8_t *)"F:   0.0Hz",
                 CYAN, BLACK, 12U, 0U);
  LCD_Fill(0U, (uint16_t)(CH0_Y_TOP - 1U), LCD_W, CH0_Y_TOP, GRAY);
  LCD_Fill(0U, (uint16_t)(CH0_Y_BOTTOM + 1U), LCD_W,
           (uint16_t)(CH0_Y_BOTTOM + 2U), GRAY);
  LCD_Fill(0U, (uint16_t)(CH1_Y_TOP - 1U), LCD_W, CH1_Y_TOP, GRAY);
  LCD_Fill(0U, (uint16_t)(CH1_Y_BOTTOM + 1U), LCD_W,
           (uint16_t)(CH1_Y_BOTTOM + 2U), GRAY);
}

void ADS_Waveform_Init(void)
{
  draw_static_screen();

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  cycles_per_us = SystemCoreClock / 1000000U;
  if (cycles_per_us == 0U)
  {
    cycles_per_us = 1U;
  }

  capture_index = 0U;
  sample_interval_us = START_INTERVAL_US;
  next_sample_cycle = DWT->CYCCNT;
  last_capture_cycle = next_sample_cycle;
  capture_elapsed_cycles = 0U;
  locked_period = 0U;
  lock_count = 0U;
}

void ADS_Waveform_Task(void)
{
  uint32_t now = DWT->CYCCNT;
  uint16_t data[2];

  if ((int32_t)(now - next_sample_cycle) < 0)
  {
    return;
  }

  Get_AUTO_RST_Mode_ADC_Data(2U, data);
  if (capture_index == 0U)
  {
    capture_elapsed_cycles = 0U;
  }
  else
  {
    capture_elapsed_cycles += (uint32_t)(now - last_capture_cycle);
  }
  last_capture_cycle = now;
  capture[0][capture_index] = data[0];
  capture[1][capture_index] = data[1];
  ++capture_index;
  next_sample_cycle = now + (sample_interval_us * cycles_per_us);

  if (capture_index >= CAPTURE_COUNT)
  {
    PeriodResult period = detect_period(1U);
    uint8_t timebase_changed = adapt_timebase(period.samples);

    if ((period.valid == 0U) || (timebase_changed != 0U))
    {
      locked_period = 0U;
      lock_count = 0U;
    }
    else if ((locked_period == 0U) ||
             ((uint32_t)((period.samples > locked_period)
                 ? (period.samples - locked_period)
                 : (locked_period - period.samples)) * 8U > locked_period))
    {
      locked_period = period.samples;
      lock_count = 1U;
    }
    else
    {
      locked_period = (uint16_t)(((uint32_t)locked_period * 3U +
                                  period.samples) / 4U);
      if (lock_count < 3U)
      {
        ++lock_count;
      }
      if (lock_count >= 2U)
      {
        draw_waveforms(&period);
      }
    }

    capture_index = 0U;
    next_sample_cycle = DWT->CYCCNT + (sample_interval_us * cycles_per_us);
  }
}
