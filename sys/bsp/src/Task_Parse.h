/*
// Task_Parse.h                         (c) 2012 Henny Penny Corp. - Eaton, OH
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

// >>> cjv

// THIS FILE NEEDS TO BE REMOVED, ALREADY HAVE A Task_Parse.h IN THE APP. AREA.

// >>> 

// macros
//
//#define PARSE_TASK_STACKSIZE     (configMINIMAL_STACK_SIZE + 1024)
//#define PARSE_TASK_PRIORITY      ( tskIDLE_PRIORITY + 2 )
//#define SEND_PROMPT   MONputString(sysprompt)
//#define DUMP_LEGEND   MONputString("Address +  0  1  2  3  4  5  6  7 -  8  9  A  B  C  D  E  F   0123456789ABCDEF\n\r")
//#define MAX_CNSL_CMD   12
//#define MAX_PRM   12
//#define CLR_SCR   "[2j"

/*
enum
{
  ToManyParms = 1,
  ToFewParms,
  StartAddressOutofBounds,
  ParmsOutofBounds,
  AddressOutofBounds
};
*/

// User defined data types
//



// Module function prototypes made external for the application
//
// extern void vParseAndExecuteTask(void *);



// Module variables made external for the application
//
//extern xTaskHandle ParseHandle;
//extern char sysprompt[];
//extern void (*MONinitUsart)(void);
//extern uint8_t (*MONputChar)(char);
//extern void (*MONputString)(char *);
//extern uint16_t (*MONgetChar)(void);
//extern void (*MONgetString)(char *);
//extern uint8_t *MON_Tx_active;

// declared in the hcc code
extern unsigned char sos_flag;