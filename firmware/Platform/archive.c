#include "archive.h"
#include "sector.h"
#include "scope.h"
#include <string.h>
static Medium sd={.bus=&spi_port};
static uint8_t block[512];
static Leg last[8];
int restore(Route *r)
{
    int e=mount_card(&sd);
    for (unsigned i=0;i<8 && !e;i++) {
        e=read_sector(&sd,64+i,block);
        if (e) break;
        Leg leg;
        memcpy(&leg,block,sizeof leg);
        if (intact(&leg) && (leg.seq&7)==i) {
            last[i]=leg;
            if (leg.seq>r->seq) { r->seq=leg.seq;r->ref=leg.ref; }
        } else if (leg.seq) say("CRC reject slot=%u",i);
    }
    return e;
}
int persist(const Leg *p)
{
    unsigned i=p->seq&7;
    memset(block,0,sizeof block);
    memcpy(block,p,sizeof *p);
    int rc=write_sector(&sd,64+i,block);
    if (rc) return rc;
    memset(block,0xff,sizeof block);
    rc=read_sector(&sd,64+i,block);
    if (rc) return rc;
    if (memcmp(block,p,sizeof *p) || !intact(p)) return INVALID;
    for (unsigned k=sizeof *p;k<512;k++) if (block[k]) return INVALID;
    last[i]=*p;
    return OK;
}
void export_log(void)
{
    for (int i=0;i<8;i++) {
        Leg leg=last[i];
        if (intact(&leg)) say("LOG id=%u ref=%u dh=%d h=%d ms=%u crc=%u",leg.seq,leg.ref,leg.delta_mm,leg.end_mm,leg.ms,leg.crc);
    }
    say("LOG END");
}
