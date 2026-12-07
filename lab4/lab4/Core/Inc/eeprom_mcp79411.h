#ifndef EEPROM_MCP79411_H
#define EEPROM_MCP79411_H

#include <stdint.h>
#include "main.h"

#define EEPROM_I2C_ADDR      0x57
#define EEPROM_TOTAL_SIZE    128
#define EEPROM_SEGMENT_SIZE  16
#define EEPROM_SEGMENT_COUNT (EEPROM_TOTAL_SIZE / EEPROM_SEGMENT_SIZE)


uint8_t eeprom_init(I2C_HandleTypeDef *hi2c);

uint8_t eeprom_read_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, uint8_t *buffer);

uint8_t eeprom_write_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, const uint8_t *buffer);

uint8_t eeprom_erase_segment(I2C_HandleTypeDef *hi2c, uint8_t segment);

#endif
