#pragma once

#include <stdint.h>
#include <stdbool.h>

#define MAX_STACK_SIZE 50

typedef struct{
    uint8_t arr[MAX_STACK_SIZE];
    int top;
} stack_t;

void stackInitialize(stack_t* stack);
bool isEmpty(stack_t* stack);
bool isFull(stack_t* stack);
void push(stack_t* stack, uint32_t value);
uint32_t pop(stack_t* stack);
uint32_t peek(stack_t* stack);