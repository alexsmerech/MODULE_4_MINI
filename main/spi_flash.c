#include "spi_flash.h"
#include "freertos/FreeRTOS.h"
#include <string.h>

uint8_t flash_read_status(spi_device_handle_t flash)
{
    uint8_t tx[2] = {0x05, 0x00};
    uint8_t rx[2];
    spi_transaction_t t = {
        .length = 16,
        .tx_buffer = tx,
        .rx_buffer = rx
    };
    spi_device_polling_transmit(flash, &t);
    //printf("FLASH status: %d", rx[1]);
    return rx[1];
}

esp_err_t flash_write_enable(spi_device_handle_t flash)
{
    uint8_t cmd = 0x06;
    spi_transaction_t t = {
        .length = 8,
        .tx_buffer = &cmd
    };
    esp_err_t err = spi_device_polling_transmit(flash, &t);
    return err;
}

void flash_wait_busy(spi_device_handle_t flash)
{
    while (flash_read_status(flash) & 0x01) {
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

esp_err_t flash_write(spi_device_handle_t flash,
                     uint32_t address,
                     void *data,
                     size_t size)
{
    // maximum to write page=256 bytes
     if (data == NULL || size == 0 || size > 60 ||
        address > 0xFFFFFF ||
        size - 1 > 0xFFFFFF - address) {
        return ESP_ERR_INVALID_ARG;
    }

    flash_write_enable(flash);

    uint8_t tx[64] = {0};
    tx[0] = 0x02;
    tx[1] = (address >> 16) & 0xFF;
    tx[2] = (address >> 8) & 0xFF;
    tx[3] = address & 0xFF;
    memcpy(tx + 4, data, size);

    spi_transaction_t t = {
        .length = (size + 4) * 8,
        .tx_buffer = tx,
    };

    esp_err_t err = spi_device_polling_transmit(flash, &t);
    if (err == ESP_OK) {
        flash_wait_busy(flash);
    }
    return err;
}

esp_err_t flash_read(spi_device_handle_t flash,
                     uint32_t address,
                     void *data,
                     size_t size)
{
    if (data == NULL || size == 0 || size > 60 ||
        address > 0xFFFFFF ||
        size - 1 > 0xFFFFFF - address) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t tx[FLASH_READ_COUNT_ONCE] = {0};
    uint8_t rx[FLASH_READ_COUNT_ONCE] = {0};

    // Команда READ (0x03) + адреса
    tx[0] = 0x03;
    tx[1] = (address >> 16) & 0xFF;
    tx[2] = (address >> 8) & 0xFF;
    tx[3] = address & 0xFF;

    spi_transaction_t trans = {
        .length = (size + 4) * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };

    esp_err_t err = spi_device_polling_transmit(flash, &trans);

    if (err == ESP_OK) {
        // Пропускаємо 4 службові байти
        memcpy(data, rx + 4, size);
    }

    return err;
}

esp_err_t flash_id_read(spi_device_handle_t flash, void *data, size_t size)
{
    uint8_t tx_id[4] = {0x9F, 0, 0, 0};
    uint8_t rx_id[4] = {0};

    spi_transaction_t id_trans = {
        .length = sizeof(tx_id) * 8,
        .tx_buffer = tx_id,
        .rx_buffer = rx_id,
    };

    esp_err_t err = spi_device_polling_transmit(flash, &id_trans);
    if (err == ESP_OK) {
        memcpy(data, rx_id + 1, size);
    }
    return err;
}

esp_err_t flash_erase_sector(spi_device_handle_t flash, uint32_t addr)
{
    flash_write_enable(flash);

    uint8_t cmd[4] =
    {
        0x20,
        (addr >> 16) & 0xFF,
        (addr >> 8) & 0xFF,
        addr & 0xFF
    };

    spi_transaction_t t = {
        .length = 32,
        .tx_buffer = cmd
    };

    esp_err_t err = spi_device_polling_transmit(flash, &t);
    if (err == ESP_OK) {
        flash_wait_busy(flash);
    }
    return err;
}