#include "scope.h"
#include "dispatch.h"
#include "sector.h"

static TaskHandle_t high,medium;
static SemaphoreHandle_t gate,mutex,binary;
static StaticSemaphore_t mutex_mem,binary_mem;
static volatile unsigned mode,trigger,t0;
static volatile bool armed;
static Range result;
static Medium card={.bus=&spi_port};
static uint8_t sector[512];

void test_irq(void)
{
    if (!armed) return;
    armed=false;
    BaseType_t woken=pdFALSE;
    GPIOA->BSRR=GPIO_PIN_10;
    t0=stamp();
    vTaskNotifyGiveFromISR(high,&woken);
    portYIELD_FROM_ISR(woken);
}
static void spin(unsigned ms)
{
    unsigned now=HAL_GetTick();
    while (HAL_GetTick()-now<ms) __NOP();
}
static void competitor(void *p)
{
    (void)p;
    for (;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        spin(15);
    }
}
static void urgent(void *p)
{
    (void)p;
    for (;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        unsigned t1=stamp();
        if (mode<2) {
            GPIOA->BSRR=GPIO_PIN_4;
            record(&result,t1-t0);
            GPIOA->BRR=GPIO_PIN_4|GPIO_PIN_10;
        } else if (mode==2) {
            GPIOA->BSRR=GPIO_PIN_10;
            configASSERT(xSemaphoreTake(gate,250));
            record(&result,stamp()-t1);
            GPIOA->BRR=GPIO_PIN_10;
            xSemaphoreGive(gate);
        } else spin(250);
        trigger++;
    }
}
static void print_range(const char *name)
{
    say("%s n=%u us=%u/%u/%u",name,result.n,result.lo,result.sum/result.n,result.hi);
    result=(Range){0};
}
static void trials(void *arg)
{
    (void)arg;
    static uint8_t storage[16];
    static StaticQueue_t queue_mem;
    QueueHandle_t box=xQueueCreateStatic(4,4,storage,&queue_mem);
    vTaskDelay(10);
    for (int i=0;i<32;i++) {
        GPIOA->BSRR=GPIO_PIN_10;
        t0=stamp();xTaskNotifyGive(high);
        vTaskDelay(2);
    }
    print_range("SWITCH");
    mode=1;
    for (int i=0;i<32;i++) {
        armed=true;
        vTaskDelay(3);
    }
    print_range("ISR");
    mode=2;
    for (unsigned pass=0;pass<2;pass++) {
        gate=pass ? binary : mutex;
        for (unsigned i=0;i<32;i++) {
            configASSERT(xSemaphoreTake(gate,20));
            GPIOA->BSRR=GPIO_PIN_9;
            xTaskNotifyGive(high);
            unsigned priority=uxTaskPriorityGet(NULL);
            xTaskNotifyGive(medium);
            configASSERT(read_sector(&card,64,sector)==0);
            GPIOA->BRR=GPIO_PIN_9;
            xSemaphoreGive(gate);
            vTaskDelay(3);
            if (!i) say("HOLDER priority=%u",priority);
        }
        print_range(pass?"BINARY":"MUTEX");
    }
    unsigned discarded=0;
    for (unsigned value=0;value<100;value++)
        if (xQueueSend(box,&value,0)!=pdPASS) discarded++;
    unsigned start=stamp();
    int timeout=xQueueSend(box,&discarded,5);
    say("QUEUE used=%u rejected=%u result=%d wait_us=%u",uxQueueMessagesWaiting(box),discarded,timeout,stamp()-start);
    mode=3;
    stats_reset();
    xTaskNotifyGive(high);
    task_report();
    say("DONE wakes=%u",trigger);
    for (;;) vTaskDelay(5000);
}
void run_bench(void)
{
    scope_init();
    dispatch_init();
    configASSERT(!journal_port_init() && !mount_card(&card));
    mutex=xSemaphoreCreateMutexStatic(&mutex_mem);
    binary=xSemaphoreCreateBinaryStatic(&binary_mem);
    configASSERT(mutex && binary);
    xSemaphoreGive(binary);
    static StaticTask_t tcb[3];
    static StackType_t stacks[3][260];
    high=xTaskCreateStatic(urgent,"urgent",260,NULL,4,stacks[0],tcb);
    medium=xTaskCreateStatic(competitor,"medium",260,NULL,2,stacks[1],tcb+1);
    xTaskCreateStatic(trials,"low",260,NULL,1,stacks[2],tcb+2);
    say("BOOT RTOS bounds");
    run_dispatch();
}
