#include "eeprom_mcp79411.h"
#include <string.h>

#define EEPROM_I2C_ADDR_8BIT (EEPROM_I2C_ADDR << 1)

uint8_t eeprom_init(I2C_HandleTypeDef *hi2c) {
    return (HAL_I2C_IsDeviceReady(hi2c, EEPROM_I2C_ADDR_8BIT, 3, 100) == HAL_OK) ? 1 : 0;
}

uint8_t eeprom_read_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, uint8_t *buffer) {
    if (segment >= EEPROM_SEGMENT_COUNT || buffer == NULL) return 0;
    uint16_t mem_addr = segment * EEPROM_SEGMENT_SIZE;
    // Последовательное чтение 16 байт
    return (HAL_I2C_Mem_Read(hi2c, EEPROM_I2C_ADDR_8BIT, mem_addr,
                             I2C_MEMADD_SIZE_8BIT, buffer, EEPROM_SEGMENT_SIZE, 100) == HAL_OK) ? 1 : 0;
}

uint8_t eeprom_write_segment(I2C_HandleTypeDef *hi2c, uint8_t segment, const uint8_t *buffer) {
    if (segment >= EEPROM_SEGMENT_COUNT || buffer == NULL) return 0;
    uint16_t base_addr = segment * EEPROM_SEGMENT_SIZE;
    // EEPROM пишется страницами по 8 байт. Сегмент 16 байт = 2 страницы.
    for (uint8_t page = 0; page < 2; page++) {
        uint16_t addr = base_addr + (page * 8);
        const uint8_t *data = buffer + (page * 8);
        if (HAL_I2C_Mem_Write(hi2c, EEPROM_I2C_ADDR_8BIT, addr,
                              I2C_MEMADD_SIZE_8BIT, (uint8_t*)data, 8, 100) != HAL_OK) {
            return 0;
        }
        HAL_Delay(5); // tWR — время записи страницы (обычно ~5 мс)
    }
    return 1;
}

uint8_t eeprom_erase_segment(I2C_HandleTypeDef *hi2c, uint8_t segment) {
    uint8_t erased[EEPROM_SEGMENT_SIZE];
    memset(erased, 0xFF, sizeof(erased));
    return eeprom_write_segment(hi2c, segment, erased);
}
