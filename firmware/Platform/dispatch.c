#include "scope.h"
#include "dispatch.h"

volatile unsigned switches,kernel_active;
static unsigned began,prior_idle,prior_switches;
static SemaphoreHandle_t output;
static StaticSemaphore_t output_mem;
static TaskStatus_t snapshot[8];
static unsigned prior[8];
TaskHandle_t terminal;
static Range tick_time;
static volatile unsigned hooks;

static void halt(const char *reason,int line)
{
    __disable_irq();
    kernel_active=0;
    while (!(USART2->ISR&USART_ISR_TXE_TXFNF)) {}
    say("FATAL %s at=%d",reason,line);
    for (;;) {}
}
void panic_at(int line) { halt("ASSERT",line); }
void vApplicationStackOverflowHook(TaskHandle_t task,char *name)
{
    (void)task;
    halt(name,-1);
}
void vApplicationMallocFailedHook(void) { halt("HEAP",0); }
void dispatch_init(void)
{
    output=xSemaphoreCreateMutexStatic(&output_mem);
    configASSERT(output);
}
void lock_output(void)
{
    if (kernel_active)
        configASSERT(xSemaphoreTake(output,pdMS_TO_TICKS(200))==pdTRUE);
}
void unlock_output(void)
{
    if (kernel_active) configASSERT(xSemaphoreGive(output));
}
void wake_console(void)
{
    if (!terminal || !kernel_active) return;
    BaseType_t woken=pdFALSE;
    vTaskNotifyGiveFromISR(terminal,&woken);
    portYIELD_FROM_ISR(woken);
}
void vApplicationTickHook(void)
{
    hooks++;
#ifdef PROBE_bounds
    extern void test_irq(void);
    test_irq();
#endif
}
void vPortSetupTimerInterrupt(void)
{
    // Keep the original HAL 1 ms clock even for the divided 100 Hz diagnostic.
    kernel_active=1;
}
void board_tick(void)
{
    static unsigned divider;
    extern void kernel_tick(void);
    probe_tick();
    if (!kernel_active) return;
    if (++divider>=1000/HERTZ) {
        divider=0;
        unsigned start=stamp();
        kernel_tick();
        record(&tick_time,stamp()-start);
    }
}
static unsigned sample(void)
{
    return uxTaskGetSystemState(snapshot,8,NULL);
}
void stats_reset(void)
{
    unsigned n=sample();
    for (unsigned i=0;i<n;i++) {
        TaskStatus_t *s=snapshot+i;
        if (s->xTaskNumber<8) prior[s->xTaskNumber]=s->ulRunTimeCounter;
        if (s->xHandle==xTaskGetIdleTaskHandle()) prior_idle=s->ulRunTimeCounter;
    }
    taskENTER_CRITICAL();
    began=stamp();prior_switches=switches;
    tick_time=(Range){0};
    taskEXIT_CRITICAL();
}
unsigned busy_time(void)
{
    unsigned n=sample();
    for (unsigned i=0;i<n;i++) if (snapshot[i].xHandle==xTaskGetIdleTaskHandle())
        return stamp()-began-(snapshot[i].ulRunTimeCounter-prior_idle);
    return 0;
}
void task_report(void)
{
    unsigned n=sample(),dt=stamp()-began;
    Range ticks=tick_time;
    say("KERNEL hz=%u elapsed_us=%u switches=%u tick_n=%u tick_us=%u/%u/%u",HERTZ,dt,switches-prior_switches,ticks.n,ticks.lo,ticks.n?ticks.sum/ticks.n:0,ticks.hi);
    for (unsigned i=0;i<n;i++) {
        TaskStatus_t *s=snapshot+i;
        unsigned us=s->ulRunTimeCounter-(s->xTaskNumber<8?prior[s->xTaskNumber]:0);
        say("TASK %s p=%u cpu_us=%u free_B=%u",s->pcTaskName,s->uxCurrentPriority,us,s->usStackHighWaterMark*4u);
    }
    say("TASKS END msp=%u heap=0",depth());
}
void run_dispatch(void)
{
    vTaskStartScheduler();
    panic_at(__LINE__);
}
