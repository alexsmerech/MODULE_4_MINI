#pragma once
#include "spi_flash.h"

#define FLASH_ADDR 0x7FF000U
#define LOG_SIZE (FLASH_SECTOR_SIZE<<4)
#define FLASH_END (FLASH_ADDR + LOG_SIZE)

typedef struct {
    uint16_t magic;
    uint16_t counter;
    uint8_t value[12];
} record_t;

typedef struct {
    spi_device_handle_t flash;
    uint32_t cur_address;
    uint16_t last_counter;
} logger_info_t;

esp_err_t logger_init(spi_device_handle_t flash);
void logger_add(char* data, size_t size);
esp_err_t logger_read(uint16_t count, record_t* records, uint32_t address);
void logger_get_info(char* data);
uint16_t logger_total_count();
uint32_t logger_start_reading(uint16_t count);