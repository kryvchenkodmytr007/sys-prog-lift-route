#include "sector.h"
static uint8_t rx(Medium *m) { return m->bus->exchange(0xff); }
static void release(Medium *m) { m->bus->select(false); rx(m); }
static int command(Medium *m,uint8_t cmd,uint32_t arg)
{
    m->last_cmd=cmd;
    m->bus->select(true);
    rx(m);
    m->bus->exchange(0x40|cmd);
    for (int s=24;s>=0;s-=8) m->bus->exchange(arg>>s);
    m->bus->exchange(cmd==0?0x95:cmd==8?0x87:0x01);
    for (int i=0;i<12;i++) {
        m->response=rx(m);
        if (!(m->response&128)) return m->response;
    }
    return 255;
}
int mount_card(Medium *m)
{
    m->bus->select(false);
    for (int i=0;i<10;i++) rx(m);
    int r=command(m,0,0);
    release(m);
    if (r!=1) return PROTOCOL;
    r=command(m,8,0x1aa);
    uint32_t echo=0;
    for (int i=0;i<4;i++) echo=(echo<<8)|rx(m);
    release(m);
    if (r!=1 || (echo&0xfff)!=0x1aa) return WRONG_ID;
    uint32_t t=m->bus->ms();
    do {
        r=command(m,55,0);
        release(m);
        if (r>1) return PROTOCOL;
        r=command(m,41,1UL<<30);
        release(m);
        if (r>1) return PROTOCOL;
        if (m->bus->ms()-t>1000) return TIMEOUT;
    } while (r);
    r=command(m,58,0);
    m->high_capacity=(rx(m)&0x40)!=0;
    rx(m);rx(m);rx(m);
    release(m);
    if (r) return PROTOCOL;
    if (!m->high_capacity) {
        r=command(m,16,512);
        release(m);
    }
    return r ? PROTOCOL : OK;
}
int read_sector(Medium *m,uint32_t lba,uint8_t *dest)
{
    int r=command(m,17,m->high_capacity?lba:lba*512);
    if (r) { release(m);return PROTOCOL; }
    uint32_t t=m->bus->ms();
    while (rx(m)!=0xfe) {
        if (m->bus->ms()-t>=100) { release(m);return TIMEOUT; }
    }
    for (int i=0;i<512;i++) dest[i]=rx(m);
    rx(m);rx(m);
    release(m);
    return OK;
}
int write_sector(Medium *m,uint32_t lba,const uint8_t *src)
{
    int r=command(m,24,m->high_capacity?lba:lba*512);
    if (r) { release(m);return PROTOCOL; }
    rx(m);
    m->bus->exchange(0xfe);
    for (int i=0;i<512;i++) m->bus->exchange(src[i]);
    rx(m);rx(m);
    uint8_t token=rx(m);
    if ((token&31)!=5) { release(m);return PROTOCOL; }
    uint32_t t=m->bus->ms();
    while (rx(m)!=0xff) {
        if (m->bus->ms()-t>=250) { release(m);return TIMEOUT; }
    }
    release(m);
    return OK;
}
