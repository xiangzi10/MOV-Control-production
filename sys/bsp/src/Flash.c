/*
//  Flash.c                             (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Drivers and API for the FLASH memory controller. Provides an interface to
//  the application for erasing and writting FLASH memory.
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

// CMSIS includes
#include <stm32f2xx.h>

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>

// application includes
#include "MyDefs.h"
#include "LovBoard.h"
#include "Flash_public.h"

// Function prototypes:
uint8_t WriteFlashData(uint32_t *, uint32_t *, uint32_t);
uint8_t BlankCheckSector(uint8_t);
uint8_t EraseFlashSector(uint8_t);
void UnlockFlashCR(void);
void LockFlashCR(void);


// Module variables
//
const uint32_t FlashSectorAddresses[MAX_FLASH_SECTORS + 1] =
{
  0x08000000,       // sector  0 start address, 16K
  0x08004000,       // sector  1 start address, 16K
  0x08008000,       // sector  2 start address, 16K
  0x0800c000,       // sector  3 start address, 16K
  0x08010000,       // sector  4 start address, 64K
  0x08020000,       // sector  5 start address, 128K
  0x08040000,       // sector  6 start address, 128K
  0x08060000,       // sector  7 start address, 128K
  0x08080000,       // sector  8 start address, 128K
  0x080a0000,       // sector  9 start address, 128K
  0x080c0000,       // sector 10 start address, 128K
  0x080e0000        // sector 11 start address, 128K
};

const uint32_t FlashSectSize[MAX_FLASH_SECTORS + 1] =
{
  0x4000,           // sector  0, 16K
  0x4000,           // sector  1, 16K
  0x4000,           // sector  2, 16K
  0x4000,           // sector  3, 16K
  0x8000,           // sector  4, 64K
  0x20000,          // sector  5, 128K
  0x20000,          // sector  6, 128K
  0x20000,          // sector  7, 128K
  0x20000,          // sector  8, 128K
  0x20000,          // sector  9, 128K
  0x20000,          // sector 10, 128K
  0x20000,          // sector 11, 128K
};

uint8_t SectorBlankStatus[MAX_FLASH_SECTORS + 1];


// Module macros
// These values are found in the PM0059 FLASH Programming Manual.
#define FLASH_KEY_1           0x45670123
#define FLASH_KEY_2           0xcdef89ab



uint8_t WriteFlashData(uint32_t *buf, uint32_t *faddr, uint32_t wcount)
/*
// Writes a number of 32 bit words specified by 'wcount' into FLASH memory.
// The data is read from '*buf' and written to '*faddr'
//
//
// Receives:  *buf    - pointer to data that will be written into FLASH
//            *faddr  - pointer to FLASH area that will be written
//            wcount  - number of 32 bit words to be written
//
// Returns:   status  - Success = Number of 32 bit words written
//                      Failed  = zero
*/
{
uint8_t status;
uint32_t counter;
uint32_t *faddrc;
uint32_t *bufc;

  // if the write address is not within the bounds of the FLASH memory
  // return indicating the write failed
  if(faddr < (uint32_t *) 0x08000000 || faddr > (uint32_t *) 0x080fffff)
    return FALSE;

  FLASH->SR |= 0xf1;          // clear out any left over error bits
  UnlockFlashCR();            // unlock the FLASH_CR register for writting
  status = 0;                 // init the return status
  faddrc = faddr;             // make copies of the pointers
  bufc = buf;

  // wait here for the flash memory to complete any previous opperation
  while(FLASH->SR & FLASH_SR_BSY)
    taskYIELD();              // relenquish the micro to another task

  FLASH->SR = 0xf1;           // clear out any left over error bits
  FLASH->CR |= FLASH_CR_PG;   // set the program bit and write the 32 bit data

  for(counter = 0; counter < wcount; counter++)
  {
    // do not allow interrupts or other tasks to run while programming
    // a FLASH word. Otherwise the micro ends up at the hard fault handler
    taskENTER_CRITICAL();

    *faddrc = *bufc;          // write data from the buffer to FLASH memory

    // wait here for the flash memory to complete programming
    while(FLASH->SR & FLASH_SR_BSY)
      ;

    taskEXIT_CRITICAL();      // allow interrupts and other tasks
    FLASH->SR |= 1;           // clear the EOP bit

    // if one of the errors occured during programming return FALSE
    if(FLASH->SR & (FLASH_SR_SOP | FLASH_SR_WRPERR | FLASH_SR_PGAERR |
                    FLASH_SR_PGPERR | FLASH_SR_PGSERR))
    {
      FLASH->SR |= 0xf1;      // clear out any left over error bits
      break;                  // leave programming loop
    }

    ++status;
    ++faddrc;                 // increment the pointers for next FLASH
    ++bufc;                   // programming iteration
  }

  // programming complete, reset the program bit and lock FLASH_CR
  FLASH->CR &= ~FLASH_CR_PG;  // disable FLASH programming
  LockFlashCR();              // lock FLASH_CR from being written
  FLASH->SR = 0xf1;           // clear out any left over error bits

  // if the programming completed without error, verify it here
  if(status == wcount)
  {
    status = 0;
    faddrc = faddr;           // make copies of the pointers
    bufc = buf;

    // verify the FLASH memory with the buffer data
    for(counter = 0; counter < wcount; counter++)
    {
      // if the FLASH does not mirror the buffer
      if(*faddrc++ != *bufc++)
        break;                // exit loop

      else
        ++status;             // this word verified, count it
    }
  }

  return status;              // and return the programming status
}


uint8_t EraseFlashSector(uint8_t sector)
/*
// Erases the complete sector of FLASH memory given by 'sector'. The sector
// is then blank checked and the results of this check are returned.
//
//
// Receives:  sector - the FLASH sector to be erased
//
// Returns:   status - FLASH_BLANK, FLASH_ERASURE_ERROR
*/
{
uint8_t status;

  status = FLASH_BLANK;

  // wait here for the flash memory to become available for writing
  while(FLASH->SR & FLASH_SR_BSY)
    taskYIELD();              // relenquish the micro to another task

  // unlock the FLASH_CR register for writting
  UnlockFlashCR();

  // set the sector identifier and the secter erase bit
  FLASH->CR |= ((sector << 3) | FLASH_CR_SER);

  // do not allow interrupts or other tasks to run while programming
  // a FLASH word. Otherwise the micro ends up at the hard fault handler
  taskENTER_CRITICAL();

  FLASH->CR |= FLASH_CR_STRT; // start the erasure process

  // wait here for the flash memory to complete the erasure
  while(FLASH->SR & FLASH_SR_BSY)
    ;              // relenquish the micro to another task

  taskEXIT_CRITICAL();        // allow interrupts and other tasks

  FLASH->CR &= ~0x00ff;       // and off sector number and erase bits
  LockFlashCR();              // lock FLASH_CR from writes

  // blank check the sector and return the results of the check
  if(BlankCheckSector(sector) == FLASH_NOT_BLANK)
    status = FLASH_ERASURE_ERROR;

  return status;
}


uint8_t BlankCheckSector(uint8_t sector)
/*
// reads an entire FLASH memory sector 'sector' and returns a result of
// either blank 'TRUE' or not blank 'FALSE'.
//
//
// Receives:  sector - the FLASH sector to be blankchecked
//
// Returns:   status - FLASH_BLANK, FLASH_NOT_BLANK
*/
{
uint8_t status;       // return flag
uint32_t fcount;      // number of bytes checked
uint32_t *flash;      // 'flash' is used as the flash address keeper

  // point to the first address in the sector to be checked
  flash = (uint32_t *) FlashSectorAddresses[sector];
  fcount = 0;           // init 'bytes checked' counter
  status = FLASH_BLANK; // init return flag to indicate 'sector blank'

  // blankcheck the indicated flash sector from start address to its end
  while(fcount < FlashSectSize[sector])
  {
    // if these 4 bytes are not blank
    if(*flash != 0xffffffff)
    {
      status = FLASH_NOT_BLANK; // set the status flag to 'not blank'
      break;
    }

    // the last 4 bytes were blank, update the flash pointer and the
    // 'bytes checked' counter to check the next 4 bytes

    // because 'flash' is a pointer of type uint32_t a single increment
    // causes it to be increase by 4 not 1
    ++flash;
    fcount += 4;      // fcount is simply a byte counter and must be
                      // incremented by 4
  }

  return status;      // return the blank status flag
}


void UnlockFlashCR(void)
/*
// Unlocks the FLASH CONTROL REGISTER for writing.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  FLASH->KEYR = FLASH_KEY_1;
  FLASH->KEYR = FLASH_KEY_2;
}


void LockFlashCR(void)
/*
// Locks the FLASH CONTROL REGISTER preventing writes to it.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  FLASH->CR |= FLASH_CR_LOCK;
}











