#pragma once
#include <stdint.h>
#include <stdbool.h>

enum result { OK, NACK, TIMEOUT, WRONG_ID, INVALID, PROTOCOL };
typedef struct {
    int (*read)(uint8_t addr, uint8_t reg, uint8_t *out, unsigned n);
    int (*write)(uint8_t addr, uint8_t reg, uint8_t value);
} RegisterBus;
typedef struct {
    void (*select)(bool active);
    uint8_t (*exchange)(uint8_t value);
    uint32_t (*ms)(void);
} CardBus;
