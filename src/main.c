#include "scheduler.h"
#include <stdio.h>

static void task1(void){
    // Execution time of 1
    vTaskDelay(1);
    printf("Task 1 done!\n");
}

static void task2(void){
    // Execution time of 2
    vTaskDelay(2);
    printf("Task 2 done!\n");
}

static void task3(void){
    // Execution time of 3
    vTaskDelay(3);
    printf("Task 3 done!\n");
}

int main(void){
    bool schedulerInitilized = schedulerStart();

    // Register task 1
    registerTask(1, 4, 4, 0, task1);
    // Register task 2
    registerTask(1, 6, 6, 0, task2);
    // Register task 3
    registerTask(1, 12, 12, 0, task3);

    vTaskStartScheduler();
    return 0;
}