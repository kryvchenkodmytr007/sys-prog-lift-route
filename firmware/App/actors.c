#include "events.h"
#include <string.h>

typedef struct {
    QActive super;
    QTimeEvt tick,beat;
    Levels keys;
    unsigned requested;
} Panel;
typedef struct {
    QActive super;
    QTimeEvt tick,phase;
    Route route;
    Levels air;
    int b,m,pa,height,mg,motion;
    unsigned origin,scenario,step,cost,bad,count;
} Sensors;
typedef struct {
    QActive super;
    QTimeEvt press;
    unsigned start,seed;
    Leg leg;
} Logbook;
typedef struct {
    QActive super;
    unsigned mode,origin,writes,seq,errors;
    int s;
    unsigned head,tail;
    char tx[1720];
} Console;
static Panel keys;
static Sensors meter;
static Logbook book;
static Console port;
QActive *const panel=&keys.super;
QActive *const sensors=&meter.super;
QActive *const console=&port.super;
QActive *const logbook=&book.super;

#define STATE(name,T) static QState name(T * const me,QEvt const * const e)
#define INIT(name,T,dest) static QState name(T * const me,void const *p) \
    { (void)p;return Q_TRAN(&dest); }
#define DATA ((Message const *)e)
#define PARENT(state) return Q_SUPER(&state)
#define DONE return Q_HANDLED()

STATE(held,Panel);
STATE(free_key,Panel);
STATE(polling,Panel)
{
    switch (e->sig) {
    case TEST_KEY:me->requested=DATA->at;DONE;
    case BEAT: {
        unsigned t=stamp();
        release_job(BEACON,t,1000000);
        led();
        POST(sensors,BEAT);
        record(&timing[BEACON].runtime,stamp()-t);
        DONE;
    }
    case SAMPLE: {
        unsigned t=stamp();
        release_job(INPUT,t,10000);
        uint16_t adc;
        bool down;
        int pitch=me->keys.pitch;
        bool old=me->keys.down;
        if (read_input(&adc,&down)) value(console,FAULT,2,2);
        else {
            bool pressed=controls(&me->keys,adc,down || me->requested);
            if (pitch!=me->keys.pitch) value(sensors,PITCH,me->keys.pitch,0);
            if (pressed) {
                unsigned dt=0;
                if (me->requested) {
                    pin_accept();dt=stamp()-me->requested;me->requested=0;
                    record(&timing[RESPONSE].runtime,dt);
                }
                value(sensors,ZERO,dt,0);
            }
        }
        record(&timing[INPUT].runtime,stamp()-t);
        if (old!=me->keys.down) {
            if (old) return Q_TRAN(&free_key);
            return Q_TRAN(&held);
        }
        DONE;
    }
    default:PARENT(QHsm_top);
    }
}
STATE(held,Panel)
{
    if(e->sig==TEST_KEY) { DONE; }
    PARENT(polling);
}
STATE(free_key,Panel) { (void)e;PARENT(polling); }
STATE(panel_boot,Panel)
{
    (void)e;
    QTimeEvt_armX(&me->tick,MS(10),MS(10));
    QTimeEvt_armX(&me->beat,MS(10),MS(1000));
    return Q_TRAN(&free_key);
}

STATE(waiting,Logbook);
STATE(writing,Logbook);
STATE(disk,Logbook)
{
    switch(e->sig) {
    case RESET_PROFILE:me->seed=27;DONE;
    case EXPORT:
        for (unsigned i=0;i<8;i++) {
            Leg const *l=entry(i);
            if (intact(l)) {
                Message *r=event(ROW);
                r->leg=*l;post(console,r);
            }
        }
        POST(console,LAST);
        DONE;
    default:PARENT(QHsm_top);
    }
}
STATE(waiting,Logbook)
{
    if (e->sig==SAVE) {
        me->leg=DATA->leg;
        me->start=stamp();
        begin_io(&me->leg);
        if (DATA->at>=2) {
            me->seed=me->seed*1664525u+1013904223u;
            QTimeEvt_rearm(&me->press,MS(2+(me->seed>>16)%20));
        }
        POST(logbook,NEXT_BYTE);
        return Q_TRAN(&writing);
    }
    PARENT(disk);
}
STATE(writing,Logbook)
{
    switch (e->sig) {
    case PRESS: {
        Message *p=event(TEST_KEY);
        pin_request();p->at=stamp();post(panel,p);
        DONE;
    }
    case NEXT_BYTE: {
        int rc=io_step();
        if (rc<0) { POST(logbook,NEXT_BYTE);DONE; }
        unsigned dt=stamp()-me->start;
        record(&timing[COMMIT].runtime,dt);
        Message *r=event(SAVED);
        r->leg=me->leg;
        r->leg.crc=rc;
        r->at=dt;
        post(console,r);
        return Q_TRAN(&waiting);
    }
    case SAVE:value(console,FAULT,3,1);DONE;
    default:PARENT(disk);
    }
}
INIT(disk_boot,Logbook,waiting)

STATE(level,Sensors);
STATE(ascending,Sensors);
STATE(descending,Sensors);
STATE(moving,Sensors);
STATE(fault,Sensors);
static void reading(Sensors *me,unsigned sig)
{
    Message *p=event(sig);
    p->x=me->route.mode;p->y=me->height;p->z=me->pa;
    p->u=me->route.ref;p->v=me->mg;p->w=me->air.pitch;
    p->at=me->b+16*me->m+256*me->motion;
    post(console,p);
}
static void pressure(Sensors *me)
{
    unsigned t=stamp();
    int old=me->b;
    if (!me->step) release_job(AMBIENT,t,100000);
    me->b=poll_pressure(me->step,&me->pa);
    me->cost+=stamp()-t;
    if (me->b!=old) value(console,FAULT,0,me->b);
    if (me->b || ++me->step==3) {
        me->step=0;
        record(&timing[AMBIENT].runtime,me->cost);
        me->cost=0;
        if (me->b || me->m) return;
        t=stamp();
        release_job(PROCESS,t,100000);
        int pa=me->pa;
        unsigned dt=clock_ms()-me->origin;
        if (me->scenario>=2 && dt>=1000 &&
            !(((dt-1000)/(me->scenario==2?30000:4300))%2)) pa-=72;
        me->height=smooth_air(&me->air,pa);
        Leg l;
        bool done=observe(&me->route,clock_ms(),me->height,me->air.pitch,me->motion,&l);
        record(&timing[PROCESS].runtime,stamp()-t);
        if (done) {
            Message *p=event(SAVE);
            p->leg=l;p->at=me->scenario;post(logbook,p);
        }
    } else QTimeEvt_rearm(&me->phase,MS(8));
}
STATE(tracking,Sensors)
{
    switch(e->sig) {
    case PITCH:me->air.pitch=DATA->x;DONE;
    case RESET_PROFILE:
        me->origin=DATA->y;me->scenario=DATA->x;
        me->air.zero=me->air.pa=0;
        reference(&me->route);
        me->bad=0;
        return Q_TRAN(&level);
    case ZERO:
        me->air.zero=me->air.pa;
        reference(&me->route);
        { Message *p=event(KEYED);
          p->x=me->route.ref;p->y=me->air.zero;p->z=DATA->x;post(console,p); }
        return Q_TRAN(&level);
    case CHANGE:change_bus(DATA->x);DONE;
    case BEAT:reading(me,BEAT);DONE;
    case QUERY:reading(me,REPORT);DONE;
    case SENSE: {
        unsigned t=stamp();
        release_job(INERTIA,t,20000);
        int old=me->m;
        me->m=poll_inertia(&me->mg,&me->motion);
        if (me->m!=old) value(console,FAULT,1,me->m);
        unsigned dt=clock_ms()-me->origin;
        if (me->scenario>=2 && dt>=1000 &&
            (dt-1000)%(me->scenario==2?30000:4300)<360) me->motion=1;
        record(&timing[INERTIA].runtime,stamp()-t);
        if (!(me->count++%5) && !me->step) { POST(sensors,PHASE); }
        break;
    }
    case PHASE:pressure(me);break;
    default:PARENT(QHsm_top);
    }
    if (me->b || me->m) {
        unavailable(&me->route);
        bool trial=(me->b && e->sig==PHASE) || (me->m && e->sig==SENSE);
        if (trial && me->bad<3 && ++me->bad==3) {
            value(console,FAULT,4,1);
            return Q_TRAN(&fault);
        }
        DONE;
    }
    if (me->bad>=3) value(console,FAULT,4,0);
    me->bad=0;
    if (e->sig==SENSE && me->route.mode!=LOST) { DONE; }
    if (me->route.mode==ASCEND) return Q_TRAN(&ascending);
    if (me->route.mode==DESCEND) return Q_TRAN(&descending);
    if (me->route.mode==STOPPED || me->route.mode==LOST) return Q_TRAN(&level);
    DONE;
}
STATE(level,Sensors) { (void)e;PARENT(tracking); }
STATE(moving,Sensors) { (void)e;PARENT(tracking); }
STATE(ascending,Sensors) { (void)e;PARENT(moving); }
STATE(descending,Sensors) { (void)e;PARENT(moving); }
STATE(fault,Sensors)
{
    if (e->sig==ZERO) { DONE; }
    PARENT(tracking);
}
STATE(sensor_boot,Sensors)
{
    (void)e;
    QTimeEvt_armX(&me->tick,MS(10),MS(20));
    
    return Q_TRAN(&level);
}

// One reply per dispatch. TX continuations go before later requests.
// Input may continue to arrive, but it cannot interleave two replies.
static void drain(void)
{
    static QEvt const tx=QEVT_INITIALIZER(SEND_BYTE);
    QACTIVE_POST_LIFO(console,&tx);
}
void enqueue_text(char const *p,unsigned n)
{
    if (port.head+n>sizeof port.tx) { port.errors++;return; }
    bool first=!port.head;
    memcpy(port.tx+port.head,p,n);
    port.head+=n;
    if (first) drain();
}
static unsigned elapsed(Console *me) { return clock_ms()-me->origin; }
static void total(Console *me)
{
    say("TOTAL S%u t=%u busy_us=%u stack=%u heap=0 errors=%u writes=%u lost=%u ore=%u id=%u",
        me->mode,elapsed(me),busy_time(),depth(),me->errors,me->writes,lost,ore,me->seq);
}
static void begin(Console *me,unsigned mode)
{
    me->mode=mode;me->origin=clock_ms();
    lost=ore=me->errors=me->writes=0;
    stats_reset();
    memset(timing,0,sizeof timing);
    value(sensors,RESET_PROFILE,mode,me->origin);
    POST(logbook,RESET_PROFILE);
    say("BEGIN S%u source=%s tick=%u",mode,source_id(),me->origin);
}
static int command(Console *me,Message const *p)
{
    char const *s=p->text;
    unsigned t=stamp(),dt=t-p->at;
    record(&timing[COMMAND].runtime,dt);
    if (s[0]=='S' && s[1]>='1' && s[1]<='3' && !s[2]) return s[1]-'0';
    if (!strcmp(s,"LIVE")) return 0;
    if (!strcmp(s,"STATUS")) { POST(sensors,QUERY); }
    else if (!strcmp(s,"LOG")) { POST(logbook,EXPORT); }
    else if (!strcmp(s,"PING")) say("PONG us=%u",dt);
    else if (!strcmp(s,"STACK")) total(me);
    else if (!strcmp(s,"TASKS")) task_report();
    else if (!strcmp(s,"QSTAT")) queues();
    else if (!strcmp(s,"STATS")) {
        total(me);trace_report();task_report();queues();say("END %s",source_id());
    } else {
        int code=!strcmp(s,"FAIL")?1:!strcmp(s,"IMUFAIL")?2:
                 !strcmp(s,"TIMEOUT")?3:!strcmp(s,"RECOVER")?0:-1;
        if (code<0) say("UNKNOWN");
        else {
            say("BUS %s t=%u",s,elapsed(me));
            value(sensors,CHANGE,code,0);
        }
    }
    record(&timing[CONSOLE].runtime,stamp()-t);
    return -1;
}
STATE(live,Console);
STATE(profile,Console);
STATE(listening,Console)
{
    static char const *const states[]={"REFERENCE","STOPPED","ASCEND","DESCEND","SETTLING","LOST"};
    static char const *const faults[]={"BMP","IMU","ADC","FULL","SENSOR"};
    Message const *p=DATA;
    switch(e->sig) {
    case SEND_BYTE:
        if (me->tail<me->head && transmit(me->tx[me->tail])) me->tail++;
        if (me->tail<me->head) drain();
        else me->tail=me->head=0;
        break;
    case LINE: {
        int mode=command(me,p);
        if (mode<0) break;
        begin(me,mode);
        if (mode) return Q_TRAN(&profile);
        return Q_TRAN(&live);
    }
    case BEAT:
        say("T S%u t=%u %s h=%d E=%u SD=%u RX=%u/%u",me->mode,elapsed(me),
            states[p->x],p->y,me->errors,me->writes,lost,ore);
        break;
    case REPORT:
        say("S%u t=%u %s Pa=%d h=%d mm Z=%d motion=%d pitch=%d ref=%u err=%d/%d/0/%d",
            me->mode,elapsed(me),states[p->x],p->z,p->y,p->v,p->at>>8,
            p->w,p->u,p->at&15,(p->at>>4)&15,me->s);
        break;
    case KEYED:say("REF %u p0=%d delay_us=%u",p->x,p->y,p->z);break;
    case FAULT:
        if (p->y) me->errors++;
        say("%s err=%d t=%u",faults[p->x],p->y,elapsed(me));break;
    case SAVED:
        me->seq=p->leg.seq;me->s=p->leg.crc;
        if (me->s) me->errors++;else me->writes++;
        say("SD id=%u dh=%d mm h=%d ms=%u write_us=%u rc=%d",p->leg.seq,p->leg.delta_mm,
            p->leg.end_mm,p->leg.ms,p->at,me->s);
        break;
    case ROW:
        say("LOG id=%u ref=%u dh=%d h=%d ms=%u crc=%u",p->leg.seq,p->leg.ref,
            p->leg.delta_mm,p->leg.end_mm,p->leg.ms,p->leg.crc);
        break;
    case LAST:say("LOG END");break;
    default:PARENT(QHsm_top);
    }
    DONE;
}
STATE(live,Console)
{
    if (e->sig==Q_ENTRY_SIG && !me->origin) me->origin=clock_ms();
    PARENT(listening);
}
STATE(profile,Console) { (void)e;PARENT(listening); }
INIT(console_boot,Console,live)

void actors_init(Route const *r)
{
    meter.route=*r;
    reference(&meter.route);
    port.seq=r->seq;
    QActive_ctor(panel,Q_STATE_CAST(&panel_boot));
    QActive_ctor(sensors,Q_STATE_CAST(&sensor_boot));
    QActive_ctor(logbook,Q_STATE_CAST(&disk_boot));
    QActive_ctor(console,Q_STATE_CAST(&console_boot));
    QTimeEvt_ctorX(&keys.tick,panel,SAMPLE,0);
    QTimeEvt_ctorX(&keys.beat,panel,BEAT,0);
    QTimeEvt_ctorX(&meter.tick,sensors,SENSE,0);
    QTimeEvt_ctorX(&meter.phase,sensors,PHASE,0);
    QTimeEvt_ctorX(&book.press,logbook,PRESS,0);
}
