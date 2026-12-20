#include "logger.h"
#include "queue.h"
#include <stdio.h>

#define LOG_QUEUE_LENGTH 16
#define LOG_MAX_MSG_LEN  128

static QueueHandle_t xLogQueue = NULL;

static const char* levelStrings[] = {
    "DEBUG", "INFO", "WARN", "ERROR"
};

static void vLoggerTask(void* pvParameters){
    (void)pvParameters;
    char msgBuffer[LOG_MAX_MSG_LEN];

    for(;;){
        if (xQueueReceive(xLogQueue, msgBuffer, portMAX_DELAY) == pdPASS){
            printf("%s\r\n", msgBuffer);
            fflush(stdout);
        }
    }
}

BaseType_t loggerInit(UBaseType_t taskPriority, uint16_t stackDepth){
    xLogQueue = xQueueCreate(LOG_QUEUE_LENGTH, LOG_MAX_MSG_LEN);
    if (xLogQueue == NULL)
        return pdFAIL;

    return xTaskCreate(vLoggerTask, "loggerTask", stackDepth, NULL, taskPriority, NULL);    
}

void loggerWrite(logLevel_t level, const char* tag, const char* format, ...){
    if (xLogQueue == NULL || level >= LOG_LEVEL_NONE)
        return;

    char msgBuffer[LOG_MAX_MSG_LEN];
    TickType_t ticks = xTaskGetTickCount();
    const char* taskName = pcTaskGetName(NULL);

    int prefixLen = snprintf(
        msgBuffer,
        LOG_MAX_MSG_LEN,
        "[%lu][%s][%s][%s] ",
        (unsigned long)ticks,
        levelStrings[level],
        taskName ? taskName : "NONE",
        tag
    );

    if (prefixLen < 0 || prefixLen >= LOG_MAX_MSG_LEN)
        return;

    va_list args;
    va_start(args, format);
    vsnprintf(msgBuffer + prefixLen, LOG_MAX_MSG_LEN - prefixLen, format, args);
    va_end(args);

    xQueueSend(xLogQueue, msgBuffer, 0);
}