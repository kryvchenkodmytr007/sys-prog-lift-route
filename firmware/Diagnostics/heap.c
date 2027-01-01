#include "scope.h"
#include "dispatch.h"
static void worker(void *arg)
{
    (void)arg;
    for (;;) vTaskDelay(1000);
}
void run_bench(void)
{
    scope_init();
    say("BOOT heap=%u need_stack_bytes=1024",configTOTAL_HEAP_SIZE);
    BaseType_t ok=xTaskCreate(worker,"test",256,NULL,1,NULL);
    say("CREATE result=%d",ok);
    for (;;) {}
}
