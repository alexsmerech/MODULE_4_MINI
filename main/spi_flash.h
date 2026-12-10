#pragma once
#include "driver/spi_master.h"
#include "esp_err.h"

#define FLASH_PAGE_SIZE 256
#define FLASH_SECTOR_SIZE 4096
#define FLASH_READ_COUNT_ONCE 48

esp_err_t flash_read(spi_device_handle_t flash, uint32_t address, void *data, size_t size);
esp_err_t flash_id_read(spi_device_handle_t flash, void *data, size_t size);
esp_err_t flash_write(spi_device_handle_t flash, uint32_t address, void *data, size_t size);
esp_err_t flash_erase_sector(spi_device_handle_t flash, uint32_t addr);