#pragma once
#include "ports.h"
typedef struct {
    const CardBus *bus;
    bool high_capacity;
    uint8_t last_cmd, response;
} Medium;
int mount_card(Medium *m);
int read_sector(Medium *m,uint32_t lba,uint8_t *dest);
int write_sector(Medium *m,uint32_t lba,const uint8_t *src);
