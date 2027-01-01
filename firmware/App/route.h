#pragma once
#include <stdint.h>
#include <stdbool.h>
enum Phase { REFERENCE,STOPPED,ASCEND,DESCEND,SETTLING,LOST };
typedef struct {
    uint32_t seq,ref,ms;
    int32_t delta_mm,end_mm;
    uint32_t crc;
} Leg;
typedef struct {
    int32_t base,peak,last;
    uint32_t ref,start,quiet,seq,move_at;
    enum Phase mode,way;
    bool moved;
} Route;
void reference(Route *r);
void unavailable(Route *r);
bool observe(Route *r,uint32_t now,int32_t h,int pitch,int motion,Leg *leg);
uint32_t checksum(const Leg *entry);
bool intact(const Leg *entry);
