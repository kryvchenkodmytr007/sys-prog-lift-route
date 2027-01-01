#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    int32_t pa,zero,adc,pitch;
    uint8_t history;
    bool down;
} Levels;
int32_t relative_mm(int32_t zero,int32_t pa);
int32_t smooth_air(Levels *s,int32_t pa);
bool controls(Levels *s,uint16_t code,bool pressed);
int vibration(int mg,int gyro10);
