#pragma once
#include "qpc.h"
void task_report(void);
void stats_reset(void);
unsigned busy_time(void);
extern volatile unsigned kernel_active;
