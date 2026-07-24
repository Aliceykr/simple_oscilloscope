#include "ads8688.h"

#define ADS8688_SPI_DELAY() do { \
  __NOP(); __NOP(); __NOP(); __NOP(); \
} while (0)

static uint8_t ads8688_spi_transfer_byte(uint8_t tx_data)
{
  uint8_t bit;
  uint8_t rx_data = 0U;

  for (bit = 0U; bit < 8U; ++bit)
  {
    if ((tx_data & 0x80U) != 0U)
    {
      ADS8688_SDI_H;
    }
    else
    {
      ADS8688_SDI_L;
    }

    ADS8688_SPI_DELAY();
    ADS8688_SCLK_H;
    ADS8688_SPI_DELAY();

    rx_data <<= 1U;
    if (ADS8688_SDO_READ())
    {
      rx_data |= 1U;
    }

    ADS8688_SCLK_L;
    ADS8688_SPI_DELAY();
    tx_data <<= 1U;
  }

  return rx_data;
}

static void ads8688_spi_transfer(const uint8_t *tx_data,
                                 uint8_t *rx_data,
                                 uint32_t length)
{
  uint32_t index;

  ADS8688_CS_L;
  ADS8688_SPI_DELAY();
  for (index = 0U; index < length; ++index)
  {
    uint8_t received = ads8688_spi_transfer_byte(
        (tx_data != NULL) ? tx_data[index] : 0U);
    if (rx_data != NULL)
    {
      rx_data[index] = received;
    }
  }
  ADS8688_SPI_DELAY();
  ADS8688_CS_H;
}

void ads8688_gpio_init(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* Establish idle levels before the pins become outputs. */
  GPIOA->BSRR = (uint32_t)(ADS8688_CS_Pin | ADS8688_RST_Pin) |
      ((uint32_t)(ADS8688_SDI_Pin | ADS8688_DAISY_Pin |
                  ADS8688_SCLK_Pin) << 16U);

  gpio.Pin = ADS8688_SDI_Pin | ADS8688_RST_Pin | ADS8688_DAISY_Pin |
             ADS8688_CS_Pin | ADS8688_SCLK_Pin;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(GPIOA, &gpio);

  gpio.Pin = ADS8688_SDO_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &gpio);
}

void ads8688_init(void)
{
  ads8688_gpio_init();

  ADS8688_RST_L;
  HAL_Delay(1U);
  ADS8688_RST_H;
  HAL_Delay(1U);
  ADS8688_DAISY_L;

  ads8688_write_command(RST);
  HAL_Delay(1U);
  ads8688_write_program(CH0_INPUT_RANGE, VREF_B_0625);
  ads8688_write_program(CH1_INPUT_RANGE, VREF_B_0625);
  ads8688_write_program(AUTO_SEQ_EN, 0x03U);
  ads8688_write_program(CH_PWR_DN, 0xFCU);
  ads8688_write_command(AUTO_RST);
}

void ads8688_write_command(uint16_t command)
{
  uint8_t tx_data[2];

  tx_data[0] = (uint8_t)(command >> 8U);
  tx_data[1] = (uint8_t)command;
  ads8688_spi_transfer(tx_data, NULL, 2U);
}

void ads8688_write_program(uint8_t address, uint8_t data)
{
  uint8_t tx_data[2];

  tx_data[0] = (uint8_t)((address << 1U) | 0x01U);
  tx_data[1] = data;
  ads8688_spi_transfer(tx_data, NULL, 2U);
}

uint8_t ads8688_read_program(uint8_t address)
{
  uint8_t tx_data[3] = {(uint8_t)(address << 1U), 0U, 0U};
  uint8_t rx_data[3];

  ads8688_spi_transfer(tx_data, rx_data, 3U);
  return rx_data[2];
}

void Get_AUTO_RST_Mode_ADC_Data(uint8_t channel_count, uint16_t *data)
{
  uint8_t channel;
  const uint8_t tx_data[4] = {0U, 0U, 0U, 0U};

  if (data == NULL)
  {
    return;
  }

  for (channel = 0U; channel < channel_count; ++channel)
  {
    uint8_t rx_data[4];
    ads8688_spi_transfer(tx_data, rx_data, 4U);
    data[channel] = ((uint16_t)rx_data[2] << 8U) | rx_data[3];
  }
}

void Get_MAN_CH_Data(uint16_t channel, uint16_t *data)
{
  const uint8_t tx_data[4] = {0U, 0U, 0U, 0U};
  uint8_t rx_data[4];

  if (data == NULL)
  {
    return;
  }

  ads8688_write_command(channel);
  ads8688_spi_transfer(tx_data, rx_data, 4U);
  *data = ((uint16_t)rx_data[2] << 8U) | rx_data[3];
}
