/*
// Task_LEDFlasher.h                    (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - APP
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//
//
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/

#ifndef TASK_LED_FLASHER_H
#define TASK_LED_FLASHER_H

// macros
//
#define LED_FLASH_TASK_STACKSIZE  (configMINIMAL_STACK_SIZE)
#define LED_FLASH_TASK_PRIORITY   ( tskIDLE_PRIORITY + 3 )

// User defined data types
//


// Module function prototypes made external for the application
//
extern void vLedFlasherTask(void *);


// Module variables made external for the application
//
extern xTaskHandle LedFlashHandle;

#endif // TASK_LED_FLASHER_H

