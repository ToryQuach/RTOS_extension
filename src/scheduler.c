#include "scheduler.h"
#include "utils.h"
#include "queue.h"

#define MAX_TASK 10
#define MAX_JOB 10
#define MAX_EVENT 10
#define SCHEDULER_STACK_DEPTH 4096
#define SCHEDULER_PRIORITY 2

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
bool registerTask(task_t* task){
    if (!arrAdd(taskArr, task))
        return false;
    
    event_t e = eTASK_REGISTERED;
    xQueueSend(eventQueueHandle, &e, 0);

    return true;
}