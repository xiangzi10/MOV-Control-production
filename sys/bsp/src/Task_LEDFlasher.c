/*
//  Task_LEDFlasher.c                   (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  Flashes the heart beat LED once per second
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

#define task_ledflasherc 1      // for protos.h and vars.h

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// CMSIS includes
#include <stm32f2xx.h>

#include "MyDefs.h"

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>




// Module function prototypes
void vLedFlasherTask(void *);


// Module variables
//
xTaskHandle LedFlashHandle;



void vLedFlasherTask(void *pvParameters)
/*
// Unblocked every 500 millie seconds to toggle the on/off state
// of the LED.
//
//
// Receives:  *pvParameters - pointer to task parameter(s)
//
// Returns:   void
*/
{
portTickType xLastWakeTime;

  /*
  // all task initializers happen here prior to entering the task's
  // infinite loop, ( while(TRUE) )
  */


  // PORTE bit 9 is the Heart Beat LED driver 0 = on, 1 = off
  GPIOE->MODER |= GPIO_MODER_MODER9_0;

  // set the output type to push/pull
  GPIOE->OTYPER &= ~GPIO_OTYPER_OT_9;

  GPIOE->BSRRH = 0xffff;         // reset all output bits (turns the LED on)

  // init xLastWakeTime for use with vTaskDelayUntil()
  xLastWakeTime = xTaskGetTickCount();

  while(TRUE)
  {
    // block this task from running for the LED toggle period
    vTaskDelayUntil(&xLastWakeTime, (500 / portTICK_RATE_MS));

    GPIOE->ODR ^= BIT9;         // toggle the LED on/off
  }

  // if for any reason task execution reaches this point the task
  // must delete itself before it executes its return instruction
  vTaskDelete(NULL);
}