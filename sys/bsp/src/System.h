/*
// System.h                             (c) 2012 Henny Penny Corp. - Eaton, OH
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
#define NVIC_SYSTICK_CTRL		(( volatile unsigned long *) 0xe000e010)
#define MAX_ERR_CODES       14


// User defined data types
//
typedef void (*p_v_Func_v)(void);

//typedef struct
//{
//  void (*MONinitUsart)(void);
//  uint8_t (*MONputChar)(char);
//  void (*MONputString)(char *);
//  uint16_t (*MONgetChar)(void);
//  void (*MONgetString)(char *);
//  uint8_t *MON_Tx_active;
//} MON;



// Module function prototypes made external for the application
//
extern void SystemHardwareInits(void);
//extern void SoftwareInits(void);
//extern void HardwareInits(void);
//extern uint16_t SetDisplayRefreshRate(uint16_t);
extern void ExitApp(void);
//extern void GetMONpointers(MON, xSemaphoreHandle *);



// Module variables made external for the application
//

//extern void (*MONinitUsart)(void);
//extern uint8_t (*MONputChar)(char);
//extern void (*MONputString)(char *);
//extern uint16_t (*MONgetChar)(void);
//extern void (*MONgetString)(char *);
//extern uint8_t *MON_Tx_active;

// extern xSemaphoreHandle *CntSem_CharReceived;



