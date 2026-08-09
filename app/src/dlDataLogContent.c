// dlDataLogContent.c

#include <stdint.h>
#include "MyDefs.h"

#include "ActivityLog.h"
#include "ActivityLogIO.h"
#include "Analog.h"
#include "CookMode.h"
#include "dlDataLogContent.h"
#include "FryrMode.h"
#include "mvcMovCom.h"
#include "om_OilMgmt.h"
#include "Put.h"
#include "SysParms.h"


int16_t	dlog_temp_int;

//  C S V   T r a c k i n g   V a r i a b l e s
// Remember "previous" value so we can log special notice when item transitions.
//	9/15/2020   10:27:16     E-10
//	9/15/2020   10:31:01    xE-10			<-- error code went away at this point.

// Static to hide from other modules

static int8_t prev_prog_mode;
static int8_t prev_filter_user_vat_id;
static int8_t prev_left_vat_sys_err_code;
static int8_t prev_left_vat_sys_err_letter;
static int8_t prev_right_vat_sys_err_code;
static int8_t prev_right_vat_sys_err_letter;

static int8_t prev_left_tmr_1;       //  Previous cook timer value.  When we see
static int8_t prev_left_tmr_2;       //   transtion from N to 0 at end of cook
static int8_t prev_right_tmr_1;      //   cycle, we'll show "xN"
static int8_t prev_right_tmr_2;

static int8_t prev_left_vat_io_status;
static int8_t prev_right_vat_io_status;

//  These variables are used to read Activity Log records from the eeprom
//  (if necessary) and to unpack the ee record to user-friendly data.
static alog_info_type  	alog_event;
static char             alog_event_msg1[8];
static char             alog_event_msg2[8];
static char             alog_event_msg3[8];

// Function prototypes:
void writeTimeStamp1DecPlace( uint32_t timeStamp10Hz );
uint16_t writeLabDataLabels( char *destPtr );
uint16_t writeActivityLogLabels( char *destPtr );
void resetActivityLogTrackingInfo( void );
uint16_t writeLabData( char* destPtr, uint32_t timeStamp10Hz );
uint16_t writeActivityLogItem( char* destPtr, uint16_t i );
uint8_t checkLabSpecialTrigger(void);

static void writeOperatingStatusAbbrev( vat_data_type *this_vat );

// ------------------------------------------------------------------------------------------------
//  w r i t e   T i m e   S t a m p   1   D e c   P l a c e
//  Writes the indicated 10Hz timestamp value (32bit) with one decimal place.
//  The timer value 12345 would be written as "1234.5".
// ------------------------------------------------------------------------------------------------

void writeTimeStamp1DecPlace( uint32_t timeStamp10Hz )
{
	if ( timeStamp10Hz < 10 )
	{										//  If we have < 10/10ths, force a leading 0.
		*put_ptr++ = '0';				//  This gives us "0.0" instead of ".0", or "0.7" vs. ".7", etc.
	}

	put_xdig32( timeStamp10Hz );	//  Print the entire integer number, then back up
	*put_ptr = *(put_ptr-1);		//  and insert dec pt: "1234"  ==> "123.4"
	*(put_ptr-1) = '.';
	put_ptr++;
}

// ------------------------------------------------------------------------------------------------
//  w r i t e L a b D a t a L a b e l s
//  Writes the Lab data LABELS at the already-established put_ptr.
//  Caller is responsible for setting put_ptr to start of dataLog.text, and for adding CR/LF
//  and NUL terminator, setting dataLog.textLength, etc., upon return from this routine.
// ------------------------------------------------------------------------------------------------

uint16_t writeLabDataLabels( char *destPtr )
{
	put_ptr = destPtr;
	
	put_text( "SECS, FAN," );
   put_text( "Mode,TMP,D/SEC,HT,DRN,ERR," );
   put_text( "Mode,TMP,D/SEC,HT,DRN,ERR," );
   put_text( "CK1,CK2,CK3,CK4" );

	*put_ptr++ = '\r';		//  CR
	*put_ptr++ = '\n';		//  LF
	*put_ptr = '\0';			// 
	
	return (put_ptr - destPtr);	// Return string length, null not counted.
}

// ------------------------------------------------------------------------------------------------
// put_detailed_rtd_tmp_f
// ------------------------------------------------------------------------------------------------

static void put_detailed_rtd_tmp_f( uint8_t rtd_num )
{
	int16_t detailedRTDTmp;
	
	detailedRTDTmp = rtd[rtd_num].user_value_4f;
	
	//  If tmp is < 0, or input is "failed", show as "-1" 
	if ( (detailedRTDTmp < 0) || (rtd[rtd_num].status >= AINP_FAILED) )
	     put_text( "  -1.00" );
	else 
	{
		put_4dig( detailedRTDTmp >> 4, ZBLANK_YES  );
	   *put_ptr++ = '.';
	   put_text( f4_dec_digits_text2[detailedRTDTmp & 0x0F]  );
	}
}

// ------------------------------------------------------------------------------------------------
// put_rate_of_rise_f
// ------------------------------------------------------------------------------------------------

static void put_rate_of_rise_f( uint8_t left_right )    // 'L'eft or 'R'ight slow deg-per-sec
{                                                // 'l'eft or 'r'ight fast deg-per-sec 
	uint8_t rateOfRisePiece;
		
	//  Print the Rate-of-rise as "  X.XX", or " -X.XX" (typ).
	//  NOTE: would be very rare to have 10.xx or higher!
	//  Will almost certainly be a single-digit before "."
	*put_ptr++ = ' ';
	
	if ( left_right == 'l' )
	     dlog_temp_int = left_vat.oil_tmp_fast_deg_f_per_sec_8f;
	else if ( left_right == 'r' )
	     dlog_temp_int = right_vat.oil_tmp_fast_deg_f_per_sec_8f;
	else if ( left_right == 'L' )
	     dlog_temp_int = left_vat.oil_tmp_deg_f_per_sec_8f;
	else dlog_temp_int = right_vat.oil_tmp_deg_f_per_sec_8f;
	
	if ( dlog_temp_int >= 0 )
	     *put_ptr = ' ';
	else {
	     //  If negative, conv to positive for display routine.
	     dlog_temp_int = -dlog_temp_int;
	     *put_ptr = '-';
	     }
	put_ptr++;
	
	//  Now print the X.XX (or XX.XX) value.  deg_per_sec is [8i:8f] format.
	rateOfRisePiece = HIGH_BYTE( dlog_temp_int );
	if ( rateOfRisePiece <= 9 )
	     put_1dig( rateOfRisePiece );
	else put_2dig( rateOfRisePiece, ZBLANK_NO  );
	*put_ptr++ = '.';
	rateOfRisePiece = LOW_BYTE( dlog_temp_int );
	if ( rateOfRisePiece == 255 ) rateOfRisePiece = 254;     //  255 rounds up to 100/100: clip to xxx.99
	put_2dig( ((100 * rateOfRisePiece) + 0x0080) >> 8, ZBLANK_NO );
	//  "+0x0080" will round up by adding 1 to top fraction bit before shifting
}

// ------------------------------------------------------------------------------------------------
// put_heat_on_off
// ------------------------------------------------------------------------------------------------

static void put_heat_on_off( uint8_t left_right )    // 'L'eft or 'R'ight
{
	uint8_t	outputControlData;

	if ( left_right == 'L' )
	     outputControlData = left_vat.outp_ctrl_data;
	else outputControlData = right_vat.outp_ctrl_data;
	
	//  Heat On/Off " 1" or " 0" 
	*put_ptr++ = ' ';     //  leading blank
	if ( outputControlData & fm_HEAT_ON )
	     *put_ptr = '1';
	else *put_ptr = '0';
	put_ptr++;
}

// ------------------------------------------------------------------------------------------------
// put_cook_tmr_secs
// ------------------------------------------------------------------------------------------------

//  Print the cook timer for whatever is being tracked by "Last Load" on Left or Right side
static void put_cook_tmr_secs( cook_group_type *this_side, uint8_t tmr_num )    
{  // left_vat or right_vat, tmr_num = 0 (Timer1) or tmr_num = 1 (Timer2)

	if ( (*this_side).cook_tmr[tmr_num].cook_state == CS_COOKING )
		put_4dig( (*this_side).cook_tmr[tmr_num].cooking_tmr.secs, ZBLANK_YES );
	else put_text( "  -1" );
}


// ------------------------------------------------------------------------------------------------
//  w r i t e L a b D a t a

//  Writes the "LAB" data to the passed in location pointed to by destPtr, adds CR/LF and NUL terminator,
//  and returns the string length with null not counted.  Data is written in "CSV" format,
//  such that data items are crowded together (no spaces) and are separated by commas.
// ------------------------------------------------------------------------------------------------

uint16_t writeLabData( char* destPtr, uint32_t timeStamp10Hz )
{
	uint8_t	errorCode;
	
	put_ptr = destPtr;

	//  Write timestamp (10hz clock) with 1 decimal place
   writeTimeStamp1DecPlace( timeStamp10Hz );
	
	//  G l o b a l 
	//  Fan output (gas fryers)
	if ( (left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) ||
	     (right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) )
	     put_text( ",1" );       //  Fan is on if EITHER vat wants it on
	else put_text( ",0" );
	
	//  L e f t   V a t
	//  3-Char ID of current operation mode: OFF, MLT, CKM, CKP, CKG, ATO, QKF, MNT, etc.
	*put_ptr++ = ',';
	writeOperatingStatusAbbrev(&left_vat);
	*put_ptr++ = ',';
	put_detailed_rtd_tmp_f( LEFT_TMP );
	*put_ptr++ = ',';
	put_rate_of_rise_f( 'l' );    //  l = "fast" deg-per-sec value
	*put_ptr++ = ',';
	put_heat_on_off( 'L' );
	*put_ptr++ = ',';
	if ( left_vat.outp_ctrl_data & fm_DRAIN_VALVE_OPEN )
	     put_text( "1" );
	else put_text( "0" );
	//  Always show vat error code status
	//  (But don't report "prompt" codes -- ie 201 = "Is Pot Filled" (?)
	errorCode = left_vat.sys_err_code;
	if ( errorCode >= 100 ) errorCode = 0;
	*put_ptr++ = ',';
	put_3dig( errorCode, ZBLANK_YES );
	
	//  R i g h t   V a t 
	//  3-Char ID of current operation mode: OFF, MLT, CKM, CKP, CKG, ATO, QKF, MNT, etc.
	*put_ptr++ = ',';
	writeOperatingStatusAbbrev(&right_vat);
	*put_ptr++ = ',';
	put_detailed_rtd_tmp_f( RIGHT_TMP );
	*put_ptr++ = ',';
	put_rate_of_rise_f( 'r' );    //  r = "fast" deg-per-sec value
	*put_ptr++ = ',';
	put_heat_on_off( 'R' );
	*put_ptr++ = ',';
	if ( right_vat.outp_ctrl_data & fm_DRAIN_VALVE_OPEN )
	     put_text( "1" );
	else put_text( "0" );
	//  Always show vat error code status
	//  (But don't report "prompt" codes -- ie 201 = "Is Pot Filled" (?)
	errorCode = right_vat.sys_err_code;
	if ( errorCode >= 100 ) errorCode = 0;
	*put_ptr++ = ',';
	put_3dig( errorCode, ZBLANK_YES );
	
	//  C o o k   T i m e r s
	*put_ptr++ = ',';
	put_cook_tmr_secs( &left_side, 0 );
	*put_ptr++ = ',';
	put_cook_tmr_secs( &left_side, 1 );
	
	*put_ptr++ = ',';
	put_cook_tmr_secs( &right_side, 0 );
	*put_ptr++ = ',';
	put_cook_tmr_secs( &right_side, 1 );	

	//  Finish with carriage return and linefeed
	*put_ptr++ = '\r';		//  CR
	*put_ptr++ = '\n';		//  LF
	*put_ptr = '\0';

	return ( put_ptr - destPtr );	// Return string length, null not counted.
}


// ------------------------------------------------------------------------------------------------
//  w r i t e A c t i v i t y L o g L a b e l s
//  Writes the Activity Log LABELS at the already-established put_ptr.
//  Caller is responsible for setting put_ptr to start of dataLog.text, and for adding CR/LF
//  and NUL terminator, setting dataLog.textLength, etc., upon return from this routine.
// ------------------------------------------------------------------------------------------------
uint16_t writeActivityLogLabels( char *destPtr )
{
// >>> Tiger project used "."'s instead of spaces.
// >>> Also replaced first column with "LBL" instead of "-".  cjv.

	put_ptr = destPtr;

	//  NOTE: The BLANKS padded into these titles are carefully designed so that
	//  once the data is in Excel, with an *Arial* font, you can select a row with
	//  labels on it, then select "Format", "Columns", "AutoFormat Selection", and
	//  the columns will be sized appropriately to fit the data.

	//  GLOBAL
	//  Date, Time, User, AIF Input, AIF Output,
	put_text( " - ,.....DATE.....,...TIME...,....PROG....,USER," );

	//  LEFT VAT
	//  Error code, Drain Valve, Return Valve, Oil Tmp, Description
	put_text( " - ,FILTER   , DRN ,ERROR, OILTMP, DESCRIPTION......................," );

	//  RIGHT VAT
	put_text( " - ,FILTER   , DRN ,ERROR, OILTMP, DESCRIPTION......................," );

	//  COOK TIMERS & CPU Temp
	put_text( "L1  ,L2  ,R1  ,R2  , CPU" );

	*put_ptr++ = '\r';		//  CR
	*put_ptr++ = '\n';		//  LF
	*put_ptr = '\0';			//

	return (put_ptr - destPtr);	// Return string length, null not counted.
}


//---------------------------------------------------------------------------------------
//  resetActivityLogTrackingInfo
//
//  This routine resets the tracking variables to "-1" values, indicating "no data yet".
//  For each tracking variable, we won't print anything until we see that
//  we have a real data value installed, either from the real-time cache data, or from
//  encountering an eeprom (microSD) log item that reveals the value to us.
//---------------------------------------------------------------------------------------
void resetActivityLogTrackingInfo( void )
{
	prev_filter_user_vat_id = -1;
	prev_left_vat_sys_err_code = -1;
	prev_right_vat_sys_err_code = -1;
	prev_left_tmr_1 = -1;
	prev_left_tmr_2 = -1;
	prev_right_tmr_1 = -1;
	prev_right_tmr_2 = -1;
}


//---------------------------------------------------------------------------------------
//  put_oil_mgmt_text()
//
//  This routine is called to print the text description for the indicated oil mgmt mode.
//---------------------------------------------------------------------------------------
void put_oil_mgmt_text( uint8_t oilMgmtMode )
{
	switch ( oilMgmtMode )
	{
	case FILTER_IDLE:
		put_text( "Idle" );
		break;

	case USER_POLISH:
		put_text( "PolTmr" );
		break;

	case QUICK_FILTER:
		put_text( "QkFltr" );
		break;

	case MAINTENANCE_FILTER:
		put_text( "Maint" );
		break;

	case DISPOSE:
		put_text( "Disp" );
		break;

	case FILL_POT_FROM_PAN:
		put_text( "FFPan" );
		break;

	case DRAIN_POT_TO_PAN:
		put_text( "DTPan" );
		break;

	case CLEAN_OUT:
		put_text( "Clean" );
		break;

	case MANUAL_FILTER:
		put_text( "MnFltr");
		break;

	default:
		put_xdig( oilMgmtMode );
		break;
	}
}


//---------------------------------------------------------------------------------------
//  c s v _ w r i t e _ d e s c r _ t e x t
//
//  This routine is called to print the text description for the current item
//---------------------------------------------------------------------------------------
void csv_write_descr_text( uint8_t i_am_controlling_filter )
{
	//  Log the text description, but NOT for TMPS & PRESSURE log items --
	//  that information is already printed in the dedicated tmp & pressure columns
	*put_ptr++ = '"';
	*put_ptr++ = ' ';
	if ( alog_event.code == log_VAT_TMPS )
	{
		put_text( "." );
	}
	else
	{
		//  Bulk-IO (RTI) stuff will be logged in parenthesis, since it is
		//  generally not stuff "controlled" by this control (i.e. "(DISW ON)").
		if ( ((alog_event.code == log_BULK_IO) && (i_am_controlling_filter == FALSE))
				|| (alog_event.code == log_24_VDC_SUPPLY) )
		{
			*put_ptr++ = '(';
		}
		memcpy( put_ptr, alog_event_msg1, 8 );
		put_ptr += 8;
		if ( alog_event_msg2[0] != NUL )
		{
			*put_ptr++ = ' ';
			memcpy( put_ptr, alog_event_msg2, 8 );
			put_ptr += 8;
		}
		if ( alog_event_msg3[0] != NUL )
		{
			*put_ptr++ = ' ';
			memcpy( put_ptr, alog_event_msg3, 8 );
			put_ptr += 8;
		}

		if ( ((alog_event.code == log_BULK_IO) && (i_am_controlling_filter == FALSE))
				|| (alog_event.code == log_24_VDC_SUPPLY) )
		{
			*put_ptr++ = ')';
		}
	}
	*put_ptr++ = '"';
}



// ------------------------------------------------------------------------------------------------
//  w r i t e A c t i v i t y L o g I t e m
//
// Writes the indicated Activity Log event to the passed in location pointed to by destPtr,
// adds CR/LF and NUL terminator, and returns the string length with null not counted.  Data
// is written in "CSV" format, such that data items are crowded together (no spaces) and are
// separated by commas.
// ------------------------------------------------------------------------------------------------
uint16_t writeActivityLogItem( char* destPtr, uint16_t i )
{
	uint8_t  c;   //  index of cache record
	uint8_t  i_am_controlling_filter;
    
	uint8_t	t;
	
	//  Locate the corresponding slot "c" in the RAM cache where
	//  activity log item "i" would be stored, if still in the cache
	c = i % WR_CACHE_NUM_RECS;
	
	//  Is eeprom record [i] still in the RAM cache?
	//  If it is, record [i] would be in slot [c], where c = i mod 8.
	if ( alog_wr_cache.rec_num[c] == i )
	{
		//  Yep -- that record is still in the RAM cache!
		alog_event = alog_wr_cache.rec[c];
	}
	else 
	{
		//  Else not still in cache, need to read the record from eeprom.
		//  This routine BUSY-WAITS for completion of the read function.
		alog_fetch_event_from_file( &alog_event, i );
	}

	// D e s c r i p t i o n s
	// Copy code & subcodes into the global "aio_log_x_" variables and then call the routine that
	// creates text info for us.  (aio_get functions should be rewritten to pass via parameters.)
	aio_log_x_code = alog_event.code;
	aio_log_x_subcode1 = alog_event.subcode1;
	aio_log_x_subcode2 = alog_event.subcode2;
	
	//  Specify the Deg Symbol in case it's needed
	aio_log_x_deg_symbol = ' ';  //  ie "123 F" -- don't use our internal deg symb
	
	//  Get the text descriptions -- results in aio_log_x_msg[] vars
	//  (Note: these routines trash out the put_ptr...)
	if ( aio_log_x_code <= 99 )
	     aio_get_log_x_err_code_msgs_1_to_3();
	else aio_get_log_x_activity_code_msgs_1_to_3();
	
	//  Finally, copy the text from global vars into our own vars
	memcpy( &alog_event_msg1, &aio_log_x_msg1, sizeof(aio_log_x_msg1) );
	memcpy( &alog_event_msg2, &aio_log_x_msg2, sizeof(aio_log_x_msg2) );
	memcpy( &alog_event_msg3, &aio_log_x_msg3, sizeof(aio_log_x_msg3) );

	// Point to where caller wants data to go.
	put_ptr = destPtr;


	//  S t a r t   p r i n t i n g   t h e   n e w   l i n e
	//  First column identifies the type of data (also '*'? for report data)
	put_text( "E," );
                    
	// DATE AND TIME
	// We print the date and time as follows: 11-07-2008,12:34:56, (24-hour time)
	// Microsoft Excel with recognize these fields as date, time values

   // Print Date: 20YY-MM-DD.
	// Excel will interpret correctly and display as localized MM/DD/YYYY or DD/MM/YYYY.
	if ((alog_event.cdate == 0) || (alog_event.cdate >= ALOG_INFO_INVALID_CDATE))
	{
		put_text(" -----");			// compressed date -- too big of value didn't come from year 0..99.
	}
	else
	{
		put_text("20");
		put_2dig(alog_event.date.year, ZBLANK_NO);
		*put_ptr++ = '-';
		put_xdig(alog_event.date.month);
		*put_ptr++ = '-';
		put_xdig(alog_event.date.date);
	}
	*put_ptr++ = ',';

	if (alog_event.ctime >= ALOG_INFO_INVALID_CTIME)
	{
		put_text(" -----");			// compressed time -- too big of value didn't come from real time.
	}
	else
	{
		// Print the Time-of-Day in 24-hr format
		put_xdig(alog_event.time.hour);
		*put_ptr++ = ':';
		put_2dig(alog_event.time.min, ZBLANK_NO);
		*put_ptr++ = ':';
		put_2dig(alog_event.time.sec, ZBLANK_NO);
	}
	*put_ptr++ = ',';


	// PROGRAMMING MODE
	if ( alog_event.prog_mode > 0)
	{
		put_text(" ");
		put_text_prog_mode(alog_event.prog_mode);
	}
	else if ( prev_prog_mode > 0)
	{
		put_text("x");
		put_text_prog_mode(prev_prog_mode);
	}
	*put_ptr++ = ',';
	
	// FILTER USER
	//  For non-vat items: is this control in charge of the filter system?
	if ( (alog_event.filter_user_vat_id+1)/2 == sys2.my_ctrl_posn_id )
	     i_am_controlling_filter = TRUE;
	else i_am_controlling_filter = FALSE;
	
	//  Filter System User -- Vat ID 1 = 1L, 2 = 1R, 3 = 2L, 4 = 2R, etc.
	if ( (alog_event.mov_comm_failed) && (alog_event.filter_user_vat_id == 0)  )
	{
		//  No Mov Comm communications working when this item was logged
		*put_ptr++ = ' ';
		*put_ptr++ = 'X';
	}
	else if ( alog_event.filter_user_vat_id > 0 )    // (0 = nobody using it)
	{
		//  Vat ID 1 = 1L, 2 = 1R, 3 = 2L, 4 = 2R, etc.
		*put_ptr++ = ' ';
		put_xdig( (alog_event.filter_user_vat_id+1)/2 );		// Put control number 1, 2, 3, etc.
		*put_ptr++ = (alog_event.filter_user_vat_id & 0x01) ? 'L' : 'R';
	}
	else if ( prev_filter_user_vat_id > 0 )   // (-1 = no prev data, 0 = prev nobody using it)
	{
		//  Else current user = 0 but previous user != 0.
		//  Show *previous* user for one more line... will be blank next time
		//  
		//     12:34:07   3L        <-- This kind of looks like 3R used
		//     12:40:15                 the filter system for an instant
		//     12:41:23
		//
		//
		//     12:34:07   3L        <-- This helps make it more apparent
		//     12:40:15   x3L           that 3L had the system for 6+ minutes
		//     12:41:23
		//
		*put_ptr++ = 'x';
		put_xdig( (prev_filter_user_vat_id+1)/2 );
		*put_ptr++ = (prev_filter_user_vat_id & 0x01) ? 'L' : 'R';
	}

	*put_ptr++ = ',';

	*put_ptr++ = ',';			// Extra "gap" column before left vat data starts


	//  ---------------  L e f t   V a t  ---------------
	//  Normally log left vat only if Split Vat fryer, but could be a full vat control
	//  that previously was on a split vat fryer so we want to print "old" left vat stuff.     
	if ( (sys1.fryer_type & ft_SPLIT_VAT) || (alog_event.l_r_vat == 'L') )
	{
		//  For left vat items: is the left vat in charge of the filter system?
		if ( ( ((alog_event.filter_user_vat_id+1)/2) == sys2.my_ctrl_posn_id )
					&& ((alog_event.filter_user_vat_id & 0x01) == 1) )
		     i_am_controlling_filter = TRUE;
		else i_am_controlling_filter = FALSE;

		// Filter Mode
		if (alog_event.left_vat_oil_mgmt_mode > FILTER_IDLE)
		{
			put_oil_mgmt_text(alog_event.left_vat_oil_mgmt_mode);
		}
		*put_ptr++ = ',';
		
		//  Drain valve status
		if ((alog_event.left_vat_io_status & vio_DRAIN_VALVE_CLOSED) == 0)
		{
			put_text("opn");
		}
		else if ((prev_left_vat_io_status & vio_DRAIN_VALVE_CLOSED) == 0)
		{
			put_text("clsd");		// Log this just once, just after drain is closed.
		}
		*put_ptr++ = ',';

		//  Error Code: show "10", for example, or leave blank if err = 0, or -1 (no data yet)
		if ( (alog_event.left_vat_sys_err_code >= 1) && (alog_event.left_vat_sys_err_code <= 99) )
		{
			put_text(" E");
			put_xdig( alog_event.left_vat_sys_err_code );
		   *put_ptr++ = alog_event.left_vat_sys_err_letter;
		}
		//  Else show "x10", for example, if E-10 error just now went away
		else if ( (prev_left_vat_sys_err_code >= 1) && (prev_left_vat_sys_err_code <= 99) )
		{
			put_text("xE");
			put_xdig( prev_left_vat_sys_err_code );
	      *put_ptr++ = prev_left_vat_sys_err_letter;
		}
		*put_ptr++ = ',';
		
		//  Oil Temp
		put_signed_xdig( alog_event.left_vat_oil_tmp_f );
		*put_ptr = ',';
		put_ptr++;
		
		//  Text Description Msgs
		if ( (alog_event.l_r_vat == 'L') || (alog_event.l_r_vat == 'X') )
		{
			//  Log the text description, but NOT for TMPS & PRESSURE log items --
			//  that information is already printed in the dedicated tmp & pressure columns
			csv_write_descr_text( i_am_controlling_filter );
		}
		*put_ptr++ = ',';
	}     
	else 
	{
		//  No data for left side -- must still have commas to keep fields consistent
		put_text( ",,,,," );
	}
          
	*put_ptr++ = ',';			// Extra "gap" column before right vat data starts

	//  ---------------  R i g h t   V a t  ---------------
	//  For left vat items: is this left vat in charge of the filter system?
	if ( ( ((alog_event.filter_user_vat_id+1)/2) == sys2.my_ctrl_posn_id )
				&& ((alog_event.filter_user_vat_id & 0x01) == 0) )
		  i_am_controlling_filter = TRUE;
	else i_am_controlling_filter = FALSE;

	// Filter Mode
	if (alog_event.right_vat_oil_mgmt_mode > FILTER_IDLE)
	{
		put_oil_mgmt_text(alog_event.right_vat_oil_mgmt_mode);
	}
	*put_ptr++ = ',';

	//  Drain valve status
	if ( (alog_event.right_vat_io_status & vio_DRAIN_VALVE_CLOSED) == 0 )
	{
		put_text("opn");
	}
	else if ( (prev_right_vat_io_status & vio_DRAIN_VALVE_CLOSED) == 0 )
	{
		put_text("clsd");		// Log this just once, just after drain is closed.
	}
	*put_ptr++ = ',';

	//  Error Code: show "10", for example, or leave blank if err = 0, or -1 (no data yet)
	if ( (alog_event.right_vat_sys_err_code >= 1) && (alog_event.right_vat_sys_err_code <= 99) )
	{
		put_text(" E");
		put_xdig( alog_event.right_vat_sys_err_code );
      *put_ptr++ = alog_event.right_vat_sys_err_letter;
	}
	//  Else show "x10", for example, if E-10 error just now went away
	else if ( (prev_right_vat_sys_err_code >= 1) && (prev_right_vat_sys_err_code <= 99) )
	{
		put_text("xE");
		put_xdig( prev_right_vat_sys_err_code );
      *put_ptr++ = prev_right_vat_sys_err_letter;
	}
	*put_ptr++ = ',';

	//  Oil temperature
	put_signed_xdig( alog_event.right_vat_oil_tmp_f );
	*put_ptr++ = ',';

	//  Text Description Msgs
	if ( (alog_event.l_r_vat == 'R') || (alog_event.l_r_vat == 'X') )
	{
		//  Log the text description, but NOT for TMPS & PRESSURE log items --
		//  that information is already printed in the dedicated tmp & pressure columns
		csv_write_descr_text( i_am_controlling_filter );
	}     
	*put_ptr++ = ',';


	//  C o o k   T i m e r s
	//  No data if timer not running, else print Button Number of product.
	//  (cache.tmr value = 0 if not cooking, else = button number 1..10)
	if ( alog_event.left_tmr_1 > 0 )    //  (0 if not in use, -1 if no data yet)
	{    //  Show button number: 1..10 ==> 1,2,3,4,5,6,7,8,9,0
		t = alog_event.left_tmr_1;
		if ( t > 9 ) t = 0;
		*put_ptr++ = ' ';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	else if ( prev_left_tmr_1 > 0 )     //  Must have just stopped cooking
	{    //  Show button number: 1..10 ==> "x1", "x2", etc.
		t = prev_left_tmr_1;
		if ( t > 9 ) t = 0;
		*put_ptr++ = 'x';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	*put_ptr++ = ',';

	if ( alog_event.left_tmr_2 > 0 )    //  (0 if not in use, -1 if no data yet)
	{    //  Show button number: 1..10 ==> 1,2,3,4,5,6,7,8,9,0
		t = alog_event.left_tmr_2;
		if ( t > 9 ) t = 0;
		*put_ptr++ = ' ';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	else if ( prev_left_tmr_2 > 0 )     //  Must have just stopped cooking
	{    //  Show button number: 1..10 ==> "x1", "x2", etc.
		t = prev_left_tmr_2;
		if ( t > 9 ) t = 0;
		*put_ptr++ = 'x';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	*put_ptr++ = ',';

	if ( alog_event.right_tmr_1 > 0 )    //  (0 if not in use, -1 if no data yet)
	{    //  Show button number: 1..10 ==> 1,2,3,4,5,6,7,8,9,0
		t = alog_event.right_tmr_1;
		if ( t > 9 ) t = 0;
		*put_ptr++ = ' ';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	else if ( prev_right_tmr_1 > 0 )     //  Must have just stopped cooking
	{    //  Show button number: 1..10 ==> "x1", "x2", etc.
		t = prev_right_tmr_1;
		if ( t > 9 ) t = 0;
		*put_ptr++ = 'x';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	*put_ptr++ = ',';

	if ( alog_event.right_tmr_2 > 0 )    //  (0 if not in use, -1 if no data yet)
	{    //  Show button number: 1..10 ==> 1,2,3,4,5,6,7,8,9,0
		t = alog_event.right_tmr_2;
		if ( t > 9 ) t = 0;
		*put_ptr++ = ' ';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	else if ( prev_right_tmr_2 > 0 )     //  Must have just stopped cooking
	{    //  Show button number: 1..10 ==> "x1", "x2", etc.
		t = prev_right_tmr_2;
		if ( t > 9 ) t = 0;
		*put_ptr++ = 'x';
		*put_ptr++ = 'b';
		put_xdig(t);
	}
	*put_ptr++ = ',';
	
	// Cpu temperature:
	put_signed_xdig( alog_event.cpu_tmp_f );
	
	//  Just to save file space, if we have any commas at end get rid of them
	while ( *(put_ptr-1) == ',' )
		put_ptr--;

	//  Add Carriage Return and Linefeed
	*put_ptr++ = '\r';		//  CR
	*put_ptr++ = '\n';		//  LF
	
	//  If this is a hard power off, next item will be a hard power on.
	//  We'll leave a blank line after pwr off, then print column labels, then do hard pwr on
	if ( alog_event.code == log_HARD_PWR_OFF )
	{
		*put_ptr++ = '\r';		//  CR
		*put_ptr++ = '\n';		//  LF
		dlRequestLabels();
	}	
	*put_ptr = '\0';	// Terminate with null.

	// Remember these values we printed here, for comparison the next time.
	prev_prog_mode = alog_event.prog_mode;
	prev_filter_user_vat_id = alog_event.filter_user_vat_id;

	prev_left_vat_io_status = alog_event.left_vat_io_status;
	prev_left_vat_sys_err_code = alog_event.left_vat_sys_err_code;
	prev_left_vat_sys_err_letter = alog_event.left_vat_sys_err_letter;

	prev_right_vat_io_status = alog_event.right_vat_io_status;
	prev_right_vat_sys_err_code = alog_event.right_vat_sys_err_code;
	prev_right_vat_sys_err_letter = alog_event.right_vat_sys_err_letter;

	prev_left_tmr_1 = alog_event.left_tmr_1;
	prev_left_tmr_2 = alog_event.left_tmr_2;
	prev_right_tmr_1 = alog_event.right_tmr_1;
	prev_right_tmr_2 = alog_event.right_tmr_2;

	return ( put_ptr - destPtr );	// Return string length, null not counted.
}

// ------------------------------------------------------------------------------------------------
// checkLabSpecialTrigger
// Returns TRUE if another line of data should be logged when outputting lab data.
// ------------------------------------------------------------------------------------------------

static uint16_t currentHeatStatus;	

uint8_t checkLabSpecialTrigger(void)
{
uint16_t previousHeatStatus;
	
	// Trip trigger on LOV if either vat heat output toggles.
	previousHeatStatus = currentHeatStatus;
	if (sys1.fryer_type & ft_SPLIT_VAT)
	{	
		currentHeatStatus = ((((uint16_t)left_vat.outp_ctrl_data & fm_HEAT_ON)<<8) +
								(right_vat.outp_ctrl_data & fm_HEAT_ON)) ;							
	}
	else currentHeatStatus = (uint16_t)right_vat.outp_ctrl_data & fm_HEAT_ON;
		
	if (currentHeatStatus != previousHeatStatus)
	{
		return (TRUE);		// Trigger requested.	
	}

	return ( FALSE );		// Trigger not requested.
}

// ************************************************************************************************
//
//		                 		M I S C   U T I L I T Y   R O U T I N E S
//
// ************************************************************************************************

//  w r i t e   O p e r a t i n g   S t a t u s   A b b r e v
//  Writes the "operating status" of the fryer -- a thee-character identifier of the current
//  operating status: Off, Melt, Cook Idle/Preheat/Cooking, Filtering, etc.
static void writeOperatingStatusAbbrev( vat_data_type *this_vat )
{
	if ( this_vat->oil_mgmt_mode > FILTER_IDLE )
	{
		put_text( "FLT" );		// We could describe the specific filter mode if it would be useful.
	}
	else if ( this_vat->fryer_on_off_mode == fm_FRYER_OFF )
	{
		put_text( "OFF" );
	}
	else if ( this_vat->fryer_mode == fm_MELT_MODE )
	{
		put_text( "MLT" );
	}
	else if ( this_vat->fryer_mode == fm_COOK_MODE )
	{
		if ( this_vat->cooking_right_now )
		{
			put_text( "CKG" );
		}
		else
		{
			put_text( "CKI" );
		}
	}
	else if ( this_vat->fryer_mode == fm_CLEAN_OUT_MODE)
	{
		put_text( "CLN" );	
	}
	else
	{
		put_text( "FM" );
		put_xdig( this_vat->fryer_mode );
	}
}
