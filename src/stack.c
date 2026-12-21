#include "stack.h"
#include "logger.h"

const char* TAG = "STACK";

void stackInitialize(stack_t* stack){
    stack->top = -1;
}

bool isEmpty(stack_t* stack){
    return stack->top == -1;
}

bool isFull(stack_t* stack){
    return stack->top >= MAX_STACK_SIZE - 1;
}

void push(stack_t* stack, uint32_t value){
    if (isFull(stack)){
        LOG_DEBUG(TAG, "Stack overflows!");
        return;
    }

    stack->arr[++stack->top] = value;
}

uint32_t pop(stack_t* stack){
    if (isEmpty(stack)){
        LOG_DEBUG(TAG, "Stack underflows!");
        return -1;
    }

    return stack->arr[stack->top--];
}

uint32_t peek(stack_t* stack){
    if (isEmpty(stack)){
        LOG_DEBUG(TAG, "Stack is empty!");
        return -1;
    }

    return stack->arr[stack->top];
}