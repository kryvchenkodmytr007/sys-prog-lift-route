#include "route.h"
#include <stddef.h>
#include <stdlib.h>

uint32_t checksum(const Leg *entry)
{
    uint32_t crc=~0u;
    const uint8_t *p=(const uint8_t *)entry;
    for (size_t i=0;i<offsetof(Leg,crc);i++) {
        crc^=p[i];
        for (int bit=0;bit<8;bit++)
            crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    return ~crc;
}
bool intact(const Leg *entry)
{
    return entry->seq && entry->crc==checksum(entry);
}
void reference(Route *r)
{
    uint32_t id=r->ref+1,seq=r->seq;
    *r=(Route){.ref=id,.seq=seq,.mode=REFERENCE};
}
void unavailable(Route *r)
{
    r->mode=LOST;
    r->moved=false;
}
bool observe(Route *r,uint32_t now,int32_t h,int pitch,int motion,Leg *leg)
{
    if (r->mode==LOST || r->mode==REFERENCE) {
        r->base=r->last=h;
        r->mode=STOPPED;
        return false;
    }
    if (motion) { r->move_at=now;r->moved=true; }
    if (r->moved && now-r->move_at>800) r->moved=false;
    int32_t travel=h-r->base;
    if (r->mode==STOPPED) {
        if (!r->moved || abs(travel)<pitch/2) return false;
        r->mode=r->way=travel>0?ASCEND:DESCEND;
        r->start=r->move_at;r->peak=h;
    } else {
        int direction=r->way==ASCEND?1:-1;
        if ((h-r->peak)*direction>0) r->peak=h;
        if ((h-r->peak)*direction < -pitch/2) {
            // A reversal without a confirmed stop is not a completed leg.
            r->mode=STOPPED;
            r->moved=false;
            return false;
        }
        if (motion || abs(h-r->last)>180) r->mode=r->way;
        else if (r->mode!=SETTLING) {
            r->mode=SETTLING;r->quiet=now;
        } else if (now-r->quiet>=1000) {
            r->mode=STOPPED;
            r->moved=false;
            if (travel*direction<pitch/2) return false;
            *leg=(Leg){++r->seq,r->ref,now-r->start,travel,h,0};
            leg->crc=checksum(leg);
            r->base=h;
            return true;
        }
    }
    r->last=h;
    return false;
}
