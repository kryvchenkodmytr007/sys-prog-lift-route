#pragma once
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
void dispatch_init(void);
void lock_output(void);
void unlock_output(void);
void wake_console(void);
void task_report(void);
void stats_reset(void);
void run_dispatch(void);
unsigned busy_time(void);
extern TaskHandle_t terminal;
extern volatile unsigned kernel_active;
