#pragma once

#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>

typedef void (*taskFunc)(void);

typedef struct{
    uint8_t ID;
    
    TickType_t period;
    TickType_t relDeadline;
    TickType_t nextRelease;
    
    taskFunc func;
    TaskHandle_t handle;
} task_t;

typedef struct{
    task_t* parent;
    
    TickType_t startTime;
    TickType_t absDeadline;
} job_t;

typedef enum{
    eTASK_REGISTERED,
} event_t;