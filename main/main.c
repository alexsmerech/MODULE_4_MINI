#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "driver/i2c_master.h"

#include "ds1307.h"
#include "spi_flash.h"
#include "uart.h"
#include "logger.h"

// I2C config
#define PIN_SDA    8
#define PIN_SCL    9
// SPI config
#define SPI_MOSI  11
#define SPI_MISO  13
#define SPI_SCK   12
#define SPI_CS    10
// UART config
#define LINK_TX_PIN    17
#define LINK_RX_PIN    18
#define LINK_BAUD      9600

#define LOGGER_READ_BULK_CNT (FLASH_READ_COUNT_ONCE / sizeof(record_t))
#define MIN(i, j) (((i) < (j)) ? (i) : (j))

static bool logging_in_progress = false;
static bool transmission_in_progress = false;
static bool data_input_in_progress = false;
static uint16_t record_count_requested = 0;
static uint16_t record_transmited = 0;

static void command_handler(int);
static void logging_process();
static void reading_loggs_to_uart_process(uint32_t);

static spi_device_handle_t spi_bus_init(void)
{
    spi_bus_config_t bus_cfg = {
        .mosi_io_num = SPI_MOSI,
        .miso_io_num = SPI_MISO,
        .sclk_io_num = SPI_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64, // no driver support(no DMA) for bigger count
    };

    spi_device_interface_config_t dev_cfg = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = SPI_CS,
        .queue_size = 1,
    };

    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus_cfg, SPI_DMA_DISABLED));

    spi_device_handle_t flash;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev_cfg, &flash));
    return flash;
}

static i2c_master_bus_handle_t i2c_bus_init(void)
{
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port                     = I2C_NUM_0,
        .sda_io_num                   = PIN_SDA,
        .scl_io_num                   = PIN_SCL,
        .clk_source                   = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt            = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));
    return bus;
}

static void uart_init(void)
{
    uart_config_t cfg = {
        .baud_rate  = LINK_BAUD,
        .data_bits  = UART_DATA_8_BITS,
        .parity     = UART_PARITY_DISABLE,
        .stop_bits  = UART_STOP_BITS_1,
        .flow_ctrl  = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(LINK_UART, LINK_RX_BUF_SIZE, LINK_TX_BUF_SIZE, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LINK_UART, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(LINK_UART, LINK_TX_PIN, LINK_RX_PIN,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    gpio_set_pull_mode(LINK_RX_PIN, GPIO_PULLUP_ONLY);
}

void app_main()
{
    i2c_master_bus_handle_t i2c_bus = i2c_bus_init();
    ESP_ERROR_CHECK(ds1307_init(i2c_bus));
    
    spi_device_handle_t spi_flash = spi_bus_init();
    ESP_ERROR_CHECK(logger_init(spi_flash));

    uart_init();
    uart_send_menu();

    uint32_t address_read = 0;
    int cmd_data = -1;

    while (1)
    {
        cmd_data = uart_get_cmd();
        if (cmd_data >= 0) {
            if (data_input_in_progress) {
                record_count_requested = MIN(cmd_data, logger_total_count());
                data_input_in_progress = false;
                record_transmited = 0;
                transmission_in_progress = true;
                address_read = logger_start_reading(record_count_requested);
            } else {
                command_handler(cmd_data);
            }
        }
        
        if (logging_in_progress) {
            logging_process();
        }
        
        if (transmission_in_progress) {
            reading_loggs_to_uart_process(address_read);
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }

    spi_bus_remove_device(spi_flash);
    spi_bus_free(SPI2_HOST);
}

static void command_handler(int cmd)
{
    static char reply_buffer[64];

    switch (cmd)
    {
        case SHOW_MENU:
            uart_send_menu();
            break;
        case CHECK_TIME:
            ds1307_time_t tt;
            if (ds1307_get_time(&tt) == ESP_OK) {
                sprintf(reply_buffer, "%02d:%02d:%02d", tt.hour, tt.min, tt.sec);
                uart_send_data(reply_buffer, strlen(reply_buffer));
                uart_send_data("\n", 1);
            } else {
                uart_send_data("RTC error\n", 10);
            }
            break;
        case CHECK_FLASH:
            logger_get_info(reply_buffer);
            uart_send_data(reply_buffer, strlen(reply_buffer));
            break;
        case START_LOG:
            if (logging_in_progress) {
                uart_send_ignored();
                break;
            }
            logging_in_progress = true;
            uart_send_logging_operation_status(true);
            break;
        case STOP_LOG:
            logging_in_progress = false;
            uart_send_logging_operation_status(false);
            break;
        case SHOW_LOG:
            data_input_in_progress = true;
            uart_send_request_for_count();
            break;
        default:
            break;
        }
}

static void logging_process()
{
    static int  last_sec = -1;
    static ds1307_time_t t;
    char buf[12]={0};

    if (ds1307_get_time(&t) == ESP_OK) {
        if (t.sec != last_sec) {
            last_sec = t.sec;
            snprintf(buf, sizeof(buf), "%02d:%02d:%02d", t.hour, t.min, t.sec);
            logger_add(buf, sizeof(buf));
            printf("RTC: %s\n", buf);
        }
    } else {
        printf("Error when reading RTC\n");
        last_sec = -1;
        logging_in_progress = false;
        sprintf(buf, "RTC error\n");
        uart_send_data(buf, strlen(buf));
    }
}

static void reading_loggs_to_uart_process(uint32_t flash_address)
{
    static record_t logger_bulk[LOGGER_READ_BULK_CNT];
    
    if (record_transmited < record_count_requested) {
        size_t cnt_left =  record_count_requested - record_transmited;
        size_t once_data_count = cnt_left >= LOGGER_READ_BULK_CNT
                                      ? LOGGER_READ_BULK_CNT
                                      : cnt_left;
        printf("%d / %d left\n", cnt_left, record_count_requested);
        logger_read(once_data_count, logger_bulk, flash_address + record_transmited * sizeof(record_t));
        for (int i = 0; i < once_data_count; i++) {
            uart_send_data(logger_bulk[i].value, strlen((const char*)(logger_bulk[i].value)));
            uart_send_data("\n", 1);
        }
        record_transmited += once_data_count;
    } else {
        transmission_in_progress = false;
        uart_send_operation_complete();
    }
}