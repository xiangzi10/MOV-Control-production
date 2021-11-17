#ifndef MAIN_H
#define MAIN_H

/* Application specific configuration options. */
#include "FreeRTOSConfig.h"
#include "task.h"

// Main Loop Task Costants and Macros
#define MAIN_TASK_STACKSIZE   (configMINIMAL_STACK_SIZE + 1024 + 512)
#define MAIN_TASK_PRIORITY    ( tskIDLE_PRIORITY + 1 )

// Line Editor Task Costants and Macros
#define EDLIN_TASK_STACKSIZE     (configMINIMAL_STACK_SIZE + 32)
#define EDLIN_TASK_PRIORITY      ( tskIDLE_PRIORITY + 2 )

// Parse Task Costants and Macros
#define PARSE_TASK_STACKSIZE     (configMINIMAL_STACK_SIZE + 1024)
#define PARSE_TASK_PRIORITY      ( tskIDLE_PRIORITY + 3 )

// LED Flasher Task Costants and Macros
#define LED_FLASH_TASK_STACKSIZE  (configMINIMAL_STACK_SIZE)
#define LED_FLASH_TASK_PRIORITY   ( tskIDLE_PRIORITY + 4 )

#endif // MAIN_H