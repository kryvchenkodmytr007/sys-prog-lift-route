#!/bin/sh
set -eu
# Production actors must not import raw RTOS APIs, block, or own wait loops.
cd "$(dirname "$0")/../firmware"
if grep -rnE 'xSemaphore|xQueue|vTaskDelay|TaskNotify|EventGroup|xTimer|HAL_Delay|HAL_.*Poll|while[[:space:]]*\(' App --include='*.c' --exclude=bsp.c --exclude=main.c; then exit 1;fi
if grep -rnE 'FreeRTOS\.h|task\.h|queue\.h|semphr\.h|HAL_Delay' App; then exit 1;fi
echo 'PASS App: QP only, no raw blocking APIs'
echo 'Review synchronous bootstrap, fatal handlers and any loops reachable through the BSP:'
grep -nE 'while[[:space:]]*\(|HAL_(SPI_TransmitReceive|UART_Transmit|ADC_PollForConversion)|for[[:space:]]*\(;;' Platform/*.c Devices/*.c || true
