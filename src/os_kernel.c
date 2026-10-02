#include <stddef.h>

#include "device/stm32f411.h"
#include "os_kernel.h"

// round robin scheduler

#define MAX_THREADS 3
#define STACK_SIZE 512

#define QUANTA_MS 10
// thread control block
struct tcb {
    int32_t *stack_ptr; // pointer to the current stack position
    struct tcb *next;    // pointer to the next thread in the list
};

typedef struct tcb tcb_t;

tcb_t tcbs[MAX_THREADS];
tcb_t *current_tcb;
uint32_t os_kernel_ticks;
volatile uint32_t ticks_left = QUANTA_MS; // ticks remaining in the current thread's time slice

int32_t tcb_stack[MAX_THREADS][STACK_SIZE];

// PendSV handler for context switching on every QUANTA_MS
void __attribute__((naked)) PendSV_Handler(void)
{
    __asm volatile(
        "push {r4-r11} \n"       // save callee-saved regs on the current stack
        "ldr r0, =current_tcb \n" // r0 = &current_tcb
        "ldr r1, [r0] \n"        // r1 = current_tcb
        "str sp, [r1] \n"        // current_tcb->stack_ptr = sp (offset 0)
        "ldr r1, [r1, #4] \n"    // r1 = current_tcb->next (offset 4)
        "str r1, [r0] \n"        // current_tcb = next
        "ldr sp, [r1] \n"        // sp = next->stack_ptr
        "pop {r4-r11} \n"        // restore next thread's callee-saved regs
        "bx lr \n"               // exception return; hw unstacks r0-r3,r12,lr,pc,xPSR
    );
}
void bsp_systick_callback(void)
{
    // SysTick is started by bsp_init(), before the kernel is set up; ignore ticks until launch
    if (current_tcb == NULL) {
        return;
    }

    os_kernel_ticks++;
    if (--ticks_left == 0) {
        ticks_left = QUANTA_MS; // next thread starts with a full time slice
        //set pendsv to trigger context switch
        SCB->ICSR = SCB_ICSR_PENDSVSET; // write-1-to-set; no read-modify-write (would re-pend PENDSTSET)
    }

}

void os_kernel_stack_init(int i)
{
    tcbs[i].stack_ptr = &tcb_stack[i][STACK_SIZE - 16];
    tcb_stack[i][STACK_SIZE - 1] = 1u << 24; // xPSR - Thumb bit

    //dummy stack content
    tcb_stack[i][STACK_SIZE - 3] = 0xAAAAAAAA; // LR
    tcb_stack[i][STACK_SIZE - 4] = 0xAAAAAAAA; // R12
    tcb_stack[i][STACK_SIZE - 5] = 0xAAAAAAAA; // R3
    tcb_stack[i][STACK_SIZE - 6] = 0xAAAAAAAA; // R2
    tcb_stack[i][STACK_SIZE - 7] = 0xAAAAAAAA; // R1
    tcb_stack[i][STACK_SIZE - 8] = 0xAAAAAAAA; // R0

    tcb_stack[i][STACK_SIZE - 9] = 0xAAAAAAAA; // R11
    tcb_stack[i][STACK_SIZE - 10] = 0xAAAAAAAA; // R10
    tcb_stack[i][STACK_SIZE - 11] = 0xAAAAAAAA; // R9
    tcb_stack[i][STACK_SIZE - 12] = 0xAAAAAAAA; // R8
    tcb_stack[i][STACK_SIZE - 13] = 0xAAAAAAAA; // R7
    tcb_stack[i][STACK_SIZE - 14] = 0xAAAAAAAA; // R6
    tcb_stack[i][STACK_SIZE - 15] = 0xAAAAAAAA; // R5
    tcb_stack[i][STACK_SIZE - 16] = 0xAAAAAAAA; // R4
}

void os_kernel_pc_init(int i, void(*task)(void))
{
    tcb_stack[i][STACK_SIZE - 2] = (int32_t)task; // PC
}

uint8_t os_kernel_init(void(*task0)(void), void(*task1)(void), void(*task2)(void))
{
    __disable_irq();
    // initialize the stack for each thread
    os_kernel_stack_init(0);
    os_kernel_pc_init(0, task0);
    os_kernel_stack_init(1);
    os_kernel_pc_init(1, task1);
    os_kernel_stack_init(2);
    os_kernel_pc_init(2, task2);

    // set the next pointer for each thread
    tcbs[0].next = &tcbs[1];
    tcbs[1].next = &tcbs[2];
    tcbs[2].next = &tcbs[0];

    current_tcb = &tcbs[0]; // set the current thread to the first thread

    // interrupts stay disabled until os_scheduler_launch() has switched to the first thread's stack
    return 0;
}

void os_scheduler_launch(void)
{   
    // Initial stack frame layout (ascending): r4-r11, r0-r3, r12, LR, PC, xPSR.
    __asm(
        "ldr r0, =current_tcb \n" // r0 = &current_tcb
        "ldr r2, [r0] \n"        // r2 = current_tcb (first thread)
        "ldr sp, [r2] \n"        // sp = current_tcb->stack_ptr
        "pop {r4-r11} \n"        // restore r4-r11 from the initial frame
        "pop {r0-r3} \n"         // restore r0-r3 (dummy values)
        "pop {r12} \n"           // restore r12 (dummy value)
        "add sp,sp,#4 \n"        // skip the stacked LR slot
        "pop {LR} \n"            // load the stacked PC slot (task entry) into LR
        "add sp,sp,#4 \n"        // skip the xPSR slot
        "cpsie i \n"             // enable interrupts
        "bx LR \n"               // jump to the task entry point
    );
}


void os_kernel_launch()
{
    // PendSV must be the lowest priority so it never preempts other ISRs
    nvic_set_priority(IRQ_PENDSV, 15U);
    // interrupts are enabled by the "cpsie i" in os_scheduler_launch()
    os_scheduler_launch();
}

void os_thread_yield(void)
{
    ticks_left = QUANTA_MS; // next thread starts with a full time slice, not the remainder
    SCB->ICSR = SCB_ICSR_PENDSVSET; // trigger PendSV for context switch
    __DSB(); // make sure the write has completed
    __ISB(); // PendSV is taken before yield returns
}