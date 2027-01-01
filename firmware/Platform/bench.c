#include "events.h"
#include "scope.h"
#include "meters.h"
#include "archive.h"
#include "dispatch.h"
#include "source.h"
#include <string.h>

static Barometer bar={.bus=&i2c_port,.address=0x77};
static Inertial imu={.bus=&i2c_port,.address=0x68};
static int b,m;
static QActive *const *const registered[]={&logbook,&console,&sensors,&panel};
static const char *const names[]={"logbook","console","sensors","panel"};
static unsigned char peaks[4];
static unsigned const lengths[]={8,24,10,6};
static QF_MPOOL_EL(Message) pool[22];
static QEvtPtr slots[48];
static StackType_t arena[196+284+224+168];
static unsigned const words[]={196,284,224,168};
unsigned clock_ms(void) { return HAL_GetTick(); }
char const *source_id(void) { return SOURCE; }
void led(void) { HAL_GPIO_TogglePin(GPIOA,GPIO_PIN_5); }
void pin_request(void) { GPIOA->BSRR=GPIO_PIN_10; }
void pin_accept(void)
{
    GPIOA->BSRR=GPIO_PIN_4;
    GPIOA->BRR=GPIO_PIN_10|GPIO_PIN_4;
}
int read_input(uint16_t *code,bool *key)
{
    *key=reference_down();
    return sample_floor(code);
}
void change_bus(int cmd)
{
    extern bool hold_clock;
    if (cmd==1) bar.address=0x76;
    if (cmd==2) imu.address=0x69;
    if (cmd==3) hold_clock=true;
    if (!cmd) { hold_clock=false;imu.address=0x68;bar.address=0x77; }
}
int poll_inertia(int *mg,int *motion)
{
    Motion axes;
    GPIOB->BSRR=GPIO_PIN_0;
    if (m) m=imu_open(&imu);
    if (!m) m=imu_read(&imu,&axes);
    GPIOB->BRR=GPIO_PIN_0;
    if (!m) {
        *mg=axes.mg[2];
        *motion=vibration(*mg,axes.dps10[2]);
    }
    return m;
}
int poll_pressure(unsigned phase,int *pa)
{
    Air a;
    if (!phase) {
        if (b) b=bar_open(&bar);
        if (!b) b=bar_temperature(&bar);
    } else if (phase==1) b=bar_pressure(&bar);
    else {
        b=bar_finish(&bar,&a);
        if (!b) *pa=a.pa;
    }
    return b;
}
bool transmit(char c)
{
    if (!(USART2->ISR & USART_ISR_TXE_TXFNF)) return false;
    USART2->TDR=(unsigned char)c;
    return true;
}
void USART2_IRQHandler(void)
{
    static char data[16];
    static unsigned used;
    if (USART2->ISR & USART_ISR_ORE) {
        USART2->ICR=USART_ICR_ORECF;
        ore++;
    }
    if (!(USART2->ISR & USART_ISR_RXNE_RXFNE)) return;
    unsigned c=USART2->RDR;
    if (c!='\n' && c!='\r') {
        if (used<15) data[used++]=c;
        else lost++;
        return;
    }
    if (!used) return;
    unsigned start=stamp();
    Message *p;
    BaseType_t woken=pdFALSE;
    Q_NEW_X_FROM_ISR(p,Message,5,LINE);
    if (p) {
        p->at=start;
        data[used]=0;
        memcpy(p->text,data,used+1);
        if (!QACTIVE_POST_X_FROM_ISR(console,&p->super,4,&woken,NULL)) lost+=used+1;
    } else lost+=used+1;
    used=0;
    portYIELD_FROM_ISR(woken);
}
void peak_queue(void const *queue,unsigned n)
{
    for (unsigned i=0;i<4;i++)
        if ((*registered[i])->eQueue==queue && n>peaks[i]) peaks[i]=n;
}
void queues(void)
{
    for (unsigned i=0;i<4;i++) say("QUEUE %s max_used=%u/%u",names[i],peaks[i],lengths[i]);
    say("POOL min_free=%u/%u now=%u block=%u lost=%u ore=%u",QF_getPoolMin(1),
        Q_DIM(pool),QF_getPoolFree(1),sizeof(pool[0]),lost,ore);
}
void run_bench(void)
{
    int a=floor_input_init(),s=journal_port_init();
    route_bus_init();
    scope_init();
    say("BOOT LiftRoute QP %s Hz=%u",SOURCE,HAL_RCC_GetSysClockFreq());
    b=bar_open(&bar);m=imu_open(&imu);
    say("SENSORS ms=%u BMP=%d MPU=%d ADC=%d",clock_ms(),b,m,a);
    Route boot={0};
    if (!s) s=restore(&boot);
    say("READY ms=%u SD=%d last=%u",clock_ms(),s,boot.seq);
    HAL_ADC_Start(&floor_adc);
    QF_init();
    QF_poolInit(pool,sizeof pool,sizeof pool[0]);
    actors_init(&boot);
    unsigned stack=0,pos=0;
    for (unsigned i=0;i<4;i++) {
        QActive *a=*registered[i];
        QActive_setAttr(a,TASK_NAME_ATTR,names[i]);
        QActive_start(a,i+1,slots+pos,lengths[i],arena+stack,4*words[i],NULL);
        pos+=lengths[i];
        stack+=words[i];
    }
    __HAL_UART_ENABLE_IT(&huart2,UART_IT_RXNE);
    QF_run();
}
