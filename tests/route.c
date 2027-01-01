#include "route.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void route_checks(void)
{
    Route r={0};
    Leg leg;
    reference(&r);
    uint32_t t=0xffffff00;
    assert(!observe(&r,t,0,3000,0,&leg));
    assert(!observe(&r,t+=100,1000,3000,2,&leg));
    assert(!observe(&r,t+=100,6000,3000,1,&leg));
    assert(r.mode==ASCEND);
    for (int i=0;i<10;i++) assert(!observe(&r,t+=100,6000,3000,0,&leg));
    assert(observe(&r,t+=100,6000,3000,0,&leg));
    assert(leg.delta_mm==6000 && leg.ms==1100 && intact(&leg));
    Leg old=leg;
    assert(!observe(&r,t+=100,3000,3000,1,&leg));
    assert(r.mode==DESCEND);
    for (int i=0;i<10;i++) assert(!observe(&r,t+=100,3000,3000,0,&leg));
    assert(observe(&r,t+=100,3000,3000,0,&leg));
    assert(leg.delta_mm==-3000 && leg.end_mm==3000 && intact(&leg));
    Leg broken={0};
    memcpy(&broken,&leg,12);
    assert(!intact(&broken) && intact(&old));
    assert(!observe(&r,t+=100,5500,3000,1,&leg));
    assert(!observe(&r,t+=100,3100,3000,1,&leg) && r.mode==STOPPED);
    unavailable(&r);
    assert(!observe(&r,t+=100,11000,3000,0,&leg) && r.base==11000);
    reference(&r);
    assert(r.ref==2 && r.seq==2);
    puts("PASS relative +6000 -3000, wrap, reversal, fault, partial record");
}
