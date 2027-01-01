#include "scope.h"
#include "dispatch.h"
#ifndef DEPTH
#define DEPTH 64
#endif
// Only the upper DEPTH words are advertised to the kernel.
// Lower words keep the controlled excursion within one reserved array.
static StackType_t protected_stack[256+DEPTH];
static StaticTask_t tcb;
static void excursion(void *arg)
{
    (void)arg;
    volatile uint8_t buffer[320];
    for (unsigned i=0;i<sizeof buffer;i++) buffer[i]=i;
    vTaskDelay(10);
    say("RESUMED used_guard=%u remaining=%u last=%u",
        protected_stack[255]!=0x78787878,uxTaskGetStackHighWaterMark(NULL)*4u,buffer[319]);
    for (;;) vTaskDelay(5000);
}
void run_bench(void)
{
    scope_init();
    dispatch_init();
    protected_stack[255]=0x78787878;
    say("BOOT stack_B=%u check=%u",4*DEPTH,configCHECK_FOR_STACK_OVERFLOW);
    xTaskCreateStatic(excursion,"STACK",DEPTH,NULL,2,protected_stack+256,&tcb);
    run_dispatch();
}
