#pragma once
#include "ports.h"
typedef struct {
    const RegisterBus *bus;
    uint8_t address, id;
    int16_t ac1, ac2, ac3, b1, b2, mb, mc, md;
    uint16_t ac4, ac5, ac6, ut;
} Barometer;
typedef struct {
    const RegisterBus *bus;
    uint8_t address, id;
} Inertial;
typedef struct { int32_t pa, deci_c; } Air;
typedef struct { int16_t mg[3], dps10[3]; } Motion;
int bar_open(Barometer *b);
int bar_temperature(Barometer *b);
int bar_pressure(Barometer *b);
int bar_finish(Barometer *b, Air *a);
int compensate(const Barometer *b, uint16_t up, Air *a);
int imu_open(Inertial *m);
int imu_read(Inertial *m, Motion *out);
