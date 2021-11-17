/*
// sysApi.h                  (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Header file for the Tiger Board BSP library file.
//  Library file: sys.a
//
//  This header must be included to utilize the BSP library.
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.09.06: Initial Release
//		GJS - 2012.11.27: Merged sysApi.h and TigerBSP_v000.001.h files.
//
//
// ***************************************************************************
*/

#ifndef SYS_API_H
#define SYS_API_H

#include <stdint.h>

// OpenRTOS includes
#include "FreeRTOS.h"
#include <semphr.h>

#include "DDrvr_public.h"
#include "Flash_public.h"
#include "GPTimer2_public.h"	// Needed for SYSTMR typedef.


/*
// ******************     macros     ******************
*/
// Vref/DAC_MAX_VAL = 3.3VDC/4095 = DACout voltage change per each lsb change
// #define DAC_STEP_VAL             .00080586
//#define MAX_FLASH_SECTORS      11 >>> put in Flash_public.h
#define NO_KEY                  0

// returned by USxGetChar() and MONgetChar() when called with an empty
// Rx buffer
#define BUF_EMPTY         (uint16_t) 0x0100

// *** time constants for use with the system software timers ***
//
// usage example for a timer of 15 millie seconds:
//
// SYSTMR timer_status;   // declare a timer status var
//
// StartTimer(15 MILLIESECONDS, &timer_status);
//
// 'timer_status' always equals the time remaining in 100us units
// The started timer has lapsed when 'timer_status' = 0
//
//#define MINUTES           * 600000
//#define SECONDS           *  10000
//#define MILLIESECONDS     *     10
//#define TENTHMILLIES      *      1

// For use with 1000 usec period timer 2.
#define MINUTES           * 60000
#define SECONDS           *  1000
#define MILLIESECONDS     *     1

//#define MAX_SYS_TIMERS    7			// >>> now defined in bsp\GPTimer2.h.  cjv.
#define NO_TIMER          0xff      // returned by StartTimer() if no system
                                    // timer was available (all in use)
// display parameter enum
enum{
  dmPRINT_LEFT = 0,
  dmPRINT_CENTER,
  dmPRINT_RIGHT
};

// spinner parameter enum
enum
{
  NO_SPINNER = 0,
  DO_SPINNER,
  START_SPINNER
};


// *** Backup Domain enum constants ***
enum
{
  rfb_NONE = 0,
  rfb_MENU_REQUEST
};


/*
// ******************     User defined data types     ******************
*/

//typedef struct
//{
//  void (*MONinitUsart)(void);
//  uint8_t (*MONputChar)(char);
//  void (*MONputString)(char *);
//  uint16_t (*MONgetChar)(void);
//  void (*MONgetString)(char *);
//  uint8_t *MON_Tx_active;
//} MON;

/*
// *****  BSP Library function prototypes made public to the application  *****
*/
// system functions
extern void SystemHardwareInits(void);
//extern void SetDisplayRefreshRate(uint16_t);
//extern void ExitBootLoader(void);
// extern void GetMONpointers(MON, xSemaphoreHandle *);
extern void SoftwareInits(void);
extern void HardwareInits(void);
extern void ExitToBootLoader(void);

// Watchdog functions
//extern void wdogInitWatchdogAndActivate( void );
//extern void wdogReloadWatchdogTimer( void );

// Backup Domain functions
extern void OpenBackupDomainAccess(void);
extern void CloseBackupDomainAccess(void);
extern void SetBackupSRAMpower(uint8_t);
extern void InitInterAppPointers(void);
extern void ResetInterAppArguments(void);

// Flash memory functions
extern uint8_t WriteFlashData(uint32_t *, uint32_t *, uint32_t);
extern uint8_t BlankCheckSector(uint8_t);
extern uint8_t EraseFlashSector(uint8_t);
//extern void UnlockFlashCR(void);
//extern void LockFlashCR(void);

// Display control functions
extern void BlankDisplay(void);
extern void UnBlankDisplay(void);
extern void DoSpinner(char *, uint8_t, uint8_t);

// consol key input access function
extern uint8_t GetKey(void);
extern uint8_t KeyIsPressed(uint8_t);
extern void EnableKeyRepeat(uint8_t, uint16_t, uint16_t);
extern void DisableKeyRepeat(uint8_t);

// Usart #3 access functions
//extern uint8_t US3PutChar(char ch);
//extern void US3PutString(char *);
//extern uint16_t US3GetChar(void);
//extern void US3GetString(char *);

// Usart #6 access functions
//extern uint8_t US6PutChar(char ch);
//extern void US6PutString(char *);
//extern uint16_t US6GetChar(void);
//extern void US6GetString(char *);




/*
// *****     Module variables made public to the application     *****
*/
// System vars
//extern void (*MONinitUsart)(void);
//extern uint8_t (*MONputChar)(char);
//extern void (*MONputString)(char *);
//extern uint16_t (*MONgetChar)(void);
//extern void (*MONgetString)(char *);
//extern uint8_t *MON_Tx_active;

// *** Backup Domain vars ***
// App to Bootloader communications
extern uint8_t *p_reasonForBootloader;
extern uint8_t *p_menuRequested;
extern uint32_t *p_sysFlags;

// Bootloader to App communications
extern uint32_t *p_RCC_CSR_reg;
extern uint8_t *p_OperationStatus;

// Flash memory vars
extern const uint32_t FlashSectorAddresses[MAX_FLASH_SECTORS + 1];
extern const uint32_t FlashSectSize[MAX_FLASH_SECTORS + 1];
extern uint8_t SectorBlankStatus[MAX_FLASH_SECTORS + 1];

// consol key input access vars
extern uint8_t CurrentRepeatKey;


// Usart #3 & #6 control vars
//extern uint8_t Tx3_active;
//extern uint8_t Tx6_active;

extern const char months[12][10];
extern const char days[7][10];


#endif	//SYS_API_H
