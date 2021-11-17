/* *********************************************************************** */
/*                                                                         */
/*                       A c t i v i t y L o g . C                         */
/*                                                                         */
/* *********************************************************************** */
#ifndef FILE_Activitylog_C
#define FILE_Activitylog_C

#include "sysApi.h"
#include "MyDefs.h"


#include "ActivityLog.h"
#include "mvcMovCom.h"

#include "Analog.h"      /*  Analog inputs -- used to validate high tmps  */
#include "CookMode.h"
#include "DefXXXXX.h"
#include "DigInp.h"
#include "eeFileIo.h"
#include "Errors.h"
#include "Filter.h"
#include "FryrMode.h"
#include "LegacyMain.h"
#include "Misc.h"
#include "OutpCtrl.h"
#include "om_OilMgmt.h"
#include "Products.h"
#include "Prog.h"
#include "PwrOnOff.h"
#include "SpkrCtrl.h"    //  chirp, peep, for debugging
#include "Stats.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"    // Access to time-of-day variables
#include "GatewayDataCollector.h"

//  ======================= data type will hand over to gateway ============================================

struct alarms gd_alarms;


/*  T E X T   a n d   M E S S A G E S  */


/*   V A R I A B L E   D E C L A R A T I O N S    */

//  a l o g _ e n d _ r e c _ n u m
//  This identifies the record num (array index) of the last item entered into the
//  Activity Log -- i.e. actually written into the EEPROM array.  This rec_num is NOT
//  incremented as items are added to the wr_cache -- only when actually saved to EE.
uint16_t alog_end_rec_num __attribute__((section(".aLogBattBup_noinit")));        //  Record num of most recently logged event

//  We also maintain a "bit complement" copy of the alog end rec num.  At pwr up, if the
//  alog_end_rec_num != ~alog_end_rec_num_complement, we can see that the end rec num 
//  value has faded or has been corrupted, so the "end rec index recovery" process is
//  performed (read ee.end_rec_num from eeprom, add "N" to it, save into ram.end_rec_num)
uint16_t alog_end_rec_num_complement __attribute__((section(".aLogBattBup_noinit")));  // bit complement of end rec, for validation

//  >>> Check all references to the above two variables, because the variable locations in memory
//  >>> could be anywhere no matter if the code declares them together or not.  cjv.
//  >>> Remove these comments and note below once checked out.  cjv.
//  NOTE: end_rec_num_complement must immediately follow end_rec_num.  Both are 
//  periodically written to eeprom, using a pointer to end_rec_num, and size of both.

//  R e p o r t i n g   t o   U S B :   alogUnloggedEventsCount, alogUnreportedEventsCount
//  We send activity log info to the USB flash drive in two different ways: in a "log" file or in a
//  manually generated "report" file.  Each time we add a new event to the Activity Log, the activity log
//  routine increment these counts.  Each time such an event is retrieved from the Activity Log and written
//  to a "log" file or a "report" file, the data log routine decrements the appropriate count.
//
//  These count values should never exceed the number of slots in the Activity Log itself.
//  A count value of "N" (> 0) implicitly means that the most recently entered event, plus
//  the N-1 events logged directly before it, have not yet been reported to the USB drive.

uint16_t  alogTotalEventsCount __attribute__((section(".aLogBattBup_noinit")));

uint16_t  alogUnloggedEventsCount __attribute__((section(".aLogBattBup_noinit")));

uint16_t  alogUnreportedEventsCount __attribute__((section(".aLogBattBup_noinit")));

//  The total events value is a fullness gauge of the activity log.
//  As an example the Activity Log array could hold 10,000 events.
//  If only 2500 events had ever been logged then alogTotalEventsCount would be 2500.
//  However, if 10,000 events had been logged, alogTotalEventsCount would be 10,000 from then on.

alog_wr_cache_t alog_wr_cache  __attribute__((section(".aLogBattBup_noinit")));


// +++++++++++++++++++++++  A L o g _ N V R a m   D a t a S e g   +++++++++++++++++++++++
//  We allocate memory for the Activity Log in its own segment so we can locate it at an
//  absolute  memory address, so it survives intact when software is updated and new RAM
//  variables are added.


//  A c t i v i t y   L o g   M o n i t o r i n g   V a r i a b l e s

//  The end_rec_num value is periodically written to eeprom, to assist in recovering the
//  end_rec_num index in the event the RAM has faded out.  If we wrote it every time we
//  logged an activity log record, we would wear out that eeprom location.  Instead, we
//  only write it to eeprom every N times we write a new log record.  If RAM fades out
//  and we have to "recover" the index, we read the value from eeprom, then add "N" to
//  it, to make sure we skip past the N-1 records that *could* have been written since
//  the last time the end_rec_num was written to eeprom.

#define END_REC_NUM_WR_CNT  16       //  We'll update the end_rec_num in eeprom
#define END_REC_NUM_WR_MASK 0x000F   //  when we hit an even multiple of 16.

uint8_t  need_to_save_end_rec_num __attribute__((section(".aLogBattBup_noinit")));


//  Snapshot of date and time, used for timestamp on activity log records.
//  Updated by "alog mgr" routine, called each pass through main.
//  At hard pwr up, holds date/time/tmp from last time we lost power.
uint16_t alog_mgr_saved_cdate __attribute__((section(".aLogBattBup_noinit")));	//  Day # since 1-1-2000.  Jan 1, 2000 = 1; Jan 2, 2000 = 2; etc.
uint16_t alog_mgr_saved_ctime __attribute__((section(".aLogBattBup_noinit")));   //  Secs-since-midnight div 2 (to fit into a WORD size variable).
year_month_date_t alog_mgr_saved_date 	__attribute__((section(".aLogBattBup_noinit")));
hour_min_sec_t    alog_mgr_saved_time 	__attribute__((section(".aLogBattBup_noinit")));


//  eventX
//  For efficiency, we'll use a static (global) variable within this file
//  when we are preparing and writing activity log records to the eeprom array.
static	alog_info_type  eventX;


//  Each "vat" record has variables that monitor fryer mode, inputs, outputs,
//  filter status, error code, etc.

uint8_t  alog_prog_mode_active = 0;

uint8_t	alog_last_logged_filter_user_vat_id = 0;

uint8_t  alog_last_logged_mov_comm_failed = FALSE;

uint16_t  alog_since_anything_logged_16hz; 	// 16hz upcount, time since tmps logged


// **********************************************************************************************************
// **********************************   A C T I V I T Y   L O G  ********************************************
// **********************************************************************************************************




// -----------------------------------------------------------------------------------------------------
// alog_fetch_event_from_file()
//
// This routine initiates the read operation to fetch the indicated alog (activity log) event record
// from the file on the memory card, then busy-waits on the completion of the read operation.
//
// Activity Log records do not have any associated checksums, so whatever we read on
// the first successful read attempt is returned.  (No way to validate good data.)
// -----------------------------------------------------------------------------------------------------
void alog_fetch_event_from_file( alog_info_type *ee_rec_ptr, uint16_t rec_num )
{
	// >>> Need to have a result returned to know if read was succesful or not.  cjv.

	// Read data from micro SD card.
	eeReadFile_ActivityDat( ee_rec_ptr, (ee_alog_base_addr + rec_num*sizeof(alog_info_type)), sizeof(alog_info_type));
     
/* >>> If read fails add this in once checked.  cjv.

	//  If still "need to fetch" after loop exit, we must have failed all 3 attempts.
	//  (This would be VERY unusual -- ee state machine keeps messing up?)
	if ( need_to_fetch == TRUE )
	{
		ee_rec_ptr->l_r_lsb_cdate = 0;
		ee_rec_ptr->ctime = 0;
		ee_rec_ptr->code = 0;
		ee_rec_ptr->subcode1 = 0;
		ee_rec_ptr->subcode2 = 0;
		ee_rec_ptr->tmp_div_2 = 0;
	}
*/
}

// --------------------------------------------------------------------------------------
//  add_eventX_to_wr_cache()
//
//  The "new" alog (activity log) record is added at the logical "end" of the activity
//  log write cache.  If there is no room available in the cache this record is simply lost.
//
//  Other code in the activity log monitoring section (below) takes care of sending these
//  cache records on to eeprom.
//
//  Note: The reason we use this cache is that there are situations -- like power up --
//  where we want to log events into the activity log, but where interrupts and eeprom
//  access have not yet been enabled.  Also, even at run-time the EEPROM could be 
//  tied up reading or writing product records or the sys record, for example, when
//  we want to write an event to the Activity Log.
// --------------------------------------------------------------------------------------
static void add_eventX_to_wr_cache( void )
{
	//  NOTE:  This should be a MONITOR routine so that calls from inside an interrupt
	//         routine cannot trash out calls already in process from application.

	uint16_t i;       //  Slot in Activity Log (0..nnnn?)
	uint8_t c;        //  Slot in Cache (0..7)

	
	//  First of all, if cache is already full, do nothing!  The existing records
	//  in the cache will be retained, and this new "overflow" record will be lost.
	if ( alog_wr_cache.unsaved_rec_cnt < WR_CACHE_NUM_RECS )
	{
		//  Figure out what slot 'i' in the *eeprom* array this new record will
		//  eventually be written to, based on last record written to eeprom, and on
		//  how many unsaved records are already waiting in the queue.  Then we'll save
		//  this new alog_rec info in cache slot [i mod 8] (assuming a cache size of 8).  
		//
		//  Activity Log rec #72 is always stored in cache slot[0] (72 mod 8 = 0).
		//  Activity Log rec #75 is always stored in cache slot[3] (75 mod 8 = 3).
		
		//  If last record written to EEPROM was #N, and we have already have 
		//  3 unsaved records waiting in the cache, then this new record will be 
		//  the fourth unsaved record, and will be written to eeprom slot N+4.
		alog_wr_cache.unsaved_rec_cnt++;
		alog_wr_cache.unsaved_rec_cnt_complement = ~alog_wr_cache.unsaved_rec_cnt;

		i = alog_end_rec_num + alog_wr_cache.unsaved_rec_cnt;
		if ( i > ALOG_MAX_EE_REC ) i -= ALOG_NUM_EE_RECS;

		//  Now figure out the cache slot we should be working with
		c = i % WR_CACHE_NUM_RECS;

		//  Save the activity log record info into the cache
		alog_wr_cache.rec_num[c] = i;   			// Show eeprom index this cache rec is holding
		alog_wr_cache.rec[c] = eventX;
		alog_wr_cache.rec[c].ee_rec_num = i;	// What array slot is this record going to?
	}     
}




// --------------------------------------------------------------------------------------
// save_wr_cached_events_to_file()
//
//  This routine initiates the eeprom write operation to save N alog records from
//  the write cache into the appropriate eeprom area, then busy-waits on the completion
//  of the write operation.
//
//  The alog (activity log) records are added at the logical "end" of the activity
//  log, as indicated by the value of "al_alog_end_rec_num" (+1).  Once the records
//  have been written to eeprom, the al_alog_end_rec_num value is updated to point to
//  the last record written.
//
//  We try to write multiple consecutive cache records as a single block to the eeprom.
//  If the records in the write cache wrap around from the end of the cache to the
//  beginning of the cache, this routine can only write the records up to the end
//  of the cache this time.  The records at the beginning will be written at the next
//  call here.
//
//  If the first attempt to save is not successful, this routine will automatically try
//  a second and third time, if necessary.  After 3 attempts, the "need to save" status
//  is canceled (set to "OK") but no error code is activated (records simply lost).
//
//  IMPORTANT NOTE: The size of the eeprom Activity Log array is GUARANTEED to be an 
//  even multiple of the size of the cache.  For example, cache = 8 records and eeprom
//  array is 1000 records (1000 = 125 * 8).  This GUARANTEES that the rollover of the
//  *eeprom* array occurs at the same time as a rollover of the cache.  Therefore, if
//  we take care to handle the cache rollover correctly (stop at end of cache), we
//  don't need to worry about watching for the eeprom array rollover.
//
//  For example, we have six unsaved items in the cache, in slots 5, 6, 7, 0, 1, and 2.
//  The last record written to the eeprom array was end_rec_num = 996, so these new
//  items correspond to slots 997, 998, 999, 0, 1, and 2 in the eeprom array.  Since
//  we avoid the cache rollover from 7 to 0, we will only write three records to eeprom
//  this time: cache[5], cache[6], and cache[7].  We'll write cache slots [0], [1], and 
//  [2] next time.  Because the eeprom rollover always matches a cache rollover,
//  we don't need to specifically watch (and avoid) the eeprom rollover from 999 to 0.
//
// --------------------------------------------------------------------------------------

#define MAX_WR_ATTEMPTS  3

static void save_wr_cached_events_to_file( void )
{
	uint16_t	i;            //  EEPROM array index of the first record we'll be writing
	uint8_t  c;            //  Cache index of first record we'll be writing
	uint8_t  wr_rec_cnt;   //  Number of records we'll be writing this time
	int16_t 	resultCode;
	
	//  NOTE: on entry here "end_rec_num" identifies the last record written to eeprom.

	//  First, use alog_end_rec index to find the next slot, "i", of the eeprom array.
	//  This identifies activity log rec num "i" (eeprom index) as the next record
	//  to be written to eeprom.  Then locate slot "c" of the cache, where eeprom rec[i]
	//  is always stored.  Assuming a cache size of 8, eeprom rec[i] is always stored
	//  in cache slot [i mod 8].
	i = alog_end_rec_num + 1;
	if ( i > ALOG_MAX_EE_REC ) i = 0;

	//  Now figure out where this record is in the cache. (c = i mod 8)
	c = i % WR_CACHE_NUM_RECS;

	//  Only one record that needs to be written?
	if ( alog_wr_cache.unsaved_rec_cnt == 1 )
	{
		//  We KNOW we can always write 1 record...
		wr_rec_cnt = 1;
	}
	//  Else see if we can write multiple records as one block, but
	//  block can't circle around from the end of the cache to the beginning.
	else 
	{
		//  Max num records we could write this time is from slot[c] to end of cache.
		wr_rec_cnt = WR_CACHE_NUM_RECS - c;
		//  But maybe we don't have that many unsaved records in the cache.
		if ( wr_rec_cnt > alog_wr_cache.unsaved_rec_cnt ) wr_rec_cnt = alog_wr_cache.unsaved_rec_cnt;
	}     


	// >>> Should put in a write passed check and what to do if write fails?  cjv. 
	
	// Write data to micro SD card.
	resultCode = eeWriteFile_ActivityDat(&alog_wr_cache.rec[c], 
													 ee_alog_base_addr + (i * sizeof(alog_info_type)),
													(wr_rec_cnt * sizeof( alog_info_type )));
	

	//  U p d a t e   E E   " l a s t   r e c   w r i t t e n "
	alog_end_rec_num += wr_rec_cnt;
	if ( alog_end_rec_num > ALOG_MAX_EE_REC )
	{	
		alog_end_rec_num -= ALOG_NUM_EE_RECS;
	}	
	alog_end_rec_num_complement = ~alog_end_rec_num;

	//  C a c h e   r e c o r d s   n o w   s a v e d
	//  Of the "X" unsaved records, we just saved "wr_rec_cnt" of them
	alog_wr_cache.unsaved_rec_cnt -= wr_rec_cnt;
	alog_wr_cache.unsaved_rec_cnt_complement = ~alog_wr_cache.unsaved_rec_cnt;


	//  N e e d   t o   s a v e   e n d _ r e c _ n u m   t o   e e p r o m ?
	//  We write "end_rec_num" to eeprom every N'th time we add an Activity Log record.
	//  Was one of these records an even multiple of N?     
	if ( wr_rec_cnt == 1 )
	{
		//  Mask is "0x000F" -- so we keep just the low 4 bits of the record num.
		//  Easy to test if we only wrote one record: are we on a multiple of N?  (i.e. xxx0)
		if ( (alog_end_rec_num & END_REC_NUM_WR_MASK) == 0 ) need_to_save_end_rec_num = TRUE;
	}
	else 
	{  
		//  Else calculate "distance" from end_rec back to prev even multiple of N (xxx0).
		//  If now K records past last xxx0 record, and we just wrote *more* than K records,
		//  then we must have just written the xxx0 record in this write operation.
		if ( wr_rec_cnt > (alog_end_rec_num & END_REC_NUM_WR_MASK) ) need_to_save_end_rec_num = TRUE;     
	}

	//  We just added X more events to the Activity Log array.
	alogTotalEventsCount += wr_rec_cnt;
	//  But we can't have more than we have slots in array
	if ( alogTotalEventsCount > ALOG_NUM_EE_RECS )
		alogTotalEventsCount = ALOG_NUM_EE_RECS;

	//  Note that we just added X more events that have not yet been LOG'd to USB drive
	alogUnloggedEventsCount += wr_rec_cnt;
	if ( alogUnloggedEventsCount > ALOG_NUM_EE_RECS )
		 alogUnloggedEventsCount = ALOG_NUM_EE_RECS;

	//  Note that we just added X more events that have not yet been REPORT'd to USB drive
	alogUnreportedEventsCount += wr_rec_cnt;
	if ( alogUnreportedEventsCount > ALOG_NUM_EE_RECS )
		 alogUnreportedEventsCount = ALOG_NUM_EE_RECS;
}


//  This struct is used to save/load activity log array info to the eeprom file
struct
{
	uint16_t endRecNum;
	uint16_t endRecNumComplement;
	uint16_t totalEventsCount;
	uint16_t unloggedEventsCount;
	uint16_t unreportedEventsCount;
} alogArrayInfo;

// --------------------------------------------------------------------------------------
//  save_alog_end_rec_info_to_file()
//
//  This routine initiates the eeprom write operation to save the indicated 
//  al_alog_end_rec_num value into the dedicated storage location in eeprom, then 
//  busy-waits on the completion of the write operation.
//
//  This routine saves both the normal "end rec num", and its validation "complement"
//  value (which must immediately follow the normal end rec num variable).
//
//  If the first attempt to save is not successful, this routine will automatically try
//  a second and third time, if necessary.  After 3 attempts, the write operation is
//  abandoned but no error code is activated.
// --------------------------------------------------------------------------------------

static void save_alog_end_rec_info_to_file( void )
{
   alogArrayInfo.endRecNum = alog_end_rec_num;
   alogArrayInfo.endRecNumComplement = alog_end_rec_num_complement;
   alogArrayInfo.totalEventsCount = alogTotalEventsCount;
	alogArrayInfo.unloggedEventsCount = alogUnloggedEventsCount;
	alogArrayInfo.unreportedEventsCount = alogUnreportedEventsCount;

   //  Set the source and destination addresses, set the number of bytes to
   //  write, then start the write operation.

   //  Send off the "unverified" Quick Write operation.  We ask the EE state machine
   //  to write this data for us, and we wait to see it completed, but since it is an
   //  unverified write (for efficiency) we don't know for sure if it really worked.
   //  This data -- activity log info -- isn't mission critical so this is acceptable.
   eeWriteFile_ActivityDat( &alogArrayInfo, ee_alog_end_rec_num_addr, sizeof(alogArrayInfo));

   need_to_save_end_rec_num = FALSE;
}

// --------------------------------------------------------------------------------------
//  fetch_alog_end_rec_info_from_file()
//
//  This routine initiates the eeprom read operation to fetch the al_alog_end_rec_num
//  value from eeprom, then busy-waits on the completion of the read operation.
//
//  This routine fetches both the normal "end rec num", and its validation "complement"
//  value (which must immediately follow the normal end rec num variable).  If the two
//  do not agree (end_rec_num != ~end_rec_num_complement), then a default value is
//  assigned to each.
//
//  This end rec index does not have any associated checksum, so whatever we read on
//  the first successful read attempt is returned.  (No way to validate good data.) 
// --------------------------------------------------------------------------------------

#define MAX_RD_ATTEMPTS  3

static void fetch_alog_end_rec_info_from_file( void )
{
   uint8_t  rd_attempts;
   uint8_t  need_to_fetch;
   int16_t  ResultCode;

   //  If read operation does not succeed, we'll try again, up to 3 times total.
   rd_attempts = 0;
   need_to_fetch = TRUE;

   do
   {
      //  Set the source and destination addresses, set the number of bytes to
      //  write, then start the read operation.
      rd_attempts++;

      //  B u s y - w a i t   o n   t h e   r e a d   o p e r a t i o n
      ResultCode = eeReadFile_ActivityDat( &alogArrayInfo, ee_alog_end_rec_num_addr,
                                                    sizeof(alogArrayInfo) );

      //  D i d   i t   w o r k ?
      //  Did we successfully complete the read operation?
      if ( ResultCode == 0 )
      {
         need_to_fetch = FALSE;
      }
      //  Else will automatically retry if we haven't used all attempts yet

   }  while ( (need_to_fetch == TRUE) && (rd_attempts < MAX_RD_ATTEMPTS) );

   //  Copy info from file back into actual array control variables.
   alog_end_rec_num = alogArrayInfo.endRecNum;
   alog_end_rec_num_complement = alogArrayInfo.endRecNumComplement;
   alogTotalEventsCount = alogArrayInfo.totalEventsCount;
	alogUnloggedEventsCount = alogArrayInfo.unloggedEventsCount;
	alogUnreportedEventsCount = alogArrayInfo.unreportedEventsCount;
	 
	//  Do we have valid values?  If not, assign default value to end_rec_num,
	//  and set complement accordingly.  In general, this "bad values in eeprom" would
	//  only occur the very first time a unit is powered up -- i.e. first pwr up in 
	//  Electronic Assembly, on a brand new board.
	if ((alog_end_rec_num_complement != ((~alog_end_rec_num) & 0xFFFF)) || 
		 (alog_end_rec_num > ALOG_MAX_EE_REC) )
	{
		//  Set to end of activity log array, so *next* item will be logged
		//  into slot[0] of the activity log eeprom array.
		alog_end_rec_num = ALOG_MAX_EE_REC;
		alog_end_rec_num_complement = ~alog_end_rec_num;
		//  Also, set the flag that indicates we need to save end_rec_num to ee
		need_to_save_end_rec_num = TRUE;
	}
}


// --------------------------------------------------------------------------------------
//  a l _ p u _ i n i t 0 _ a c t i v i t y _ l o g    (called BEFORE timer interrupts enabled)
//
//  This routine -- which should be called AS SOON AS POSSIBLE after power up -- simply
//  validates or resets the activity log write cache.  After this task is completed,
//  routines can ask to log items to the activity log -- even before timer interrupts
//  are enabled and EEPROM access is activated -- because these log items are actually
//  stored in a "cache" until they can be written to eeprom.
// --------------------------------------------------------------------------------------

void al_pu_init0_activity_log( void )
{
	//  NOTE: This routine should be called AFTER the time-keeper init routine has
	//  already been called to get date & time from chip and put into tod_xxx vars.

	//  Cache Validation: We keep a "bit complement" (mirror image) copy of the cache
	//  "rec cnt" value.  If RAM backup voltage stays good, this should be intact
	//  through a pwr down.  If values don't agree, RAM must have faded out.
	//  (Else try to preserve whatever might be waiting in the cache from just before
	//  we lost power the last time...)
	if ( ((alog_wr_cache.unsaved_rec_cnt_complement & 0x00FF)
			!= ((~alog_wr_cache.unsaved_rec_cnt) & 0x00FF) )
			|| (alog_wr_cache.unsaved_rec_cnt > WR_CACHE_NUM_RECS) )
	{
		uint8_t c;

		//  No records in cache to be written to eeprom
		alog_wr_cache.unsaved_rec_cnt = 0;

		//  Show the indiv. cache records as "empty" by putting -1 in record numbers
		for ( c = 0; c <= (WR_CACHE_NUM_RECS-1); c++ )
			alog_wr_cache.rec_num[c] = -1;
	}

	//  See if the "old" (last time running) date time looks like garbage.
	//  At pwr up, we have a "frozen" copy of the date and time from the last time
	//  we were running, and we use this to log the "PWR LOST" date and time whenever
	//  we have a hard power up.  If those values look bad -- or faded out -- supply
	//  a "dummy" value until we retreive a good value...
	if ( (alog_mgr_saved_cdate > TK_MAX_VALID_CDATE) || (alog_mgr_saved_cdate == 0) )
	{
		alog_mgr_saved_cdate = 1;       // Jan 1, 2000
		alog_mgr_saved_ctime = 0;
		alog_mgr_saved_date.year = 0;
		alog_mgr_saved_date.month = 1;
		alog_mgr_saved_date.date = 1;
		alog_mgr_saved_time.hour = 0;
		alog_mgr_saved_time.min = 0;
		alog_mgr_saved_time.sec = 0;
		left_vat.alog_oil_tmp_f = 0;
		right_vat.alog_oil_tmp_f = 0;
	}

	//  H a r d   p o w e r   u p
	//  Log the time we previously lost power, using the frozen date/time in RAM...

	//  L o g   t h e   p r e v i o u s   P o w e r   L o s s
	//  We never know when we are about to lose power, so each pass through the
	//  main loop we call the "alog mgr" routine below, which saves a snapshot of
	//  the date and time.  When we DO lose power, then at the next power up we can
	//  consult the saved date and time values to see when we were last running,
	//  and can then make a "hard pwr down" entry into the Activity Log

	//  Create a "pwr off" log record, timestamped with *old* date and time
	alog_add_to_activity_log( 0, log_HARD_PWR_OFF, left_vat.alog_oil_tmp_f,
			right_vat.alog_oil_tmp_f );

	//  ---  R e s e t   S t a t u s   V a r s ?  ---
	//  We reset these only on a hard power up, and only when powering up
	//  *more* than one day later than the last time we were running.
	//  Otherwise, on a soft pwr off and on, or when only a brief power loss has
	//  occured, we assume continuity of operation.
	if ( tod_cdate > (alog_mgr_saved_cdate+1) )
	{
		//  Reset the present fryer mode.  Once "pwr_up_delay" is complete, the
		//  monitor routine will automatically log the mode we assume at power up
		// (excluding transition modes like "GO_MELT_OR_COOK").
		left_vat.alog_fryer_mode = 0;
		right_vat.alog_fryer_mode = 0;

		//  Inputs: Force status flags to 0 so we immediately will note in log
		//  if drain or high limit is presently open
		left_vat.alog_input_status = 0;
		right_vat.alog_input_status = 0;
	}

	//  Now update the ALog date and time values to *present* date and time.
	//  (Normally done by alog mgr, which isn't running yet...)
	alog_mgr_saved_cdate = tod_cdate;		// Compressed date.
	alog_mgr_saved_ctime = tod_ctime;		// Compressed time.
	alog_mgr_saved_date = tod_date;			// .year, .month, .date
	alog_mgr_saved_time = tod_time;			// .hour, .min, .sec
	left_vat.alog_oil_tmp_f = 0;
	right_vat.alog_oil_tmp_f = 0;

	//  Log this HARD power up... Note that we DO NOT log the temperature in
	//  the second subcode because this routine is called before we have a new,
	//  up-to-date temperature value.
	alog_add_to_activity_log( 0, log_HARD_PWR_ON, 0, ((*p_RCC_CSR_reg)>>24) );

	//  Reset the prog mode monitor.  Gets reset to 0 at each power up.
	alog_prog_mode_active = 0;

	//  N O T E :
	//  Be very careful with '~' bit-complement function!  Since unsaved_rec_cnt_complement
	//  is a byte size value, it gets promoted to int (integer) BEFORE the bit comp.
	//  That is why we need to mask off just the low 8 bits.
	//
	//  Example: unsaved_rec_cnt = 7 (0000 0111), so unsaved_rec_cnt_complement = 248 (1111 1000).
	//  However "~unsaved_rec_cnt_complement" ==> a. extend to integer 0000 0000 1111 1000.
	//                                    b. do bit complement 1111 1111 0000 0111.
	//  So "if ( unsaved_rec_cnt != ~unsaved_rec_cnt_complement )" then becomes
	//     "if ( [0000 0000 0000 0111] != [1111 1111 0000 0111] )" (TRUE...)
	//  That's why we must mask off just the low 8 bits for the comparison...
}


// --------------------------------------------------------------------------------------
//  a l _ p u _ i n i t 1 _ a c t i v i t y _ l o g    (called AFTER timer interrupts enabled)
//
//  This routine initializes the activity log variables.
//
//  The status tracking variables are initialized.  If this is a Hard power up, then a 
//  "Hard Pwr Off" record is logged into the Activity Log using the alog_mgr_cdate and
//  alog_mgr_ctime values -- preserved in battery backed memory -- from the last time
//  we were running.  Following that a "Hard Pwr On" event is recorded.
//
//  Note: Soft Pwr On's and Soft Pwr Off's are logged in the PwrOnOff.C module.
// --------------------------------------------------------------------------------------

void al_pu_init1_activity_log( void )
{
	//  NOTE: pu_init0_activity_log() above has already been called (right after pwr up)
	//  to validate wr_cache and reset it if necessary.  Also, logs "pwr lost" and
	//  "pwr resume" if this is a hard pwr up.

	//  E n d   R e c   N u m   V a l i d a t i o n
	//  If ram.end_rec_num == ~ram.end_rec_num_complement, it looks like the end_rec_num
	//  value in RAM is still good -- continue with this value.  Otherwise, read the
	//  end_rec_num value from EEPROM.  Since we only write the end_rec_num to eeprom
	//  every N times we write an Activity Log record, we need to then skip ahead N-1
	//  positions -- to assure we don't overwrite any of the records that *could* have
	//  been written since the last time we updated the ee.end_rec_num.
	if ( /*(alog_end_rec_num_complement != ~alog_end_rec_num)*/
			(alog_end_rec_num_complement != ((~alog_end_rec_num) & 0xFFFF) )
			|| (alog_end_rec_num > ALOG_MAX_EE_REC) )
	{
		//  Fetch "end rec num" from eeprom.  (If eeprom read is not successful,
		//  the fetch routine installs a default value into end_rec_num...)
		fetch_alog_end_rec_info_from_file();

		//  Now step ahead "N-1" positions.
		alog_end_rec_num += (END_REC_NUM_WR_CNT-1);
		if ( alog_end_rec_num > ALOG_MAX_EE_REC )
			alog_end_rec_num = alog_end_rec_num % ALOG_NUM_EE_RECS;
		alog_end_rec_num_complement = ~alog_end_rec_num;

		alog_add_to_activity_log( 0, log_ALOG_INDEX_RECOVERY, 0, 0 );
	}
}



// --------------------------------------------------------------------------------------
//  a l _ r e s e t _ a c t i v i t y _ l o g
//
//  This routine resets with Activity Log variables without actually resetting the entire
//  activity_log array to "empty" values.  In an uninitialized eeprom, the $FF bytes will
//  cause the records to be shown as "empty" records anyway, since $FFFF > 
//  TK_MAX_VALID_CDATE.  Routines that actually reset each record to empty values take
//  about 10 seconds or so to clear out 1000 Activity Log records.
// --------------------------------------------------------------------------------------
void al_reset_activity_log( void )
{
	uint8_t c;

	//  make sure the write cache is shown as empty
	alog_wr_cache.unsaved_rec_cnt = 0;
	alog_wr_cache.unsaved_rec_cnt_complement = ~alog_wr_cache.unsaved_rec_cnt;

	// DON'T force activity log index to last slot.  Let it keep rolling from wherever it is,
	// unless it is out of range.  Else each init resets index back to start of circular array,
	// and we start overwriting data there.  If control got re-initialized three times in the
	// same day, we would keep overwriting recent activity log events.  By leaving the index
	// roll where it is, we stand the best chance of not overwriting recent event data -- we'll
	// always overwrite the *oldest* event data in the array, just as we normally do.
	if (alog_end_rec_num > ALOG_MAX_EE_REC)
	{
		alog_end_rec_num = ALOG_MAX_EE_REC;
	}
	alog_end_rec_num_complement = ~alog_end_rec_num;
	need_to_save_end_rec_num = TRUE;

	//  Also show that we have no activity log events and no "unreported" activity log events yet.
	alogTotalEventsCount = 0;
	alogUnloggedEventsCount = 0;
	alogUnreportedEventsCount = 0;

	//  Show the indiv. cache records as "empty" by putting -1 in record numbers
	for ( c = 0; c <= (WR_CACHE_NUM_RECS-1); c++ )
		alog_wr_cache.rec_num[c] = -1;

	// Don't do this -- causes a few false "drain open" events to get logged during an Init operation.
	// left_vat.alog_vat_io_status = 0;
	// right_vat.alog_vat_io_status = 0;

	left_vat.alog_fryer_mode = left_vat.fryer_mode;
	right_vat.alog_fryer_mode = right_vat.fryer_mode;

	alog_prog_mode_active = prog_mode_active;
}


// -----------------------------------------------------------------------------------------------------
//  a l _ a d d _ t o _ a c t i v i t y _ l o g 
//
// This routine accepts the code, subcode1, and subcode2 values passed here, adds global data like
// current date, time, temperatures, etc., and writes the log record to the next slot in the activity
// log event "cache" array.  The cache events are automatically written to Activity.dat file as soon
// as possible.
//
// Caller must identify left_vat or right_vat, or must pass a 0 in place of the pointer if the event
// is not vat-specific.
// -----------------------------------------------------------------------------------------------------
void alog_add_to_activity_log( vat_data_type *left_right_vat,   // <-- or 0 if not vat specific
                               int16_t code, int16_t subcode1, int16_t subcode2 )
{
	//  NOTE: This is a MONITOR routine -- makes sure a call here from inside
	//  and interrupt routine wouldn't mess up a call from application level.

	//  FOR EFFICIENCY... we use a static (global) variable "ee_rec_x" when
	//  preparing to write a new record to the eeprom Activity Log array

	// Grab the current date and time.
	eventX.cdate = tod_cdate;
	eventX.ctime = tod_ctime;
	eventX.date = tod_date;		// .year, .month, .date (year is 0..99)
	eventX.time = tod_time;		// .hour, .min, .sec (to the nearest 1 second)

	// Is this Left Vat or Right Vat specific?
	if ( left_right_vat == &left_vat )
		eventX.l_r_vat = 'L';
	else if ( left_right_vat == &right_vat )
		eventX.l_r_vat = 'R';
	else
		eventX.l_r_vat = 'X';

	//  Store the codes and subcodes
	eventX.code = code;
	eventX.subcode1 = subcode1;
	eventX.subcode2 = subcode2;

	// What programming mode are we in at this moment.
	eventX.prog_mode = prog_mode_active;

	// Anybody using the filter system right now?  Record vat id #1..10 if in use.
	// Also record if we currently have "good" or "failed" board-to-board communications.
	eventX.filter_user_vat_id = mvcFilterUserVatId;
	eventX.mov_comm_failed = mvcCommFailed;

	// Left vat error code status, temperatures, output status
	eventX.left_vat_oil_mgmt_mode = left_vat.oil_mgmt_mode;
	eventX.left_vat_oil_tmp_f = left_vat.oil_tmp_f;
	eventX.left_vat_sys_err_code = left_vat.sys_err_code;
	eventX.left_vat_sys_err_letter = left_vat.sys_err_letter;
	eventX.left_vat_io_status = left_vat.alog_vat_io_status;

	// Right vat error code status, temperatures, output status
	eventX.right_vat_oil_mgmt_mode = right_vat.oil_mgmt_mode;
	eventX.right_vat_oil_tmp_f = right_vat.oil_tmp_f;
	eventX.right_vat_sys_err_code = right_vat.sys_err_code;
	eventX.right_vat_sys_err_letter = right_vat.sys_err_letter;
	eventX.right_vat_io_status = right_vat.alog_vat_io_status;

	// Assume, for the moment, that cook timers are NOT running, then update below as appropriate.
	eventX.left_tmr_1 = 0;
	eventX.left_tmr_2 = 0;
	eventX.right_tmr_1 = 0;
	eventX.right_tmr_2 = 0;

	// For timers that are cooking right now, log the product button number
	if ( ((sys1.fryer_type & ft_SPLIT_VAT) && (left_vat.fryer_mode == fm_COOK_MODE)) ||
			(!(sys1.fryer_type & ft_SPLIT_VAT) && (right_vat.fryer_mode == fm_COOK_MODE)) )
	{
		if ( left_side.cook_tmr[0].cook_state == CS_COOKING )
			eventX.left_tmr_1 = left_side.cook_tmr[0].prod_btn_num+1;
		if ( left_side.cook_tmr[1].cook_state == CS_COOKING )
			eventX.left_tmr_2 = left_side.cook_tmr[1].prod_btn_num+1;
	}
	if ( right_vat.fryer_mode == fm_COOK_MODE )
	{
		if ( right_side.cook_tmr[0].cook_state == CS_COOKING )
			eventX.right_tmr_1 = right_side.cook_tmr[0].prod_btn_num+1;
		if ( right_side.cook_tmr[1].cook_state == CS_COOKING )
			eventX.right_tmr_2 = right_side.cook_tmr[1].prod_btn_num+1;
	}

	// Cpu temperature.
	eventX.cpu_tmp_f = cpu_tmp.user_value;

	// SPARE BYTES: Initialize all spare bytes to 0's
	memset( &eventX.spare, 0, sizeof(eventX.spare) );

	//  Save the record at the end of the Activity Log (put into write cache, in RAM)
	add_eventX_to_wr_cache();


	// Keep a record of the last Filter User we logged, so we can log automatically on change.
	alog_last_logged_filter_user_vat_id = eventX.filter_user_vat_id;
	alog_last_logged_mov_comm_failed = eventX.mov_comm_failed;

	// Reset this clock every time we log something.
	// If we don't log anything for a long time, we'll log something just to see general status.
	alog_since_anything_logged_16hz = 0;
}


// -----------------------------------------------------------------------------------------------------
//  a l o g _ a d d _ t o _ a c t i v i t y _ l o g _ c o o k _ t m r _ e v e n t
//
// Cook timer events store Timer Index in the top half of subcode1, and button index in the
// bottom half of subcode1, and additional data -- like time remaining in cook cycle -- in subcode2.
// This functions handles some of the data details to make it easier on the cook application.
// -----------------------------------------------------------------------------------------------------
void alog_add_to_activity_log_cook_tmr_event( cook_group_type *left_right_side, int16_t code,
															uint8_t tmr_index, uint8_t btn_num, int16_t  extra_info )
{
	int16_t subcode1;

	// Subcode 1: L/R Side bit (0x80), Tmr 1/2 bit (0x40), low 4 bits = button num.
	subcode1 = btn_num & 0x0F;

	if (left_right_side == &right_side)
	{
		subcode1 |= bTMR_SIDE;			// bit 0 = left side, bit 1 = right side.
	}

	if (tmr_index > 0)
	{
		subcode1 |= bTMR_INDEX;			// bit 0 = left side, bit 1 = right side.
	}

	//  Left Vat or Right Vat?  (Definitely set one or the other)
	//  If split vat, Left Timers belong to Left Vat, Right Timers to Right Vat.
	//  Else if full vat, ALL timers (left side and right side) belong to Right Vat.
	if ( (sys1.fryer_type & ft_SPLIT_VAT) && (left_right_side == &left_side) )
	{
		alog_add_to_activity_log( &left_vat, code, subcode1, extra_info );
	}
	else
	{
		alog_add_to_activity_log( &right_vat, code, subcode1, extra_info );
	}
}



// --------------------------------------------------------------------------------------
//  u p d a t e _ v a t _ i o _ s t a t u s
//
// --------------------------------------------------------------------------------------
void update_vat_io_status( vat_data_type *this_vat )
{
	uint8_t newVatIoStatus;

	// Save the previous status value
	this_vat->alog_prev_vat_io_status = this_vat->alog_vat_io_status;

	// Now compile the new, up-to-date information for this vat's inputs and outputs.
	// Note that vat_io_status bits are organized for positive "signal present" logic,
	// which might be the opposite of how the inputs are handled internally in the program.
	newVatIoStatus = 0;

	//  Track selected inputs and outputs
	if ( (this_vat->input_status & fm_HIGH_LIMIT_IS_OPEN) == 0 )
	{
		newVatIoStatus |= vio_HIGH_LIMIT_GOOD;					// 1 = high limit signal good.
	}

	if ( (this_vat->input_status & fm_DRAIN_SW_IS_OPEN) == 0 )
	{
		newVatIoStatus |= vio_DRAIN_VALVE_CLOSED;				// 1 = drain switch closed.
	}

	if ( (this_vat->input_status & fm_ELEMENTS_UP_OR_NO_DRAFT) == 0 )
	{
		newVatIoStatus |= vio_FAN_OR_ELEMENT_SW_CLOSED;				// 1 = elements down or fan sw closed.
	}

	if ( sys1.fryer_type & ft_GAS )     //  Fan outp, MV inp only for gas fryers
	{
		if ( this_vat->input_status & fm_GAS_IGN_MV_INP )    		// 1 = MV signal detected
		{
			newVatIoStatus |= vio_GAS_IGN_MV_INP;
		}

		if ( this_vat->outp_ctrl_data & fm_GAS_DRAFT_FAN_ON )		// 1 = Fan output is on
		{
			newVatIoStatus |= vio_GAS_FAN_OUTP_ON;
		}
	}

	// Update the vat variable.
	this_vat->alog_vat_io_status = newVatIoStatus;
}


// --------------------------------------------------------------------------------------
//  l o g _ v a t _ i o _ c h a n g e s 
//
// --------------------------------------------------------------------------------------
void log_vat_io_changes( vat_data_type *this_vat )
{
	// The vat.alog_vat_io_status and vat.alog_prev_vat_io_status were updated already.

	// If any change has occurred for any input or output we monitor, log an event now.
	if (this_vat->alog_vat_io_status != this_vat->alog_prev_vat_io_status)
	{
		alog_add_to_activity_log( this_vat, log_VAT_IO, this_vat->alog_vat_io_status,
											this_vat->alog_prev_vat_io_status );
	}
}


// --------------------------------------------------------------------------------------
//  l o g _ o t h e r _ v a t _ i t e m s ( )
//
//  Special temperature/pressure logging during AutoFilter.
//  Also, log changes in or out of "Low Temp" range.  Log changes in Melt/Cook modes, etc.
// --------------------------------------------------------------------------------------
static void log_other_vat_items( vat_data_type *this_vat )
{
	//  - - - - - - - - - - - -  N o r m a l   L o g g i n g  - - - - - - - - - - - - - 

	// FRYER MODE: Any change in fryer mode? (Melt, Cook, etc.)
	// (Special Handling: Wait until pwr up delay complete, and don't log 
	// the "GO_MELT_OR_COOK" transition state)
	if ( ((*this_vat).alog_fryer_mode != (*this_vat).fryer_mode) 
			&& ((*this_vat).fryer_mode >= fm_MELT_MODE) && (pwr_up_delay == FALSE) )  
	{
		(*this_vat).alog_fryer_mode = (*this_vat).fryer_mode;
		alog_add_to_activity_log( this_vat, log_FRYER_MODE, (*this_vat).alog_fryer_mode, 0 );
	}

	// LOW TEMP Status: log transitions into or out of LOW TEMP condition (if cook mode)
	if ( ((*this_vat).fryer_mode == fm_COOK_MODE) 
			&& ((*this_vat).alog_low_tmp_condition != (*this_vat).low_tmp_condition) )
	{
		(*this_vat).alog_low_tmp_condition = (*this_vat).low_tmp_condition;
		if ( (*this_vat).alog_low_tmp_condition )
		{
			alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_ENTER_LOW_TMP, 0 );

			/* TT code： Get alarm */
			if ( this_vat == &left_vat )
			{
				gd_alarms.recovery_alarm.left_alarm_sta = TRUE;
			}
			else
			{
				gd_alarms.recovery_alarm.right_alarm_sta = TRUE;
			}
		}
		else
		{
			alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_EXIT_LOW_TMP, 0 );

			/* TT code： Get alarm */
			if ( this_vat == &left_vat )
			{
				gd_alarms.recovery_alarm.left_alarm_sta = FALSE;
			}
			else
			{
				gd_alarms.recovery_alarm.right_alarm_sta = FALSE;
			}
		}

	}

	// - - - - - -  T e m p e r a t u r e    L o g g i n g  - - - - - -
	// Periodically log temperatures or pressure (if not cooking).
	if ( (this_vat->oil_mgmt_mode == QUICK_FILTER)
				&& (alog_since_anything_logged_16hz >= (5*16)) )
	{
		// During Quick Filter, log temperatures every 5 seconds.
		alog_add_to_activity_log( this_vat, log_VAT_TMPS, 0, 0 );
	}
}



// --------------------------------------------------------------------------------------
//  l o g _ g l o b a l _ i t e m s ( )
//
// --------------------------------------------------------------------------------------
static void log_global_items(void)
{
	//  - - - - - - - - - - - -  N o r m a l   L o g g i n g  - - - - - - - - - - - - -

	// Change in Filter User or in MovComm board-to-board communications good/bad?
	// Just log a "temps" event: every logged event reports filter user and movComm status.
	if ( (mvcFilterUserVatId != alog_last_logged_filter_user_vat_id)
			|| (mvcCommFailed !=	alog_last_logged_mov_comm_failed) )
	{
		alog_add_to_activity_log( 0, log_VAT_TMPS, 0, 0 );
	}
	// Periodic logging when nothing is going on and nothing has been logged for a while.
	// If either vat is on, log temps at least every 5 minutes.
	else if ( ((left_vat.fryer_on_off_mode == fm_FRYER_ON) || (right_vat.fryer_on_off_mode == fm_FRYER_ON))
					&& (alog_since_anything_logged_16hz >= (5*60*16)) )
	{
		alog_add_to_activity_log( 0, log_VAT_TMPS, 0, 0 );
	}
	// Else if both vats off, but fryer is powered, log every 10 minutes.
	else if ( alog_since_anything_logged_16hz >= (10*60*16) )
	{
		alog_add_to_activity_log( 0, log_VAT_TMPS, 0, 0 );
	}
}



// --------------------------------------------------------------------------------------
//  a l o g _ c a l l _ a c t i v i t y _ l o g _ m a n a g e r
//
//  This routine monitors the values of many different status variables and automatically
//  logs status changes into the Activity Log.  It also monitors the read/write caches
//  and interfaces with the eeprom routines, as necessary.
// --------------------------------------------------------------------------------------
void alog_call_activity_log_manager( void )
{
	//  Make a snapshot of the date, time, and tmp of this "monitor" operation.  
	//  These "alog mgr" dates and times are used by the "add to alog" routines.
	//  Also, we can lose power at any moment, so we can consult these saved values at
	//  the *next* power up to see when we were last running.  We can then use the
	//  saved "alog mgr" date/time to log the hard power down into the Activity Log.
	alog_mgr_saved_cdate = tod_cdate;
	alog_mgr_saved_ctime = tod_ctime;
	alog_mgr_saved_date = tod_date;			// .year, .month, .date
	alog_mgr_saved_time = tod_time;			// .hour, .min, .sec
	
	left_vat.alog_oil_tmp_f = rtd[LEFT_TMP].user_value;
	right_vat.alog_oil_tmp_f = rtd[RIGHT_TMP].user_value;

	// For each vat we maintain a snapshot of current inputs and outputs: vat.alog_vat_io_status,
	// along with the previous vat io status from the last time we were here.
	update_vat_io_status(&left_vat);
	update_vat_io_status(&right_vat);

	//  ----------------  M o n i t o r   /   A u t o - L o g g i n g  ----------------
	//  Any new activation or deactivation of a program mode?
	if ( prog_mode_active != alog_prog_mode_active )  
	{
		//  Did we just exit whatever prog mode we had been in?
		if ( prog_mode_active == 0 )
		{	
			alog_add_to_activity_log( 0, log_PROG_EXIT, alog_prog_mode_active, 0 );
			alog_prog_mode_active = prog_mode_active;
		}	
		//  Else we just activated a new prog mode
		else
		{
			alog_prog_mode_active = prog_mode_active;
			alog_add_to_activity_log( 0, log_PROG_MODE, prog_mode_active, 0 );
		}
	}

	//  Log changes in individual vat inputs and outputs
	if ( sys1.fryer_type & ft_SPLIT_VAT )
	{	
		log_vat_io_changes( &left_vat );
	}
	log_vat_io_changes( &right_vat );


	//  Additional logging while filtering.  Log LowTemp status.  Log Melt/Cook, etc.
	if ( sys1.fryer_type & ft_SPLIT_VAT )
	{	
		log_other_vat_items( &left_vat );
	}
	log_other_vat_items( &right_vat );

	log_global_items();


	//  --------------------  E E P R O M   R e a d ,   W r i t e  --------------------
	//  The actual activity log is stored as an array in the serial eeprom chip.  We
	//  add records to the activity log by putting them into the "alog write cache".
	//  (We can't send directly to eeprom because some records are logged at pwr up
	//  before interrupts and the eeprom are even enabled.)
	//
	//  If we have records in the alog write cache, send them to eeprom now.
	//  (Note: This routine busy-waits for the eeprom write operation to complete.)
	//  (Note: EE goes to EE_IDLE_UNAVAIL if pwr fail is imminent...)

	//  S y s t e m   S h u t d o w n   P e n d i n g ?
	//  If shutdown or power loss is imminent, don't start any reads or writes...
	if ( ocSystemShutdownRequested == TRUE )
	{
		//  Can't risk losing power in the middle of a read or right.
		ocActivityLogMgrShutdownOk = TRUE;
	}
	else if ( eeSdMemoryCardReady == TRUE )	// >>> Would be nice here to also confirm file is open
	{
		if ( need_to_save_end_rec_num )
		{
			save_alog_end_rec_info_to_file();
		}
		else if ( alog_wr_cache.unsaved_rec_cnt > 0 )
		{
			save_wr_cached_events_to_file();
		}
	}
}

#endif
// end of file

