/*
//  Main.c                  (c) Henny Penny Corp. - Eaton, OH - 2011-2025
// ***************************************************************************
//
//  Project:   MOV Control - ARM
//  Author:    Harold Ritter, Greg Smith, Craig Vagedes Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.4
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

#include "MyDefs.h"

// OpenRTOS includes
#include <FreeRTOS.h>  // wtf?
#include <task.h>
#include <queue.h>
#include <semphr.h>

#include "sysApi.h"

#include "Watchdog_public.h"
#include "BackupDomain_public.h"

#include "Main.h"
#include "Task_MainLoop.h"
#include "Task_LEDFlasher.h"
//#include "Task_LineEdit.h"
//#include "Task_Parse.h"

// Variables:
xTaskHandle MainHandle;




// Function prototypes:

void CreateAppTasksSemsQueues(void);


int main(void)
/*
// Application main function.
//
// NOTE: CMSIS is now responsible for initializing the clock module. This is
//       performed by the function "static void SetSysClock(void)" in the file
//       "system_stm32f2xx.c" beginning at line 214. The clock module init is
//       performed from the call to void target_init(void) in file "SysInits.c",
//       function "void HardwareInits(void)."
//
//       For information on processor and bus clock frequencies see Revisions.h
//       under the heading "***   System Clock Module Setup   ***"
//
//
// Receives:  void
//
// Returns:   not applicable, main should never return
*/
{
	wdogInitWatchdogTimerAndActivate();

	SoftwareInits();            // perform the necessary var and pointer inits

	HardwareInits();            // initialize the peripheral hardware modules

	CreateAppTasksSemsQueues(); // create all RTOS objects

	// if the RTOS scheduler is successful in creating the idle task it
	// will never return
	vTaskStartScheduler();

	// this loop is reached only if there was not enough memory on
	// the heap for the scheduler to create the idle task
	while(TRUE)
    ;
}


void CreateAppTasksSemsQueues(void)
/*
// Create the application tasks and their associated RTOS managed semephores
// queues and other objects. All RTOS managed objects created and initialized
// here are declared in vars.h under the heading "Task Objects and Constants"
//
//
// Receives:  void
//
// Returns:   void
*/
{
// The result value can only be one of two values for xTaskCreate on FreeRTOS v9.0.0:
// pdPASS: (1) - task created successfully.
// errCOULD_NOT_ALLOCATE_REQUIRED_MEMORY: (-1) - task not created.
// The definitions can be found in sys\FreeRTOS v9.0.0\Source\include\projdefs.h.
volatile portBASE_TYPE Result;

  // Main Task Creation
  // this task runs all the time and is never blocked. It is the application
  // main loop.
  Result = xTaskCreate(vMainTask,       // function implementing the task
              "LEGACY_MAIN_Task",       // ASCII task identifier
              MAIN_TASK_STACKSIZE,      // task stack size
              NULL,                     // task parameters pointer
              MAIN_TASK_PRIORITY,       // task priority
              &MainHandle);             // task handle

  if (Result != pdPASS)
  {
	  // Log that main task was not created.
	  // Need a variable that triggers a later Activity Log entry.
  }

  /* -----------------------------------------------------------------------*/
/*
  // Command Line Editor Task Creation
  // create the command line editor task and its associated objects
  Result = xTaskCreate(vLineEditTask,   // function implementing the task
              "EDLIN_Task",             // ASCII task identifier
              EDLIN_TASK_STACKSIZE,     // task stack size
              NULL,                     // task parameters pointer
              EDLIN_TASK_PRIORITY,      // task priority
              &EdLinHandle);            // task handle

  // create the semaphore that the line editor task will block on while
  // waiting for a character to be received from the console
  CntSem_CharReceived = xSemaphoreCreateCounting(200, 0);
*/
  /* -----------------------------------------------------------------------*/
/*
  // Parse Task Creation
  // this task runs periodically by blocking on vTaskSuspend() waiting for
  // the line editor task to resume it. vLineEditTask resumes this task
  // after every ENTER key press (0x0d or '\r') detection
  Result = xTaskCreate(vParseAndExecuteTask,     // function implementing the task
              "PARSE_Task",             // ASCII task identifier
              PARSE_TASK_STACKSIZE,     // task stack size
              &cmdline,                 // task parameters pointer
              PARSE_TASK_PRIORITY,      // task priority
              &ParseHandle);            // task handle
*/
  /* -----------------------------------------------------------------------*/

  // LED flasher task creation
  // this task runs periodically by blocking on vTaskDelayUntil()
  // instead of a semephore
  Result = xTaskCreate(vLedFlasherTask, // function implementing the task
              "Flasher_Task",           // ASCII task identifier
              LED_FLASH_TASK_STACKSIZE, // task stack size
              NULL,                     // task parameters pointer
              LED_FLASH_TASK_PRIORITY,  // task priority
              &LedFlashHandle);         // task handle

  if (Result != pdPASS)
  {
	  // Log that led flasher task was not created.
	  // Need a variable that triggers a later Activity Log entry.
  }

  /* -----------------------------------------------------------------------*/
}


