#include "scope.h"
#include "dispatch.h"
#include <stdarg.h>
Timing timing[NJOBS];
volatile unsigned lost,ore;
extern uint32_t _estack;
#define WATER 0x4eedc0deu
unsigned stamp(void)
{
    unsigned ms,v;
    do {
        ms=HAL_GetTick();
        v=SysTick->VAL;
    } while(ms!=HAL_GetTick());
    return ms*1000+(47999-v)/48;
}
void probe_tick(void) {}
void scope_init(void)
{
    GPIO_InitTypeDef outputs={.Mode=GPIO_MODE_OUTPUT_PP,.Pin=GPIO_PIN_4|GPIO_PIN_9|GPIO_PIN_10};
    HAL_GPIO_Init(GPIOA,&outputs);
    outputs.Pin=GPIO_PIN_0;
    HAL_GPIO_Init(GPIOB,&outputs);
    HAL_NVIC_SetPriority(USART2_IRQn,2,0);
    HAL_NVIC_EnableIRQ(USART2_IRQn);

    for (volatile uint32_t *p=(uint32_t *)((uintptr_t)&_estack-1536);(uintptr_t)p+100<__get_MSP();++p) *p=WATER;
}
unsigned depth(void)
{
    volatile uint32_t *p=(uint32_t *)((uintptr_t)&_estack-1536);
    while ((uintptr_t)p<(uintptr_t)&_estack && *p==WATER) ++p;
    return (uintptr_t)&_estack-(uintptr_t)p;
}
void record(Range *r,unsigned v)
{
    if (!r->n || v<r->lo) r->lo=v;
    if (v>r->hi) r->hi=v;
    r->n++;r->sum+=v;
}
void release_job(int job,unsigned us,unsigned period)
{
    Timing *t=timing+job;
    if (t->last) {
        unsigned dt=us-t->last;
        unsigned j=dt>period ? dt-period : period-dt;
        record(&t->jitter,j);
        t->bin[j<100?0:j<500?1:j<1000?2:j<10000?3:4]++;
    }
    t->last=us;
}
static char *number(char *p,unsigned v)
{
    if (v>=10) p=number(p,v/10);
    *p++='0'+v%10;
    return p;
}
void say(const char *fmt,...)
{
    va_list args;
    va_start(args,fmt);
    char buf[176],*p=buf;
    while (*fmt && p<buf+sizeof buf-14) {
        if (*fmt!='%') *p++=*fmt++;
        else {
            ++fmt;
            if (*fmt=='s') {
                const char *s=va_arg(args,const char *);
                while (*s && p<buf+sizeof buf-3) *p++=*s++;
            } else if (*fmt=='d') {
                int v=va_arg(args,int);
                if (v<0) *p++='-';
                p=number(p,v<0?0u-(unsigned)v:(unsigned)v);
            } else p=number(p,va_arg(args,unsigned));
            ++fmt;
        }
    }
    va_end(args);
    *p++='\r';*p++='\n';
#ifndef PROBE_names
    extern void enqueue_text(const char *,unsigned);
    if (kernel_active) { enqueue_text(buf,p-buf);return; }
#endif
    // Only cold start or a fatal hook reaches this branch.
    HAL_UART_Transmit(&huart2,(uint8_t *)buf,p-buf,50);
}
static void show(const char *label,Range *r)
{
    say("%s n=%u us=%u/%u/%u",label,r->n,r->lo,r->n?r->sum/r->n:0,r->hi);
}
void trace_report(void)
{
    static const char *const names[]={"INPUT","IMU","AIR","FSM","SD","RX","LED","LOOP","REF","CMD"};
    for (unsigned i=0;i<NJOBS;++i) {
        Timing *t=timing+i;
        show(names[i],&t->runtime);
        if (t->jitter.n) {
            show("JITTER",&t->jitter);
            say("MISS=%u bins=%u/%u/%u/%u/%u",t->miss,t->bin[0],t->bin[1],t->bin[2],t->bin[3],t->bin[4]);
        }
    }
}
