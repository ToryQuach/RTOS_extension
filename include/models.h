#pragma once

#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>
#include <stdbool.h>

typedef void (*taskFunc)(void);

typedef struct{
    uint8_t ID;
    
    TickType_t period;
    TickType_t relDeadline;
    TickType_t nextRelease;
    
    taskFunc func;
    TaskHandle_t handle;
    TickType_t absDeadline;

    bool running;
} task_t;

typedef enum{
    eTASK_REGISTERED,
    eJob_RELEASED
} event_t;