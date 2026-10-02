#ifndef __OSKERNEL_H__
#define __OSKERNEL_H__

#include <stdint.h>
#include "cortex_m4.h"

void os_kernel_launch();
uint8_t os_kernel_init(void(*task0)(void), void(*task1)(void), void(*task2)(void));
void os_thread_yield(void);


#endif /* __OSKERNEL_H__ */