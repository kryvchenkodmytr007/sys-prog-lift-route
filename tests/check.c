#include "route.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "meters.h"
#include "levels.h"
#include "sector.h"

static int fault;
static uint8_t id=0x55, step;
static int read_reg(uint8_t addr,uint8_t reg,uint8_t *out,unsigned n)
{
    if (fault) return fault;
    // C031 bus capture, 0xAA..BF
    const uint8_t coeff[]={1,0x98,0xff,0xb8,0xc7,0xd1,0x7f,0xe5,0x7f,0xf5,
        0x5a,0x71,0x18,0x2e,0,4,0x80,0,0xdd,0xf9,0x0b,0x34};
    if (addr==0x77) {
        if (reg==0xd0) *out=id;
        else if (reg==0xaa) { assert(n==22);memcpy(out,coeff,n); }
        else {
            assert(reg==0xf6);
            uint16_t x=n==2?27898:23843;
            out[0]=x>>8;out[1]=x;
            if (n==3) out[2]=0;
        }
    } else {
        assert(addr==0x68);
        if (reg==0x75) *out=id;
        else {
            assert(reg==0x3b && n==14);
            memset(out,0,n);
            out[4]=0x40;out[12]=0xff;out[13]=0x7d;
        }
    }
    return OK;
}
static int write_reg(uint8_t address,uint8_t reg,uint8_t value)
{
    static const uint8_t commands[][3]={{0x77,0xf4,0x2e},{0x77,0xf4,0x34},
        {0x68,0x6b,1},{0x68,0x1b,0},{0x68,0x1c,0}};
    assert(step<5 && address==commands[step][0] && reg==commands[step][1] && value==commands[step][2]);
    step++;
    return OK;
}
static void meters(void)
{
    const RegisterBus bus={read_reg,write_reg};
    Barometer bar={.address=0x77,.bus=&bus};
    Inertial imu={.address=0x68,.bus=&bus};
    Air air;
    Motion axis;
    assert(imu_open(&imu)==WRONG_ID);
    fault=NACK;
    assert(bar_open(&bar)==NACK && imu_read(&imu,&axis)==NACK);
    fault=TIMEOUT;
    assert(imu_open(&imu)==TIMEOUT && bar_pressure(&bar)==TIMEOUT && bar_finish(&bar,&air)==TIMEOUT);
    fault=0;
    assert(!bar_open(&bar) && bar.ac3==-14383);
    assert(!bar_temperature(&bar) && !bar_pressure(&bar) && !bar_finish(&bar,&air));
    assert(air.pa==69964 && air.deci_c==150);
    printf("Bosch UT=27898 UP=23843: %d Pa %d dC\n",(int)air.pa,(int)air.deci_c);
    // docs/captures/i2c-samples: F6 returned 71 64 and 83 81 00.
    bar.ut=0x7164;
    assert(!compensate(&bar,0x8381,&air));
    assert(air.pa==101327 && air.deci_c==240);
    printf("Wokwi UT=0x7164 UP=0x8381: %d Pa %d dC\n",(int)air.pa,(int)air.deci_c);
    bar.ac4=0;assert(compensate(&bar,23843,&air)==INVALID);
    id=0x68;
    assert(bar_open(&bar)==WRONG_ID);
    assert(!imu_open(&imu) && step==5 && !imu_read(&imu,&axis));
    assert(axis.mg[2]==1000 && axis.dps10[2]==-10);
}
static void controls_test(void)
{
    Levels s={0};
    assert(!relative_mm(0,0));
    assert(smooth_air(&s,101325)==0);
    assert(smooth_air(&s,101253)>2900);
    assert(smooth_air(&s,101470)<0);
    assert(!controls(&s,0,true) && s.pitch==2400);
    assert(!controls(&s,0,false));
    assert(!controls(&s,0,true) && !controls(&s,0,true) && controls(&s,0,true));
    assert(s.zero==s.pa && !controls(&s,0,true));
    for (int i=0;i<50;i++) assert(!controls(&s,4095,false));
    assert(s.pitch>=4180 && s.pitch<=4200 && !s.down);
    assert(vibration(1149,0)==0 && vibration(1150,0)==1);
    assert(vibration(1000,-250)==1 && vibration(499,0)==2);
}
static int pos,cmd,ncmd,alive;
static uint8_t disk[512],seen[12];
static uint32_t clock_now(void) {static uint32_t t;return ++t;}
static void select_card(bool selected)
{
    pos=-1;
    alive=selected;
}
static uint8_t exchange(uint8_t v)
{
    if (!alive) return 255;
    int i=pos++;
    if (i==0) {
        assert((v&0xc0)==0x40);
        cmd=v&63;
        assert(ncmd<12);
        seen[ncmd++]=cmd;
    }
    if (i==6) return cmd==0||cmd==8||cmd==55;
    if (cmd==8 && i==9) return 1;
    if (cmd==8 && i==10) return 0xaa;
    if (cmd==58 && i==7) return 0xc0;
    if (cmd==24) {
        if (i==8) assert(v==0xfe);
        if (i>=9 && i<521) disk[i-9]=v;
        if (i==523) return 5;
    }
    if (cmd==17) {
        if (i==7) return 0xfe;
        if (i>=8 && i<520) return disk[i-8];
    }
    return 0xff;
}
static void card(void)
{
    CardBus bus={select_card,exchange,clock_now};
    Medium m={.bus=&bus};
    uint8_t out[512],in[512];
    for (int i=0;i<512;i++) out[i]=(uint8_t)(i^0xa5);
    assert(!mount_card(&m) && m.high_capacity);
    assert(!write_sector(&m,32,out) && !read_sector(&m,32,in));
    uint8_t expected[]={0,8,55,41,58,24,17};
    assert(ncmd==7 && !memcmp(expected,seen,7) && !memcmp(in,out,512));
}
int main(void)
{
    route_checks();
    meters();
    controls_test();
    card();
    puts("PASS sensors, fault codes, input filters, SD command order and 512-byte readback");
}
