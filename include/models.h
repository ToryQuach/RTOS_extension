#pragma once

#include "FreeRTOS.h"
#include "task.h"
#include <stdint.h>
#include <stdbool.h>

typedef void (*taskFunc)(void);

typedef enum{
    eTASK_REGISTERED,
    eJOB_RELEASED,
    eJOB_COMPLETED,
    eRES_UNLOCKED
} event_t;

typedef enum{
    sUNREADY,
    sRELEASED,
    sRUNNING,
    sPREEMPTED
} state_t;

typedef struct{
    uint8_t ID;
    
    TickType_t period;
    TickType_t relDeadline;
    TickType_t nextRelease;
    
    taskFunc func;
    TaskHandle_t handle;
    TickType_t absDeadline;

    state_t state;
} task_t;

typedef struct{
    TickType_t arrivalTime;

    taskFunc func;
} job_t;

typedef struct{
    bool locked;
    uint32_t ceiling;
    TaskHandle_t owner;
} resource_t;
