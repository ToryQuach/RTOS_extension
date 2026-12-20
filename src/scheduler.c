#include "scheduler.h"
#include "queue.h"
#include "timers.h"

#define MAX_TASK 10
#define MAX_EVENT 10
#define SCHEDULER_STACK_DEPTH 4096
#define SCHEDULER_PRIORITY 2
#define TASK_STACK_DEPTH 4096
#define TASK_DEFAULT_PRIORITY 3
#define TIMER_DEFAULT_PERIOD 5

static bool started = false;

static task_t taskArr[MAX_TASK];
static uint8_t taskCount = 0;

static TaskHandle_t schedulerHandle;
static QueueSetHandle_t eventQueueHandle;
static TimerHandle_t timerHandle; 

static uint8_t nextTaskToRelease = -1;
static uint8_t curRunningTask = -1;

static void getNextTaskToRelease(void){
    if (taskCount <= 0) return;
    
    uint8_t minNextReleaseTimeTask = 0;
    
    if (taskCount > 1)
        for (int i = 1; i < taskCount; ++i)
            if (taskArr[i].state == sUNREADY && taskArr[i].nextRelease < taskArr[minNextReleaseTimeTask].nextRelease)
                minNextReleaseTimeTask = i;
    
    if (taskArr[minNextReleaseTimeTask].state != sUNREADY) return;

    nextTaskToRelease = minNextReleaseTimeTask;
    TickType_t now = xTaskGetTickCount();
    TickType_t delay = (taskArr[minNextReleaseTimeTask].nextRelease > now) ? taskArr[minNextReleaseTimeTask].nextRelease - now : 1;
    xTimerChangePeriod(timerHandle, delay, 0);   
}

static void getNextJob(void){
    if (taskCount <= 0) return;

    uint8_t minAbsDealineTask = 0;

    if (taskCount > 1)
        for (int i = 1; i < taskCount; ++i)
            if ((taskArr[i].state == sRELEASED || taskArr[i].state == sPREEMPTED) && taskArr[i].absDeadline < taskArr[minAbsDealineTask].absDeadline)
                minAbsDealineTask = i;
    
    if (curRunningTask == -1){
        taskArr[minAbsDealineTask].state = sRUNNING;
        vTaskResume(taskArr[minAbsDealineTask].handle);

        curRunningTask = minAbsDealineTask;

        return;
    }
    
    if (minAbsDealineTask == curRunningTask) return;

    taskArr[curRunningTask].state = sPREEMPTED;
    taskArr[minAbsDealineTask].state = sRUNNING;

    vTaskSuspend(taskArr[curRunningTask].handle);
    vTaskResume(taskArr[minAbsDealineTask].handle);

    curRunningTask = minAbsDealineTask;
}

static void onJobComplete(void){
    task_t* t = &taskArr[curRunningTask];
    
    t->nextRelease += t->period;
    t->absDeadline += t->period;
    t->state = sUNREADY;

    vTaskSuspend(t->handle);
    curRunningTask = -1;
}

static schedulerTask(void* arg){
    event_t e;
    while (true)
    {
        if (xQueueReceive(eventQueueHandle, &e, portMAX_DELAY) != pdTRUE) continue;

        switch(e){
            case eTASK_REGISTERED:
                getNextTaskToRelease();
                break;
            case eJOB_RELEASED:
                getNextJob();
                break;
            case eJOB_COMPLETED:
                onJobComplete();
                getNextJob();
                break;
        }

    }
}

static taskTask(void* arg){
    task_t* t = (task_t*)arg;
    
    while (true){
        t->func();

        event_t e = eJOB_COMPLETED;
        xQueueSend(eventQueueHandle, &e, 0);
    }
}

static void timerCallback(TimerHandle_t xTimer){
    if (taskCount <= 0) return;

    taskArr[nextTaskToRelease].state = sRELEASED;
    event_t e = eJOB_RELEASED;
    xQueueSend(eventQueueHandle, &e, 0);

    getNextTaskToRelease();
}

bool schedulerStart(void){
    if (started) return false;

    if (xTaskCreate(schedulerTask, "Scheduler Task", SCHEDULER_STACK_DEPTH, NULL, SCHEDULER_PRIORITY, &schedulerHandle) != pdPASS)
        return false;

    eventQueueHandle = xQueueCreate(MAX_EVENT, sizeof(event_t));
    if (eventQueueHandle == NULL){
        vTaskDelete(schedulerHandle);
        return false;
    }  

    timerHandle = xTimerCreate("Timer", TIMER_DEFAULT_PERIOD, pdTRUE, (void*)0, timerCallback);
    if (timerHandle == NULL){
        vTaskDelete(schedulerHandle);
        vQueueDelete(eventQueueHandle);
        return false;
    }

    started = true;
    return true;
}

void schedulerStop(void){
    if (!started) return;

    if (schedulerHandle != NULL)
        vTaskDelete(schedulerHandle);
    
    if (eventQueueHandle != NULL)
        vQueueDelete(eventQueueHandle);

    started = false;
}

bool registerTask(uint8_t ID, TickType_t period, TickType_t relDeadline, TickType_t offset, taskFunc func){
    if (taskCount >= MAX_TASK) return false;

    taskArr[taskCount] = (task_t){
        .ID = ID,
        .period = period,
        .relDeadline = relDeadline,
        .nextRelease = offset,
        .func = func,
        .handle = NULL,
        .absDeadline = 0,
        .state = sUNREADY
    };

    char c = (char)(ID + '0');
    if (xTaskCreate(taskTask, &c, TASK_STACK_DEPTH, &taskArr[taskCount], TASK_DEFAULT_PRIORITY, &taskArr[taskCount].handle) != pdTRUE){
        return false;
    }
    vTaskSuspend(&taskArr[taskCount].handle);
    
    ++taskCount;

    event_t e = eTASK_REGISTERED;
    xQueueSend(eventQueueHandle, &e, 0);

    return true;
}