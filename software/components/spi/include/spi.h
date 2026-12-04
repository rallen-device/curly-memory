/**
 * @file spi.h
 * @author ra
 * @brief source file for controlling the spi functions, including accessing
 * all of the spi enabled devices on the board, e.g. adc, dac and resistor
 * @version 0.1
 * @date 2024-11-24
 * 
 * @copyright Copyright (c) 2024
 * 
 */

#include <stdint.h>

/* Public variables */
typedef enum SPI_DAC_E
{
  SPI_DAC_0,
  SPI_DAC_1,
  SPI_DAC_2,
  SPI_DAC_3
} SPI_DAC_E;

typedef enum SPI_RES_E
{
  SPI_RES_0,
  SPI_RES_1
} SPI_RES_E;

/* Public functions */
void init_spi(void);    // Intialises the spi devices
uint16_t read_adc(uint8_t single_diff, uint8_t channel); // Read the adc U101
void write_dac(SPI_DAC_E dac, uint16_t value);
void init_res();
void write_res(SPI_RES_E res);
