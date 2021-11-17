//-------------------------------------------------------------------------------------------------
//
//                                  e e F i l e I o . H
//
//-------------------------------------------------------------------------------------------------

#ifndef EEFILEIO_H_
#define EEFILEIO_H_

#include "MyDefs.h"
#include "Stats.h"
#include "SysParms.h"

// dddddddddddddddddddddddddddddd  D A T A   S T R U C T U R E S  ddddddddddddddddddddddddddddddddd




// ccccccccccccccccccccccccccccccccccc  C O N S T A N T S  cccccccccccccccccccccccccccccccccccccccc

//  Address of first product.  Each product allocated 64 bytes
extern const uint16_t ee_addr_of_prod0;
extern const uint8_t ee_size_of_each_prod;

extern const uint16_t ee_addr_of_sys1;
extern const uint16_t ee_addr_of_sys2;
extern const uint16_t ee_addr_of_sys3;

extern const uint16_t ee_addr_of_stats1;
extern const uint16_t ee_addr_of_stats2;
extern const uint16_t ee_addr_of_stats3;


//  e e _ r d _ w r . b u f f e r   ( e t c . )
//  This buffer may be used by the "backgound" eeprom read and write functions.
//  This includes reading and writing product, sys, and the stats records.
union ee_buf_t
{
	uint8_t             buffer[32];    //  Generic read/write buffer...
	
	prod_type           prod;          //  Product record for read or write
	
	stats1_type         stats1;        //  Stats records for read or write
	stats2_type         stats2;
	stats3_type         stats3;
	
	sys1_type           sys1;          //  System settings records for read or write
	sys2_type           sys2;
	sys3_type           sys3;

	uint8_t				  tstBuff[128];

};

extern union ee_buf_t ee_buf;

#define EEPROM_DAT_FILENAME "/eeprom.dat"

//  NOTE: since the above data structure is a "union", the above elements all occupy the
//  same RAM locations.  The size of the EE_rd_wr data structure will simply be the size
//  of the biggest element.  By defining specific data types mapped directly into the
//  read write buffer, we make it easy to put data into the buffer, or retrieve data from
//  it, or perform checkvalue calculations of a data record just read, etc.

/* 
*  2016.02.01  Monday - Changed comments over from Tiger project to EEx project.
*  C u r r e n t   D a t a   S t r u c t u r e   S i z e s
*  EEPROM.DAT file layout and size:
*
*				Reserved:		Allocated:
*  Id			64 bytes			0 bytes
*  Sys1		448 bytes		208 bytes
*  Sys2		512 bytes		100 bytes
*  Sys3		512 bytes		108 bytes
*  Stats1	512 bytes		128 bytes
*  Stats2	512 bytes		252 bytes
*	Stats3	512 bytes		418 bytes
*	Products	64 bytes EA	x 41 products = 64*41 = 2624 bytes.
*
*  File total size = (12*512).
*  File reserved size = (11*512) (only 11 of the 12 sectors are currently used).
*/

// 12 sectors of size 512 bytes each.
#define EEPROM_DAT_FILESIZE (12*512)			

/*
*  2016.02.01 Monday
*  ALLOCATION OF BLOCKS (512-byte sectors) IN THE EEPROM.DAT FILE
*
*  Note: We allocate data items at 512-byte boundries because our "eeprom" data is actually saved
*  to a uSD (micro-SD) card, which is a sectored flash memory that is written in 512 byte sectors
*  (similar to a disk drive).  Consequently, we want to avoid having data structures that
*  straddle a 512-byte boundaries, since reads or writes would require reading/writing two
*  sectors -- even if the data item itself was very small.
*
*  Sector    Addr      	Content			Reserved			Actual Use
*	0     	0x0000		plaintext id	  64          "Henny Penny", Serial Number, etc.
*	0			0x0040		sys1 record      448				  208
*
*	1			0x0200		sys2 record      512            100
*
*	2			0x0400		sys3 record      512            108
*
*	3			0x0600		Stats1			  256            128
*
*	4			0x0800      Stats2			  512				  252
*
*	5			0x0A00		Stats3			  512			     418
*                                         	             Reserved      Actual
*	6			0x0C00		prods[0..7]			Products			  64 ea 		 	 29 ea
*  7			0x0E00		prods[8..15]		@64 each, room for 8 products in each 512 byte sector.
*  8			0x1000		prods[16..23]		
*  9			0x1200		prods[24..31]		
*  10			0x1400      prods[32..39]
*  11			0x1600      prods[40]     		file ends at 0x17FF.
*
*  TOTAL EEPROM.DAT FILE SIZE:
*  12 sectors * 0.5 KB ea = 6 KB total file size
*
*/

#define EE_MAX_PROD_INDEX (40)			//  Max prod index we can accomodate in eeprom.dat



//  ACTIVITY LOG -- currently defining 10,000 events, each event = 12 bytes.
//  We set aside 16 bytes at the start of the file to store "end rec" index, etc.
//  Actual "event[0]" record starts at offset 0x0010

#define ACTIVITY_DAT_FILENAME "/activity.dat"

//#define ACTIVITY_DAT_FILESIZE (120*1024)	//  120 KB of storage -- 10,000 recs x 12 bytes ea
                                          //  (this is actual a little bigger than we really need)

#define ACTIVITY_DAT_FILESIZE (sizeof(alog_info_type)*ALOG_NUM_EE_RECS + ee_alog_base_addr)


//  THESE ARE ADDRESSES (OFFSETS) WITHIN THE ACTIVITY.DAT FILE:
extern const uint32_t ee_alog_end_rec_num_addr;
extern const uint32_t ee_alog_base_addr;





// bbbbbbbbbbbbbbbbbbbbbbbbbbb  B A T T E R Y - B A C K E D   R A M  bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb

// __attribute__((section(".battBup_noinit")))

extern uint8_t eeSdMemoryCardHccResult __attribute__((section(".battBup_noinit")));	//  HCC Result from last "f_checkvolume" call

extern uint8_t eeSdMemoryCardReady __attribute__((section(".battBup_noinit")));			//  TRUE ==> card present, ready to use




// vvvvvvvvvvvvvvvvvvvvvvvv  V O L A T I L E   R A M   V A R I A B L E S  vvvvvvvvvvvvvvvvvvvvvvvvv

//  Keep track whether or not the SD card (internal memory) is present.
extern uint8_t	  eeDriveAPresent;


//  Files Monitor -- need to call a routine at 1 Hz to monitor files, auto-flush, etc.
extern uint8_t   eeFilesMonitor1HzFlag;	//  Main loop uses to trigger our 1Hz function calls


//  e e _ e e p r o m _ e r r o r _ y n
//  Latched error flag to signal write error to the error reporting routines.
//
//  NOTE: This variable is managed by the REQUESTING applications -- not by the serial
//  eeprom routines!  For example, this flag may be set YES by the requester (prod mgr,
//  sys mgr, etc) if the eeprom write fails after several attempts (ie automatic retries
//  fail).  This flag is cleared by the error user-io routine when user has acknowledged
//  the error.

extern uint8_t  ee_eeprom_card_error_yna;		//  YN_YES ==> internal SD card missing or nonresponsive
														//  YN_ACKD ==> user has acknowledged the error

extern uint8_t  ee_eeprom_write_error_yna;	//  YN_YES ==> some problem with writing to eeprom file
														//  YN_ACKD ==> user has acknowledged the error


//  HCC file system return codes for most recent file open, read and write
extern int	activityFileOpenStep;

extern int	activityFileOpenHccResult;

extern int	activityFileReadHccResult;

extern int	activityFileWriteHccResult;



// ((((((((((((((((((((((((((  F U N C T I O N   P R O T O T Y P E S  )))))))))))))))))))))))))))))

// ------------------------------------------------------------------------------------------------
//  e e S h o w A c t i v i t y F i l e D i a g n o s t i c I n f o
//
//  Displays low-level "hidden" variables relating to the Activity Log.
// ------------------------------------------------------------------------------------------------
void eeShowActivityFileDiagnosticInfo( void );


extern uint32_t eeAddrOfProd( uint8_t prodIndex );

extern uint8_t openEepromFile(void);

extern uint8_t openActivityFile(void);

extern uint8_t eeReadFile_EepromDat( void *memPtr,  uint32_t fileOffset,  uint16_t numBytes );

extern uint8_t eeWriteFile_EepromDat( void *memPtr,  uint32_t fileOffset,  uint16_t numBytes );

extern uint8_t eeReadFile_ActivityDat( void *memPtr,  uint32_t fileOffset,  uint16_t numBytes );

extern uint8_t eeWriteFile_ActivityDat( void *memPtr,  uint32_t fileOffset,  uint16_t numBytes );

extern void eeUpdateSdMemoryCardStatus( void );

extern void eeOpenOrCreateEepromAndActivityFiles( void );

extern void eeFilesMonitor1Hz( void );

extern void eeCloseAllFiles( void );

#endif // EEFILEIO_H_

//  end of file
