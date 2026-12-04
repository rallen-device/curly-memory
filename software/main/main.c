/* TODO
THIS HEADER
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "sdkconfig.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "spi.h"
#include "esp_chip_info.h"

static const char TAG[] = "MAI-CM"; // curly-memory-delay tag



/* Setup software effects vars*/
#define BUF_SIZE  50*1000

#define TEMPO   90
#define TEMPO_TS    10 / portTICK_PERIOD_MS
#define TEMPO_DELAY ((30000 / TEMPO) / portTICK_PERIOD_MS) - TEMPO_TS
#define TEMPO_CV    TEMPO_DELAY + TEMPO_TS

uint16_t buf[BUF_SIZE];
uint32_t buf_head;
uint32_t buf_tail;

uint32_t tempo_delay = TEMPO_DELAY;


uint16_t buf_pop()
{
  uint16_t value = buf[buf_tail];
  buf[buf_tail] = 0;
  buf_tail++;
  if (buf_tail == BUF_SIZE)
  {
    buf_tail = 0;
  }
  return value;
}


void buf_add_delay(uint16_t value, uint16_t delay, uint8_t decay)
{
  uint16_t delay_value = value / decay;
  uint32_t delay_index = buf_tail + delay;
  if (delay_index >= BUF_SIZE)
  {
    delay_index = delay_index - BUF_SIZE;
  }
  buf[delay_index] = buf[delay_value] + delay_value;
}

void vTaskClock( void * pvParameters )
{
  uint8_t delta = 0;
  uint8_t bar = 0;
  while (1)
  {
    // write_dac(0, 0, 1, 255);
    vTaskDelay(TEMPO_TS);
    // write_dac(0, 1, 1, 0);
    vTaskDelay(TEMPO_DELAY + (delta / portTICK_PERIOD_MS));
    delta++;
    bar++;
    if (bar == 8)
    {
      bar = 0;
      delta++;
      tempo_delay = tempo_delay + (delta / portTICK_PERIOD_MS);
    }
  }
}

void vTaskCV( void * pvParameters )
{
  uint16_t value = 0;
  uint8_t values[4];
  values[0] = 255;
  values[1] = 50;
  values[2] = 127;
  values[3] = 50;

  while (1)
  {
    uint8_t gain = (value >> 8) & 1;
    // write_dac(1, 1, 1, values[value]);
    value++;
    if (value >= 4)
    {
      value = 0;
    }
    vTaskDelay(tempo_delay + TEMPO_TS);
  }
}

void app_main(void)
{
  init_spi();
  ESP_LOGI(TAG, "");
  uint16_t dac_val = 0;
  init_res();
  while (1) {
    // for (uint16_t i = 0; i < 8; i++) 
    // {
    //   uint16_t val = read_adc(1, i);
    // }
    write_dac(SPI_DAC_0, dac_val);
    write_dac(SPI_DAC_1, dac_val);
    write_dac(SPI_DAC_2, dac_val);
    write_dac(SPI_DAC_3, dac_val);
    dac_val++;
    if (dac_val > 4096)
    {
      dac_val = 0;
    }
    vTaskDelay(1000 / portTICK_PERIOD_MS);
//     esp_chip_info_t chip_info;
// esp_chip_info(&chip_info);
// ESP_LOGI("Chip Info", "Chip revision: %x", chip_info.revision);
  }
  // xTaskCreate(vTaskClock, "clock", 2048, NULL, 0, NULL);
  // xTaskCreate(vTaskCV, "cv", 2048, NULL, 0, NULL);
}
