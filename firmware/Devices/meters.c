#include "meters.h"
static uint16_t be(const uint8_t *p) { return (uint16_t)(p[0]*256u+p[1]); }

int bar_open(Barometer *b)
{
    uint8_t k[22];
    int r=b->bus->read(b->address,0xd0,&b->id,1);
    if (r) return r;
    if (b->id!=0x55) return WRONG_ID;
    r=b->bus->read(b->address,0xaa,k,sizeof k);
    if (r) return r;
    b->ac1=be(k); b->ac2=be(k+2); b->ac3=be(k+4);
    b->ac4=be(k+6); b->ac5=be(k+8); b->ac6=be(k+10);
    b->b1=be(k+12); b->b2=be(k+14); b->mb=be(k+16);
    b->mc=be(k+18); b->md=be(k+20);
    for (unsigned i=0;i<22;i+=2)
        if (!be(k+i) || be(k+i)==65535) return INVALID;
    return OK;
}

// Bosch BST-BMP180-DS000-09, fig. 4, OSS=0. Widen products before shifting.
int compensate(const Barometer *b, uint16_t up, Air *a)
{
    int64_t x=((int64_t)b->ut-b->ac6)*b->ac5>>15;
    if (x+b->md==0) return INVALID;
    int64_t b5=x+(int64_t)b->mc*2048/(x+b->md);
    int32_t t=(b5+8)>>4;
    if (t < -400 || t>850) return INVALID;
    int64_t v=b5-4000, q=v*v>>12;
    int64_t b3=(b->ac1*4+(b->b2*q>>11)+(b->ac2*v>>11)+2)>>2;
    int64_t y=((b->ac3*v>>13)+(b->b1*q>>16)+2)>>2;
    int64_t b4=b->ac4*(y+32768)>>15, b7=(up-b3)*50000;
    if (b4<=0 || b7<=0) return INVALID;
    int64_t p=b7<2147483648LL ? b7*2/b4 : (b7/b4)*2;
    if (p>150000) return INVALID;
    p+=((((p>>8)*(p>>8)*3038)>>16)+((-7357*p)>>16)+3791)>>4;
    if (p<30000 || p>110000) return INVALID;
    *a=(Air){p,t};
    return OK;
}
int bar_temperature(Barometer *b)
{
    return b->bus->write(b->address,0xf4,0x2e);
}
int bar_pressure(Barometer *b)
{
    uint8_t raw[2];
    int r=b->bus->read(b->address,0xf6,raw,2);
    if (r) return r;
    b->ut=be(raw);
    return b->bus->write(b->address,0xf4,0x34);
}
int bar_finish(Barometer *b, Air *a)
{
    uint8_t raw[3];
    int r=b->bus->read(b->address,0xf6,raw,3);
    return r ? r : compensate(b,be(raw),a);
}
int imu_open(Inertial *m)
{
    int r=m->bus->read(m->address,0x75,&m->id,1);
    if (r) return r;
    if (m->id!=0x68) return WRONG_ID;
    r=m->bus->write(m->address,0x6b,1);
    if (!r) r=m->bus->write(m->address,0x1b,0);
    if (!r) r=m->bus->write(m->address,0x1c,0);
    return r;
}
int imu_read(Inertial *m, Motion *out)
{
    uint8_t raw[14];
    int r=m->bus->read(m->address,0x3b,raw,14);
    if (r) return r;
    for (int i=0;i<3;i++) {
        out->mg[i]=(int16_t)be(raw+2*i)*1000/16384;
        out->dps10[i]=(int16_t)be(raw+8+2*i)*10/131;
    }
    return OK;
}
