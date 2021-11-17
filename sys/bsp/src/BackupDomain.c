/*
//  BackupDomain.c                      (c) 2012 Henny Penny Corp. - Eaton, OH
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

// CMSIS includes
#include <stm32f2xx.h>

// application includes
#include "LovBoard.h"
#include "BackupDomain.h"

#include "BackupDomain_public.h"

// Function prototypes:
void OpenBackupDomainAccess(void);
void CloseBackupDomainAccess(void);
void SetBackupSRAMpower(uint8_t);
void InitInterAppPointers(void);
void ResetInterAppArguments(void);

// Variable declarations:
// App to Bootloader communications
uint8_t *p_reasonForBootloader;
uint8_t *p_menuRequested;
uint32_t *p_sysFlags;


// Bootloader to App communications
uint32_t *p_RCC_CSR_reg;
uint8_t *p_OperationStatus;
char *p_ThisAssembly;

// system parameters
uint8_t *p_speakerVolume;


void OpenBackupDomainAccess(void)
/*
// Opens the Backup Domain by setting the bit "Disable Protection".
// DBP: Disable backup domain write protection.
//
//
// Receives:  void
//
// Returns:   void
*/
{
	// Enable access to the Backup Domain
	// The backup domain will remain unlocked until software relocks it.
	PWR->CR |= PWR_CR_DBP;
}



void CloseBackupDomainAccess(void)
/*
// Closes the Backup Domain by resetting the "Disable Protection".
// bit.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // Disable access to the Backup Domain
  // The backup domain will remain locked until software unlocks it.
  PWR->CR &= ~PWR_CR_DBP;
}



void SetBackupSRAMpower(uint8_t powerSwitch)
/*
// Sets the power to the 4KB backup domain SRAM to ON or OFF determined
// by 'powerSwitch'.
// PWR_CSR - Power control/status register.
// BRE - Backup Regulator Enable.
//
// Receives:  powerSwitch - BUP_ON or BUP_OFF only
//
// Returns:   0 = OK, > 0 = 'powerSwitch' invalid >>> currently not implimented, no return.
*/
{
  if(powerSwitch == BUP_ON)
  {
    // Enable the battery backed SRAM in the backup domain.
    RCC->AHB1ENR |= RCC_AHB1ENR_BKPSRAMEN; 	// Backup SRAM interface clock enabled.
    PWR->CSR |= PWR_CSR_BRE;    					// power up the battery backed SRAM
  }

  else if(powerSwitch == BUP_OFF)
  {
    // Disable the battery backed SRAM in the backup domain.
    RCC->AHB1ENR &= ~RCC_AHB1ENR_BKPSRAMEN;	// Backup SRAM interface clock disabled.
    PWR->CSR &= ~PWR_CSR_BRE;    				// power down the battery backed SRAM
  }
}


void InitInterAppPointers(void)
/*
// Hard codes the locations of the inter-application communications pointers
// that point to arguments located in the Backup SRAM.
//
// These arguments allow 2 way communications between the application and the
// bootloader.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // Legend
  //                      Pointer      Address it
  // Pointer arg          type         points to

  // initialize the backup SRAM uint32_t type pointers
  // alligned on 32 bit boundaries
  p_sysFlags =            (uint32_t *) 0x40024fe0;	// Sytem flags.
  p_RCC_CSR_reg =         (uint32_t *) 0x40024fe4;	// Set by bootloader, reason for reset flags.


  // initialize the backup SRAM uint16_t type pointers
  // alligned on 16 bit boundaries


  // initialize the backup SRAM uint8_t type pointers
  // alligned on 8 bit boundaries
  p_reasonForBootloader = (uint8_t  *) 0x40024ff8;	// Set by app., reason app. called bootloader.
  p_menuRequested       = (uint8_t  *) 0x40024ff9;	// Set by app., specific menu req. update, restore, export.
  p_OperationStatus     = (uint8_t  *) 0x40024ffa;	// Set by bootloader.  Success, canceled, failed, etc.
  p_speakerVolume       = (uint8_t  *) 0x40024ffb;	// Set by app. when changing volume.  BL then uses.
  p_ThisAssembly        = (char *)     0x40024fd0;	// Let's app. know assembly number of board.
}


void ResetInterAppArguments(void)
/*
// Resets the inter-application arguments to their benign state. It is the
// applications responsibility to write these arguments prior to rebooting
// to the Bootloader.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // reset the application's arguments to the bootloader
  *p_reasonForBootloader = rfb_NONE;
  *p_menuRequested = NO_MENU;
}





