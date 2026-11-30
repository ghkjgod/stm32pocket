.syntax unified
.cpu cortex-m3
.thumb

.global g_pfnVectors
.global Reset_Handler
.global Default_Handler

.extern main
.extern _estack
.extern _sidata
.extern _sdata
.extern _edata
.extern _sbss
.extern _ebss
.extern SysTick_Handler
.extern USART2_IRQHandler
.extern TIM3_IRQHandler

.section .isr_vector,"a",%progbits
.type g_pfnVectors, %object
.align 2
g_pfnVectors:
    .word _estack
    .word Reset_Handler
    .word Default_Handler        /* NMI */
    .word Default_Handler        /* HardFault */
    .word Default_Handler        /* MemManage */
    .word Default_Handler        /* BusFault */
    .word Default_Handler        /* UsageFault */
    .word 0
    .word 0
    .word 0
    .word 0
    .word Default_Handler        /* SVCall */
    .word Default_Handler        /* Debug monitor */
    .word 0
    .word Default_Handler        /* PendSV */
    .word SysTick_Handler        /* SysTick */

    /* STM32F103 medium-density IRQ slots 0..28. */
    .rept 29
    .word Default_Handler
    .endr
    .word TIM3_IRQHandler     /* IRQ 29 */
    .rept 8                   /* IRQ 30..37 */
    .word Default_Handler
    .endr
    .word USART2_IRQHandler   /* IRQ 38 */
    .rept 4                   /* IRQ 39..42 */
    .word Default_Handler
    .endr
.size g_pfnVectors, . - g_pfnVectors

.section .text.Reset_Handler,"ax",%progbits
.type Reset_Handler, %function
.thumb_func
Reset_Handler:
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
1:
    cmp r1, r2
    bcs 2f
    ldr r3, [r0]
    str r3, [r1]
    adds r0, r0, #4
    adds r1, r1, #4
    b 1b
2:
    ldr r1, =_sbss
    ldr r2, =_ebss
    movs r3, #0
3:
    cmp r1, r2
    bcs 4f
    str r3, [r1]
    adds r1, r1, #4
    b 3b
4:
    bl main
    b Default_Handler
.size Reset_Handler, . - Reset_Handler

.section .text.Default_Handler,"ax",%progbits
.type Default_Handler, %function
.thumb_func
Default_Handler:
    b .
.size Default_Handler, . - Default_Handler
