#include "levels.h"
#include <stdlib.h>

// Local linearization at 15 C, pressure in Pa. One reference per route.
int32_t relative_mm(int32_t zero,int32_t pa)
{
    return zero ? (int64_t)(zero-pa)*8434000/zero : 0;
}
int32_t smooth_air(Levels *s,int32_t pa)
{
    if (!s->pa) s->pa=pa;
    int32_t d=pa-s->pa;
    s->pa+=(d+(d>0?1:-1))/2;
    if (!s->zero) s->zero=s->pa;
    return relative_mm(s->zero,s->pa);
}
bool controls(Levels *s,uint16_t code,bool pressed)
{
    s->adc=s->pitch ? (s->adc*3+code+2)/4 : code;
    int pitch=2400+(s->adc*1800+2047)/4095;
    if (abs(s->pitch-pitch)>20) s->pitch=pitch;
    s->history=((s->history<<1)|pressed)&7;
    if (!s->history) s->down=false;
    if (s->down || s->history!=7) return false;
    s->down=true;
    s->zero=s->pa;
    return true;
}
int vibration(int mg,int gyro10)
{
    int offset=abs(mg-1000);
    if (offset>500) return 2;
    return offset>=150 || abs(gyro10)>=250;
}
