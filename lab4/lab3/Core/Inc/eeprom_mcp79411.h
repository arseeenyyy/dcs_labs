#ifndef EEPROM_MCP79411_H
#define EEPROM_MCP79411_H

#include <stdint.h>
#include "main.h"

#define EEPROM_I2C_ADDR      0x57   // 7-битный адрес EEPROM
#define EEPROM_TOTAL_SIZE    128    // всего байт
#define EEPROM_SEGMENT_SIZE  16     // размер сегмента по заданию
#define EEPROM_SEGMENT_COUNT (EEPROM_TOTAL_SIZE / EEPROM_SEGMENT_SIZE) // 8

// Инициализация (проверка связи)
uint8_t eeprom_init(I2C_HandleTypeDef *hi2c);

// Прочитать segment (0..7) в buffer (размером не менее 16 байт)
uint8_t eeprom_read_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, uint8_t *buffer);

// Записать 16 байт из buffer в segment (0..7)
uint8_t eeprom_write_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, const uint8_t *buffer);

// Стереть segment (записать 0xFF во все 16 байт)
uint8_t eeprom_erase_segment(I2C_HandleTypeDef *hi2c, uint8_t segment);

#endif
