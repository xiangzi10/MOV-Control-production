//-------------------------------------------------------------------------------------------------
//
//												r e p R e p o r t . c
//
//
//-------------------------------------------------------------------------------------------------

#include <string.h>

#include "MyDefs.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"
#include "Analog.h"
#include "DigInp.h"
#include "ActivityLog.h"
#include "ActivityLogIo.h"

// #include "ALogELogIo.h"

#include "OutpCtrl.h"
#include "Products.h"
#include "CookMode.h"

// #include "omOilMgmt.h"

// #include "opmOperatingMode.h"				//  Melt Mode, Cook Mode, etc.

#include "PwrOnOff.h"
#include "Errors.h"
#include "Put.h"
#include "DefXxxxx.h"
#include "repReport.h"
#include "spkrCtrl.h"
#include "stats.h"
#include "DataLog.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "HPInfoMode.h"

// Column offset for formatting information.
#define INFO_OFFSET 45

#define COLUMN_OFFSET1 20
#define COLUMN_OFFSET2 35
#define COLUMN_OFFSET3 50
#define COLUMN_OFFSET4 65

#define STATS_INDENT	11

// extern const char lcoded_alarm_text7[MAX_LCODE+1][ALM_MAX_VALUE+1][8];

extern const char melt_cycle_options_text6[MCO_MAX_VALUE+1][7];

// extern const char sys_pbtn_options_text6[PBTN_MAX_VALUE+1][7];

extern const char* const sysLanguageCodeTextPtrs[MAX_LCODE+1];
extern const uint8_t sysLanguageCodeTextWidth;

// extern const char* const sysGoWhereTextPtrs[gw_MAX_VALUE+1];
extern const uint8_t sysGoWhereTextWidth;

/*   T e x t  (language coded text)   */
extern const char lcode_key_text8[MAX_LCODE+1][9];     /*  "1=ENGL", "2=FREN", etc  */
extern const char melt_cycle_options_text8[MCO_MAX_VALUE+1][9];
extern const char lcoded_elec_text7[MAX_LCODE+1][8];
extern const char lcoded_gas_text3[MAX_LCODE+1][4];
extern const char lcoded_split_text8[MAX_LCODE+1][9];
extern const char lcoded_full_text6[MAX_LCODE+1][7];
// extern const char sys_auto_dst_adj_text6[AUTO_DST_MAX_VALUE+1][7];

//extern const char software_id_text8[8];
extern const char  software_release_text8[9];

extern const char lcoded_12hr_text6[MAX_LCODE+1][7];
extern const char lcoded_24hr_text6[MAX_LCODE+1][7];

extern const char lcoded_mmddyy_text8[MAX_LCODE+1][9];
extern const char lcoded_ddmmyy_text8[MAX_LCODE+1][9];

//*************************************************************************************************
//
//											P U B L I C   V A R I A B L E S
//
//*************************************************************************************************


//  T y p e s   o f   R e p o r t s   t h a t   c a n   b e   r e q u e s t e d
//  These are the settings offered to the user when he selects what to include in the report.
const char repReportTypeText7[rt_NUM_REPORT_TYPES][8] =
{
	[rt_REPORT_NORMAL] = 				"NORMAL ",
	[rt_REPORT_SETTINGS] = 			 	"SETINGS",
	[rt_REPORT_STATS] = 				 	"STATS  ",
	[rt_REPORT_SETTINGS_AND_STATS] = "SET+STA",
	[rt_REPORT_ACTIVITY_LOG] = 		"ACTIVTY",
	[rt_REPORT_ALL] = 					"ALL    ",
};



//*************************************************************************************************
//
//											L O C A L   V A R I A B L E S
//
//*************************************************************************************************

//  Bit-mapped choices for the various content that can be included in the report.
#define  ro_SETTINGS 		0x80		//  product cook settings
#define  ro_STATS				0x40		//  Cook Menu settings
#define  ro_ACTIVITY_LOG   0x20		//  activity log dump

//  Table is indexed by the "report type" value, and returns a bit-map version of the choices.
const uint8_t reportOptionsTable[rt_NUM_REPORT_TYPES] =
{
   [rt_REPORT_NORMAL] =					(ro_SETTINGS | ro_STATS | ro_ACTIVITY_LOG),
	[rt_REPORT_SETTINGS] = 			 	(ro_SETTINGS),
	[rt_REPORT_STATS] = 				 	(ro_STATS),
	[rt_REPORT_SETTINGS_AND_STATS] = (ro_SETTINGS | ro_STATS),
	[rt_REPORT_ACTIVITY_LOG] = 		(ro_ACTIVITY_LOG),
	[rt_REPORT_ALL] = 			 		(ro_SETTINGS | ro_STATS | ro_ACTIVITY_LOG),
};

//  The Report structure holds the status variables for the data log Summary Report feature.

typedef struct
{
	//  Report state machine
	uint16_t			state;
   uint16_t			subState;

	uint8_t			extraCrLfCount;		//  Current line can request extra (blank) lines

	uint16_t			textItemCount;

	uint8_t			type;						//  choose from several types of report content choices
	uint16_t			options;					//  bit-mapped list of options

} Report;


Report  report;

//  report.state values
#define  rs_INIT  				0
#define  rs_HEADER				1
#define  rs_UNIT_ID				2
#define  rs_PRODUCTS				3
#define  rs_SPECIAL_PROG		4
#define  rs_CLOCK_SET_PROG		5
#define  rs_DATA_COMM_PROG		6
#define  rs_HEAT_CTRL_PROG 	7
#define  rs_STATS 				8
#define  rs_LAST_LOAD			9
#define	rs_DAILY_AND_USAGE	10
#define	rs_ERROR_LOG			11
#define	rs_FOOTER				12

#define  rs_COMPLETE 			13


//  report.subState values
#define  rss_INIT					0
#define  rss_THIS_STATE_DONE	99


// Product support variables:
uint8_t  report_prod_num;
prod_type *report_prod_ptr;

//*************************************************************************************************
//
//					R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  Public routines
void repInitSummaryReport( uint16_t requestedReportType );

uint8_t repIncludesActivityLog( uint16_t requestedReportType );

uint16_t repWriteNextReportItem( char* cPtr );

//  Private Routines
static void writeNextHeaderItem( void );
static void writeNextUnitIdItem( void );
static void writeNextProductItem( void );
static void writeNextSpecialProgramItem( void );
static void writeNextClockSetProgramItem( void );
static void writeNextDataCommProgramItem( void );
static void writeNextHeatControlProgramItem( void );
static void writeNextStatsItem( void );
static void writeNextLastLoadStatsItem( void );
static void writeNextDailyAndUsageStatsItem( void );
static void writeNextErrorLogItem( void );
static void writeNextFooterItem( void );

static void advanceToNextReportState( void );



//*************************************************************************************************
//
//									A P P L I C A T I O N   R O U T I N E S
//
//*************************************************************************************************



//  r e p   I n i t   S u m m a r y   R e p o r t
//	 Initializes the state machine and related variables for the start of printing a Summary Report.
void repInitSummaryReport( uint16_t requestedReportType )
{
	report.state = 0;
	report.subState = 0;

	report.textItemCount = 0;

	if ( requestedReportType > rt_MAX_REPORT_TYPE )
	{
		requestedReportType = rt_DEFAULT_REPORT_TYPE;
	}

	//  Convert the requested report type to a bit-mapped list of content flags
	report.options = reportOptionsTable[requestedReportType];
}


//  r e p   I n c l u d e s   A c t i v i t y   L o g
//  Examines the report type passed here and returns TRUE or FALSE to identify whether or not
//  the specified report is supposed to include a dump of activity log items.
uint8_t repIncludesActivityLog( uint16_t requestedReportType )
{
	if ( requestedReportType > rt_MAX_REPORT_TYPE )
	{
		return FALSE;
	}
	else if ( reportOptionsTable[requestedReportType] & ro_ACTIVITY_LOG )
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}

}


//  r e p   W r i t e   N e x t   R e p o r t   I t e m
//  Each time this routine is called, it prints another line of Summary Report data into the text
//  array pointed to by cPtr.  That "line" of data can actually result in more than one line
//  in the output, but generally it is a single line of data, and possibly one or two extra
//  blank lines.  Once the report is complete, further calls to this routine will return an
//  empty text and indicate that 0 characters were printed.  This is how the caller recognizes
//  that the report is complete.
//
//  returns: Number of chars printed to cPtr, but NOT including the NUL terminator.
//           (return value is like a "string length" value -- doesn't include the NUL)
uint16_t repWriteNextReportItem( char* cPtr )
{
	uint16_t  charCount;


	//  I N I T ?
	if ( report.state == 0 )
	{
		report.state = rs_HEADER;
		report.subState = 0;
	}

	put_ptr = cPtr;

	//  If we have completed the report, return an empty line
	if ( report.state >= rs_COMPLETE )
	{
		 *put_ptr = '\0';
		 return 0;
	}

	//  Else we still have more data to print:
	else
	{
		//  Each line of the report starts with "REP" in the first column.
		//  The entire report info item itself is then enclosed in double-quotes as one long literal.
		report.extraCrLfCount = 0;
		put_text( "REP,");
		*put_ptr++ = '"';
		*put_ptr++ = ' ';

		//  Each of these "write next xxx item" routines writes a single line to the text item,
		//  and either advances the report.subState to the next item in that same category (for the
		//  next time we come back here), or it sets subState = rss_DONE to indicate to this
		//  routine that the current section is done and that this routine must advance to the
		//  beginning of the next appropriate state (i.e. the next content section).
		switch ( report.state )
		{
			case rs_HEADER:
				writeNextHeaderItem();
				break;

			case rs_UNIT_ID:
				writeNextUnitIdItem();
				break;

			case rs_PRODUCTS:
				writeNextProductItem();
				break;

			case rs_SPECIAL_PROG:
				writeNextSpecialProgramItem();
				break;

			case rs_CLOCK_SET_PROG:
				writeNextClockSetProgramItem();
				break;

			case rs_DATA_COMM_PROG:
				writeNextDataCommProgramItem();
				break;

			case rs_HEAT_CTRL_PROG:
				writeNextHeatControlProgramItem();
				break;

			case rs_STATS:
				writeNextStatsItem();
				break;

			case rs_LAST_LOAD:
				writeNextLastLoadStatsItem();
				break;

			case rs_DAILY_AND_USAGE:
				writeNextDailyAndUsageStatsItem();
				break;

			case rs_ERROR_LOG:
				writeNextErrorLogItem();
				break;

			case rs_FOOTER:
				writeNextFooterItem();
				break;

			default:		//  Invalid?  Quit now...
				report.state = rs_COMPLETE;
		}

		//  If the current state (content section) just finished, figure out which state to do next.
		//  Depending on which report type was selected, we may skip entire content sections.
		if ( report.subState == rss_THIS_STATE_DONE )
		{
			advanceToNextReportState();	//  Could be state+1, or could jump ahead further
		}

		*put_ptr++ = '"';

		*put_ptr++ = '\r';		//  CR
		*put_ptr++ = '\n';		//  LF

		report.textItemCount++;

		//  Has the above code requested any extra lines?
		//  (We want all report lines to have the "*" at the front)
		while ( report.extraCrLfCount > 0 )
		{
			put_text( "REP\r\n" );
			report.extraCrLfCount--;
		}

		//  Add terminating NULL (even if we didn't print anything)
		*put_ptr = '\0';
		charCount = put_ptr - cPtr;

		//  Return the number of characters we wrote (not including NUL)
		return charCount;
   }
}



//*************************************************************************************************
//
//										P R I V A T E   R O U T I N E S
//
//*************************************************************************************************

//  a d v a n c e T o N e x t R e p o r t S t a t e
//  Each time a section finishes -- signaled by setting report.subState = rss_THIS_STATE_DONE --
//  this routine is called to determine which section (report.state) to go to next.  The content
//  sections to be included in this report are determined by the type of report that was selected
//  (all, settings, stats, settings & stats, activity log, etc.)  This routine increments the
//  state value repeatedly until an "included" section is found, or until the state variable
//  reaches the "footer" state.
static void advanceToNextReportState( void )
{
	uint8_t	thisStateIncluded;

	thisStateIncluded = FALSE;
	do
	{
		report.state++;

		switch ( report.state )
		{
			case rs_HEADER:
			case rs_UNIT_ID:
			case rs_FOOTER:
				thisStateIncluded = TRUE;			//  ALWAYS do these items
				break;

			case rs_PRODUCTS:
			case rs_SPECIAL_PROG:
			case rs_CLOCK_SET_PROG:
			case rs_DATA_COMM_PROG:
			case rs_HEAT_CTRL_PROG:
				if ( report.options & ro_SETTINGS )
				{
					thisStateIncluded = TRUE;
				}
				break;

			case rs_STATS:
			case rs_LAST_LOAD:
			case rs_DAILY_AND_USAGE:
			case rs_ERROR_LOG:
				if ( report.options & ro_STATS )
				{
					thisStateIncluded = TRUE;
				}
				break;

			case rs_COMPLETE:
				thisStateIncluded = TRUE;			//  ALWAYS do "complete"
				break;

			default:		//  Invalid?  Quit now...
				report.state = rs_COMPLETE;
				thisStateIncluded = TRUE;
		}

	} while ( thisStateIncluded == FALSE );

	report.subState = rss_INIT;

}



//  w r i t e N e x t H e a d e r I t e m
//  Writes the next line of header information at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextHeaderItem( void )
{
	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	switch ( report.subState )
	{
		case 1:				//  This substate generates a total of 2 blank lines at start of report
			report.extraCrLfCount = 1;
			report.subState++;
			break;

		case 2:
			put_text( "****** R E P O R T ******" );
			report.extraCrLfCount = 1;
			report.subState++;
			break;

		case 3:
			put_text( "Printed " );
			put_text( tod_month_text3[tod_date.month] );
			*put_ptr++ = '-';
			put_2dig( tod_date.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tod_date.year, ZBLANK_NO );
			*put_ptr++ = ' ';
			//  Print the Time-of-Day (in 24-hr or AM/PM format)
			put_tod_hh_mm_ss_9dig( tod_time.hour, tod_time.min, tod_time.sec );

			report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}

}



//  w r i t e N e x t U n i t I d I t e m
//  Writes the next line of unit ID information at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextUnitIdItem( void )
{
	char* startPtr;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			//  Unit Type and Identification
			put_text( "--- Unit Identification ---" );
			report.subState++;
			break;

		case 2:
			//  Unit Type and Identification
			put_text( "MOV/KVE/GVE with ARM CPU" );
			report.subState++;
			break;

		case 3:
			put_text( "Fryer Serial No." );
			put_ptr = startPtr+INFO_OFFSET;
			memcpy( put_ptr , sys1.fryer_serial_num, sizeof(sys1.fryer_serial_num) );
			put_ptr += sizeof(sys1.fryer_serial_num);
			report.subState++;
			break;

		case 4:
			put_text( "Fryer Type" );
			put_ptr = startPtr+INFO_OFFSET;

			if ( sys1.fryer_type & ft_GAS )
         	put_text( lcoded_gas_text3[LCODE_ENGLISH] );
         else
         	put_text( lcoded_elec_text7[LCODE_ENGLISH] );
                         
         report.subState++;
			break;

		case 5:
			put_text( "Control Position" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.my_ctrl_posn_id );
         report.subState++;
			break;

		case 6:
			//  Software Identification
			put_text( "Vat Type" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			     put_text( lcoded_split_text8[LCODE_ENGLISH] );
			else put_text( lcoded_full_text6[LCODE_ENGLISH] );
			report.subState++;
			break;
			
		case 7:
			put_text( "Software - HP Part No." );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( software_hp_part_num_text7 );
			report.subState++;
			break;

		case 8:
			put_text( "Software - Customer ID" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( software_id_text8 );
			report.subState++;
			break;

		case 9:
			put_text( "Software Release Level" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( software_release_text8 );
			report.subState++;
			break;

		case 10:
			put_text( "Date Format" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_DDMMYY_DATE )
				put_text( lcoded_ddmmyy_text8[LCODE_ENGLISH] );
			else
				put_text( lcoded_mmddyy_text8[LCODE_ENGLISH] );
			report.subState++;
			break;

		case 11:
			put_text( "Date (MM-DD-YY)" );
			if (tod_date.month < 10) 
				put_ptr = startPtr+INFO_OFFSET-1;
			else
				put_ptr = startPtr+INFO_OFFSET;
			put_2dig( tod_date.month, ZBLANK_YES );
			*put_ptr++ = '-';
			put_2dig( tod_date.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tod_date.year, ZBLANK_NO );
			put_text( "   " );
			put_text( tod_day_text3[tod_day_of_the_week] );
			report.subState++;
			break;
			
		case 12:
			put_text( "Time Format" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_24HR_CLOCK )
				put_text( lcoded_24hr_text6[LCODE_ENGLISH] );
			else
				put_text( lcoded_12hr_text6[LCODE_ENGLISH] );
			report.subState++;
			break;

		case 13:
			put_text( "Time" );
			if (((tod_time.hour >= 1) && (tod_time.hour < 10)) || 	// 1-9 AM.
				 ((tod_time.hour >= 13) && (tod_time.hour < 22))) 	// 1-9 PM.
			{
				put_ptr = startPtr+INFO_OFFSET-1;
			}
			else put_ptr = startPtr+INFO_OFFSET;
			put_tod_hh_mm_ss_9dig( tod_time.hour, tod_time.min, tod_time.sec );
			report.subState++;
			break;
			
		case 14:
			put_text( "Daylight Saving Time" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( getAutoDstText(sys2.auto_dst_adj) );
			report.subState++;
			break;
			
		case 15:
			put_text( "Language" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys3.language_code == LCODE_RUSSIAN )
				put_text( "PYCCKNN (Russian)" );   // cyrillic chars don't print right
			else put_text( lcode_key_text8[sys3.language_code] );
			report.subState++;
			break;

		case 16:
			put_text( "Deg F/C" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys3.deg_c_pref )  put_text( "C" ); else put_text( "F" );
			report.subState++;
			break;
			
		case 17:
			put_text( "Filter After" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys3.global_filter_cycles );
			report.subState++;
			break;

		case 18:		 // global filter time is in minutes.
			put_text( "Filter Time" );
			if ( sys3.global_filter_time < 10*60) put_ptr = startPtr+INFO_OFFSET-1;
			else put_ptr = startPtr+INFO_OFFSET;
			put_time_xx_xx( sys3.global_filter_time );
			report.subState++;
			break;
			
		case 19:
			put_text( "Audio Volume" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys3.user_defined_spkr_vol );
			report.subState++;
			break;

		case 20:
			put_text( "Audio Tone" );
			put_ptr = startPtr+INFO_OFFSET;
			put_4dig( (sys3.user_defined_spkr_tone*SPKR_TONE_TABLE_STEP_HZ), ZBLANK_YES );
			put_text( " Hz" );
			
			//  LAST STEP FOR THIS SECTION
			report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;			

			
		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}

}

//  w r i t e N e x t P r o d u c t I t e m
//  Writes the next line of product information at the current put_ptr location.
//  All products are listed, and each product generally occupies multiple lines in order to list
//  all intervals and all alarms.
//
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextProductItem( void )
{
	uint8_t i;
	
	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	switch ( report.subState )
	{
		case 1:
			put_text( "----- Product Settings -----" );
			report.subState++;
			break;		

		case 2:
			//  Print the labels for this section
         put_text( "Prod Name       Time  Temp   ID   Duty1  Duty2  "
#ifndef McDONALDS_MOV
         				"Duty3   "		// McD doesn't have the third alarm
#endif
         				"Qual  Dis  LComp LCRef FullHt PC  Btn" );
			//  Prepare to report the products
         report_prod_num = 0;
         report_prod_ptr = &prod[report_prod_num];
			report.subState++;
			break;
			
		case 3:
			//  Now print the first line
			*put_ptr++ = 'P';
			put_2dig( report_prod_num+1, ZBLANK_NO );
			put_text( "  " );
			memcpy( put_ptr, (*report_prod_ptr).name, PROD_NAME_NUM_CHARS );
			put_ptr += PROD_NAME_NUM_CHARS;
			put_text( "  " );

			put_time_xx_xx( (*report_prod_ptr).cook_secs );
			put_text( "  " );

			put_tmp_value_ext( (*report_prod_ptr).oil_tmp_setpt_f );
			put_text( "  " );

			memcpy( put_ptr, (*report_prod_ptr).abbrev, PROD_ABBREV_NUM_CHARS );
			put_ptr += PROD_ABBREV_NUM_CHARS;
			put_text( "  " );

			put_time_xx_xx( (*report_prod_ptr).alarm[0].secs );
			put_text( "  " );

			put_time_xx_xx( (*report_prod_ptr).alarm[1].secs );
			put_text( "  " );

#ifndef McDONALDS_MOV
			put_time_xx_xx( (*report_prod_ptr).alarm[2].secs );	// McD doesn't have 3rd alarm
			put_text( "  " );

#endif
			put_time_xx_xx( (*report_prod_ptr).quality_secs );

			if ( ( (*report_prod_ptr).product_flags & PRODUCT_FLAG_AIF_DISABLE ) != FALSE )
				  put_text( "  YES   " );
			else put_text( "  NO    " );

			put_3dig( (*report_prod_ptr).load_comp, ZBLANK_YES );
			put_text( "  " );

			put_tmp_value_ext( (*report_prod_ptr).oil_tmp_setpt_f
									  + (*report_prod_ptr).load_comp_ofs_f );
			put_text( "  " );

			put_3dig( (*report_prod_ptr).load_anticip_secs, ZBLANK_YES );
			put_text( "  " );

			put_3dig( (*report_prod_ptr).cooking_pc_factor, ZBLANK_YES );
			put_text( " " );

			// Put button assignment at end, in case assigned to multiple buttons.
			for ( i = 0; i <= 9; i++ )
				  {
				  if ( sys3.prod_btn_assign[i] == report_prod_num )
						 {
						 //  Normally assigned to just one button, but this
						 //  loop will print out all buttons which have
						 //  this product assigned to them.
						 put_text( " B0" );       //  button index 9 ==> B0

						 if ( i <= 8 )
								*(put_ptr-1) = '1' + i;    //  0..8 ==> B1..B9
						 }                                   
				  }

			//  Move on to next product: back to substep 1 for product i+1
			//  If past last product, move on to overall footer for product settings
			report_prod_num++;
			if ( report_prod_num <= MAX_PROD_INDEX )  
				  report_prod_ptr = &prod[report_prod_num];
			else
			{	//  DONE with all products -- done with this content section
				report.subState = rss_THIS_STATE_DONE;
				report.extraCrLfCount = 1;
			}			
			break;			

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}




//  w r i t e N e x t S p e c i a l P r o g r a m I t e m
//  Writes the next line of Special Program mode settings at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextSpecialProgramItem( void )
{
	char* startPtr;
	
	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "--- Special Program Settings ---"  );
			report.subState++;
			break;

		case 2:
			put_text( "SP-1:  World Zone" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if (sys3.world_zone <= wz_MAX_VALUE)
			{
				put_text(sys_world_zone_text8[sys3.world_zone]);
			}
			else
			{
				put_text("Invalid value: ");
				put_xdig(sys3.world_zone);
			}
			report.subState++;
			break;
			
		case 3:
			put_text( "SP-2:  (SP-2 is 'init' step)" );
			report.subState++;
			break;
			
		case 4:
			put_text( "SP-3:  Second Language" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys3.language_code == LCODE_RUSSIAN )
			{
				put_text( "PYCCKNN (Russian)" );   // cyrillic chars don't print right
			}
			else if ( sys3.language_code <= MAX_LCODE)
			{
				put_text( lcode_key_text8[sys3.second_language_code] );
			}
			else
			{
				put_text("Invalid value: ");
				put_xdig(sys3.language_code);
			}
			report.subState++;
			break;

		case 5:
			put_text( "SP-4:  Second Volume" );

			put_ptr = startPtr+INFO_OFFSET;
			if ( sys3.second_spkr_vol <= SPKR_MAX_VOL)
			{
				put_2dig( sys3.second_spkr_vol, ZBLANK_YES );		
			}
			else if ( sys3.second_spkr_vol == SECOND_SPKR_VOL_NONE )
			{
				put_text( "None" );	
			}
			else put_text( "Undefined" );
			
			report.subState++;
			break;	

		case 6:			
			put_text( "SP-5:  Quick Config." );	
			
			put_ptr = startPtr+INFO_OFFSET;
			// If legitimate value, display text.
			if (sys3.quick_config_num <= (numQuickConfigs-1) )
			{
				put_text( quick_config[sys3.quick_config_num].id_text8 );	
			}
			// otherwise just show value.
			else put_xdig( sys3.quick_config_num );
			
			report.subState++;
			break;

		case 7:
			put_text( "SP-6:  Serial Number" );
			put_ptr = startPtr+INFO_OFFSET;
			memcpy( put_ptr , sys1.fryer_serial_num, sizeof(sys1.fryer_serial_num) );
			put_ptr += sizeof(sys1.fryer_serial_num);
			report.subState++;
			break;

		case 8:
			put_text( "SP-7:  OBSOLETE-Decal Layout" );
			report.subState++;
			break;

		case 9:
			put_text( "SP-8:  Recovery Time Limit" );
			
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys3.recovery_test_limit_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 10:
			put_text( "SP-9:  Melt Cycle Select" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.melt_cycle_option > MCO_MAX_VALUE )
			{
				put_text( "Undefined" );
			}	
			else put_text( melt_cycle_options_text8[sys2.melt_cycle_option] );
			report.subState++;
			break;

		case 11:
			put_text( "SP-10: Oil Drain Time" );
			
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.oil_drain_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 12:
			put_text( "SP-11: Oil Wash Time" );

			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.oil_wash_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 13:
			put_text( "SP-12: Oil Fill Time" );

			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.oil_fill_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 14:
			put_text( "SP-13: Heat Error Enabled" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_HEAT_ERR_ENABLED) put_text( "Yes" );
			else put_text( "No" );
			report.subState++;
			break;

		case 15:
			put_text( "SP-14: Idle Mode" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_IDLE_MODE_ENABLED ) put_text( "On" );
			else put_text( "Off" );
			report.subState++;
			break;

		case 16:
			put_text( "SP-15: Use '0' for Idle" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if (( sys2.misc_options & misc_IDLE_MODE_ENABLED ) && (sys2.misc_options & misc_IDLE_BTN_ENABLED))
			{
				put_text( "Yes" );
			}
			else put_text( "No" );
			report.subState++;
			break;
			
		case 17:
			put_text( "SP-16: Auto Idle Minutes" );
			
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys3.auto_idle_minutes );
			put_text( " Minutes" );
			report.subState++;
			break;
			
		case 18:
			put_text( "SP-17: Idle Set Point" );
			
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys3.idle_tmp_setpt_f );
			put_text( " F" );
			report.subState++;	
			break;

		case 19:
			put_text( "SP-18: Alarm Auto Cancel" );

			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_ALARM_AUTO_CANCEL)
				put_text( "Yes" );
			else
				put_text( "No" );
			report.subState++;
			break;

		case 20:
			put_text( "SP-19: Auto Cancel Time" );
			
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.alarm_max_active_secs );
			put_text( " Seconds" );
			report.subState++;
			break;
			
		case 21:
			put_text( "SP-20: User Polish Enabled" );
			
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_USER_POLISH_ENABLED)
				put_text( "Yes" );
			else
				put_text( "No" );
			report.subState++;
			break;

		case 22:
			put_text( "SP-21: Polish Time" );

			// Check for time < 10 minutes.  If so adjust where time text starts.
			if (sys3.polish_secs < 10*60)
				put_ptr = startPtr+INFO_OFFSET-1;
			else
				put_ptr = startPtr+INFO_OFFSET;
			put_time_xx_xx( sys3.polish_secs );
			put_text(" MSS");
			report.subState++;
			break;

		case 23:
			put_text( "SP-22: Ok to Skip 'Skim'?" );

			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_OK_TO_SKIP_SKIM)
				put_text( "Yes" );
			else
				put_text( "No" );
			report.subState++;
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}



//  w r i t e N e x t C l o c k S e t P r o g r a m I t e m
//  Writes the next line of Clock Set mode settings at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextClockSetProgramItem( void )
{
	char* 			startPtr;
   hour_min_sec_t tempTime;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Clock Set Mode -----" );
			report.subState++;
			break;

		case 2:
			put_text( "CS-1: Date" );
			if (tod_date.month < 10) 
				put_ptr = startPtr+INFO_OFFSET-1;
			else put_ptr = startPtr+INFO_OFFSET;
			put_2dig( tod_date.month, ZBLANK_YES );
			*put_ptr++ = '-';
			put_2dig( tod_date.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tod_date.year, ZBLANK_NO );
			*put_ptr++ = ' ';
			put_text( tod_day_text3[tod_day_of_the_week] );
			report.subState++;
			break;

		case 3:
			put_text( "CS-2: Time" );
			if (((tod_time.hour >= 1) && (tod_time.hour < 10)) || 	// 1-9 AM.
				 ((tod_time.hour >= 13) && (tod_time.hour < 22))) 	// 1-9 PM.
			{
				put_ptr = startPtr+INFO_OFFSET-1;
			}
			else put_ptr = startPtr+INFO_OFFSET;
			put_tod_hh_mm_ss_9dig( tod_time.hour, tod_time.min, tod_time.sec );
			report.subState++;
			break;

		case 4:
			put_text( "CS-3: Clock Mode" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_24HR_CLOCK )
				  put_text( "24-HR" );
			else put_text( "AM/PM" );
			report.subState++;
			break;

		case 5:
			put_text( "CS-4: Daylight Sav Adj" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( getAutoDstText(sys2.auto_dst_adj) );
			report.subState++;
			break;

		case 6:
			put_text( "CS-5: Begin New Day" );
			put_ptr = startPtr+INFO_OFFSET;
			conv_ctime_to_hms( sys2.begin_new_day_ctime, &tempTime );
			if ( tempTime.hour <= 9 )
			{
				put_ptr--;
			}
			put_tod_hh_mm_6dig( tempTime.hour, tempTime.min );

			report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}


static void writeNextDataCommProgramItem( void )
{
	char* startPtr;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks

	switch ( report.subState )
	{
		case 1:
			put_text( "----- Data Comm Settings -----" );
			report.subState++;
			break;
			
		case 2:
			put_text( "DC-1&2: Device Addresses" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( "Position: " );
			put_xdig( sys2.my_ctrl_posn_id );
			put_text( ", Alternate Device Position: " );
			put_xdig( sys2.my_alt_device_id );	
			report.subState++;
			break;

		case 3:
			put_text( "DC-3: DataLogging" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.dataLoggingEnabled ) put_text ( "Enabled" );
			else put_text ( "Disabled" );
			report.subState++;
			break;
			
		case 4:
			put_text( "DC-4: DataLog Output" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( dataLogOutputTo_TextPtrs[sys2.dataLogOutputTo] );
			report.subState++;
			break;

		case 5:
			put_text( "DC-5: DataLog Content" );
			put_ptr = startPtr+INFO_OFFSET;
			put_text( dataLogContent_TextPtrs[sys2.dataLogContent] );
			report.subState++;
			break;			
			
		case 6:
			put_text( "DC-6: Monday Report" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_AUTO_MONDAY_REPORT ) put_text ( "Enabled" );
			else put_text ( "Disabled" );
			report.subState++;
			break;
			
		case 7:
			put_text( "DC-7: DataLog Period" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.dataLogPeriodSeconds );
			put_text( " Second(s)" );	
			report.subState++;
			break;

		case 8:
			put_text( "DC-11: LonWorks" );
			put_ptr = startPtr+INFO_OFFSET;
			if ( sys2.misc_options & misc_MODBUS_COM_ENABLED ) put_text ( "Enabled" );
			else put_text ( "Disabled" );
			report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}		
}	



//  w r i t e N e x t H e a t C o n t r o l P r o g r a m I t e m
//  Writes the next line of Heat Control Program mode settings at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextHeatControlProgramItem( void )
{
	char* startPtr;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Heat Control Program Mode -----" );
			report.subState++;
			break;

		case 2:
			put_text( "HC-1:  PC Factor - Not Cooking" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.hc_not_cooking_pc_factor );	
			report.subState++;
			break;
			
		case 3:
			put_text( "HC-2:  Heat Duty Cycle at Set Point" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.hc_at_setpt_pcnt );		
			*put_ptr++ = '%';		
			report.subState++;
			break;

		case 4:
			put_text( "HC-3:  Rate of Rise Adjust" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.hc_not_cooking_rise_adj );
			put_text( " F" );
			report.subState++;
			break;

		case 5:
			put_text( "HC-4:  Idle Heat Cycle" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.hc_not_cooking_pulse_cycle_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 6:
			put_text( "HC-5:  Cooking Heat Cycle" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( sys2.hc_cooking_pulse_cycle_secs );
			put_text( " Seconds" );
			report.subState++;
			break;

		case 7:
			put_text( "HC-6:  Energy Save Enabled" );
			put_ptr = startPtr+INFO_OFFSET;
			if (sys2.misc_options & misc_ENERGY_SAVE_ENABLED) put_text( "Yes" );
			else put_text( "No" );		
			report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;			
			
		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}



//  w r i t e N e x t S t a t s I t e m
//  Writes the next line of Stats values (operating statistics) at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextStatsItem( void )
{
	char* 				startPtr;
   year_month_date_t tempDate;
   hour_min_sec_t 	tempTime;
	uint32_t	 			tempSum;
	uint16_t				tempWord;
	uint8_t				tempByte;
	uint8_t 				i;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', INFO_OFFSET );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Operation Stats -----"  );
			report.subState++;
			break;

		case 2:
			put_text( "ST-1  Since" );
			put_ptr = startPtr+INFO_OFFSET;
			conv_cdate_to_ymd( stats3.reset_cdate, &tempDate );
			conv_ctime_to_hms( stats3.reset_ctime, &tempTime );
			put_text( tod_month_text3[tempDate.month] );
			*put_ptr++ = '-';
			put_2dig( tempDate.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tempDate.year, ZBLANK_NO );
			*put_ptr++ = ' ';
			put_tod_hh_mm_ss_9dig( tempTime.hour, tempTime.min, tempTime.sec );			
			report.subState++;
			break;
			
		case 3:
			put_text( "ST-2  Total CPU Run Time" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.pwr_live_secs/3600 );
			put_text( " hrs" );
			report.subState++;
			break;
			
		case 4:
			put_text( "ST-3&7  Melt Mode Hours" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_melt_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_melt_secs/3600, ZBLANK_YES );
			put_text( " hrs" );			
			report.subState++;
			break;

		case 5:
			put_text( "ST-4&8  Cook Mode Hours" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_cook_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_cook_secs/3600, ZBLANK_YES );
			put_text( " hrs" );
			report.subState++;
			break;

		case 6:	
			put_text( "ST-5&9  Idle Mode Hours" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_idle_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_idle_secs/3600, ZBLANK_YES );
			put_text( " hrs" );
			report.subState++;
			break;
			
		case 7:
			put_text( "ST-6&10 Filter Mode Hours" );		// >>> This shows as FILTER LOCKOUT HRS in stats area. cjv.???
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_filter_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_filter_secs/3600, ZBLANK_YES );
			put_text( " hrs" );
			report.subState++;
			break;

		case 8:
			put_text( "ST-11  Number of Pwr Up's" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.pwr_up_cnt );
			report.subState++;
			break;

		case 9:
			put_text( "ST-12  Number of Errors" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.err_cnt );
			report.subState++;
			break;

		case 10:
			put_text( "ST-13&14  Heat 'On' Time" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_heat_on_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_heat_on_secs/3600, ZBLANK_YES );
			put_text( " hrs" );
			report.subState++;
			break;

		case 11:
			put_text( "ST-15&16  Highest Oil Tmp" );
			put_ptr = startPtr+INFO_OFFSET;
			put_tmp_value_ext( stats1.highest_left_oil_tmp_f );
			put_text( " /  " );
			put_tmp_value_ext( stats1.highest_right_oil_tmp_f );
			report.subState++;
			break;

		case 12:
			put_text( "ST-17 Highest CPU Tmp" );
			if ( stats1.highest_cpu_tmp_f < 100) put_ptr = startPtr+INFO_OFFSET-1;
			else put_ptr = startPtr+INFO_OFFSET;
			put_tmp_value_ext( stats1.highest_cpu_tmp_f ); // Display = 3 digit temp value with blanking.
			report.subState++;
			break;

		case 13:
			put_text( "ST-18 Draft Fan On Hours" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.draft_fan_on_secs/3600 );
			put_text( " hrs" );
			report.subState++;
			break;			
			
		case 14:
			put_text( "ST-19&24 Ignition Module On Hours" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_ign_mod_on_secs/3600 );
			put_text( "  /" );
			put_5dig( stats1.right_ign_mod_on_secs/3600, ZBLANK_YES );
			put_text( " hrs" );
			report.subState++;
			break;
			
		case 15:
			put_text( "ST-20&25 Light Pilot Attempts" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_pilot_try_cnt );
			put_text( "  /" );
			put_5dig( stats1.right_pilot_try_cnt, ZBLANK_YES );
			put_text( " counts" );
			report.subState++;
			break;	

		case 16:
			put_text( "ST-21&26 Fan Drop-outs" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_fan_dropout_cnt );
			put_text( "  /" );
			put_5dig( stats1.right_fan_dropout_cnt, ZBLANK_YES );
			put_text( " counts" );
			report.subState++;
			break;	
			
		case 17:
			put_text( "ST-22&27 Pilot Success" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_pilot_success_cnt );
			put_text( "  /" );
			put_5dig( stats1.right_pilot_success_cnt, ZBLANK_YES );
			put_text( " counts" );
			report.subState++;
			break;				
			
		case 18:
			put_text( "ST-23&28 Ignition Module Drop-outs" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats1.left_ign_mod_dropout_cnt );
			put_text( "  /" );
			put_5dig( stats1.right_ign_mod_dropout_cnt, ZBLANK_YES );
			put_text( " counts" );
			report.subState++;
			break;				

		case 19:
			put_text( "ST-29 Sys RAM Fades" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.sys_ram_fade_cnt );
			report.subState++;
			break;

		case 20:
			put_text( "ST-30 Cook RAM Fades" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.cook_ram_fade_cnt );
			report.subState++;
			break;

		case 21:
			put_text( "ST-31 Product RAM Fades" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.prod_ram_fade_cnt );
			report.subState++;
			break;

		case 22:
			put_text( "ST-32 Stats RAM Fades" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.stats_ram_fade_cnt );
			report.subState++;
			break;

		case 23:
			put_text( "ST-33 RAM Data Errors" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.ram_data_trashed_cnt );
			report.subState++;
			break;

		case 24:
			put_text( "ST-34 Data Total Loss" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.data_total_loss_cnt );
			report.subState++;
			break;

		case 25:
			put_text( "ST-35 User Init's" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.user_init_cnt );
			report.subState++;
			break;

		case 26:
			put_text( "ST-36 Auto Init's" );
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( stats3.auto_init_cnt );
			report.extraCrLfCount = 1;
			report.subState++;
			break;

		case 27:
			put_text( "ST-37 Cook Cycle Cnts" );
			report.subState++;
			break;

		case 28:
			put_ptr = startPtr+STATS_INDENT;
			put_text( "Button" );
			put_ptr = startPtr+COLUMN_OFFSET1;
			for ( i = 0; i <= 9; i++ )
			{
				put_text( "     B0 " );         //  Index 9 = "B0"
				if ( i <= 8 )
					 *(put_ptr-2) = '1' + i;  //  Index 0..8 = "B1".."B9"
			}
			report.subState++;
			break;

		case 29:
			put_ptr = startPtr+STATS_INDENT;
			put_text( "Abbrev" );
			put_ptr = startPtr+COLUMN_OFFSET1;
			for ( i = 0; i <= 9; i++ )
			{ 
				put_text( "     " );
				tempByte = sys3.prod_btn_assign[i];
				if ( tempByte <= MAX_PROD_INDEX )
				{
					memcpy( put_ptr, &(prod[tempByte].abbrev), PROD_ABBREV_NUM_CHARS );
					put_ptr += PROD_ABBREV_NUM_CHARS;
				}
				else put_text( "---" );
			}
			report.subState++;
			break;

		case 30:
			put_ptr = startPtr+STATS_INDENT;
			put_text( "Cooked" );
			put_ptr = startPtr+COLUMN_OFFSET1;
			for ( i = 0; i <= 9; i++ )
			{
				put_text( "   " );
				put_5dig( stats2.prod_cook_cnt[i], ZBLANK_YES );
			}
			report.extraCrLfCount = 1;
			report.subState++;
			break;

		case 31:
			put_text( "ST-38 Cook Cycle Stop Info" );
			report.subState++;
			break;

		case 32:
		case 33:
		case 34:
		case 35:			
			put_text( "   " );
			switch ( report.subState ) 
			{
				case 32:
					put_text( "A: In first 30 sec" );
					tempWord = stats2.stop_cnt_a;
					report.subState++;
					break;
				case 33:
					put_text( "B: > 30 sec remain" );
					tempWord = stats2.stop_cnt_b;
					report.subState++;
					break;
				case 34:
					put_text( "C: In last 30 sec" );
					tempWord = stats2.stop_cnt_c;
					report.subState++;
					break;
				case 35:
					put_text( "D: When *DONE*" );
					tempWord = stats2.stop_cnt_d;
					report.extraCrLfCount = 1;
					report.subState = rss_THIS_STATE_DONE;
					break;
			}

			//  For steps A..D, print the total, then add % after it...
			put_ptr = startPtr+INFO_OFFSET;
			put_xdig( tempWord );

			//  Only do % value if we have a non-zero total
			tempSum = stats2.stop_cnt_a + stats2.stop_cnt_b + 
								  stats2.stop_cnt_c + stats2.stop_cnt_d;
			if ( tempSum > 0 ) 
			{
				put_text( "   " );
				put_4dig( (int32_t)100*tempWord / tempSum, ZBLANK_YES );
				*put_ptr++ = '%';
			}
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}			
}




//  w r i t e N e x t L a s t L o a d S t a t s I t e m
//  Writes the next line of "Last Load" stats info at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextLastLoadStatsItem( void )
{
	char* 				startPtr;
   year_month_date_t tempDate;
   hour_min_sec_t 	tempTime;
	uint8_t				tempByte;
	uint16_t				tempWord;
	uint8_t 				i;
	uint16_t				centuryDay;
	
	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  Most of these lines are written with a description on the left, and a value of some kind
	//  starting in column 30 of the the output text:
	//
	//			"Legend or descr  	      VALUE"
	//
	//  We need to blank-fill the first 30 chars, so that we can write the legend and then
	//  jump ahead to the "column 30" position and write the value there.

	memset( startPtr, ' ', COLUMN_OFFSET4 );		//  pad the "legend" side with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Last Load -----" );
			report.subState++;
			break;

		case 2:
			put_ptr = startPtr+COLUMN_OFFSET1;
			put_text( "L Tmr1" );
			put_ptr = startPtr+COLUMN_OFFSET2;
			put_text( "L Tmr2" );
			put_ptr = startPtr+COLUMN_OFFSET3;
			put_text( "R Tmr1" );
			put_ptr = startPtr+COLUMN_OFFSET4;
			put_text( "R Tmr2" );					
			report.subState++;
			break;
		
		case 3:
			put_text( "Cycle Started" );
			for ( i = 0; i <= 3; i++ )
			{
				// put_ptr = (char *)&comm_xmit_data.byte[20+15*i];
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				centuryDay = stats2.last_load[i].started_cdate;
				if ( centuryDay == 0 )  
				{
					put_text( "-NO DATA- ");
				}
				else 
				{
					conv_cdate_to_ymd( centuryDay, &tempDate );
					put_text( tod_month_text3[tempDate.month] );
					*put_ptr++ = '-';
					put_2dig( tempDate.date, ZBLANK_NO );
				}
			}
			report.subState++;
			break;			
			
		case 4:			
			for ( i = 0; i <= 3; i++ )
         {
         	//put_ptr = (char *)&comm_xmit_data.byte[20+15*i];
            put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				conv_ctime_to_hms( stats2.last_load[i].started_ctime, &tempTime );
            put_tod_hh_mm_ss_9dig( tempTime.hour, tempTime.min, tempTime.sec );
         }
         report.subState++;
			break;			

		case 5:			
			put_text( "Button" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				*put_ptr++ = 'B';   // index 0..9 ==> button 1..10
				tempByte = stats2.last_load[i].btn_num + 1;
				if ( tempByte == 10 ) tempByte = 0;   // 10 --> 'B0'
				*put_ptr++ = '0' + tempByte;
			}			
         report.subState++;
			break;			

		case 6:			
			put_text( "Product" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				*put_ptr++ = 'P';
				put_xdig( stats2.last_load[i].prod_num + 1 );
				*put_ptr++ = '/';
				memcpy( put_ptr, prod[stats2.last_load[i].prod_num].abbrev,
												 PROD_ABBREV_NUM_CHARS );
				put_ptr += PROD_ABBREV_NUM_CHARS;
			}
         report.subState++;
			break;			

		case 7:			
			put_text( "Ready?" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				if ( stats2.last_load[i].secs_since_ready <= CM_READY_BEFORE_START_OK_SECS )
					 put_text( "YES" );
				else put_text( " NO" );
			}
         report.subState++;
			break;			

		case 8:			
			put_text( "Stopped" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				if ( stats2.last_load[i].cook_substate == CS_COOKING_COOK_EOC )
				{    //  Reached "DONE" -- how long did it beep before acknowledge?
					put_text( "DONE+" );
					put_xdig( stats2.last_load[i].eoc_or_rem_secs );
				}
				else 
				{    //  Quit Early, with time left on the clock
					put_time_xx_xx( stats2.last_load[i].eoc_or_rem_secs );
					put_text( " REM" );
				}
			}
         report.subState++;
			break;			

		case 9:			
			put_text( "Actual Time" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				put_time_xx_xx( stats2.last_load[i].elapsed_real_secs );
			}
         report.subState++;
			break;			

		case 10:			
			put_text( "Prog Time" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				put_time_xx_xx( stats2.last_load[i].prog_cook_secs );
			}
         report.subState++;
			break;						
			
		case 11:			
			put_text( "Act / Prog" );

			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				if ( stats2.last_load[i].prog_cook_secs > 0 )
					 tempWord = (int32_t)100 * stats2.last_load[i].elapsed_real_secs 
													/ stats2.last_load[i].prog_cook_secs;
				else tempWord = 0;
				if ( tempWord > 999 ) 
					 tempWord = 999;
				put_3dig( tempWord, ZBLANK_YES );
				*put_ptr++ = '%';
			}
         report.subState++;
			break;			

		case 12:
		case 13:
		case 14:			
			switch ( report.subState )
			{
				case 12:  
					 put_text( "Max" );
					 break;
				case 13:  
					 put_text( "Min" );
					 break;
				case 14:  
					 put_text( "Avg" );
					 break;
			}
			put_text( " Temp" );
                              
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				switch ( report.subState )
				{
					case 12:  
						tempWord = stats2.last_load[i].max_tmp_f;
						break;
					case 13:  
						tempWord = stats2.last_load[i].min_tmp_f;
						break;
					case 14:  
						tempWord = stats2.last_load[i].avg_tmp_f;
						break;
					default:
						tempWord = 0;
						break;
				}
				put_tmp_value_ext( tempWord );
			}
         report.subState++;
			break;			

		case 15:			
			put_text( "Heat On" );
			for ( i = 0; i <= 3; i++ )
			{
				put_ptr = startPtr+COLUMN_OFFSET1+15*i;
				if ( stats2.last_load[i].elapsed_real_secs > 0 )
	 			{
					//  Since "on secs" accumulation is independent of "elapsed secs",
					//  "elapsed" can lead "on" slightly:  if on == elapsed-1, set on = elapsed.
					tempWord = stats2.last_load[i].heat_on_secs;
					if ( tempWord == (stats2.last_load[i].elapsed_real_secs - 1) )
						tempWord++;
					tempWord = ( (int32_t)100 * tempWord ) 
							  / stats2.last_load[i].elapsed_real_secs;
					//  Since "on secs" accumulation is independent of "elapsed secs",
					//  heat on secs can lead elapsed slightly:  on 10, elapsed 9 = 111%.
					if ( tempWord > 100 )
						tempWord = 100;
				}
				else tempWord = 0;
				put_3dig( tempWord, ZBLANK_YES );
				*put_ptr++ = '%';
			}
         report.extraCrLfCount = 1;
			report.subState = rss_THIS_STATE_DONE;
			break;			
			
		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}



//  w r i t e N e x t D a i l y A n d U s a g e S t a t s I t e m
//  Writes the next line of "Daily Stats" info at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextDailyAndUsageStatsItem( void )
{
	static uint8_t		btnIndex;
	char* 				startPtr;
   year_month_date_t tempDate;
   uint8_t				i;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  This report consists of brief legends at the left and eight columns of data: one for each
	//  day of the week, plus a column for Usage data.  We need to blank-fill the first 100 chars,
	//	 so that we can write the legend and then jump ahead to the various columns to write data
	//  of varying lengths, and be assured that characters we skip over are already set to blanks.

	memset( startPtr, ' ', 100 );		//  pad the entire line with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Daily Stats and Accumulated Usage -----" );
			report.subState++;
			break;

		case 2:
			for ( i = 0; i <= 6; i++ )
			{
				//  Title bar: SUN  MON  TUE  WED  THU  FRI  SAT
				put_ptr = startPtr + 26 + (8*i);
 				put_text( tod_day_text3[i] );
				if ( i == stats_day_of_the_week )
				{
					*put_ptr++ = '*';     //  Special indicator for "today"
				}
			}

			put_ptr = startPtr + 82;
			put_text( "Usage Since" );

			report.subState++;
			break;

		case 3:
			// put_text( "    Date" );
			for ( i = 0; i <= 6; i++ )
			{
				put_ptr = startPtr + 25 + (8*i);
				if ( stats3.day_cdate[i] == 0 )
				{
					put_text( "NO DATA");
				}
				else
				{
					conv_cdate_to_ymd( stats3.day_cdate[i], &tempDate );
					put_text( tod_month_text3[tempDate.month] );
					*put_ptr++ = '-';
					put_2dig( tempDate.date, ZBLANK_NO );
				}
			}

			put_ptr = startPtr + 82;
			conv_cdate_to_ymd( stats3.usage_since_cdate, &tempDate );
			put_text( tod_month_text3[tempDate.month] );
			*put_ptr++ = '-';
			put_2dig( tempDate.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tempDate.year, ZBLANK_NO );

			report.subState++;
			break;

		case 4:
			put_text( "On Hours (hh:mm)" );
			for ( i = 0; i <= 6; i++ )
			{
				//  For each day: hours on -- "14/17" for split, "17" for full
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_ptr = startPtr + 25 + (8*i);
					put_2dig( (stats1.day_left_pwr_on_minutes[i]+30)/60, ZBLANK_YES );
					put_text( " / " );
					put_xdig( (stats1.day_right_pwr_on_minutes[i]+30)/60 );
				}
				else 
				{
					put_ptr = startPtr + 27 + (8*i);
					put_2dig( (stats1.day_right_pwr_on_minutes[i]+30)/60, ZBLANK_YES );
				}
			}
			put_ptr = startPtr + 84;
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats1.usage_left_pwr_on_hours, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats1.usage_right_pwr_on_hours );

			report.subState++;
			break;

		case 5:
			put_text( "Filtered" );
			for ( i = 0; i <= 6; i++ )
			{
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_ptr = startPtr + 25 + (8*i);
					put_2dig( stats3.day_left_vat_filtered_cnt[i], ZBLANK_YES );
					put_text( " / " );
					put_xdig( stats3.day_right_vat_filtered_cnt[i] );
				}
				else 
				{
					put_ptr = startPtr + 27 + (8*i);
					put_2dig( stats3.day_right_vat_filtered_cnt[i], ZBLANK_YES );
				}
			}
			
			put_ptr = startPtr + 84;
         if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats3.usage_left_vat_filtered_cnt, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats3.usage_right_vat_filtered_cnt );

			report.subState++;
			break;

// new
			
		case 6:        
			put_text( "Filter Bypassed" );
			for ( i = 0; i <= 6; i++ )
			{
				if ( sys1.fryer_type & ft_SPLIT_VAT )        
				{
					put_ptr = startPtr + 24 + (8*i);
					put_3dig( stats3.day_left_vat_filter_declined_cnt[i], ZBLANK_YES );
					put_text( " / " );
					put_xdig( stats3.day_right_vat_filter_declined_cnt[i] );
				}
				else 
				{
					put_ptr = startPtr + 26 + (8*i);
					put_3dig( stats3.day_right_vat_filter_declined_cnt[i], ZBLANK_YES );
				}
			}
			
			put_ptr = startPtr + 84;
         if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats3.usage_left_vat_filter_declined_cnt, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats3.usage_right_vat_filter_declined_cnt );
			
			report.subState++;
			break;
          
		case 7:        
			put_text( "Add Oil" );
			for ( i = 0; i <= 6; i++ )
			{
				if ( sys1.fryer_type & ft_SPLIT_VAT )        
				{
					put_ptr = startPtr + 24 + (8*i);
					put_3dig( stats1.day_left_auto_add_oil_cnt[i], ZBLANK_YES );
					put_text( " / " );
					put_xdig( stats1.day_right_auto_add_oil_cnt[i] );
				}
				else 
				{
					put_ptr = startPtr + 26 + (8*i);
					put_3dig( stats1.day_right_auto_add_oil_cnt[i], ZBLANK_YES );
				}
			}
			
			put_ptr = startPtr + 84;
         if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats1.usage_left_auto_add_oil_cnt, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats1.usage_right_auto_add_oil_cnt );			
			
			report.subState++;
			break;

		case 8:        
			put_text( "Dispose" );
			for ( i = 0; i <= 6; i++ )
			{
				if ( sys1.fryer_type & ft_SPLIT_VAT )        
				{
					put_ptr = startPtr + 24 + (8*i);
					put_3dig( stats3.day_left_vat_disposed_cnt[i], ZBLANK_YES );
					put_text( " / " );
					put_xdig( stats3.day_right_vat_disposed_cnt[i] );
				}
				else 
				{
					put_ptr = startPtr + 26 + (8*i);
					put_3dig( stats3.day_right_vat_disposed_cnt[i], ZBLANK_YES );
				}
			}

			put_ptr = startPtr + 84;
         if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats3.usage_left_vat_disposed_cnt, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats3.usage_right_vat_disposed_cnt );

			report.subState++;
			break;

		case 9:
			put_text( "Total Cooks" );
			for ( i = 0; i <= 6; i++ )
			{
				if ( sys1.fryer_type & ft_SPLIT_VAT )        
				{
					put_ptr = startPtr + 24 + (8*i);  	//  <-- start 1 posn left... leave room for 3 dig 
					put_3dig( stats2.day_left_vat_cook_cnt[i], ZBLANK_YES );
					put_text( " / " );
					put_xdig( stats2.day_right_vat_cook_cnt[i] );
				}
				else 
				{
					put_ptr = startPtr + 26 + (8*i);
					put_3dig( stats2.day_right_vat_cook_cnt[i], ZBLANK_YES );
				}
			}
			put_ptr = startPtr + 84;
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_5dig( stats2.usage_left_vat_cook_cnt, ZBLANK_YES );
				put_text( " / " );
			}
			put_xdig( stats2.usage_right_vat_cook_cnt );
			report.subState++;
			break;

		case 10:
			put_text( "Quit Cooks" );
			for ( i = 0; i <= 6; i++ )
			{
				put_ptr = startPtr + 25 + (8*i);
				put_4dig( stats2.day_cook_quit_early_cnt[i], ZBLANK_YES );
			}
			put_ptr = startPtr + 84;
			put_5dig( stats2.usage_cook_quit_early_cnt, ZBLANK_YES );

			btnIndex = 0;   // Start on prod #0 for cook counts below...
			report.subState++;
			break;

		case 11:
			put_text( "Cooked  Btn B" );
			if ( btnIndex == 9 )
				  *put_ptr++ = '0';             //  index 9 = button B0
			else *put_ptr++ = '1' + btnIndex;     // else 0..8 = B1..B9

			for ( i = 0; i <= 6; i++ )
			{
				put_ptr = startPtr + 25 + (8*i);
				put_4dig( stats2.day_cook_cnt[i][btnIndex], ZBLANK_YES );
			}

			put_ptr = startPtr + 84;
			put_5dig( stats2.usage_cook_cnt[btnIndex], ZBLANK_YES );

			//  Advance to same substep/next product, else on to next substep
			if ( btnIndex < 9 )
			{
				btnIndex++;	//  Stay on same step, next product, for next time here
			}
			else
			{						//  Done with Daily Stats section -- move on to the next section
				report.extraCrLfCount = 1;
				report.subState = rss_THIS_STATE_DONE;
			}
			break;
			
		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}





//  w r i t e N e x t E r r o r L o g I t e m
//  Writes the next line of "Error Log" info at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextErrorLogItem( void )
{
	static uint8_t		logIndex;
	char* 				startPtr;
   year_month_date_t tempDate;
   hour_min_sec_t 	tempTime;

	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	startPtr = put_ptr;					//  remember where the "line" we are writing begins

	//  This report consists of several columns of data: ID, date, time, error code, info, etc.
	//  We need to blank-fill the first 60 chars, so that we can write jump from one column of
	//  datat to the next, and be assured that characters we skip over are already set to blanks.

	memset( startPtr, ' ', 60 );		//  pad the entire line with blanks


	switch ( report.subState )
	{
		case 1:
			put_text( "----- Error Log -----" );
			report.subState++;
			break;

		case 2:
			put_text( "Tot Num Errors = " );
			put_xdig( stats3.err_cnt );
			report.extraCrLfCount = 1;
			report.subState++;
			break;

		case 3:
			// A. DEC-14-2012  1:37:52P   *NOW*    (current date/time as this is printed)
			conv_cdate_to_ymd( tod_cdate, &tempDate );
			conv_ctime_to_hms( tod_ctime, &tempTime );
         put_text( "A. " );

			put_text( tod_month_text3[tempDate.month] );
			*put_ptr++ = '-';
			put_2dig( tempDate.date, ZBLANK_NO );
			put_text( "-20" );
			put_2dig( tempDate.year, ZBLANK_NO );

			*put_ptr++ = ' ';
			put_tod_hh_mm_ss_9dig( tempTime.hour, tempTime.min, tempTime.sec );

			put_ptr = startPtr + 30;
			put_text( "*NOW*" );

			logIndex = 0;			//  reset the log index as we move to the next substate
			report.subState++;
			break;

		case 4:
			// B. DEC-13-2012 11:19:45A  E-10  312 F
			*put_ptr++ = 'B' + logIndex;
         put_text( ". " );

			if ( stats3.err_log[logIndex].cdate == 0 )
			{
				//  This slot empty -- does not hold an error yet
				put_text( "---- Empty ----" );
			}
			else
			{
				conv_cdate_to_ymd( stats3.err_log[logIndex].cdate, &tempDate );
				conv_ctime_to_hms( stats3.err_log[logIndex].ctime, &tempTime );

				put_text( tod_month_text3[tempDate.month] );
				*put_ptr++ = '-';
				put_2dig( tempDate.date, ZBLANK_NO );
				put_text( "-20" );
				put_2dig( tempDate.year, ZBLANK_NO );

				*put_ptr++ = ' ';
				put_tod_hh_mm_ss_9dig( tempTime.hour, tempTime.min, tempTime.sec );

				put_text( "   " );
				
				//  Codes 1..99 are Error Codes. (Code 0 is "no error" -- previous error vanished.)
				if ( stats3.err_log[logIndex].code <= 99 )
				{
					// >>> Log Msgs: GLOBAL VARIABLES BOTH DIRECTIONS!  We should improve this!

					// Left / Right vat indicator (space if global error):
					if ( stats3.err_log[logIndex].left_right == 'L' )
						put_text( "L: " );
               else if ( stats3.err_log[logIndex].left_right == 'R' )
               	put_text( "R: " );
               else
               	put_text( "   " );
					
					aio_log_x_code = stats3.err_log[logIndex].code;
					aio_log_x_subcode1 = stats3.err_log[logIndex].letter;
					aio_log_x_subcode2 = stats3.err_log[logIndex].data;
					aio_log_x_deg_symbol = ' ';
					aio_get_log_x_err_code_msgs_1_to_3();

					put_ptr = startPtr + 30;				//  Note: "get msg" routine messes up put_ptr...
					memcpy( put_ptr, aio_log_x_msg1, 8 );
					put_ptr += 8;

					if ( aio_log_x_msg2[0] != NUL )
					{
						*put_ptr++ = ' ';
						memcpy( put_ptr, aio_log_x_msg2, 8 );
						put_ptr += 8;
					}

					if ( aio_log_x_msg3[0] != NUL )
					{
						*put_ptr++ = ' ';
						memcpy( put_ptr, aio_log_x_msg3, 8 );
						put_ptr += 8;
					}
				}
				else
				{
					put_text( "E-" );
					put_xdig( stats3.err_log[logIndex].code );
					*put_ptr = '-';
					put_xdig( stats3.err_log[logIndex].letter );
					*put_ptr = '-';
					put_xdig( stats3.err_log[logIndex].data );
				}
         }

			//  Advance to next item: same substep/next product? else on to next substep
			if ( logIndex < MAX_ERR_LOG_INDEX )
			{
				logIndex++;	//  Stay on same step, next product, for next time here
			}
			else
			{						//  Done with Daily Stats section -- move on to the next section
				report.extraCrLfCount = 1;
				report.subState = rss_THIS_STATE_DONE;
			}
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}
}



//  w r i t e N e x t F o o t e r I t e m
//  Writes the next line of header information at the current put_ptr location.
//  Advances report.subState to the next appropriate item, or sets it to rss_DONE after writing
//  the last item for this content section.
static void writeNextFooterItem( void )
{
	if ( report.subState == rss_INIT )
	{
		report.subState = 1;
	}

	switch ( report.subState )
	{
		case 1:
			put_text( "******  - E N D -  ******" );
			report.extraCrLfCount = 2;
			report.subState = rss_THIS_STATE_DONE;
			break;

		default:		//  invalid
			report.subState = rss_THIS_STATE_DONE;
	}

}




// =================================================================================================
//
//            O N L Y   D O C U M E N T A T I O N   B E L O W   T H I S   L I N E !
//
//       N O   C O D E   O R   D E C L A R A T I O N S   B E Y O N D   T H I S   P O I N T !
//
// =================================================================================================

