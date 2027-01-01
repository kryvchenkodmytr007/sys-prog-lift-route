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

#ifndef PROBE_names
// After the synchronous scan at reset, only logbook may reach this driver.
// One byte in flight at a time. Each RTC continuation either makes bounded
// progress or returns immediately. A missing byte expires on the next step.
enum Step { HEADER, R1, GAP, TOKEN, BODY, CRC1, CRC2, REPLY, BUSY, FINISH, TRAILER };
static struct {
    Leg leg;
    enum Step state;
    unsigned at,offset,limit;
    bool read,pending;
    uint8_t tx;
} op;
const Leg *entry(unsigned slot) { return &last[slot]; }
static void header(void)
{
    op.state=HEADER;
    op.offset=0;
    spi_port.select(true);
    op.tx=0xff;
}
void begin_io(Leg const *leg)
{
    GPIOA->BSRR=GPIO_PIN_9;
    op.leg=*leg;
    op.read=op.pending=false;
    op.at=HAL_GetTick();
    __HAL_SPI_ENABLE(&card_spi);
    header();
}
static int advance(uint8_t rx)
{
    unsigned slot=op.leg.seq&7;
    unsigned addr=(64+slot)*(sd.high_capacity?1:512);
    uint8_t const *p=(uint8_t const *)&op.leg;
    op.tx=0xff;
    switch(op.state) {
    case HEADER:
        if (!op.offset) op.tx=op.read?0x51:0x58;
        else if (op.offset<=4) op.tx=addr>>((4-op.offset)*8);
        else if (op.offset==5) op.tx=1;
        else { op.state=R1;op.limit=12; }
        ++op.offset;
        break;
    case R1:
        if (rx&128) { if (!--op.limit) return PROTOCOL;break; }
        if (rx) return PROTOCOL;
        op.state=op.read?TOKEN:GAP;
        break;
    case GAP:op.tx=0xfe;op.state=TOKEN;break;
    case TOKEN:
        if (op.read && rx!=0xfe) break;
        op.offset=0;op.state=BODY;
        if (!op.read) op.tx=p[0];
        break;
    case BODY:
        if (op.read && rx!=(op.offset<sizeof op.leg?p[op.offset]:0)) return INVALID;
        if (++op.offset==512) op.state=CRC1;
        else if (!op.read) op.tx=op.offset<sizeof op.leg?p[op.offset]:0;
        break;
    case CRC1:op.state=CRC2;break;
    case CRC2:op.state=op.read?FINISH:REPLY;break;
    case REPLY:
        if ((rx&31)!=5) return PROTOCOL;
        op.state=BUSY;
        break;
    case BUSY:if (rx!=0xff) break;
        op.state=FINISH;
        break;
    case FINISH:spi_port.select(false);op.state=TRAILER;break;
    case TRAILER:
        if (op.read) { last[slot]=op.leg;return OK; }
        op.read=true;header();
        break;
    }
    return -1;
}
int io_step(void)
{
    int rc=-1;
    if (HAL_GetTick()-op.at>1200) rc=TIMEOUT;
    else for (unsigned i=0;i<6;i++) {
        if (op.pending) {
            if (!(SPI1->SR&SPI_SR_RXNE)) break;
            op.pending=false;
            rc=advance(*(__IO uint8_t *)&SPI1->DR);
            if (rc>=0) break;
        }
        if (!(SPI1->SR&SPI_SR_TXE)) break;
        *(__IO uint8_t *)&SPI1->DR=op.tx;
        op.pending=true;
    }
    if (rc>=0) {
        spi_port.select(false);
        GPIOA->BRR=GPIO_PIN_9;
    }
    return rc;
}
#endif
