#include "scheduler.h"
#include "utils.h"
#include "queue.h"

#define MAX_TASK 10
#define MAX_JOB 10
#define MAX_EVENT 10
#define SCHEDULER_STACK_DEPTH 4096
#define SCHEDULER_PRIORITY 2
#define TASK_STACK_DEPTH 4096
#define TASK_DEFAULT_PRIORITY 3

static bool started = false;
static task_t taskArr[MAX_TASK];
static job_t  jobArr[MAX_JOB];
static TaskHandle_t schedulerHandle;
static QueueSetHandle_t eventQueueHandle;

static schedulerTask(void* arg){
    while (true)
    {

    }
}

static taskTask(void* arg){
    task_t* t = (task_t*)arg;
    
    while (true){
        t->func();
    }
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
    task_t newTask = {
        .ID = ID,
        .period = period,
        .relDeadline = relDeadline,
        .nextRelease = offset,
        .func = func,
        .handle = NULL
    };

    task_t* taskInArray = (task_t*)arrAdd(taskArr, &newTask);
    if (taskInArray == NULL)
        return false;
    
    char c = (char)(ID + '0');
    if (xTaskCreate(taskTask, &c, TASK_STACK_DEPTH, taskInArray, TASK_DEFAULT_PRIORITY, &taskInArray->handle) != pdTRUE){
        arrRemove(taskArr, taskInArray);
        return false;
    }
    
    event_t e = eTASK_REGISTERED;
    xQueueSend(eventQueueHandle, &e, 0);

    return true;
}