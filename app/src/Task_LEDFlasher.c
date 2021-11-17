/*
//  Task_LEDFlasher.c                 (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.2
//
// ***************************************************************************
//
//  LIMITATIONS/RESTRICTIONS:
//
//  This code is written and compiled for the STmicro STM32F2xx family
//  of ARM microcontrollers.  These functions address hardware specific to
//  the STM32F205ZGT microcontroller and the Tiger Rev A Control Board.
//
//  See Protos.h for a complete list of functions in this module.
//  See Vars.h for a complete list of variables global and local to this module.
//  See Revs.h for application and module revision levels.
//
// ***************************************************************************
*/

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// CMSIS includes
// #include <stm32f2xx.h>

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>

// application includes
#include "MyDefs.h"
#include "Task_LEDFlasher.h"
#include "LEDFlasher_public.h"

// hcc FAT File System and disk device driver includes
//#include "hcc/src/api/api_fat.h"

// application includes
//#include "../Board.h"
//#include "../Protos.h"
//#include "../Vars.h"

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

	initLedPort();

  	// init xLastWakeTime for use with vTaskDelayUntil()
  	xLastWakeTime = xTaskGetTickCount();

  	while(TRUE)
  	{
		// block this task from running for the LED toggle period
    	vTaskDelayUntil(&xLastWakeTime, (500 / portTICK_RATE_MS));

		toggleAliveLED();
    	
  	}

// Code never gets here.  So, compiler wants to optimize and gives Pe111 warning.
// Disable this warning and then reenable.

  	// if for any reason task execution reaches this point the task
  	// must delete itself befor it executes its return instruction
  	vTaskDelete(NULL);
}
