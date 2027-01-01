#include "scope.h"
#include "dispatch.h"

volatile unsigned switches,kernel_active;
static unsigned began,prior_idle,prior_switches;
static TaskStatus_t snapshot[8];
static unsigned prior[8];
static Range tick_time;
static volatile unsigned hooks;

static _Noreturn void halt(const char *reason,int line)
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
void Q_onError(const char *module,int id) { halt(module,id); }
void QF_onStartup(void)
{
    // TIM14 is not clocked. Only its spare vector is used as a software IRQ.
    NVIC_SetPriority(TIM14_IRQn,3);
    NVIC_EnableIRQ(TIM14_IRQn);
}
void QF_onCleanup(void) {}
void vApplicationTickHook(void)
{
    hooks++;
    BaseType_t woken=pdFALSE;
#ifndef PROBE_names
    extern void deliver_lines(BaseType_t *);
    deliver_lines(&woken);
#endif
    QTIMEEVT_TICK_FROM_ISR(0U,&woken,NULL);
    portYIELD_FROM_ISR(woken);
}
void vPortSetupTimerInterrupt(void)
{
    // Keep the original HAL 1 ms clock even for the divided 100 Hz diagnostic.
    kernel_active=1;
}
// On the simulation target a SysTick can arrive inside a masked section.
// Defer QP and scheduler access until the next open tick, retaining HAL time.
volatile unsigned active_priority;
static volatile unsigned char inside[configMAX_PRIORITIES];
static volatile unsigned delayed,masked,divider,wrapped;
void __real_vPortEnterCritical(void);
void __real_vPortExitCritical(void);
void __wrap_vPortEnterCritical(void)
{
    if (kernel_active) ++inside[active_priority];
    __real_vPortEnterCritical();
}
void __wrap_vPortExitCritical(void)
{
    __real_vPortExitCritical();
    if (kernel_active && inside[active_priority]) {
        if (!--inside[active_priority] && divider>=1000/HERTZ)
            NVIC_SetPendingIRQ(TIM14_IRQn);
    }
}
static void service(void);
void TIM14_IRQHandler(void)
{
    if (!inside[active_priority]) service();
}
void board_tick(void)
{
    probe_tick();
    if (!kernel_active) return;
    divider++;
    if (inside[active_priority]) { delayed++;if (__get_PRIMASK()) masked++;return; }
    service();
}
static void service(void)
{
    extern void kernel_tick(void);
    while (divider>=1000/HERTZ) {
        divider-=1000/HERTZ;
        unsigned start=stamp();
        kernel_tick();
        unsigned dt=stamp()-start;
        // SysTick at equal priority cannot update HAL within this ISR.
        if (dt>UINT32_MAX-1000) { dt+=1000;wrapped++; }
        record(&tick_time,dt);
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
    say("DEFER ticks=%u masked=%u wraps=%u",delayed,masked,wrapped);
    say("TASKS END msp=%u heap=0",depth());
}
