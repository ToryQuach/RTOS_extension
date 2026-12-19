#pragma once

#include "models.h"
#include <stdbool.h>

bool schedulerStart(void);
void schedulerStop(void);

bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, taskFunc func);