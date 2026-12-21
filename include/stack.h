#pragma once

#include <stdint.h>
#include <stdbool.h>

#define MAX_STACK_SIZE 50

typedef struct{
    uint32_t arr[MAX_STACK_SIZE];
    int top;
} stack_t;

void stackInitialize(stack_t* stack);
bool stackIsEmpty(stack_t* stack);
bool stackIsFull(stack_t* stack);
int stackSize(stack_t* stack);
void stackPush(stack_t* stack, uint32_t value);
uint32_t stackPop(stack_t* stack);
uint32_t stackPeek(stack_t* stack);