/*
// Flash.h                              (c) 2012 Henny Penny Corp. - Eaton, OH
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



// User defined data types
//



// Module function prototypes made external for the application
//
//extern uint8_t WriteFlashData(uint32_t *, uint32_t *, uint32_t);
//extern uint8_t BlankCheckSector(uint8_t);
//extern uint8_t EraseFlashSector(uint8_t);
extern void UnlockFlashCR(void);
extern void LockFlashCR(void);


// Module variables made external for the application
//
//extern const uint32_t FlashSectorAddresses[MAX_FLASH_SECTORS + 1];
//extern const uint32_t FlashSectSize[MAX_FLASH_SECTORS + 1];
//extern uint8_t SectorBlankStatus[MAX_FLASH_SECTORS + 1];