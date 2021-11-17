/*
//  BackupDomain.h                    (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.4
//
// ***************************************************************************
//
//  Purpose:
//
//  Parameter passing between the application and the boot loader is performed
//  using the 4KB backup SRAM on the microcontroller. Because the application
//  and the boot loader are 2 separate projects the locations of the parameters
//  must be hard coded in each to absolute addresses so that both may access
//  the parameters correctly.
//
// ***************************************************************************
*/


// *p_reasonForBootloader "Reason" constants
enum
{
  rfb_NONE = 0,
  rfb_MENU_REQUEST
};


// BackupDomain variable declarations
//
// these poionters are initialized by the function
// "void InitInterAppPointers(void)" This function must be called once during
// system reset inits prior to attempting to use them. They point at locations
// in the 4KB backupp SRAM that are used for 2 way communication between the
// bootloader and the application

// App to Bootloader communications
extern uint8_t *p_reasonForBootloader;
extern uint8_t *p_menuRequested;
extern uint32_t *p_sysFlags;


// Bootloader to App communications
extern uint32_t *p_RCC_CSR_reg;
extern uint8_t *p_OperationStatus;


extern uint8_t *p_speakerVolume;

// BackupDomain prototypes
extern void OpenBackupDomainAccess(void);
extern void CloseBackupDomainAccess(void);
extern void SetBackupSRAMpower(uint8_t);
extern void InitInterAppPointers(void);
extern void ResetInterAppArguments(void);







