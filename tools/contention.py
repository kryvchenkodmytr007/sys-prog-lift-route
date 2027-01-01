"""Generate an isolated instrumented copy of the two production translation units."""
from pathlib import Path
fw=Path(__file__).resolve().parents[1]/'firmware'
out=fw/'build'
out.mkdir(exist_ok=True)
src=(fw/'App/actors.c').read_text()+'\n'+(fw/'Platform/bench.c').read_text()
def patch(needle, replacement):
    global src
    assert src.count(needle)==1,needle
    src=src.replace(needle,replacement)
patch('#include "events.h"\n#include <string.h>', '''#include "events.h"
#include <string.h>
#include "semphr.h"
enum { INSPECT=KEYED+1, LOOKUP, RESULT };
static Range access_time;
static unsigned issued,sequence_seen;
#if (STRATEGY==1 || STRATEGY==4)
static StaticSemaphore_t storage;
static SemaphoreHandle_t lock;
#endif''')
# Reserve enough room for the intentionally stalled high-priority subscriber.
patch('char tx[1720]', 'char tx[1456]')
patch('8,24,10,6','8,24,40,6')
patch('slots[48]','slots[78]')
patch('    actors_init(&boot);','''#if (STRATEGY==1 || STRATEGY==4)
    lock=xSemaphoreCreateMutexStatic(&storage);
#endif
    actors_init(&boot);''')
patch('        begin_io(&me->leg);','''#if (STRATEGY==1 || STRATEGY==4)
        configASSERT(xSemaphoreTake(lock,100));
#endif
        begin_io(&me->leg);
        POST(sensors,INSPECT);''')
patch('    case EXPORT:', '''    case LOOKUP:
#if STRATEGY==3
        vTaskDelay(MS(5));
#endif
        value(sensors,RESULT,entry(1)->seq,0);
        DONE;
    case EXPORT:''')
patch('    case PITCH:','''    case INSPECT:
        issued=stamp();
#if (STRATEGY==1 || STRATEGY==4)
        configASSERT(xSemaphoreTake(lock,1600));
        sequence_seen=entry(1)->seq;
        xSemaphoreGive(lock);
        record(&access_time,stamp()-issued);
#else
        POST(logbook,LOOKUP);
#endif
        DONE;
    case RESULT:
        sequence_seen=DATA->x;
        record(&access_time,stamp()-issued);
        DONE;
    case PITCH:''')
patch('        int rc=io_step();','''        int rc=io_step();
#if STRATEGY==4
        // Single synchronous owner of the lock. No return to the kernel
        // through the AO event queue with a priority-inherited mutex held.
        while (rc<0) rc=io_step();
#elif STRATEGY==2
        while (rc<0) { vTaskDelay(1);rc=io_step(); }
#endif''')
patch('        unsigned dt=stamp()-me->start;', '''#if (STRATEGY==1 || STRATEGY==4)
        xSemaphoreGive(lock);
#endif
        unsigned dt=stamp()-me->start;''')
# An alarm queued during the deliberately blocking loop must still be acknowledged.
i=src.index('    case PRESS:')
j=src.index('    case NEXT_BYTE:',i)
alarm=src[i:j]
src=src[:i]+src[j:]
patch('    case LOOKUP:',alarm+'    case LOOKUP:')
patch('        release_job(INERTIA,t,20000);','''        unsigned last=timing[INERTIA].last;
        if (last) timing[INERTIA].miss+=(t-last)/20000u ? (t-last)/20000u-1 : 0;
        release_job(INERTIA,t,20000);''')
patch('        total(me);trace_report();', '''        say("ACCESS policy=%u n=%u max_us=%u last=%u",STRATEGY,access_time.n,access_time.hi,sequence_seen);
        total(me);trace_report();''')
(out/'comparison.h').write_text(src)
