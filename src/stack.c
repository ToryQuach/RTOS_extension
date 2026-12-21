#include "stack.h"
#include "logger.h"

const static char* TAG = "STACK";

void stackInitialize(stack_t* stack){
    stack->top = -1;
}

bool stackIsEmpty(stack_t* stack){
    return stack->top == -1;
}

bool stackIsFull(stack_t* stack){
    return stack->top >= MAX_STACK_SIZE - 1;
}

int stackSize(stack_t* stack){
    return stack->top + 1;
}

void stackPush(stack_t* stack, uint32_t value){
    if (stackIsFull(stack)){
        LOG_DEBUG(TAG, "Stack overflows!");
        return;
    }

    stack->arr[++stack->top] = value;
}

uint32_t stackPop(stack_t* stack){
    if (stackIsEmpty(stack)){
        LOG_DEBUG(TAG, "Stack underflows!");
        return -1;
    }

    return stack->arr[stack->top--];
}

uint32_t stackPeek(stack_t* stack){
    if (stackIsEmpty(stack)){
        LOG_DEBUG(TAG, "Stack is empty!");
        return -1;
    }

    return stack->arr[stack->top];
}