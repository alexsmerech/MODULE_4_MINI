#include <stdio.h>
#include <string.h>
#include "logger.h"

static logger_info_t logger_info = {0};

static const uint16_t magicID = 0x1381;
static const size_t record_size = sizeof(record_t);// should be 16

inline static bool isDataValid(record_t* _data)
{
    return _data->magic == magicID && _data->counter != 0xffff;
}
inline static bool isDataEmpty(record_t* _data)
{
    uint64_t* d = (void*)_data;
    return d[0] == 0xffffffffffffffff && d[1] == d[0];
}

esp_err_t logger_init(spi_device_handle_t flash)
{
    logger_info.flash = flash;
    logger_info.last_counter = 0;
    logger_info.cur_address = FLASH_ADDR;
    record_t data[2];
    uint32_t data_size = record_size << 1; // read 2 record at once
    bool er = 0;
    uint32_t i;
    printf("LOGGER init...\r\n");
    uint8_t flash_id[3] = {0};
    ESP_ERROR_CHECK(flash_id_read(flash, flash_id, 3));
    printf("JETEC ID: %02X %02X %02X\n", flash_id[0], flash_id[1], flash_id[2]);

    for (i = 0; i < LOG_SIZE; i += data_size) {
        flash_read(flash, FLASH_ADDR + i, data, data_size);
        if (isDataEmpty(data)) {
            logger_info.cur_address = FLASH_ADDR + i;
            break;
        } else if (isDataValid(data)) {
            logger_info.last_counter = data[0].counter;
            if (isDataEmpty(data + 1)) {
                logger_info.cur_address = FLASH_ADDR + i + record_size;
                break;
            } else if (isDataValid(data + 1) && (data[0].counter + 1 == data[1].counter)) {
                logger_info.last_counter = data[1].counter;
            } else {
                printf("LOGGER: inconsistent data at address=%lx: %Lx%Lx\r\n",
                    FLASH_ADDR + i + record_size,
                    *((uint64_t*)(data+1)),
                    *((uint64_t*)(data+1) + 1));
                er = 1;
                break;
            }
        } else {
            printf("LOGGER: inconsistent data at address=%lx: %Lx%Lx\r\n",
                FLASH_ADDR + i,
                *((uint64_t*)data),
                *((uint64_t*)data + 1));
            er = 1;
            break;
        }
    }
    if (er) {
        // erase all sectors for the logger from inconsistent data till the end
        uint32_t sector_adr = (i / FLASH_SECTOR_SIZE) * FLASH_SECTOR_SIZE + FLASH_ADDR;
        esp_err_t esp_er = ESP_OK;
        do {
            printf("LOGGER: erase sector=%lx...\r\n", sector_adr);
            esp_er = flash_erase_sector(flash, sector_adr);
            flash_read(flash, sector_adr, data, data_size);
            printf("LOGGER: control check at address=%lx: %Lx%Lx\r\n",
                sector_adr,
                *((uint64_t*)data),
                *((uint64_t*)data + 1));
            sector_adr += FLASH_SECTOR_SIZE;
        } while(sector_adr < FLASH_END && esp_er == ESP_OK);

        if (esp_er != ESP_OK) {
            return esp_er;
        }
    }
    printf("LOGGER: current address=%lx, last counter=%d\r\n",
        logger_info.cur_address, logger_info.last_counter);
    return ESP_OK;
}

void logger_add(char* data, size_t size)
{
    record_t record = {.magic = magicID, .counter = logger_info.last_counter + 1};
    record_t rr;
    if (logger_info.flash == NULL || size > sizeof(record.value)) {
        return;
    }
    memcpy(record.value, data, size);
    if ((logger_info.cur_address >= FLASH_END)) {
        printf("LOGGER: the space %x is overflowed: %lx\r\n", FLASH_END, logger_info.cur_address);
        for (uint32_t i = FLASH_ADDR; i < FLASH_END; i+=FLASH_SECTOR_SIZE) {
            printf("LOGGER: erase sector=%lx...\r\n", i);
            flash_erase_sector(logger_info.flash, i);
        }
        logger_info.cur_address = FLASH_ADDR;
    }
    esp_err_t er = flash_write(logger_info.flash, logger_info.cur_address, &record, record_size);
    printf("LOGGER: added data=%s -> CNT=%d, ADR=%lx\n", (const char*)(record.value), logger_info.last_counter, logger_info.cur_address);
    if (er == ESP_OK) {
        logger_info.last_counter++;
        logger_info.cur_address+=record_size;
    }
}

uint32_t logger_start_reading(uint16_t record_count)
{
    uint32_t size = record_count * record_size;
    uint32_t offset = logger_info.cur_address - record_size - FLASH_ADDR;
    return size > offset
           ? FLASH_ADDR
           : logger_info.cur_address - size - record_size;
}

esp_err_t logger_read(uint16_t count, record_t* records, uint32_t address)
{
    uint32_t size = count * record_size; 
    esp_err_t er = flash_read(logger_info.flash, address, records, size);
    if (er != ESP_OK) {
        ESP_ERROR_CHECK(er);    
    }
    return er;
}

void logger_get_info(char* data)
{
    sprintf(data, "Logger has %d items recorded.\n", logger_info.last_counter);
}

uint16_t logger_total_count()
{
    return logger_info.last_counter;
}