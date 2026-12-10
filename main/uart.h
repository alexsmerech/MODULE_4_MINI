#pragma once
#include "driver/uart.h"
#include "driver/gpio.h"

#define LINK_UART      UART_NUM_1
#define LINK_RX_BUF_SIZE    256
#define LINK_TX_BUF_SIZE    256

typedef enum {
    SHOW_MENU,
    CHECK_TIME,
    CHECK_FLASH,
    START_LOG,
    STOP_LOG,
    SHOW_LOG
} COMMAND_COM;

int uart_get_cmd();
void uart_send_menu();
void uart_send_ignored();
void uart_send_request_for_count();
void uart_send_logging_operation_status(bool _started);
void uart_send_operation_complete();
void uart_send_data(const void *cmd, size_t count);
