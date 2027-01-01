#pragma once
#include "qpc.h"
#include "route.h"
#include "levels.h"
#include "metering.h"

enum Signal {
    SAMPLE=Q_USER_SIG, TEST_KEY, ZERO, PITCH, BEAT, SENSE, PHASE,
    RESET_PROFILE, CHANGE, QUERY, REPORT, FAULT, SAVED, SAVE, EXPORT, ROW, LAST,
    NEXT_BYTE, PRESS, SEND_BYTE, LINE, KEYED
};
typedef struct {
    QEvt super;
    unsigned at;
    union {
        Leg leg;
        char text[16];
        struct { int x,y,z,u,v,w; };
    };
} Message;

extern QActive *const panel;
extern QActive *const sensors;
extern QActive *const console;
extern QActive *const logbook;
#define MS(t) (((t)*HERTZ+999u)/1000u)
#define POST(dst,sig) do { static QEvt const msg=QEVT_INITIALIZER(sig); \
    QACTIVE_POST(dst,&msg,NULL); } while(0)
static inline Message *event(unsigned signal)
{
    Message *p=Q_NEW(Message,signal);
    p->at=stamp();
    return p;
}
static inline void post(QActive *a,Message *m) { QACTIVE_POST(a,&m->super,NULL); }
static inline void value(QActive *a,unsigned signal,int x,int y)
{
    Message *p=event(signal);p->x=x;p->y=y;post(a,p);
}
unsigned clock_ms(void);
int read_input(uint16_t *code,bool *key);
void led(void);
void pin_request(void);
void pin_accept(void);
void change_bus(int code);
int poll_inertia(int *mg,int *motion);
int poll_pressure(unsigned phase,int *pa);
void begin_io(Leg const *leg);
int io_step(void);
const Leg *entry(unsigned i);
bool transmit(char c);
void stats_reset(void);
void task_report(void);
void queues(void);
unsigned busy_time(void);
char const *source_id(void);
void actors_init(Route const *boot);
