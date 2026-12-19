#pragma once

#include "models.h"
#include <stdbool.h>

bool schedulerStart(void);
void schedulerStop(void);

bool registerTask(task_t* task);