#include <stdio.h>

#include "bsp.h"
#include "os_kernel.h"

typedef uint32_t task_profiler_t;

task_profiler_t task0_profiler, task1_profiler, task2_profiler;

void task0(void) {
    while (1) {
        task0_profiler++;
        os_thread_yield();
    }
}

void task1(void) {
    while (1) {
        task1_profiler++;
    }
}

void task2(void) {
    while (1) {
        printf("task2: %lu, %lu, %lu\r\n", (unsigned long)task0_profiler, (unsigned long)task1_profiler, (unsigned long)task2_profiler);
        task2_profiler++;
    }
}

int main(void)
{
    if (bsp_init() != BSP_OK)
    {
        bsp_error_handler();
    }

    printf("necko-rtos: BSP up, SYSCLK %lu Hz\r\n", (unsigned long)BSP_SYSCLK_HZ);
    os_kernel_init(task0, task1, task2);
    os_kernel_launch();
}