#include "platform.h"

// Software I2C on the same PB8/PB9 pair. High means released, never driven.
#define SCL GPIO_PIN_8
#define SDA GPIO_PIN_9
void route_bus_init(void)
{
    HAL_I2C_DeInit(&hi2c1);
    HAL_GPIO_WritePin(GPIOB,SCL|SDA,GPIO_PIN_RESET);
    GPIO_InitTypeDef lines={.Pin=SCL|SDA,.Mode=GPIO_MODE_INPUT,
        .Pull=GPIO_PULLUP,.Speed=GPIO_SPEED_FREQ_HIGH};
    HAL_GPIO_Init(GPIOB,&lines);
}
static void gap(void)
{
    uint32_t begin=SysTick->VAL;
    for (;;) {
        uint32_t now=SysTick->VAL;
        uint32_t ticks=begin>=now ? begin-now : begin+SysTick->LOAD+1-now;
        if (ticks>=240) break;
    }
}
static void line(unsigned pin,bool high)
{
    // Input mode is the released state. The output latch always stays low.
    uint32_t mask=pin==SCL ? (1UL<<16) : (1UL<<18);
    if (high) GPIOB->MODER&=~mask;
    else GPIOB->MODER|=mask;
}
bool hold_clock;
static int high_clock(void)
{
    line(SCL,true);
    uint32_t start=HAL_GetTick();
    while (hold_clock || !(GPIOB->IDR&SCL))
        if (HAL_GetTick()-start>=2) return TIMEOUT;
    gap();
    return OK;
}
static int start_bit(void)
{
    line(SDA,true);
    gap();
    if (high_clock() || !(GPIOB->IDR&SDA)) return TIMEOUT;
    line(SDA,false);
    gap();
    line(SCL,false);
    return OK;
}
static void stop_bit(void)
{
    line(SDA,false);
    gap();
    high_clock();
    line(SDA,true);
    gap();
}
static int bit(bool value)
{
    line(SDA,value);
    gap();
    if (high_clock()) return -1;
    int one=(GPIOB->IDR&SDA)!=0;
    line(SCL,false);
    return one;
}
static int put(uint8_t x)
{
    for (unsigned mask=128;mask;mask>>=1)
        if (bit(x&mask)<0) return TIMEOUT;
    int ack=bit(true);
    return ack<0 ? TIMEOUT : ack ? NACK : OK;
}
static int point(uint8_t addr,uint8_t reg)
{
    int rc=start_bit();
    if (!rc) rc=put(addr<<1);
    if (!rc) rc=put(reg);
    return rc;
}
static int fetch(uint8_t addr,uint8_t reg,uint8_t *p,unsigned n)
{
    int rc=point(addr,reg);
    if (!rc) rc=start_bit();
    if (!rc) rc=put((addr<<1)|1);
    for (unsigned i=0;i<n && !rc;i++) {
        uint8_t v=0;
        for (int j=0;j<8;j++) {
            int b=bit(true);
            if (b<0) { rc=TIMEOUT;break; }
            v=(v<<1)|b;
        }
        if (!rc && bit(i+1==n)<0) rc=TIMEOUT;
        if (!rc) p[i]=v;
    }
    stop_bit();
    return rc;
}
static int set(uint8_t addr,uint8_t reg,uint8_t value)
{
    int rc=point(addr,reg);
    if (!rc) rc=put(value);
    stop_bit();
    return rc;
}
const RegisterBus i2c_port={fetch,set};
