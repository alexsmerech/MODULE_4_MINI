#include "ds1307.h"
#include "esp_log.h"

static const char *TAG = "ds1307";
static const ds1307_time_t new_time = {
    .sec   = 0,
    .min   = 30,
    .hour  = 12,
    .dow   = 2,
    .day   = 10,
    .month = 11,
    .year  = 2026,
};

static i2c_master_dev_handle_t s_rtc;

static inline uint8_t bcd2dec(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static inline uint8_t dec2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

esp_err_t ds1307_init(i2c_master_bus_handle_t bus)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = DS1307_ADDR,
        .scl_speed_hz    = 100000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &dev_cfg, &s_rtc);
    if (err != ESP_OK)
        return err;

    err = i2c_master_probe(bus, DS1307_ADDR, 100);
    if (err != ESP_OK) {
        return err;
    }
    printf("RTC found at 0x%02X\n", DS1307_ADDR);

    bool running;
    err = ds1307_is_running(&running);
    if (!running && (err == ESP_OK)) {
        ESP_ERROR_CHECK(ds1307_set_default_time());
        ESP_LOGI(TAG, "RTC time is set up.");
    }
    return err;
}

esp_err_t ds1307_set_time(const ds1307_time_t *time)
{
    uint8_t data[8];

    data[0] = 0x00; 

    data[1] = dec2bcd(time->sec) & 0x7F;
    data[2] = dec2bcd(time->min);
    data[3] = dec2bcd(time->hour) & 0x3F; 

    data[4] = dec2bcd(time->dow);
    data[5] = dec2bcd(time->day);
    data[6] = dec2bcd(time->month);
    data[7] = dec2bcd(time->year - 2000);

    return i2c_master_transmit(s_rtc, data, sizeof(data), 1000);
}

esp_err_t ds1307_set_default_time()
{
    return ds1307_set_time(&new_time);
}

esp_err_t ds1307_get_time(ds1307_time_t *time)
{
    uint8_t reg = 0x00;
    uint8_t data[7];

    esp_err_t err = i2c_master_transmit_receive(s_rtc, &reg, 1, data, sizeof(data), 1000);
    if (err != ESP_OK)
        return err;

    time->sec   = bcd2dec(data[0] & 0x7F);
    time->min   = bcd2dec(data[1] & 0x7F);
    time->hour  = bcd2dec(data[2] & 0x3F);
    time->dow   = bcd2dec(data[3] & 0x07);
    time->day   = bcd2dec(data[4] & 0x3F);
    time->month = bcd2dec(data[5] & 0x1F);
    time->year  = bcd2dec(data[6]) + 2000;

    return ESP_OK;
}

esp_err_t ds1307_is_running(bool *running)
{
    uint8_t reg = 0x00;
    uint8_t sec;

    esp_err_t err = i2c_master_transmit_receive(s_rtc, &reg, 1, &sec, 1, 1000);
    if (err != ESP_OK)
        return err;

    *running = (sec & 0x80) == 0;
    return ESP_OK;
}