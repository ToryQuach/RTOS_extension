#pragma once

#include "FreeRTOS.h"
#include "task.h"
#include <stdarg.h>
#include <stdint.h>

typedef enum {
    LOG_LEVEL_DEBUG = 0,
    LOG_LEVEL_INFO,
    LOG_LEVEL_WARN,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_NONE
} logLevel_t;

#ifndef CURRENT_LOG_LEVEL
#define CURRENT_LOG_LEVEL LOG_LEVEL_DEBUG
#endif

BaseType_t loggerInit(UBaseType_t taskPriority, uint16_t stackDepth);

void loggerWrite(logLevel_t level, const char* tag, const char* format, ...);

#define LOG_DEBUG(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL <= LOG_LEVEL_DEBUG) loggerWrite(LOG_LEVEL_DEBUG, tag, fmt, ##__VA_ARGS__); } while(0)

#define LOG_INFO(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL <= LOG_LEVEL_INFO) loggerWrite(LOG_LEVEL_INFO, tag, fmt, ##__VA_ARGS__); } while(0)

#define LOG_WARN(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL <= LOG_LEVEL_WARN) loggerWrite(LOG_LEVEL_WARN, tag, fmt, ##__VA_ARGS__); } while(0)

#define LOG_ERROR(tag, fmt, ...) \
    do { if (CURRENT_LOG_LEVEL <= LOG_LEVEL_ERROR) loggerWrite(LOG_LEVEL_ERROR, tag, fmt, ##__VA_ARGS__); } while(0)
