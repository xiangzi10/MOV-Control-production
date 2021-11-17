/*
//  Task_ReFlash.c                    (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.2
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

#define task_reflashc 1        // for protos.h and vars.h

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// CMSIS includes
#include <stm32f2xx.h>


// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>


// hcc FAT File System and disk device driver includes
#include "hcc/src/api/api_fat.h"
#include "hcc/src/api/api_mdriver_mst.h"    // usb mass storage driver includes
#include "hcc/src/api/api_mdriver_mmcsd.h"  // sdio driver includes


// application includes
#include "Typedefs.h"
#include "CompBoard.h"
#include "protos.h"
#include "vars.h"



void vReFlashTask(void *pvParameters)
/*
// The reflash task performs a reflash of the Tiger board from a binary file
// on drive A (USB flash drive) if such a file exists.
//
// A backup of the application currently in the flash memory is first written
// to the drive. The application area of the flash is then erased and rewritten
// with the new appp file. 3 attempts are made to boot the new app file. If it
// does not boot then the system is restored from the backup file.
//
//
// Receives:  *pvParameters - pointer to task parameter(s)
//
// Returns:   void
*/
{
uint16_t ch;
portTickType xLastWakeTime;
uint32_t amode;
uint32_t alckr;
uint32_t aafrh;


  /*
  // all task initializers happen here prior to entering the task's
  // infinite loop, ( while(TRUE) )
  */

  // necessary delay here to allow the drives to be ready
  vTaskDelay(250);

  f_enterFS();                // start the FAT for this task
  f_chdrive(DRV_A);           // and log to drive a:

  // system has just started. Mark these status flags appropriately
  SystemDriveAstatus = DRIVE_MISSING;
  SystemDriveBstatus = DRIVE_MISSING;
  BackupFileStatus = UNVERIFIED;
  AppFileStatus = UNVERIFIED;
  FlashAppStatus = UNVERIFIED;

  AppAreaEndAddress = 0;
  NoAppWarn = TRUE;
  InitOnceA = 0;
  InitOnceB = 0;

  // init xLastWakeTime for use with vTaskDelayUntil()
  xLastWakeTime = xTaskGetTickCount();

  // reflash task main loop
  while(TRUE)
  {
    // this task runs at 4 Hz or every 250mS
    vTaskDelayUntil(&xLastWakeTime, (250 / portTICK_RATE_MS));

    // checks and records the status of disks, files and FLASH memory used
    // in maintaining the system
    GetSystemResourceStatus();

    amode = GPIOA->MODER;
    alckr = GPIOA->LCKR;
    aafrh = GPIOA->AFR[1];

    // if there is an authenticated application file present for reflashing
    // the fryer then update the fryer using that file if the user grants
    // permission
    if(AppFileStatus == FILE_GOOD && ReFlashPermissionApp == FALSE)
    {
      // suspend the line editor task to prevent it from capturing key presses
      // so that this task may capture the user's input
      vTaskSuspend(EdLinHandle);

      // inform the user that an update exists and ask for permission to reflash
      MONputString("\n\n\r   An update exists for this fryer at B:\\ReFlash\\ \n\n\r");
      MONputString("\n\n\r        Do you wish to update this fryer?  (Y/N)\n\n\r");

      ch = 0;             // init the key input buffer

      // retrieve user inout until a valid response is given
      while(ch != 'Y' && ch != 'N')
      {
        ch = MONgetChar();  // get a character from the console

        if(ch > 'a')        // if it is a lower case char
          ch -= 0x20;       // convert it to an upper case
      }

      // record the users permission input
      ReFlashPermissionApp = ch;

      // un-suspend or resume the line editor task previouosly suspended
      // for proper opperation
      vTaskResume(EdLinHandle);

      // if the user granted permission update this fryer
      if(ch == 'Y')
        DoFryerUpdate();

      else            // else redisplay the prompt and do nothing
        SEND_PROMPT;

      if(FlashAppStatus != FLASH_GOOD)
        NoAppWarn = TRUE;
    }

    // if there is an authenticated system restore file present for reflashing
    // the fryer and there is no application present in FLASH memory use it to
    // program the fryer if the user grants permission
    if(BackupFileStatus == FILE_GOOD && FlashAppStatus != FLASH_GOOD
                        && ReFlashPermissionSR == FALSE)
    {
      // suspend the line editor task to prevent it from capturing key presses
      // so that this task may capture the user's input
      vTaskSuspend(EdLinHandle);

      // inform the user that an update exists and ask for permission to reflash
      MONputString("\n\n\r   The fryer application in FLASH memory is bad or missing.\n\n\r");
      MONputString("\n\n\r   A system restore file exists for this fryer on A:\\ \n\n\r");
      MONputString("\n\n\r     Do you wish to restore this fryer with it?  (Y/N)\n\n\r");

      ch = 0;             // init the key input buffer

      // retrieve user inout until a valid response is given
      while(ch != 'Y' && ch != 'N')
      {
        ch = MONgetChar();  // get a character from the console

        if(ch > 'a')        // if it is a lower case char
          ch -= 0x20;       // convert it to an upper case
      }

      // record the users permission input
      ReFlashPermissionSR = ch;

      // un-suspend or resume the line editor task previouosly suspended
      // for proper opperation
      vTaskResume(EdLinHandle);

      // if the user granted permission update this fryer
      if(ch == 'Y')
        DoFryerRestore();

      else            // else redisplay the prompt and do nothing
        SEND_PROMPT;

      if(FlashAppStatus != FLASH_GOOD)
        NoAppWarn = TRUE;
    }

    // if there is a valid fryer application in FLASH boot to it
    if(FlashAppStatus == FLASH_GOOD)
      // exits the bootloader and reboots the system with the application
      ExitBootLoader();

    else if(NoAppWarn == TRUE)
    {
      MONputString("\n\n\r          WARNING! This fryer has no application software!\n\n\r");
      SEND_PROMPT;
      NoAppWarn = FALSE;
    }
  }

  // if for any reason task execution reaches this point the task
  // must delete itself befor it executes its return instruction
  vTaskDelete(NULL);
}


void GetSystemResourceStatus(void)
/*
// Checks and records the presence and authentication of files and memory used
// to maintain a secure and up to date system
//
//
// Receives:  void
//
// Returns:   void
*/
{
uint8_t i;
uint8_t status;

  // check for the presence of drive A
  SystemDriveAstatus = CheckForDrive(DRV_A);

  // check for the presence of drive B
  SystemDriveBstatus = CheckForDrive(DRV_B);

  // check for presence and authentication of a system restore backup file
  if(SystemDriveAstatus == DRIVE_PRESENT)
  {
    InitOnceA = 1;

    if(BackupFileStatus == UNVERIFIED)
      BackupFileStatus = VerifyAppFile(APPFILE_BACKUP);
  }

  // if drive A is not present reset status indicators, once per occurrence
  else if(InitOnceA == 1)
  {
    InitOnceA = 0;
    BackupFileStatus = UNVERIFIED;
    ReFlashPermissionSR = FALSE;

    // this volume re-init was necessary. without it the FAT sometimes
    // didn't see when the drives were re-inserted
    (void)f_initvolume(DRV_A, mmcsd_initfunc, 0);
    (void)f_initvolume(DRV_B, mst_initfunc, 0);
  }

  // check for presence and authentication of an application reflash file
  if(SystemDriveBstatus == DRIVE_PRESENT)
  {
    InitOnceB = 1;

    if(AppFileStatus == UNVERIFIED)
      AppFileStatus = VerifyAppFile(APPFILE_NEW);
  }

  // if drive B is not present reset status indicators, once per occurrence
  else if(InitOnceB == 1)
  {
    InitOnceB = 0;
    AppFileStatus = UNVERIFIED;
    ReFlashPermissionApp = FALSE;

    // this volume re-init was necessary. without it the FAT sometimes
    // didn't see when the drives were re-inserted
		(void)f_initvolume(DRV_B, mst_initfunc, 0);
    (void)f_initvolume(DRV_A, mmcsd_initfunc, 0);
  }

  // check the FLASH application area for valid application code
  if(FlashAppStatus == UNVERIFIED)
    FlashAppStatus = VerifyFlashAppArea();

  // if the application area of FLASH memory failed to verify attempt
  // here to erase it in preperation for a reflash
  if(FlashAppStatus == FLASH_VERIFY_FAILURE)
  {
    status = 0;

    for(i = 4; i < 11; i++)
      status += BlankCheckSector(i);

    if(status == (FLASH_BLANK * 7))
      FlashAppStatus = FLASH_BLANK;

    else
      FlashAppStatus = EraseAppSectors();
  }
}


uint8_t ReFlashApp(uint8_t flashfile)
/*
// Re programs the application area of the FLASH memory with the new application
// file or the system restore file determined by 'flashfile'
//
// Receives:  flashfile - FLASH image switch old/new
//
// Returns:   0 = used APPFILE_NEW, 1 = used APPFILE_BACKUP, 2 = failure
*/
{
uint8_t result;
uint8_t count;
uint8_t wcnt;
F_FILE *ffile;
long fsize;
long fbcnt;
long i;
uint32_t *appflash;

typedef union
{
  uint8_t bbuf[32];
  uint32_t wbuf[8];
} FBUF;

FBUF *buf;

  ffile = 0;                  // init the file handle to NULL

  // if FLASH erased properly open the new app file
  if(flashfile == APPFILE_NEW)
  {
    MONputString("   FLASH erased successfuly, Re-Flashing using B:\\ReFlash\\TigerApp.bin\n\n\r");
    f_chdrive(DRV_B);
    f_chdir("/");
    f_chdir("ReFlash");
    ffile = f_open("TigerApp.bin", "r");
    fsize = f_filelength("TigerApp.bin");
    result = APPFILE_NEW;
  }

  // if FLASH did not erase properly or the above attempt at opening the app file
  // failed attempt to reprogram with the backup file
  if(flashfile == APPFILE_BACKUP || ffile == 0)
  {
    if(flashfile == FLASH_ERASURE_ERROR)
      MONputString("   FLASH failed to erase, Re-Flashing using A:\\SysRestore.bkp\n\n\r");

    else if(flashfile == APPFILE_NEW)
      MONputString("   TigerApp.bin failed to open, Re-Flashing using A:\\SysRestore.bkp\n\n\r");

    else
      MONputString("   Flashing the fryer using A:\\SysRestore.bkp\n\n\r");

    f_chdrive(DRV_A);
    f_chdir("/");
    ffile = f_open("SysRestore.bkp", "r");
    fsize = f_filelength("SysRestore.bkp");
    result = APPFILE_BACKUP;
  }

  // if niether file opened return failure
  if(ffile == 0)
    return 0;

  buf = pvPortMalloc(32);     // allocate buffer memory from the heap
  fbcnt = 0;                  // init the counter and the index to zero
  i = 0;

  // init the flash pointer to the start of the application code section
  appflash = (uint32_t *) 0x08010000;

  // program the application area of FLASH with the binary image file
  while(fbcnt < fsize)
  { // data is read from the image file 32 bytes at a time
    count = f_read(buf->bbuf, 1, 32, ffile);
    fbcnt += count;             // update the byte counter

    // if the end of the file is reached and does not fill the buffer
    // fill out the remaining bytes with FF
    while(count < 32)
      buf->bbuf[count++] = 0xff;

    // write the FLASH memory with the file data 8x32 bits at a time
    wcnt = WriteFlashData(buf->wbuf, &appflash[i], 8);

    // if the result comes back zero break from the loop. There is
    // no need to further program. The control board probably needs
    // to be replaced.
    if(wcnt == 0)
    {
      result = 0;
      break;
    }

    i += 8;                   // advance to next 32 bytes
  }

  f_close(ffile);             // programming complete, close the image file
  vPortFree(buf);             // free the previously allocated heap memory
  return result;              // return the results of the programming
}


uint8_t EraseAppSectors(void)
/*
// Erases the sectors necessary for reflashing the application area. Returns
// TRUE of successful and FALSE if not.
//
// Receives:  the last FLASH address known to hold application code
//
// Returns:   flash erasure success or failure - true/false
*/
{
uint8_t i;
uint8_t scount;
uint8_t result;
uint8_t retval;

  i = 4;                      // the application code starts in sector 5
  scount = 4;                 // count the sectors that successfuly erase
  retval = FLASH_BLANK;       // assume all flash will erase

  // Erase FLASH sectors 5 through 10. Sector 11 is the bootloader so
  // DO NOT erase sector 11
  while(i < 11)
  { // erase the sector
    result = EraseFlashSector(i);

    // if the sector did not successfuly erase try it again
    if(result == FLASH_ERASURE_ERROR)
      result = EraseFlashSector(i);

    if(result == FLASH_BLANK);// count the sectors that successfuly erased
      ++scount;

    ++i;                      // check the next sector
  }

  if(scount < i)              // if not all sectors erased properly
    retval = FLASH_ERASURE_ERROR; // set retval to FLASH_ERASURE_ERROR

  return retval;
}


uint8_t CreateBackup(void)
/*
// Creates a backup or system restore file from the existing application
// residing in FLASH memory. The restore file is written to Drive B:\ (SD card)
//
// Receives:  void
//
// Returns:   file creation success or failure - true/false
*/
{
uint8_t status;
F_FILE *srfile;
uint32_t Append;
uint32_t num;
uint32_t numbytes;
uint32_t bytecnt;
uint8_t *ptrAppflash;


  status = FALSE;             // init status as FALSE

  // check for an SD card in drive B (SD card socket)
  if(!f_chdrive(DRV_A))
  { // change the current working directory to "B:\"
    if(!f_chdir("/"))
    { // attempt to find the end of the application area in FLASH
      if((Append = FindAppEnd()) > 0)
      { // attempt to open or create the system restore file
        if((srfile = f_open("SysRestore.bkp", "w+")) > 0)
        {
          numbytes = (Append - 0x08020000);
          bytecnt = 0;
          ptrAppflash = (uint8_t *) 0x08020000;
          num = 32;

          while(bytecnt < numbytes)
          {
            // write out 32 bytes from the application area of FLASH
            // to the file
            num = f_write(ptrAppflash, 1, num, srfile);
            bytecnt += num;
            ptrAppflash += 32;

            num = (numbytes - bytecnt);

            if(num > 32)
              num = 32;

            if(bytecnt >= numbytes)
              break;
          }

          // close the file and check for correct number of words written
          if(!f_close(srfile))
          { // if the file closed successfuly and the correct number of
            // words were written set status to TRUE
            if(bytecnt >= numbytes)
              status = TRUE;
          }
        }
      }
    }
  }

  return status;
}


uint8_t CreateSystemRestoreFile(void)
/*
// Creates a backup or system restore file from the existing application
// residing in FLASH memory. The restore file is written to Drive A:\ (SD card)
// as A:\SysRestore.bkp
//
//
// Receives:  void
//
// Returns:   file creation success or failure - true/false
*/
{
F_FILE *srfile;
uint32_t Append;
uint32_t numi;
uint32_t numw;
uint32_t numbytes;
uint32_t bytecnt;
uint8_t *ptrAppflash;
uint8_t status;

  // check for an SD card in drive B (SD card socket)
  if(!f_chdrive(DRV_A))
  { // change the current working directory to "B:\"
    if(!f_chdir("/"))
    { // attempt to find the end of the application area in FLASH
      if((Append = FindAppEnd()) > 0)
      { // attempt to open or create the system restore file
        if((srfile = f_open("SysRestore.bkp", "w+")) > 0)
        {
          numbytes = (Append - 0x08020000);
          bytecnt = 0;
          ptrAppflash = (uint8_t *) 0x08020000;
          numi = 32;

          while(bytecnt < numbytes)
          {
            // write out 'numi' bytes from the application area of FLASH
            // to the file
            numw = f_write(ptrAppflash, 1, numi, srfile);

            // if the number of bytes actually written does not equal the
            // number of bytes supposed to be written
            if(numw != numi)
              return FILE_VERIFY_FAILURE;

            bytecnt += numw;
            ptrAppflash += 32;

            // number of file bytes to write next
            numi = (numbytes - bytecnt);

            // if greater than 32 clip here to 32
            if(numi > 32)
              numi = 32;

            // if the file is complete stop writting to the file
            if(bytecnt >= numbytes)
              break;
          }

          // close the file and check for correct number of words written
          if(!f_close(srfile))
          { // if the file closed successfuly and the correct number of
            // words were written set status to TRUE
            if(bytecnt == numbytes)
              status = FILE_GOOD;

            else
              status = FILE_VERIFY_FAILURE;
          }

          else
            status = FILE_VERIFY_FAILURE;
        }
      }
    }
  }

  return status;
}


uint8_t CheckForDrive(uint8_t volume)
/*
// Checks and returns the status of a system hard drive 'volume' either
// present or missing.
//
//
// Receives:  volume - disk volume to check
//
// Returns:   volume status, present or missing
*/
{
  if(f_checkvolume(volume) == F_NO_ERROR)
    return DRIVE_PRESENT;

  return DRIVE_MISSING;
}


uint8_t VerifyAppFile(uint8_t sf)
/*
// Checks and records the presence and authentication of one of the two
// possible application files needing authentication.
//
//
// Receives:  sf - 0 = tigerapp.bin, 1 = systemrestore.bkp
//
// Returns:   file's status
*/
{
uint32_t fsize_a;     // actual file size as reported by the FAT
uint32_t fsize_e;     // file size embedded in this file
uint32_t crc_a;       // actual file crc as calculated by this function
uint32_t crc_e;       // file crc embedded in this file
uint32_t fcnt;        // file read count
uint32_t tmp1;        // temporary crc calculation place holder
uint32_t tmp2;        // temporary crc calculation place holder
uint32_t br;          // actual number of bytes read by f_read()
F_FILE *file;         // stream handle to open file
uint8_t status;
uint8_t i;

typedef union         // requires both 8 and 32 bit access
{
  uint8_t fbufb[32];
  uint32_t fbufw[8];
} Fbuf;

Fbuf *fbuf;

  status = FILE_GOOD;               // assume good status
  file = 0;                         // assume file failed to open

  // if a new application file on drive B is indicated open it
  if(sf == APPFILE_NEW)
  {
    if(f_chdrive(DRV_B) == 0)
    {
      f_chdir("/");

      // change to the reflash dir if it is there
      if(f_chdir("ReFLASH") == 0)
      {
        file = f_open("TigerApp.bin", "r");
        fsize_a = f_filelength("TigerApp.bin");
      }
    }
  }

  // else if the backup file on drive A is indicated
  else if(sf == APPFILE_BACKUP)
  {
    if(f_chdrive(DRV_A) == 0)
    {
      f_chdir("/");
      file = f_open("SysRestore.bkp", "r");
      fsize_a = f_filelength("SysRestore.bkp");
    }
  }

  else
    return FILE_NOT_PRESENT;

  // if the file failed to open return FILE_NOT_PRESENT
  if(file == 0)
    return FILE_NOT_PRESENT;

  fbuf = pvPortMalloc(32);          // allocaet memory from the heap for fbuf
  fcnt = 0;                         // file byte counter
  // flag = 0;                         //
  crc_a = 0xffffffff;               // initialize crc_a to all 1s
  afbcount = 0;

  // calculate the CRC on the entire file
  while(fcnt < fsize_a)
  {
    // read 32 bytes from the fie
    br = f_read(fbuf->fbufb, 1, 32, file);
    fcnt += br;

    // if the file's embedded crc and size are now in the buffer copy them to
    // place holders and replace them with FFFFFFFF. The embedded CRC and file
    // size are not calulated in but run through as FFFFFFFF instead.
    // if(fcnt > 0x1e0 && !flag)
    if(fcnt == 0x200)
    {
      crc_e = fbuf->fbufw[0];
      fsize_e = fbuf->fbufw[2];
      fbuf->fbufw[0] = 0xffffffff;
      fbuf->fbufw[2] = 0xffffffff;

      if(fsize_e != fsize_a)
        return FILE_VERIFY_FAILURE;
    }

    // run these 32 bytes through the crc machine
    for(i = 0; i < br; i++)
    {
      tmp1 = ((crc_a >> 8) & 0x00ffffff);
      tmp2 = CalcCRC(((uint32_t) crc_a ^ fbuf->fbufb[i]) & 0xff);
      crc_a = (tmp1 ^ tmp2);
    }
  }

  // if the calculated crc does not equal the crc stored in the file
  // set the status to "verify failure"
  if(crc_a != crc_e)
    status = FILE_VERIFY_FAILURE;

  fileCRC = crc_a;              // store the calculated crc
  vPortFree(fbuf);              // free the previously allocated heap memory
  f_close(file);                // close the file
  fileCRC = crc_a;              // report the calculated crc here
  return status;                // and return the status
}


uint8_t VerifyFlashAppArea(void)
/*
// Verifies the area in FLASH memory where the fryer application resides and
// returns the status of the verification.
//
//
// Receives:  void
//
// Returns:   status - FLASH_GOOD, FLASH_BLANK, FLASH_VERIFY_FAILURE
*/
{
uint32_t asize_e;     // application size embedded in the application
uint32_t crc_a;       // actual crc as calculated by this function
uint32_t crc_e;       // crc embedded in the application
uint32_t rcnt;        // read byte count
uint32_t tmp1;        // temporary crc calculation place holder
uint32_t tmp2;        // temporary crc calculation place holder
uint32_t br;          // actual number of words read by the read process
uint32_t *flash;      // pointer into the flash area
uint32_t fi;          // flash pointer index
uint32_t blankCount;  // counts blank words to determine if blank or not
uint8_t status;
uint8_t i;
// char *sptr;

typedef union         // requires both 8 and 32 bit access
{
  uint8_t fbufb[32];
  uint32_t fbufw[8];
} Fbuf;

Fbuf *fbuf;

//  sptr = (char *) 0x8020184;
//
//  if(strstr(sptr, "1H37Z6Q24WF3C21P"))
//    return FLASH_GOOD;

  fi = 0;
  asize_e = 0xffffffff;           // for now. the actual size will be read below
  flash = (uint32_t *) 0x08010000;// point to the beginning of the app area
  status = FLASH_GOOD;            // assume flash app good to begin with

  fbuf = pvPortMalloc(32);        // allocaet memory from the heap for fbuf
  rcnt = 0;                       // read byte counter
  crc_a = 0xffffffff;             // initialize crc_a to all 1s
  blankCount = 0;                 // initialize the blank kcounter
  afbcount = 0;

  // calculate the CRC on the entire file
  while(rcnt < asize_e)
  {
    i = 0;                // init i for the loop

    // read 4 - 32 bit words from FLASH memory or to the reported end
    for(br = 0; br < 8; br++)
    {
      fbuf->fbufw[br] = flash[fi++];    // read a 32 bit word from flash
      i += 4;                           // update the byte counter

      if(fbuf->fbufw[br] == 0xffffffff) // if this word is blank
        blankCount += 4;                // show 4 more bytes blank

      // if this read brings the byte count up to or past the actual
      // app byte count
      if((i + rcnt) >= asize_e)
      {
        i = asize_e - rcnt;             // calculate real number of bytes read
        break;                          // and break from the loop
      }
    }

    rcnt += i;                  // add bytes read to the total read count

    // if the file's embedded crc and size are now in the buffer copy them to
    // place holders and replace them with FFFFFFFF. The embedded CRC and file
    // size are not calulated in the crc but run through as FFFFFFFF instead.
    // if(fcnt > 0x1e0 && !flag)
    if(rcnt == 0x200)
    {
      crc_e = fbuf->fbufw[0];           // copy embedded crc
      asize_e = fbuf->fbufw[2];         // copy embedded app size
      fbuf->fbufw[0] = 0xffffffff;      // overwrite both with FFFFFFFF
      fbuf->fbufw[2] = 0xffffffff;

      if(asize_e == 0xffffffff || crc_e == 0xffffffff)
        return FLASH_VERIFY_FAILURE;

      // if all bytes read from FLASH memory have been blank to this point
      // exit this function returning verify failure
      if(blankCount == rcnt)
        return FLASH_VERIFY_FAILURE;
    }

    // run the actual number of bytes read through the crc machine
    for(br = 0; br < i; br++)
    {
      tmp1 = ((crc_a >> 8) & 0x00ffffff);
      tmp2 = CalcCRC(((uint32_t) crc_a ^ fbuf->fbufb[br]) & 0xff);
      crc_a = (tmp1 ^ tmp2);
    }
  }

  // if the calculated crc does not equal the crc stored in the file
  // set crc to zero indicating failure
  if(crc_a != crc_e)
    status = FLASH_VERIFY_FAILURE;

  vPortFree(fbuf);              // free the previously allocated heap memory
  return status;                // and return the 'good' status
}


uint32_t CalcCRC(uint8_t dat)
/*
// Calculates a CRC on the code area in FLASH memory and returns the calculated
// CRC.
//
//
// Receives:  dat - data to calculatethe CRC on
//
// Returns:   the calculated CRC
*/
{
uint8_t i;
uint32_t crc;

  ++afbcount;

  if((afbcount % 233) == 0)
    dat &= 0x55;

  crc = dat;

  for(i = 8; i > 0; i--)
  {
    if(crc & 1)
      crc = ((crc >> 1) ^ CRC_POLYNOMIAL);

    else
      crc >>= 1;
  }

  return crc;
}


uint32_t FindAppEnd(void)
/*
// Locates the end of the application area in FLASH memory by reading 32 bytes
// consecutively equaling 0xff.
//
// Receives:  void
//
// Returns:   - pointer to last address in FLASH memory in the application area
//            - zero if error (end not found)
*/
{

uint32_t *faddr;
uint32_t csize;
uint32_t ffcnt;

  faddr = (void *) 0x080201e8;

  if(*faddr != 0xffffffff)
  {
    csize = (uint32_t) *faddr;
    AppAreaEndAddress = (void *)(csize + 0x08020000);

    return (uint32_t) AppAreaEndAddress;
  }

  else
  {
    // look past the vector table and the gap of unprogrammed space to where
    // the app code begins
    faddr = (uint32_t *) 0x8020200;
    ffcnt = 0;                  // start the ff counter at zero

    // search for the end up to the start of the bootloader area
    while(ffcnt < 16 && faddr < (uint32_t *) 0x080e0000)
    {
      if(*faddr == 0xffffffff)  // if this word is blank
        ++ffcnt;                // increment ff counter

      else                      // if not blank
        ffcnt = 0;              // reset the ff counter

      ++faddr;                  // look at the next word
    }

    // if faddr is pointing at the bootloader area and the ff counter
    // is not at least 16 an error occured. The app area end was not found
    if(faddr == (uint32_t *) 0x080e0000 && ffcnt < 16)
      return 0;                 // return error, end not found

    AppAreaEndAddress = faddr;  // for calculating last sector to erase (later)
  }

  return (uint32_t) faddr;               // success! return faddr
}


void DoFryerUpdate(void)
/*
// Updates the fryer using the new application file found on drive B. If the
// application area of FLASH memory authenticates then its contents are
// written out to a system restore file on drive A as a backup.
//
// The application area of FLASH memory will then be erased and blank checked.
// If the blank check passes the new app file on drive B is used to update
// the fryer. If the FLASH fails to fully erase an attempt is then made to
// restore the fryer using the system restore file created.
//
// Receives:  void
//
// Returns:   void
*/
{
uint8_t status;
uint8_t filesw;

  // inform the user
  MONputString("\n\n\r   B:\\ReFlash\\TigerApp.bin is present, creating backup.\n\n\r");

  // if drive A: is not present for backing up the current application
  // in FLASH
  if(SystemDriveAstatus != DRIVE_PRESENT)
    MONputString("   Drive A: not present! Backup file not created!\n\n\r");

  // if the application in FLASH memory fails authentication
  else if(FlashAppStatus != FLASH_GOOD)
    MONputString("   FLASH verify failure! Backup file not created!\n\n\r");

  // the application area of the FLASH memory authenticated. Create a
  // system restore file from the contents of the FLASH memory
  else
  { // create the system restore file
    BackupFileStatus = CreateSystemRestoreFile();

    // if the file failed to be created inform the user
    if(BackupFileStatus != FILE_GOOD)
      MONputString("   Backup file creation errer! Backup file not created!\n\n\r");

    // system restore file was created successfuly, inform the user
    else
      MONputString("   Backup file created successfuly. Erasing FLASH\n\n\r");
  }

  // if the application area of FLASH is not blank erase it here
  if(FlashAppStatus != FLASH_BLANK)
    FlashAppStatus = EraseAppSectors();

  // if the FLASH erased successfuly perform a reflash using the new app
  // file on drive B
  if(FlashAppStatus == FLASH_BLANK)
    filesw = APPFILE_NEW;

  // FLASH did not fully erase. Attempt a reflash using the system
  // restore file
  else
    filesw = APPFILE_BACKUP;

  status = ReFlashApp(filesw);  // flash the fryer with the selected file

  // if the reflash failed
  if(status == 2)
  {
    AppFileStatus = UNVERIFIED; // update the status and inform the user
    MONputString("   Error! Failure occurred while reflashing.!\n\n\r");
  }

  else    // the fryer flashed
  {
    FlashAppStatus = FLASH_GOOD;    // update the status

    if(status == APPFILE_NEW)       // and inform the user of the file used
      MONputString("   Success! The fryer has successfuly been updated!\n\n\r");

    else
      MONputString("   Failure! The fryer was not updated\n\n\r");

    // fryer flashed. inform the user of the reboot to app
    MONputString("   Bootloader exiting... Booting to fryer application.\n\n\r");
  }
}


void DoFryerRestore(void)
/*
// Restores the fryer using the system restore file found on drive A. This
// function is called only when there is no valid application present in FLASH.
// No attempt to create a backup file is made because there is no valid
// application in FLASH from which to create it.
//
// The application area of FLASH memory will then be erased and blank checked.
// If the blank check passes the system restore file on drive A is used to
// restore the fryer. If the FLASH fails to fully erase an attempt is still made
// to restore the fryer using the system restore file.
//
// Receives:  void
//
// Returns:   void
*/
{
uint8_t status;

  // inform the user
  MONputString("\n\n\r   A:\\SysRestore.bkp is present, preping for system restore.\n\n\r");

  // if the application area of FLASH is not blank erase it here
  if(FlashAppStatus != FLASH_BLANK)
    FlashAppStatus = EraseAppSectors();

  // flash the fryer with the system restore file
  status = ReFlashApp(APPFILE_BACKUP);

  // if the reflash failed
  if(status == 2)
  {
    AppFileStatus = UNVERIFIED; // update the status and inform the user
    MONputString("   Error! Failure occurred while reflashing!\n\n\r");
    MONputString("   REPLACE THIS CONTROL BOARD!!!\n\n\r");
  }

  else    // the fryer flashed
  {
    FlashAppStatus = FLASH_GOOD;    // update the status
    MONputString("   This fryer was successfuly restored\n\n\r");

    // fryer flashed. inform the user of the reboot to app
    MONputString("   Bootloader exiting... Booting to fryer application.\n\n\r");
  }
}











