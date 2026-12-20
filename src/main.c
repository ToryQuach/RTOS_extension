#include "scheduler.h"
#include "logger.h"

static void task1(void){
    // Execution time of 1
    vTaskDelay(1);
    LOG_INFO("TASK 1", "Done!");
}

static void task2(void){
    // Execution time of 2
    vTaskDelay(2);
    LOG_INFO("TASK 2", "Done!");
}

static void task3(void){
    // Execution time of 3
    vTaskDelay(3);
    LOG_INFO("TASK 3", "Done!");
}

int main(void){
    // Start logger
    loggerInit(tskIDLE_PRIORITY + 1, 512);

    // Start my scheduler
    schedulerStart();

    // Register task 1
    registerTask(1, 4, 4, 0, task1);
    // Register task 2
    registerTask(2, 6, 6, 0, task2);
    // Register task 3
    registerTask(3, 12, 12, 0, task3);

    vTaskStartScheduler();
    return 0;
}