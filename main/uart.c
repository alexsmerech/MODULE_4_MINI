#include "uart.h"
#include "freertos/FreeRTOS.h"


#define ACK_TIMEOUT_MS 50

static const char* TAG="UART";

typedef struct {
    int command;
    char text[20];
} menu_command;

#define CMD_COUNT 6
static const char* menu_commands=
    "0) Show menu\n"
    "1) Check current time\n"
    "2) Check logger status\n"
    "3) Start logging\n"
    "4) Stop logging\n"
    "5) Read loggs\n";

static const char* promt_menu = "Please choose the number:\n";
static const char* promt_5 = "Please input the count of records: ";
static const char* promt_ignored = "Ignored: operation is already in progress.\n";
static const char* promt_started = "Logging process has started...\n";
static const char* promt_stopped = "Logging process is stopped.\n";
static const char* promt_data_passed = "Loggings are retrieved.\n";
/*
bool uart_read_data(char *buf, size_t len, int timeout_ms)
{
    size_t n = 0;
    TickType_t start = xTaskGetTickCount();

    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms)) {
        uint8_t c;
        if (uart_read_bytes(LINK_UART, &c, 1, pdMS_TO_TICKS(10)) == 1) {
            ESP_LOGI(TAG, "RX <- %c", c);
            if (c == '\r') continue;
            if (c == '\n') { buf[n] = '\0'; return true; }
            if (n < len - 1) buf[n++] = (char)c;
        }
    }
    buf[n] = '\0';
    return false;
}
*/
bool uart_read_data(char *buf, size_t *cnt_received, size_t len, int timeout_ms)
{
    size_t *n = cnt_received;
    TickType_t start = xTaskGetTickCount();

    while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(timeout_ms)) {
        uint8_t c;
        if (uart_read_bytes(LINK_UART, &c, 1, pdMS_TO_TICKS(10)) == 1) {
            ESP_LOGI(TAG, "RX <- %c(%02x), pos=%d", c, c, *n);
            if (c == '\r')
                continue;
            if (c == '\n' || c == 0x0a || c == 0x0d) {
                buf[*n] = '\0';
                return *n > 0;
            }
            if (*n < len - 1) {
                buf[(*n)++] = (char)c;
            } else {
                buf[*n] = '\0';
                return true;
            }
        }
    }
    return false;
}

int uart_get_cmd()
{
    static char buf[32] = {0};
    static size_t buf_cnt = 0;
    if (uart_read_data(buf, &buf_cnt, sizeof buf, ACK_TIMEOUT_MS)) {
        if(strlen(buf) > 0) {
            int cmd = atoi(buf);
            ESP_LOGI(TAG, "cnt = %d, CMD = %d", buf_cnt, cmd);
            ESP_LOGI(TAG, "RX <- %s, cnt = %d, CMD = %d", buf, buf_cnt, cmd);
            buf_cnt = 0;
            return cmd;
        }
    }
    return (-1);
}
/*
int uart_get_cmd()
{
    char buf[32];

    if (uart_read_data(buf, sizeof buf, ACK_TIMEOUT_MS)) {
        if(strlen(buf) > 0) {
            int cmd = atoi(buf);
            ESP_LOGI(TAG, "RX <- %s", buf);
            return cmd;
        }
    }
    return (-1);
}
*/

void uart_send_data(const void *data_, size_t count)
{    
    uart_flush_input(LINK_UART);
    uart_write_bytes(LINK_UART, data_, count);
}

void uart_send_menu()
{
    uart_send_data(promt_menu, strlen(promt_menu));
    uart_send_data(menu_commands, strlen(menu_commands));
}

void uart_send_request_for_count()
{
    uart_send_data(promt_5, strlen(promt_5));
}

void uart_send_ignored()
{
    uart_send_data(promt_ignored, strlen(promt_ignored));
}

void uart_send_logging_operation_status(bool _started)
{
    const char* s = _started ? promt_started : promt_stopped;
    uart_send_data(s, strlen(s));
}

void uart_send_operation_complete()
{
    uart_send_data(promt_data_passed, strlen(promt_data_passed));
}
