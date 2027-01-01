// Isolated fault injection. Never linked with the product's state machines.
#include "scope.h"
#include "dispatch.h"
#include "sector.h"
#include "semphr.h"
#include "events.h"

enum { START=Q_USER_SIG, WORK, ALERT, TIMEOUT_EVT, FINISH, REQ, ACK, MEDIUM, NEXT, LATE, PERIOD };
typedef struct { QActive super; QTimeEvt timer; } Actor;
static Actor a[3];
#define LOW (&a[0].super)
#define MID (&a[1].super)
#define HIGH (&a[2].super)
static QEvtPtr queue[3][8];
static StackType_t stacks[3][320];
static QF_MPOOL_EL(Message) pool[1];
static volatile unsigned ready,denied,empty,peak[3],alarm_at,expiry;
static unsigned cycles,origin,replies;
static Range wait,interval;
static unsigned previous,missed;
#define BUS_TEST (CASE==7 || CASE==9 || CASE==10)
#define MUTEX_TEST ((CASE==7 && cycles<32) || CASE==9)
static Medium card={.bus=&spi_port};
static unsigned char block[512];
static StaticSemaphore_t lock_mem;
static SemaphoreHandle_t gate;
static volatile unsigned depth_mark;
static void spin(unsigned us)
{
    unsigned t=stamp();
    while (stamp()-t<us) __NOP();
}
void peak_queue(void const *q,unsigned n)
{
    for (unsigned i=0;i<3;i++)
        if (q==a[i].super.eQueue && n>peak[i]) peak[i]=n;
}
// Diagnostics print only in a single reporting task, outside the intervals.
void enqueue_text(char const *s,unsigned n)
{
    HAL_UART_Transmit(&huart2,(uint8_t *)s,n,100);
}
void deliver_lines(BaseType_t *wake)
{
    static QEvt const job=QEVT_INITIALIZER(WORK);
    static QEvt const alarm=QEVT_INITIALIZER(ALERT);
    static QEvt const expired=QEVT_INITIALIZER(TIMEOUT_EVT);
    if (!ready || --ready) return;
    if (CASE==1 || CASE==4) {
        for (unsigned i=0;i<50;i++) {
            if (CASE==1) { QACTIVE_POST_FROM_ISR(LOW,&job,wake,NULL); }
            else if (!QACTIVE_POST_X_FROM_ISR(LOW,&job,1,wake,NULL)) denied++;
        }
        Message *m;
        Q_NEW_X_FROM_ISR(m,Message,0,WORK);
        if (m) { QACTIVE_POST_FROM_ISR(MID,&m->super,wake,NULL); }
        Q_NEW_X_FROM_ISR(m,Message,0,WORK);
        if (!m) empty++;
    } else if (CASE==6 || CASE==11) {
        alarm_at=stamp();
        QACTIVE_POST_FROM_ISR(HIGH,&alarm,wake,NULL);
        expiry=stamp();
        QACTIVE_POST_FROM_ISR(LOW,&expired,wake,NULL);
    }
}
__attribute__((noinline)) static void use_stack(void)
{
    volatile unsigned words[92];
    for (unsigned i=0;i<92;i++) words[i]=i;
    depth_mark=words[91];
}
static QState idle(Actor * const me,QEvt const * const e);
static QState capture(Actor * const me,QEvt const * const e)
{
    switch (e->sig) {
    case WORK:
        spin(cycles==0?1000:30000);
        POST(LOW,WORK);
        return Q_HANDLED();
    case TIMEOUT_EVT:
        record(&wait,stamp()-expiry);
        POST(LOW,LATE);
        return Q_TRAN(&idle);
    default:return Q_SUPER(&QHsm_top);
    }
}
static unsigned alarm_delay[2],late;
static void probe_bus(void)
{
    GPIOA->BSRR=GPIO_PIN_9;
    if (MUTEX_TEST) configASSERT(xSemaphoreTake(gate,200));
    POST(HIGH,REQ);
    POST(MID,MEDIUM);
    configASSERT(read_sector(&card,64,block)==0);
    GPIOA->BRR=GPIO_PIN_9;
    if (MUTEX_TEST) xSemaphoreGive(gate);
    POST(LOW,NEXT);
}
static QState idle(Actor * const me,QEvt const * const e)
{
    switch (e->sig) {
    case PERIOD: {
        unsigned now=stamp();
        if (previous) {
            unsigned dt=now-previous;
            record(&interval,dt>20000?dt-20000:20000-dt);
            if (dt>=40000) missed+=dt/20000-1;
        }
        previous=now;
        break;
    }
    case START:
        if (CASE==8) {
            if (cycles) record(&wait,stamp()-origin);
            if (cycles++==32) {
                say("DONE hz=%u MS1=%u n=%u us=%u/%u/%u",HERTZ,MS(1),wait.n,wait.lo,wait.sum/wait.n,wait.hi);
            } else {
                origin=stamp();QTimeEvt_rearm(&me->timer,MS(1));
            }
        }
        if (CASE==1 || CASE==4) ready=2;
        if (CASE==2) {
            Message *p=event(REQ);
            post(LOW,p);
            post(LOW,event(REQ));
        }
        if (CASE==3) {
            use_stack();
            POST(HIGH,WORK);
        }
        if (CASE==5) {
            stats_reset();
            origin=stamp();
            POST(LOW,MEDIUM);
            POST(HIGH,WORK);
        }
        if (CASE==6 || CASE==11) {
            ready=5;
            POST(LOW,WORK);
            POST(HIGH,WORK);
            return Q_TRAN(&capture);
        }
        if (BUS_TEST) probe_bus();
        break;
    case WORK:
        if (CASE==4 && me==a && ++cycles==7)
            say("DONE served=%u dropped=%u peak=%u pool_low=%u refused=%u",cycles,denied,peak[0],QF_getPoolMin(1),empty);
        if (CASE==5 && me==a+2) {
            cycles++;
            if (stamp()-origin<250000) { POST(HIGH,WORK); }
            else {
                unsigned us=stamp()-origin;
                task_report();
                say("DONE self=%u us=%u low_runs=%u",cycles,us,replies);
            }
        }
        if (CASE==6 && me==a+2 && cycles) spin(30000);
        break;
    case ALERT:alarm_delay[cycles]=stamp()-alarm_at;break;
    case LATE:
        // Completion belongs to an expired generation. No result is committed.
        late++;
        say("RTC split=%u alert_us=%u abort_us=%u ignored=%u",!cycles,alarm_delay[cycles],wait.hi,late);
        wait=(Range){0};
        if (!cycles++) { POST(LOW,START); }
        else say("DONE accepted=%u",replies);
        break;
    case MEDIUM:
        if (CASE==5) replies++;
        else spin(15000);
        break;
    case REQ:
        if (me==a+2) {
            origin=stamp();
            GPIOA->BSRR=GPIO_PIN_10;
            if (MUTEX_TEST) {
                configASSERT(xSemaphoreTake(gate,250));
                depth_mark=block[0];
                record(&wait,stamp()-origin);
                GPIOA->BRR=GPIO_PIN_10;
                xSemaphoreGive(gate);
            } else { POST(LOW,REQ); }
        } else {
            depth_mark=block[0];
            POST(HIGH,ACK);
        }
        break;
    case ACK:
        record(&wait,stamp()-origin);
        GPIOA->BRR=GPIO_PIN_10;
        break;
    case NEXT:
        if (CASE==9 || CASE==10) {
            if (++cycles<32) QTimeEvt_rearm(&a[0].timer,3);
            else {
                say("SPI mutex=%u n=%u us=%u/%u/%u peak_high=%u",CASE==9,wait.n,wait.lo,wait.sum/wait.n,wait.hi,peak[2]);
                say("DONE intervals=%u jitter_us=%u late_slots=%u",interval.n,interval.hi,missed);
            }
            break;
        }
        if (!(++cycles%32)) {
            say("SPI mutex=%u n=%u us=%u/%u/%u peak_high=%u",cycles==32,wait.n,wait.lo,wait.sum/wait.n,wait.hi,peak[2]);
            wait=(Range){0};
        }
        if (cycles<64) QTimeEvt_rearm(&a[0].timer,3);
        else say("DONE transactions=%u",cycles);
        break;
    default:return Q_SUPER(&QHsm_top);
    }
    return Q_HANDLED();
}
static QState boot(Actor * const me,void const *p)
{
    (void)p;
    if (me==a) QTimeEvt_armX(&me->timer,10,0);
    if ((CASE==9 || CASE==10) && me==a+2) QTimeEvt_armX(&me->timer,2,20);
    return Q_TRAN(&idle);
}
void run_bench(void)
{
    scope_init();
    if (BUS_TEST) {
        configASSERT(!journal_port_init() && !mount_card(&card));
        gate=xSemaphoreCreateMutexStatic(&lock_mem);
    }
    QF_init();
    QF_poolInit(pool,sizeof pool,sizeof pool[0]);
    static char const *const names[]={"logbook","medium","sensor"};
    for (unsigned i=0;i<3;i++) {
        QActive *obj=&a[i].super;
        QActive_ctor(obj,Q_STATE_CAST(&boot));
        QTimeEvt_ctorX(&a[i].timer,obj,i==2?PERIOD:START,0);
        QActive_setAttr(obj,TASK_NAME_ATTR,(void *)names[i]);
        unsigned guard=CASE==3 && !i?224:0;
        QActive_start(obj,i==2?4:i+1,queue[i],8,stacks[i]+guard,4*(320-guard),NULL);
    }
    say("BOOT QP fault %u",CASE);
    QF_run();
}
