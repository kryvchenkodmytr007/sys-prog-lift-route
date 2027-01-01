#include "dispatch.h"
#include "scope.h"
// Verify that QP starts the four named tasks and the time-event service.
typedef struct { QActive super; QTimeEvt when; unsigned n; } Check;
static Check ao[4];
static QEvtPtr events[4][4];
static StackType_t stacks[4][248];
static QState ready(Check * const me,QEvt const * const e)
{
    if (e->sig==Q_USER_SIG) {
        if (me->n++==0) stats_reset();
        else if (me->n==3) {
            task_report();
            say("DONE sizeof=%u",sizeof(QActive));
        }
        return Q_HANDLED();
    }
    return Q_SUPER(&QHsm_top);
}
static QState initial(Check * const me,void const *par)
{
    (void)par;
    if (me==ao+1) QTimeEvt_armX(&me->when,10,50);
    return Q_TRAN(&ready);
}
void run_bench(void)
{
    scope_init();
    QF_init();
    static const char *const names[]={"logbook","console","sensors","panel"};
    for (unsigned i=0;i<4;i++) {
        QActive *a=&ao[i].super;
        QActive_ctor(a,Q_STATE_CAST(&initial));
        QTimeEvt_ctorX(&ao[i].when,a,Q_USER_SIG,0);
        QActive_setAttr(a,TASK_NAME_ATTR,(void *)names[i]);
        QActive_start(a,i+1,events[i],4,stacks[i],sizeof stacks[i],NULL);
    }
    say("BOOT QP names");
    QF_run();
}
