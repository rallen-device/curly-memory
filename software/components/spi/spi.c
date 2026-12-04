/**
 * @file spi.c
 * @author ra
 * @brief source file for controlling the spi functions, including accessing
 * all of the spi enabled devices on the board, e.g. adc, dac and resistor
 * @version 0.1
 * @date 2024-11-24
 *
 * @copyright Copyright (c) 2024
 *
 */

#include "spi.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include <driver/gpio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char TAG[] = "SPI-CM"; // curly-memory-delay tag

/* Private Defines */
#define BYTE_TO_BINARY_PATTERN "%c%c%c%c%c%c%c%c"
#define BYTE_TO_BINARY(byte)                                                   \
  ((byte) & 0x80 ? '1' : '0'), ((byte) & 0x40 ? '1' : '0'),                    \
      ((byte) & 0x20 ? '1' : '0'), ((byte) & 0x10 ? '1' : '0'),                \
      ((byte) & 0x08 ? '1' : '0'), ((byte) & 0x04 ? '1' : '0'),                \
      ((byte) & 0x02 ? '1' : '0'), ((byte) & 0x01 ? '1' : '0')

/* Setup comms for the various SPI ICs */
#define CLK_SPEED       3600000       // 3.6 MHz
#define TRANSFER_SIZE   24

#define SPI_2_MISO      12
#define SPI_2_MOSI      13
#define SPI_2_CLK       14
#define SPI_2_HOST      HSPI_HOST

#define SPI_3_MISO      19
#define SPI_3_MOSI      23
#define SPI_3_CLK       18
#define SPI_3_HOST      VSPI_HOST

#define ADC0_CS         5             // U101
#define DAC0_CS         15            // U103
#define DAC1_CS         16            // U104
#define RES0_CS         4             // U105
#define RES1_CS         17            // U106

#define ADC0_HOST       SPI_3_HOST    // U101
#define DAC0_HOST       SPI_2_HOST    // U103
#define DAC1_HOST       SPI_2_HOST    // U104
#define RES0_HOST       SPI_3_HOST    // U105
#define RES1_HOST       SPI_2_HOST    // U106

#define NUM_DEVICES 5

/* Private variables */
spi_device_handle_t spi_adc0;
spi_device_handle_t spi_dac0;
spi_device_handle_t spi_dac1;
spi_device_handle_t spi_res0;
spi_device_handle_t spi_res1;

/* Public Functions */

/**
 * @brief Inits the spi lines
 * 
 */
void init_spi(void) {
  int spi_CS_pins[] = {ADC0_CS, DAC0_CS, DAC1_CS, RES0_CS, RES1_CS};
  int spi_hosts[] = {ADC0_HOST, DAC0_HOST, DAC1_HOST, RES0_HOST, RES1_HOST};
  spi_device_handle_t *spi_handles[] = {&spi_adc0, &spi_dac0, &spi_dac1,
                                        &spi_res0, &spi_res1};

  /* Setup SPI2 bus */
  ESP_LOGI(TAG, "Initing the SPI2 bus");
  esp_err_t ret;
  spi_bus_config_t spi_2_buscfg = {.miso_io_num = SPI_2_MISO,
                                   .mosi_io_num = SPI_2_MOSI,
                                   .sclk_io_num = SPI_3_CLK,
                                   .quadwp_io_num = -1,
                                   .quadhd_io_num = -1,
                                   .max_transfer_sz = TRANSFER_SIZE};
  // Initialize the SPI2 bus
  ret = spi_bus_initialize(SPI_2_HOST, &spi_2_buscfg, SPI_DMA_CH_AUTO);

  /* Setup SPI3 bus */
  ESP_LOGI(TAG, "Initing the SPI3 bus");
  spi_bus_config_t spi_3_buscfg = {.miso_io_num = SPI_3_MISO,
                                   .mosi_io_num = SPI_3_MOSI,
                                   .sclk_io_num = SPI_3_CLK,
                                   .quadwp_io_num = -1,
                                   .quadhd_io_num = -1,
                                   .max_transfer_sz = TRANSFER_SIZE};
  // Initialize the SPI bus
  ret = spi_bus_initialize(SPI_3_HOST, &spi_3_buscfg, SPI_DMA_CH_AUTO);

  /* Setup all CS pins */
  for (int index = 0; index < NUM_DEVICES; index++) {
    gpio_reset_pin(spi_CS_pins[index]);
    gpio_set_direction(spi_CS_pins[index], GPIO_MODE_OUTPUT);
    gpio_set_level(spi_CS_pins[index], 1);
  }

  /* Init each spi device */
  for (int index = 0; index < NUM_DEVICES; index++) {
    ESP_LOGI(TAG, "Initing the spi device: %d/%d", index + 1, NUM_DEVICES);
    spi_device_interface_config_t spi_device = {
        .clock_speed_hz = CLK_SPEED,         // Clock out at 10 MHz
        .mode = 0,                           // SPI mode 0
        .spics_io_num = spi_CS_pins[index],  // CS pin
        .queue_size = 7                      // We want to be able to queue 7
    };
    ESP_ERROR_CHECK(ret);
    // Attach device to the SPI bus
    ret = spi_bus_add_device(spi_hosts[index], &spi_device, spi_handles[index]);
    ESP_ERROR_CHECK(ret);
  }

  ESP_LOGI(TAG, "SPI init complete");
}

/**
 * @brief Reads the MCP3008 ADC
 * 
 * @param single_diff Singe/Diff selects the mode for the device, see datasheet
 * for full description of what single/diff mode means, 1 for single mode, 0 for
 * diff mode
 * @param channel channel number for MCP3008 range is 0-7
 * @return uint16_t value from the ADC
 */
uint16_t read_adc(uint8_t single_diff, uint8_t channel) {
  static spi_transaction_t trans;
  memset(&trans, 0, sizeof(spi_transaction_t));
  trans.length = 3 * 8;
  trans.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
  trans.tx_data[0] = 1;
  trans.tx_data[1] = (single_diff << 7) | (channel << 4);
  trans.tx_data[2] = 0;
  gpio_set_level(ADC0_CS, 0);  // Pull CS low before transaction
  esp_err_t ret = spi_device_transmit(spi_adc0, &trans);
  if (ret != ESP_OK) {
    ESP_LOGE("SPI", "SPI transmission failed: %s", esp_err_to_name(ret));
  }
  gpio_set_level(ADC0_CS, 1);  // Pull CS low before transaction
  uint16_t adc = ((trans.rx_data[1] & 3) << 8) + trans.rx_data[2];
  ESP_LOGI(TAG,
           "Channel %d: Sending value to spi : " BYTE_TO_BINARY_PATTERN
           " " BYTE_TO_BINARY_PATTERN " " BYTE_TO_BINARY_PATTERN
           " - " BYTE_TO_BINARY_PATTERN " " BYTE_TO_BINARY_PATTERN
           " " BYTE_TO_BINARY_PATTERN " " BYTE_TO_BINARY_PATTERN
           " - %d",
           channel, BYTE_TO_BINARY(trans.tx_data[0]),
           BYTE_TO_BINARY(trans.tx_data[1]), BYTE_TO_BINARY(trans.tx_data[2]),
           BYTE_TO_BINARY(trans.rx_data[0]), BYTE_TO_BINARY(trans.rx_data[1]),
           BYTE_TO_BINARY(trans.rx_data[2]), BYTE_TO_BINARY(trans.rx_data[3]),
           adc);
  return adc;
}

/**
 * @brief Writes to the DACs on U103 and U104
 * 
 */

/**
 * @brief Writes to the DACs on U103 and U104
 * 
 * @param dac Output 0, 1, 2 or 3 on the DACs
 * @param value Value to send to DAC
 */
void write_dac(SPI_DAC_E dac, uint16_t value)
{
  ESP_LOGD(TAG, "Sending value to spi : %d", value);
  static spi_transaction_t trans;
  memset(&trans, 0, sizeof(spi_transaction_t));
  uint8_t A_B = 0;
  if (dac % 2 == 1)
  {
    A_B = 1;
  }
  uint8_t gain = 1;
  uint8_t shdn = 1;
  trans.length = 16;
  trans.flags = SPI_TRANS_USE_TXDATA;
  trans.tx_data[0] = (A_B << 7) | (gain << 5) | (shdn << 4) | (value >> 7);
  trans.tx_data[1] = value;
  if ((dac == SPI_DAC_0) || (dac == SPI_DAC_1))
  {
    spi_device_transmit(spi_dac0, &trans);
  }
  else if ((dac == SPI_DAC_2) || (dac == SPI_DAC_3))
  {
    spi_device_transmit(spi_dac1, &trans);
  }
  else
  {
    ;
  }
  ESP_LOGI(TAG,
           "DAC %d: Sending value to spi : " BYTE_TO_BINARY_PATTERN
           " " BYTE_TO_BINARY_PATTERN " ",
           dac, BYTE_TO_BINARY(trans.tx_data[0]),
           BYTE_TO_BINARY(trans.tx_data[1]));
}


void init_res()
{
    gpio_reset_pin(25);
    gpio_set_direction(25, GPIO_MODE_OUTPUT);
    gpio_set_level(25, 1);
    gpio_reset_pin(26);
    gpio_set_direction(26, GPIO_MODE_OUTPUT);
    gpio_set_level(26, 1);
}
