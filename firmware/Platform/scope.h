#pragma once
#include "platform.h"

typedef struct {
    unsigned n,lo,hi,sum;
} Range;
typedef struct {
    Range runtime, jitter;
    unsigned last,miss,bin[5];
} Timing;
enum Job { INPUT, INERTIA, AMBIENT, PROCESS, COMMIT, CONSOLE, BEACON, SCAN, RESPONSE, COMMAND, NJOBS };
extern Timing timing[NJOBS];
extern volatile unsigned lost,ore;
extern volatile bool request;
extern volatile unsigned request_at;
unsigned stamp(void);
void record(Range *r,unsigned v);
void release_job(int job,unsigned us,unsigned period);
void trace_report(void);
void scope_init(void);
void schedule_probe(unsigned delay);
void say(const char *fmt,...);
int take(char *cmd,unsigned *received);
unsigned depth(void);
void probe_tick(void);
