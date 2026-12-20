#include "scheduler.h"
#include "queue.h"
#include "timers.h"

#define MAX_TASK 10
#define MAX_EVENT 10
#define SCHEDULER_STACK_DEPTH 4096
#define SCHEDULER_PRIORITY 5
#define TASK_STACK_DEPTH 4096
#define TASK_DEFAULT_PRIORITY 3
#define TIMER_DEFAULT_PERIOD 5

static bool started = false;

static task_t taskArr[MAX_TASK];
static uint8_t taskCount = 0;

static TaskHandle_t schedulerHandle;
static QueueHandle_t eventQueueHandle;
static TimerHandle_t timerHandle; 

static size_t nextTaskToRelease = -1;
static size_t curRunningTask = -1;

static void getNextTaskToRelease(void){
    size_t best = -1;
    for (size_t i = 0; i < taskCount; ++i){
        if (taskArr[i].state != sUNREADY) continue;

        if (best == -1 || taskArr[i].nextRelease < taskArr[best].nextRelease)
            best = i;
    }    

    nextTaskToRelease = best;
    if (best == -1){
        xTimerStop(timerHandle, 0);
        return;
    }

    TickType_t now = xTaskGetTickCount();
    TickType_t delay = (taskArr[best].nextRelease > now) ? taskArr[best].nextRelease - now : 1;
    xTimerChangePeriod(timerHandle, delay, 0);   
}

static void getNextJob(void){
    size_t best = -1;
    for (size_t i = 0; i < taskCount; ++i){
        if (taskArr[i].state == sUNREADY) continue;

        if (best == -1 || taskArr[i].absDeadline < taskArr[best].absDeadline)
            best = i;
    }

    if (best == -1 || best == curRunningTask) return;

    if (curRunningTask != -1){
        taskArr[curRunningTask].state = sPREEMPTED;
        vTaskSuspend(taskArr[curRunningTask].handle);
    }

    task_t* t = &taskArr[best];
    bool firstRun = (t->state == sRELEASED);
    t->state = sRUNNING;
    curRunningTask = best;

    if (firstRun) 
        xTaskNotifyGive(t->handle);
    else 
        vTaskResume(t->handle);
}

static void onJobComplete(void){
    task_t* t = &taskArr[curRunningTask];
    
    t->nextRelease += t->period;
    t->absDeadline += t->period;
    t->state = sUNREADY;

    curRunningTask = -1;
}

static void schedulerTask(void* arg){
    event_t e;
    while (true)
    {
        if (xQueueReceive(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE) continue;

        switch(e){
            case eTASK_REGISTERED:
                getNextTaskToRelease();
                break;
            case eJOB_RELEASED:
                if (nextTaskToRelease != -1 && taskArr[nextTaskToRelease].nextRelease <= xTaskGetTickCount())
                    taskArr[nextTaskToRelease].state = sRELEASED;
                getNextTaskToRelease();
                getNextJob();
                break;
            case eJOB_COMPLETED:
                if (curRunningTask == -1)
                    break;

                onJobComplete();
                getNextTaskToRelease();
                getNextJob();
                break;
        }

    }
}

static void taskTask(void* arg){
    task_t* t = (task_t*)arg;
    
    while (true){
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        t->func();

        event_t e = eJOB_COMPLETED;
        xQueueSend(eventQueueHandle, &e, portMAX_DELAY);
    }
}

static void timerCallback(TimerHandle_t xTimer){
    event_t e = eJOB_RELEASED;
    xQueueSend(eventQueueHandle, &e, 0);
}

bool schedulerStart(void){
    if (started) return false;

    eventQueueHandle = xQueueCreate(MAX_EVENT, sizeof(event_t));
    if (eventQueueHandle == NULL){
        return false;
    }  
    
    timerHandle = xTimerCreate("Timer", TIMER_DEFAULT_PERIOD, pdFALSE, (void*)0, timerCallback);
    if (timerHandle == NULL){
        vQueueDelete(eventQueueHandle);
        return false;
    }
    
    if (xTaskCreate(schedulerTask, "Scheduler Task", SCHEDULER_STACK_DEPTH, NULL, SCHEDULER_PRIORITY, &schedulerHandle) != pdPASS){
        vQueueDelete(eventQueueHandle);
        xTimerDelete(timerHandle, portMAX_DELAY);

        return false;
    }
    
    started = true;
    return true;
}

void schedulerStop(void){
    if (!started) return;

    xTimerDelete(timerHandle, portMAX_DELAY);

    for (size_t i = 0; i < taskCount; ++i)
        vTaskDelete(taskArr[i].handle);

    vTaskDelete(schedulerHandle);
    vQueueDelete(eventQueueHandle);

    taskCount = 0;
    curRunningTask = nextTaskToRelease = -1;
    started = false;
}

bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, taskFunc func){
    if (!started) return false;

    if (taskCount >= MAX_TASK) return false;

    taskArr[taskCount] = (task_t){
        .ID = ID,
        .period = period,
        .relDeadline = relDeadline,
        .nextRelease = offset,
        .func = func,
        .handle = NULL,
        .absDeadline = offset + relDeadline,
        .state = sUNREADY
    };

    char name[2] = {(char)('0' + ID), 0};
    if (xTaskCreate(taskTask, name, TASK_STACK_DEPTH, &taskArr[taskCount], TASK_DEFAULT_PRIORITY, &taskArr[taskCount].handle) != pdTRUE){
        return false;
    }
    
    ++taskCount;

    event_t e = eTASK_REGISTERED;
    xQueueSend(eventQueueHandle, &e, 0);

    return true;
}