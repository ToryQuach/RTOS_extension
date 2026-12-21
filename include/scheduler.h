#pragma once

#include "models.h"
#include <stdbool.h>

/* ---------- Scheduler ----------*/
bool schedulerStart(void);
void schedulerStop(void);

/* ---------- APIs ----------*/
bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, taskFunc func, uint32_t resBitMask);

void takeLock(uint32_t ID);
void giveLock(uint32_t ID);