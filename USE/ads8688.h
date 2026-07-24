#ifndef ADS8688_H
#define ADS8688_H

#include "main.h"

/* Software SPI pins: SDI, RST, DAISY, CS, SCLK, SDO = PA7..PA2. */
#define ADS8688_SDI_GPIO_Port    GPIOA
#define ADS8688_SDI_Pin          GPIO_PIN_7
#define ADS8688_RST_GPIO_Port    GPIOA
#define ADS8688_RST_Pin          GPIO_PIN_6
#define ADS8688_DAISY_GPIO_Port  GPIOA
#define ADS8688_DAISY_Pin        GPIO_PIN_5
#define ADS8688_CS_GPIO_Port     GPIOA
#define ADS8688_CS_Pin           GPIO_PIN_4
#define ADS8688_SCLK_GPIO_Port   GPIOA
#define ADS8688_SCLK_Pin         GPIO_PIN_3
#define ADS8688_SDO_GPIO_Port    GPIOA
#define ADS8688_SDO_Pin          GPIO_PIN_2

#define ADS8688_PIN_SET(port, pin) ((port)->BSRR = (uint32_t)(pin))
#define ADS8688_PIN_CLR(port, pin) ((port)->BSRR = ((uint32_t)(pin) << 16U))

#define ADS8688_SDI_L    ADS8688_PIN_CLR(ADS8688_SDI_GPIO_Port, ADS8688_SDI_Pin)
#define ADS8688_SDI_H    ADS8688_PIN_SET(ADS8688_SDI_GPIO_Port, ADS8688_SDI_Pin)
#define ADS8688_RST_L    ADS8688_PIN_CLR(ADS8688_RST_GPIO_Port, ADS8688_RST_Pin)
#define ADS8688_RST_H    ADS8688_PIN_SET(ADS8688_RST_GPIO_Port, ADS8688_RST_Pin)
#define ADS8688_DAISY_L  ADS8688_PIN_CLR(ADS8688_DAISY_GPIO_Port, ADS8688_DAISY_Pin)
#define ADS8688_DAISY_H  ADS8688_PIN_SET(ADS8688_DAISY_GPIO_Port, ADS8688_DAISY_Pin)
#define ADS8688_CS_L     ADS8688_PIN_CLR(ADS8688_CS_GPIO_Port, ADS8688_CS_Pin)
#define ADS8688_CS_H     ADS8688_PIN_SET(ADS8688_CS_GPIO_Port, ADS8688_CS_Pin)
#define ADS8688_SCLK_L   ADS8688_PIN_CLR(ADS8688_SCLK_GPIO_Port, ADS8688_SCLK_Pin)
#define ADS8688_SCLK_H   ADS8688_PIN_SET(ADS8688_SCLK_GPIO_Port, ADS8688_SCLK_Pin)
#define ADS8688_SDO_READ() ((ADS8688_SDO_GPIO_Port->IDR & ADS8688_SDO_Pin) != 0U)

/* Command register values. */
#define NO_OP       0x0000U
#define STDBY       0x8200U
#define PWR_DN      0x8300U
#define RST         0x8500U
#define AUTO_RST    0xA000U
#define MAN_CH_0    0xC000U
#define MAN_CH_1    0xC400U
#define MAN_CH_2    0xC800U
#define MAN_CH_3    0xCC00U
#define MAN_CH_4    0xD000U
#define MAN_CH_5    0xD400U
#define MAN_CH_6    0xD800U
#define MAN_CH_7    0xDC00U
#define MAN_AUX     0xE000U

/* Program register addresses. */
#define AUTO_SEQ_EN             0x01U
#define CH_PWR_DN               0x02U
#define FEATURE_SELECT          0x03U
#define CH0_INPUT_RANGE         0x05U
#define CH1_INPUT_RANGE         0x06U
#define CH2_INPUT_RANGE         0x07U
#define CH3_INPUT_RANGE         0x08U
#define CH4_INPUT_RANGE         0x09U
#define CH5_INPUT_RANGE         0x0AU
#define CH6_INPUT_RANGE         0x0BU
#define CH7_INPUT_RANGE         0x0CU
#define CH0_HYSTERESIS          0x15U
#define CH0_HIGH_THRESHOLD_MSB  0x16U
#define CH0_HIGH_THRESHOLD_LSB  0x17U
#define CH0_LOW_THRESHOLD_MSB   0x18U
#define CH0_LOW_THRESHOLD_LSB   0x19U
#define CH7_HYSTERESIS          0x38U
#define CH7_HIGH_THRESHOLD_MSB  0x39U
#define CH7_HIGH_THRESHOLD_LSB  0x3AU
#define CH7_LOW_THRESHOLD_MSB   0x3BU
#define CH7_LOW_THRESHOLD_LSB   0x3CU
#define COMMAND_READ_BACK       0x3FU

/* Input ranges for VREF = 4.096 V. */
#define VREF_B_25    0x00U
#define VREF_B_125   0x01U
#define VREF_B_0625  0x02U
#define VREF_U_25    0x05U
#define VREF_U_125   0x06U

void ads8688_gpio_init(void);
void ads8688_init(void);
void ads8688_write_command(uint16_t command);
void ads8688_write_program(uint8_t address, uint8_t data);
uint8_t ads8688_read_program(uint8_t address);
void Get_AUTO_RST_Mode_ADC_Data(uint8_t channel_count, uint16_t *data);
void Get_MAN_CH_Data(uint16_t channel, uint16_t *data);

#endif
