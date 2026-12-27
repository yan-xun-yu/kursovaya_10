/**
 * startup_stm32f429.s — STM32F429ZI 最小启动文件
 * 复位后初始化 .data / .bss，然后跳转到 main()
 */
  .syntax unified
  .cpu cortex-m4
  .fpu softvfp
  .thumb

  .global  g_pfnVectors
  .global  Default_Handler

/*-------------------------------------------------------------------------*/
/* 中断向量表（前 16 个系统向量，足够本闪烁程序使用）                      */
/*-------------------------------------------------------------------------*/
  .section  .isr_vector,"a",%progbits
  .type  g_pfnVectors, %object
g_pfnVectors:
  .word  _estack                   /* 0  初始栈指针 */
  .word  Reset_Handler             /* 1  复位 */
  .word  NMI_Handler               /* 2  NMI */
  .word  HardFault_Handler         /* 3  HardFault */
  .word  MemManage_Handler         /* 4  MemManage */
  .word  BusFault_Handler          /* 5  BusFault */
  .word  UsageFault_Handler        /* 6  UsageFault */
  .word  0                         /* 7  保留 */
  .word  0                         /* 8  保留 */
  .word  0                         /* 9  保留 */
  .word  0                         /* 10 保留 */
  .word  SVC_Handler               /* 11 SVCall */
  .word  DebugMon_Handler          /* 12 DebugMon */
  .word  0                         /* 13 保留 */
  .word  PendSV_Handler            /* 14 PendSV */
  .word  SysTick_Handler           /* 15 SysTick */
  .size  g_pfnVectors, .-g_pfnVectors

/*-------------------------------------------------------------------------*/
/* 复位处理函数                                                             */
/*-------------------------------------------------------------------------*/
  .section  .text.Reset_Handler
  .weak  Reset_Handler
  .type  Reset_Handler, %function
Reset_Handler:
  ldr   sp, =_estack

  /* 拷贝 .data 段（初值从 Flash 复制到 RAM） */
  movs  r1, #0
  b     LoopCopyDataInit

CopyDataInit:
  ldr   r3, =_sidata
  ldr   r3, [r3, r1]
  str   r3, [r0, r1]
  adds  r1, r1, #4

LoopCopyDataInit:
  ldr   r0, =_sdata
  ldr   r3, =_edata
  adds  r2, r0, r1
  cmp   r2, r3
  bcc   CopyDataInit

  /* 清零 .bss 段 */
  ldr   r2, =_sbss
  b     LoopFillZerobss

FillZerobss:
  movs  r3, #0
  str   r3, [r2], #4

LoopFillZerobss:
  ldr   r3, =_ebss
  cmp   r2, r3
  bcc   FillZerobss

  /* 进入主函数 */
  bl    main
  bx    lr
  .size  Reset_Handler, .-Reset_Handler

/*-------------------------------------------------------------------------*/
/* 默认中断处理（死循环，捕获意外异常）                                    */
/*-------------------------------------------------------------------------*/
  .section  .text.Default_Handler,"ax",%progbits
Default_Handler:
Infinite_Loop:
  b  Infinite_Loop
  .size  Default_Handler, .-Default_Handler

/*-------------------------------------------------------------------------*/
/* 弱符号别名，把所有未使用的中断指向 Default_Handler                      */
/*-------------------------------------------------------------------------*/
  .weak  NMI_Handler
  .thumb_set NMI_Handler,Default_Handler
  .weak  HardFault_Handler
  .thumb_set HardFault_Handler,Default_Handler
  .weak  MemManage_Handler
  .thumb_set MemManage_Handler,Default_Handler
  .weak  BusFault_Handler
  .thumb_set BusFault_Handler,Default_Handler
  .weak  UsageFault_Handler
  .thumb_set UsageFault_Handler,Default_Handler
  .weak  SVC_Handler
  .thumb_set SVC_Handler,Default_Handler
  .weak  DebugMon_Handler
  .thumb_set DebugMon_Handler,Default_Handler
  .weak  PendSV_Handler
  .thumb_set PendSV_Handler,Default_Handler
  .weak  SysTick_Handler
  .thumb_set SysTick_Handler,Default_Handler
