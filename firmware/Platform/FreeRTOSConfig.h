#pragma once
#include <stdint.h>

#ifndef HERTZ
#define HERTZ 1000
#endif
#define configENABLE_MPU                       0
#define configUSE_PREEMPTION                   1
#define configUSE_TIME_SLICING                 1
#define configUSE_IDLE_HOOK                    0
#define configUSE_TICK_HOOK                    1
#define configCPU_CLOCK_HZ                     48000000UL
#define configTICK_RATE_HZ                     HERTZ
#define configMAX_PRIORITIES                   8
#define configMINIMAL_STACK_SIZE               112
#define configMAX_TASK_NAME_LEN                12
#define configTICK_TYPE_WIDTH_IN_BITS          TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                0
#define configUSE_MUTEXES                      1
#define configUSE_RECURSIVE_MUTEXES            0
#define configUSE_COUNTING_SEMAPHORES          0
#define configUSE_TIMERS                       0
#define configTIMER_TASK_STACK_DEPTH           configMINIMAL_STACK_SIZE
#define configSUPPORT_STATIC_ALLOCATION        1
#define configKERNEL_PROVIDED_STATIC_MEMORY    1
#ifdef HEAP_TEST
#define configSUPPORT_DYNAMIC_ALLOCATION       1
#define configTOTAL_HEAP_SIZE                  128
#define configUSE_MALLOC_FAILED_HOOK           1
#else
#define configSUPPORT_DYNAMIC_ALLOCATION       0
#define configTOTAL_HEAP_SIZE                  0
#endif
#ifdef GUARD_OFF
#define configCHECK_FOR_STACK_OVERFLOW         0
#else
#define configCHECK_FOR_STACK_OVERFLOW         2
#endif
#define configUSE_TRACE_FACILITY               1
#define configGENERATE_RUN_TIME_STATS          1
#define configUSE_STATS_FORMATTING_FUNCTIONS   0
#define INCLUDE_vTaskDelay                     1
#define INCLUDE_xTaskDelayUntil                1
#define INCLUDE_vTaskSuspend                   1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_xTaskGetSchedulerState         1
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_uxTaskPriorityGet              1

#ifndef __ASSEMBLER__
unsigned stamp(void);
void panic_at(int line);
extern volatile unsigned switches;
#define configASSERT(x) do { if (!(x)) panic_at(__LINE__); } while (0)
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS()
#define portGET_RUN_TIME_COUNTER_VALUE() stamp()
#ifndef PROBE_names
void peak_queue(void const *,unsigned);
#define traceQUEUE_RECEIVE(q) peak_queue(q,(q)->uxMessagesWaiting)
#endif
extern volatile unsigned active_priority;
#define traceTASK_SWITCHED_IN() do { ++switches;active_priority=pxCurrentTCB->uxPriority; } while(0)
#endif
