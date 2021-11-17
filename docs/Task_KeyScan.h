/*
// Task_KeyScan.h                       (c) 2012 Henny Penny Corp. - Eaton, OH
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

// macros
//
#define KEYSCAN_TASK_STACKSIZE   (configMINIMAL_STACK_SIZE + 32)
#define KEYSCAN_TASK_PRIORITY    ( tskIDLE_PRIORITY + 5 )
#define MAX_SCANCODES       20
#define NO_KEY               0
#define MAX_KEY_BUF         15

enum
{
  NO_REPEAT = 0,
  INITIAL_DELAY,
  REPEATING
};


// User defined data types
//



// Module function prototypes made external for the application
//
extern void vKeyScanTask(void *);
extern void PutKey(uint8_t);
extern uint8_t GetKey(void);
extern uint8_t KeyIsPressed(uint8_t);
extern void EnableKeyRepeat(uint8_t, uint16_t, uint16_t);
extern void DisableKeyRepeat(uint8_t);



// Module variables made external for the application
//
extern xTaskHandle KeyScanHandle;
extern xSemaphoreHandle BinSem_ScanKeys;
extern uint8_t CurrentRepeatKey;

