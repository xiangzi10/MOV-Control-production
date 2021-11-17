/*
//  FileIO.c                          (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.4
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

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// CMSIS includes
//#include <stm32f20x.h>

// OpenRTOS includes
#include <FreeRTOS.h>	//wtf?
#include <task.h>
#include <queue.h>
#include <semphr.h>

// hcc FAT File System includes
#include "api_fat.h"

#include "Watchdog_public.h"

// application includes
#include "LovBoard.h"	// Needed for DRV_A and DRV_B defines.  cjv.

#include "MyDefs.h"

#include "activityLog.h"
#include "eeFileIO.h"
#include "OutpCtrl.h"


// dddddddddddddddddddddddddddddd  D A T A   S T R U C T U R E S  ddddddddddddddddddddddddddddddddd




// ccccccccccccccccccccccccccccccccccc  C O N S T A N T S  cccccccccccccccccccccccccccccccccccccccc




//  THESE ARE ADDRESSES (OFFSETS) WITHIN THE EEPROM.DAT FILE:
// >>> This is the same as ee_addr_of_product_description in ee_Eeprom.c cjv.
const uint32_t ee_addr_of_id = { 0x0000 };	//  We'll write a plain-text ID into the uSD
const uint16_t ee_bytes_for_id = { 64 };		//  at the start: "Henny Penny", serial num, etc.

// Set up first 64 bytes as a product descriptor (Henny Penny, copyright, serial number, etc.).

const uint16_t ee_addr_of_product_description = { 0x0000 };

//  We'll leave room for up to 512 bytes of sys prog settings
const uint16_t ee_addr_of_sys1 = { 0x0040 };     //  (up to 448 bytes for sys1)
const uint16_t ee_addr_of_sys2 = { 0x0200 };     //  (up to 512 bytes for sys2)
const uint16_t ee_addr_of_sys3 = { 0x0400 };     //  (up to 512 bytes for sys3)

//  Have to manually allocate the 3 blocks of stats data
const uint16_t ee_addr_of_stats1 = { 0x0600 };   //  (up to 512 bytes per block)
const uint16_t ee_addr_of_stats2 = { 0x0800 };
const uint16_t ee_addr_of_stats3 = { 0x0A00 };

//  Address of first product.  Each product allocated 64 bytes
const uint16_t ee_addr_of_prod0 = { 0x0C00 };
const uint8_t ee_size_of_each_prod = { 64 };

// NOTE:  Activity log now has it's own file and not represented here.


//  e e _ r d _ w r . b u f f e r   ( e t c . )
//  This buffer may be used by the "backgound" eeprom read and write functions.
//  This includes reading and writing product, sys, and the stats records.
// *See ee_buf_t union in eeFileIo.h.
union ee_buf_t ee_buf;


// const uint32_t ee_addr_of_sys = { 0x0040 };

//  Oil Mgmt parameters (filter ports, pump times, detect parameters, etc.)
// const uint32_t ee_addr_of_omParms = { 0x0200 };		//  Shares same sector with stats1

// >>> Right now using ee_Eeprom.c definitions.  Will remap and use these once project is up and running on board.  cjv.

//  Have to manually allocate the 3 blocks of stats data
//const uint32_t ee_addr_of_stats1 = { 0x0300 };		//  Shares same sector with omParms
//const uint32_t ee_addr_of_stats2 = { 0x0400 };
//const uint32_t ee_addr_of_stats3 = { 0x0600 };

//  Cook Menus -- Reserve 64 bytes for each menu (only using about 35 bytes)
//const uint32_t ee_addr_of_cookMenus = { 0x0800 }; 	//  cook menus base address
//const uint16_t ee_bytes_per_cookMenu = { 64 };		//  bytes reserved per cook menu

//  Products -- Reserve 128 bytes for each product (only using about 104 bytes)
//const uint32_t ee_addr_of_prods = { 0x1400 }; 	//  products base address
//const uint16_t ee_bytes_per_prod = { 128 };		//  bytes reserved per product


//  THESE ARE ADDRESSES (OFFSETS) WITHIN THE ACTIVITY.DAT FILE:

const uint32_t ee_alog_end_rec_num_addr = ( 0x0000 );	//  periodically save "last record" ptr
const uint32_t ee_alog_base_addr = ( 0x0010 );        //  currently 5000 records (12 bytes ea)




// bbbbbbbbbbbbbbbbbbbbbbbbbbb  B A T T E R Y - B A C K E D   R A M  bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb

// __attribute__((section(".battBup_noinit")))

uint8_t eeSdMemoryCardHccResult __attribute__((section(".battBup_noinit")));		//  HCC Result from last "f_checkvolume" call

uint8_t eeSdMemoryCardReady __attribute__((section(".battBup_noinit")));			//  TRUE ==> card present, ready to use

// Debug:
long USBResult;


// vvvvvvvvvvvvvvvvvvvvvvvv  V O L A T I L E   R A M   V A R I A B L E S  vvvvvvvvvvvvvvvvvvvvvvvvv

F_FILE *eepromFileHandle  = 0;
F_FILE *activityFileHandle = 0;

uint8_t   eeFilesMonitor1HzFlag;		//  Main loop uses to trigger our 1Hz function calls

uint8_t	 activityFileUnsavedFlag;	//  TRUE: we have written data to file but not yet flushed it
uint16_t  activityFileUnsavedClk1Hz;

//  HCC file system return codes for most recent read and write
int	activityFileOpenStep;
int	activityFileOpenHccResult;
int	activityFileReadHccResult;
int	activityFileWriteHccResult;


#define LOG_FILE_AUTOFLUSH_SECS 10

//  e e _ e e p r o m _ e r r o r _ y n
//  Latched error flag to signal write error to the error reporting routines.
//
//  NOTE: This variable is managed by the REQUESTING applications -- not by the serial
//  eeprom routines!  For example, this flag may be set YES by the requester (prod mgr,
//  sys mgr, etc) if the eeprom write fails after several attempts (ie automatic retries
//  fail).  This flag is cleared by the error user-io routine when user has acknowledged
//  the error.

uint8_t  ee_eeprom_card_error_yna;		//  YN_YES ==> internal SD card missing or nonresponsive
												//  YN_ACKD ==> user has acknowledged the error

uint8_t  ee_eeprom_write_error_yna;		//  YN_YES ==> some problem with writing to eeprom file
												//  YN_ACKD ==> user has acknowledged the error





//*************************************************************************************************
//
//					F U N C T I O N S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  PUBLIC FUNCTIONS

void eeShowActivityFileDiagnosticInfo( void );

//uint32_t eeAddrOfCookMenu( uint8_t menuIndex );

uint32_t eeAddrOfProd( uint8_t prodIndex );

uint8_t openEepromFile(void);

uint8_t openActivityFile(void);

uint8_t eeReadFile_EepromDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes );

uint8_t eeWriteFile_EepromDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes );

uint8_t eeReadFile_ActivityDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes );

uint8_t eeWriteFile_ActivityDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes );

void eeUpdateSdMemoryCardStatus( void );

void eeOpenOrCreateEepromAndActivityFiles( void );

void eeFilesMonitor1Hz( void );

void eeCloseAllFiles( void );


//  PRIVATE FUNCTIONS

static uint8_t createSystemFile(F_FILE *sysfile, char *fname, uint32_t fileSize );
static uint8_t padFileToBiggerSize( F_FILE *sysfile, uint32_t fileSizeReq );




// ------------------------------------------------------------------------------------------------
//  e e S h o w A c t i v i t y F i l e D i a g n o s t i c I n f o
//
//  Displays low-level "hidden" variables relating to the Activity Log.
// ------------------------------------------------------------------------------------------------

// Rewrite for alphanumeric displays

/*
void eeShowActivityFileDiagnosticInfo( void )
{
	//  Top Line
	dmSetPrintPtr( &dmDisp[0], 1 );
	dmPrintText( "AFILE=" );
	dmPrintXDig32( (uint32_t)activityFileHandle );

	//  Middle Line -- Opening File results
	dmSetPrintPtr( &dmDisp[1], 1 );
	dmPrintText( "OPN=" );
	dmPrintXDig( activityFileOpenStep );
	dmPrintPtr.Col +=3;
	dmPrintText( "HCC=" );
	dmPrintXDig( activityFileOpenHccResult );

	//  Bottom Line:  Last Read: HCC code, Last Write: HCC code
	dmSetPrintPtr( &dmDisp[2], 1 );
	dmPrintText( "RD=" );
	dmPrintXDig( activityFileReadHccResult );

	dmPrintPtr.Col +=3;
	dmPrintText( "WR=" );
	dmPrintXDig( activityFileWriteHccResult );
}
*/



// ------------------------------------------------------------------------------------------------
//  e e   A d d r   O f   C o o k   M e n u
//  Function calculates the address of cookMenu[i]
// ------------------------------------------------------------------------------------------------
/*
uint32_t eeAddrOfCookMenu( uint8_t menuIndex )
{
	if ( menuIndex > EE_MAX_COOK_MENU_INDEX )
		menuIndex = EE_MAX_COOK_MENU_INDEX;

	return ee_addr_of_cookMenus + (menuIndex * ee_bytes_per_cookMenu);
}
*/

// ------------------------------------------------------------------------------------------------
//  e e   A d d r   O f   P r o d
//  Function calculates the address of product[i]
// ------------------------------------------------------------------------------------------------

/*
uint32_t eeAddrOfProd( uint8_t prodIndex )
{
	if ( prodIndex > EE_MAX_PROD_INDEX )
		prodIndex = EE_MAX_PROD_INDEX;

	return ee_addr_of_prods + (prodIndex * ee_bytes_per_prod);
}
*/


uint8_t openEepromFile(void)
/*
// Attempts to open or create EEprom.dat File on drive A: (MicroSD Card)
//
//
// Receives:  void
//
// Returns:   0 = Success, >0 = Failure
*/
{
	uint16_t  result;

	//  If file is already open -- close it
	if ( eepromFileHandle != 0 )
	{
		f_close( eepromFileHandle );
	}

	result = f_chdrive( DRV_A );

	// open the Eeprom file for reading and writing
	eepromFileHandle = f_open( EEPROM_DAT_FILENAME, "r+" );

	// if the EEprom file failed to open it does not exist so create it
	if( eepromFileHandle == 0 )
	{
		result = createSystemFile( eepromFileHandle, EEPROM_DAT_FILENAME, EEPROM_DAT_FILESIZE );
		//  "create file" closes it after created -- need to re-open it
		if ( result == 0 )
		{
			eepromFileHandle = f_open( EEPROM_DAT_FILENAME, "r+" );
		}
	}

	// if file is open at this point, make sure it is padded out to proper size
	if ( eepromFileHandle != 0 )
	{
		result = f_seek( eepromFileHandle, 0, F_SEEK_END );
		if ( f_tell(eepromFileHandle) < EEPROM_DAT_FILESIZE )
		{
			result = padFileToBiggerSize( eepromFileHandle, EEPROM_DAT_FILESIZE );
		}
		//  NOTE: If file was already *longer* than we want, we leave it -- don't cut it shorter.
	}

	if ( eepromFileHandle == 0 )
		return 1;                     //  filehandle = 0 ==> error
	else
		return 0;                     //  else eeprom file opened or created successfully.

}




uint8_t openActivityFile(void)
/*
// Attempts to open or create Activity.dat File on drive A: (MicroSD Card)
//
//
// Receives:  void
//
// Returns:   0 = Success, >0 = Failure
*/
{
	int miscCode;

	//  If file is already open, close it (shouldn't be open?)
	activityFileOpenStep = 0;
	if ( activityFileHandle != 0 )
	{
		activityFileOpenHccResult = f_close( activityFileHandle );
	}

	activityFileOpenStep = 1;
	activityFileOpenHccResult = f_chdrive( DRV_A );

	if ( activityFileOpenHccResult == F_NO_ERROR )
	{
		// open the Activity Log file for reading and writing
		activityFileOpenStep = 2;
		activityFileHandle = f_open( ACTIVITY_DAT_FILENAME, "r+" );

		// if the file failed to open...
		if( activityFileHandle == 0 )
		{
			activityFileOpenHccResult = f_getlasterror();	//  Get error code from HCC system

			//  File probably does not exist, so try to create it
			activityFileOpenStep = 3;
			miscCode = createSystemFile( activityFileHandle,
													ACTIVITY_DAT_FILENAME, ACTIVITY_DAT_FILESIZE );
			if ( miscCode != 0 )
			{
				activityFileOpenHccResult = 100 + miscCode;
			}
			else
			{
				//  File created & closed.  Now we need to open it.
				activityFileOpenStep = 4;
				activityFileHandle = f_open( ACTIVITY_DAT_FILENAME, "r+" );
				if( activityFileHandle == 0 )
				{
					activityFileOpenHccResult = f_getlasterror();	//  Get error code from HCC system
				}
			}
		}

		// if file is open at this point, make sure it is padded out to proper size
		if ( activityFileHandle != 0 )
		{
			//  Seek to end of file
			activityFileOpenStep = 5;
			activityFileOpenHccResult = f_seek( activityFileHandle, 0, F_SEEK_END );

			if ( f_tell(activityFileHandle) < ACTIVITY_DAT_FILESIZE )
			{
				activityFileOpenStep = 6;
				activityFileOpenHccResult = padFileToBiggerSize( activityFileHandle,
																				 ACTIVITY_DAT_FILESIZE );
			}
			//  NOTE: If file was already *longer* than we want, we leave it -- don't cut it shorter.
		}
	}

	if ( activityFileHandle == 0 )
	{
		return 1;                     //  filehandle = 0 ==> error
	}
	else
	{
		return 0;                     //  else activity file opened or created successfuly
	}
}




static uint8_t createSystemFile(F_FILE *sysfile, char *fname, uint32_t fileSize )
/*
//  Attempts to create a system file on drive A: (MicroSD Card). A system file
//  is one of either the EEprom Data File or the Activity Log File.  The file is created
//  and filled with 0xFF's to the indicated size.  512-byte blocks are written until
//  the actual filesize reaches or exceeds the requested filesize, or until an error code
//  is returned by the file system routines.
//
//
// Receives:  sysfile - file handle for the newly created file
//            fname   - character array containing the name of the file
//				  fileSize - size of file to be created
//
// Returns:   0 = Success, >0 = Failure
*/
{
	uint8_t *buf;
	uint32_t cnt;
	uint8_t status;

	status = 0;               	// init status to SUCCESS

	// create the system file and open for reading and writing
	sysfile = f_open( fname, "w+" );

	// if the system file failed to create, return ERROR
	if( sysfile == 0 )
		return 1;

	buf = pvPortMalloc(512);   // allocate buffer memory from the heap

	// if buffer did not allocate return > 1 indicating error
	if( buf == 0 )
		return 1;

	for( cnt = 0; cnt < 512; cnt++ ) // fill the allocated buffer with FF
		buf[cnt] = 0xff;

	// and fill out the created file to the requested number of bytes with FF
	for( cnt = 0; cnt < fileSize; cnt += 512 )
	{
		if( f_write(buf, 1, 512, sysfile) < 512 )
		{
			status = 1;          // if 512 bytes were not written return error
			break;
		}
		//  Concerned about how long this could take for a really long Activity Log file --
		//  reset the watchdog timer each pass through this loop
		wdogReloadWatchdogTimer();
	}

	f_close( sysfile );       	// close file after writing to establish
										// file size attribute

	vPortFree( buf );         	// return allocated memory to the heap
	return status;
}



// ------------------------------------------------------------------------------------------------
//  p a d F i l e T o B i g g e r S i z e
//
//  If the indicated file already exists but is shorter than what we currently need, this routine
//  will pad it out by seeking to the end of the file and then writing 512-byte blocks of data
//  until the size reaches or exceeds the required file size.  The file must ALREADY BE OPEN
//  (for read/write access) when this routine is called.  It is left open on return, with the
//  file pointer at the end of the file (after the last block written).
// ------------------------------------------------------------------------------------------------
static uint8_t padFileToBiggerSize( F_FILE *fileHandle, uint32_t fileSizeReq )
{
	uint8_t 		*buf;
	int 			hccResult;
	uint32_t 	filePos;					//  position (byte offset) within file
	uint16_t 	bytesWritten;
	uint16_t 	errorStatus;			//  error status of this operation

	errorStatus = 0;               	//  init status to SUCCESS
   hccResult = 0;

	buf = pvPortMalloc(512);   		//  allocate buffer memory from the heap

	if( buf == 0 )
	{
		errorStatus = 100;				//  buffer did not allocate
	}
	else
	{
		//  fill the allocated buffer with FF
		memset( buf, 0xFF, 512 );

		//  Go to the end of the file, see where that puts us
		hccResult = f_seek( fileHandle, 0, F_SEEK_END );
		if ( hccResult != F_NO_ERROR )
		{
			 errorStatus = 200;			//  Had trouble performing the seek
		}
		else
		{
			filePos = f_tell( fileHandle );

			//  Keep writing 512-byte blocks until we get to requested size or we encounter a problem
			while ( (filePos < fileSizeReq) && (errorStatus == 0) )
			{
				bytesWritten = f_write( buf, 1, 512, fileHandle );
				filePos += bytesWritten;

				if ( bytesWritten != 512 )
				{
					 hccResult = f_getlasterror();
					 errorStatus = 300;	//  We'll bail if we have a problem writing 512 bytes
				}

				//  Concerned about how long this could take for a really long Activity Log file --
				//  reset the watchdog timer each pass through this loop
				wdogReloadWatchdogTimer();
			}

         //  Make sure the changes get committed to the media
			f_flush( fileHandle );

		}

		vPortFree( buf );         	// return allocated memory to the heap
   }

	return errorStatus + hccResult;	// i.e. "208" if seek failed (200) with "file not open" (hcc 8)
}



uint8_t eeReadFile_EepromDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes )
/*
// Reads "numbytes" number of bytes from the file eeprom.dat beginning at
// "fileoffset" and stores them in the buffer pointed to by "memptr"
//
//
// Receives:  *memPtr     - Storage buffer for the bytes read from the file
//            FileOffset  - Place in the file to begin reading from
//            numBytes    - Number of bytes to write from the buffer to the file
//
// Returns:   Status      - 0 = Success,
//                          1 = seek error, offset may be beyond file size
//                          2 = number of bytes read not equal to requested num
*/
{
  // set the file stream pointer to the requested offset
  if(f_seek(eepromFileHandle, FileOffset, F_SEEK_SET) != F_NO_ERROR)
    return 1;                   // if a seek error occurred

  // read bytes from the file and store them
  if(f_read(memPtr, 1, numBytes, eepromFileHandle) != numBytes)
    return 2;                   // if a read error occurred

  return 0;                     // read was successful
}



uint8_t eeWriteFile_EepromDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes )
/*
// Writes "numbytes" number of bytes from the buffer "memPtr"to the file
// eeprom.dat beginning at "fileoffset" and stores them in the buffer pointed
// to by "memptr"
//
//
// Receives:  *memPtr     - buffer containing the bytes to write to the file
//            FileOffset  - Place in the file to begin writing to
//            numBytes    - Number of bytes to write to the file from the buffer
//
// Returns:   Status      - 0 = Success,
//                          1 = seek error, offset may be beyond file size
//                          2 = number of bytes written not equal to numBytes
*/
{
  // set the file stream pointer to the requested offset
  if(f_seek(eepromFileHandle, FileOffset, F_SEEK_SET) != F_NO_ERROR)
    return 1;                   // if a seek error occurred

  // write bytes from the buffer to the file
  if(f_write(memPtr, 1, numBytes, eepromFileHandle) != numBytes)
    return 2;                   // if a write error occurred

  //  Flush the file to assure data is immediately written to the media
  if ( f_flush(eepromFileHandle) != F_NO_ERROR )
    return 3;

  return 0;                     // write was successful
}



uint8_t eeReadFile_ActivityDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes )
/*
// Reads "numbytes" number of bytes from the file Activity.dat beginning at
// "fileoffset" and stores them in the buffer pointed to by "memptr"
//
//
// Receives:  *memPtr     - Storage buffer for the bytes read from the file
//            FileOffset  - Place in the file to begin reading from
//            numBytes    - Number of bytes to write from the buffer to the file
//
// Returns:   Status      - 0 = Success,
*/
{
	uint16_t bytesRead;

	// set the file stream pointer to the requested offset
   activityFileReadHccResult = f_seek( activityFileHandle, FileOffset, F_SEEK_SET );
   if ( activityFileReadHccResult != F_NO_ERROR )
	{
		return activityFileReadHccResult;				// if a seek error occurred, return the error code
	}

  	// read bytes from the file and store them
	bytesRead = f_read( memPtr, 1, numBytes, activityFileHandle );
	if ( bytesRead	!= numBytes )
	{
		activityFileReadHccResult = f_getlasterror();// if read problem, ask hcc what the error was
    	return activityFileReadHccResult;
   }

  	return F_NO_ERROR;			// read was successful
}



uint8_t eeWriteFile_ActivityDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes )
/*
// Writes "numbytes" number of bytes from the buffer "memPtr"to the file
// activity.dat beginning at "fileoffset" and stores them in the buffer pointed
// to by "memptr"
//
//
// Receives:  *memPtr     - buffer containing the bytes to write to the file
//            FileOffset  - Place in the file to begin writing to
//            numBytes    - Number of bytes to write to the file from the buffer
//
// Returns:   Status      - 0 = Success,
*/
{
	uint16_t bytesWritten;

	// set the file stream pointer to the requested offset
   activityFileWriteHccResult = f_seek( activityFileHandle, FileOffset, F_SEEK_SET );
   if ( activityFileWriteHccResult != F_NO_ERROR )
	{
		return activityFileWriteHccResult;			// if a seek error occurred, return the error code
	}

  	// write bytes to the file
	bytesWritten = f_write( memPtr, 1, numBytes, activityFileHandle );
	if ( bytesWritten	!= numBytes )
	{
		activityFileWriteHccResult = f_getlasterror();// if write problem, ask hcc what the error was
    	return activityFileWriteHccResult;
   }

	// The data we write goes to a RAM buffer and is not yet written to the actual media.
	// We'll track unsaved data and we'll automatically flush the file after X seconds.
	if ( activityFileUnsavedFlag != TRUE )
	{
		activityFileUnsavedFlag = TRUE;
		activityFileUnsavedClk1Hz = 0;
	}

  	return F_NO_ERROR;			// read was successful
}



// ------------------------------------------------------------------------------------------------
//  e e   U p d a t e   S d   M e m o r y   C a r d   S t a t u s
//  Monitors whether the uSD memory card (user for internal storage) is present or not.
//  Updates the eeSdMemoryCardHccResult status (TRUE, FALSE).  Logs changes in status.
// ------------------------------------------------------------------------------------------------
void eeUpdateSdMemoryCardStatus( void )
{
	uint16_t prevHccResult;

	//  Check the status of the micro-SD memory card (used for internal storage)
	prevHccResult = eeSdMemoryCardHccResult;
	eeSdMemoryCardHccResult = f_checkvolume( DRV_A );

	if ( eeSdMemoryCardHccResult == F_NO_ERROR )
	{
		if ( eeSdMemoryCardReady == FALSE )
		{
			alog_add_to_activity_log( 0, LOG_SD_MEMORY_CARD, sdmc_FOUND_IT, eeSdMemoryCardHccResult );
		}
		eeSdMemoryCardReady = TRUE;		// drive present and ready for use
	}
	else
	{
		//  Log any change in status -- even "notReady.reasonX" -> "notReady.reasonY"
		if ( (eeSdMemoryCardReady == TRUE) || (eeSdMemoryCardHccResult != prevHccResult) )
		{
			alog_add_to_activity_log( 0, LOG_SD_MEMORY_CARD, sdmc_LOST_IT, eeSdMemoryCardHccResult );
		}
		eeSdMemoryCardReady = FALSE;		// drive missing, or present but with problems
	}
}



// ------------------------------------------------------------------------------------------------
//  e e   O p e n   O r   C r e a t e   E e p r o m   A n d   A c t i v i t y   F i l e s
//  This routine opens the two system files that are used routinely and kept open continuously:
//  eeprom.dat and activity.dat.  If the files do not exist, they are created and filled out to
//  the expected size as needed.  eeprom.dat is used to store programmable settings and stats.
//  activity.dat is used to store the activity log records.
// ------------------------------------------------------------------------------------------------
void eeOpenOrCreateEepromAndActivityFiles( void )
{
	int32_t	result;

	//  As a safety, close the files in case they are already open.
	if ( eepromFileHandle != 0 )
		f_close( eepromFileHandle );

	if ( activityFileHandle != 0 )
		f_close( activityFileHandle );

	//  Now attempt open or create each file
	//  >>> 	We should be doing something with these result codes here...
  	result = openEepromFile();

  	result = openActivityFile();
}


// ------------------------------------------------------------------------------------------------
//  e e   F i l e s   M o n i t o r   1   H z
//  This routine is called once per second.  It monitors the "eeprom" files -- eepromFile and
//  activityFile -- and performs auto-flush functions as needed.  It also watches for memory card
//  problems, and re-opens the files as needed in the event the connection to the memory card
//  is lost and then reestablished.
// ------------------------------------------------------------------------------------------------
void eeFilesMonitor1Hz( void )
{
	uint8_t prevSdCardReady;

	activityFileUnsavedClk1Hz++;

	//  Monitor whether or not the uSD card is still there
	prevSdCardReady = eeSdMemoryCardReady;
	eeUpdateSdMemoryCardStatus();
	
	// Range check:
	if ( (ee_eeprom_card_error_yna != YN_NO) && (ee_eeprom_card_error_yna != YN_YES) &&
		  (ee_eeprom_card_error_yna != YN_ACKD))
	{
		ee_eeprom_card_error_yna = YN_NO;	
	}	

	//  If card missing, signal an error (unless we already signaled it & user acknowledged)
	//  Error IO code will change error from "YES" to "ACKD" when user acknowledges.
	if ( eeSdMemoryCardReady == FALSE )
	{
		if ( ee_eeprom_card_error_yna == YN_NO )
		{
			//  Activate new error code.  (Don't reactivate if already ACKD)
			ee_eeprom_card_error_yna = YN_YES;
		}
	}
	else
	{
		ee_eeprom_card_error_yna = YN_NO;
	}

	//  If drive was missing and now we see it, try to open/reopen/create the needed files.
	//  (This routine will attempt to close the files first, if they are already open.)
	if ( (prevSdCardReady == FALSE) && (eeSdMemoryCardReady == TRUE) )
	{
		eeOpenOrCreateEepromAndActivityFiles();
	}

	//  System Reset Pending?
	//  Theoretically, we'll want to actually CLOSE the files when we see a power loss or reset
	//  is pending or imminent.  However, we currently flush the eeprom.data file each time we
	//  write to it, and we flush (below) the activity.dat file as soon as we see the
	//  "reset pending" flag.  For now, that will do the job.  Flushing the files -- and not
	//  writing to them if the "reset pending" flag is set -- should be just as good as actually
	//  closing them.
	//
	//  NOTE: If we actually closed the files here, we'd need a means of re-opening them again
	//  if the shutdown flag was canceled or the power loss flag was a false alarm.


	//  Flush the Activity Log file after X seconds to assure the data actually gets written to
	//  the uSD card.  Otherwise, when we do a file write the data is simply held in a RAM buffer
	//  until the file is closed or the file is flushed.
	//
	//  For the Activity Log we don't flush the file after *every* write because we could be writing
	//	 many times per second.  i.e. writing 12 bytes of data to Activity Log would force write of
	//	 512 bytes to uSD card, or maybe 2x or 3x 512 bytes if the FAT needs to be updated -- and
	//	 then we could do it all over again several times even in the same second, in cases where
	//  a lot of things are happening.
	//
	//  If we auto-flush the file within 10 seconds of every write operation, for example, then
	//  the most we would risk losing would be at most 10 seconds of data.

	if ( (activityFileUnsavedFlag == TRUE)
	 	&& ((activityFileUnsavedClk1Hz >= LOG_FILE_AUTOFLUSH_SECS) || (ocSystemShutdownRequested == TRUE)) )
	{
		f_flush( activityFileHandle );
		activityFileUnsavedFlag = FALSE;
		activityFileUnsavedClk1Hz = 0;
	}

	//  Note: For the "eeprom.dat" file, we perform a flush operation after EVERY write operation
	//	 above, so there is no need to perform a flush here.  Everything in the eeprom.dat file is
	//	 pretty important, but in reality those writes and flushes are pretty rare -- only if the
	//  user gets into a programming mode and changes a setting.  Stats records are updated
	//  automatically and somewhat frequently, but are only written to the eeprom every hour or two.


	// Debug:	
	USBResult = f_checkvolume( DRV_B );	



}



void eeCloseAllFiles( void )
//  This routine is called to close the eeprom.dat and activity.dat files.
//  If part of a shutdown process, the caller should make sure all file users (prodMgr, sysMgr,
//  etc.) have indicated they are shutdown, then the caller can call this routine to make sure
//  that the files are actually closed and committed to the media.
{
	f_close( activityFileHandle );

	f_close( eepromFileHandle );

}


uint8_t MicroSDWriteResult;
uint8_t MicroSDReadResult;

uint8_t	tstBuffWrt[128];
uint8_t	tstBuffRd[128];

void	testEEProm(void)
{
static	uint8_t	cntr = 1;
uint8_t	results;

//	uint8_t eeWriteFile_EepromDat( void *memPtr, uint32_t FileOffset, uint16_t numBytes )
			cntr = rand();
			memset(&tstBuffWrt[0], cntr, sizeof(tstBuffWrt) );
			MicroSDWriteResult = eeWriteFile_EepromDat(&tstBuffWrt,
																	 0x2000,
																	 sizeof( ee_buf.tstBuff));

			// Get current selected product record from micro SD card.
			MicroSDReadResult = eeReadFile_EepromDat( &tstBuffRd,
																	0x2000,
																	sizeof( ee_buf.tstBuff));

			cntr++;

			results = memcmp(&tstBuffWrt, &tstBuffRd, sizeof(tstBuffWrt));
			if (results != 0)
				results = 0xff;

}


//  end of file
