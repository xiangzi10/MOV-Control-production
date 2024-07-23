/* *********************************************************************** */
/*                                                                         */
/*                              D C P r o g . C                            */
/*                                                                         */
/*  This file provides "Data Comm Program" (configuration) mode.           */
/* *********************************************************************** */

#define  FILE_DcProg_c


#include "MyDefs.h"
#include "Display_public.h"
#include "SysParms.h"    /*  System settings  */

#include "Products.h"    /*  Product record definitions -- for total init  */

#include "Stats.h"       /*  user init count  */


#include "KeyInp.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */
#include "Put.h"
#include "Display.h"
#include "Misc.h"
#include "DataEntr.h"     /*  Data entry routines...  */

#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "CookMode.h"

#include "api_fs_err.h"

#include "dlDataLogContent.h"

// #include "rp_ReportIo.h"
//#include "mb_ModBusIo.h"

#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "dataLog.h"
#include "repReport.h"
#include "ActivityLog.h"
#include "Msgs.h"

#include "Rs232_public.h"

#include "DcProg.h"
#include "HPInfoMode.h"

/*  E X T E R N A L   V A R I A B L E S  */


/*  E X T E R N A L   R O U T I N E S   */



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

/*   S o n g s    */
extern const song_type  general_exit_song[];
extern const song_type  menu_exit_song[];
extern const song_type  auto_exit_warning_song[];
extern const song_type  user_defined_tone_vol_sample_song[];
extern const song_type  medium_beep_song[];
extern const song_type  cancel_song[];

/*   T e x t   */
extern const char lcoded_yes_text4[MAX_LCODE+1][5];    /*  "YES ", "OUI ", "YA  ", etc  */
extern const char lcoded_no_text4[MAX_LCODE+1][5];     /*  "NO  ", "NON ", "NEIN", etc  */

extern const char lcoded_on_text4[MAX_LCODE+1][5];     /*  "ON  ", "ON  ", "ON  ", etc  */
extern const char lcoded_off_text4[MAX_LCODE+1][5];    /*  "OFF ", "OFF ", "OFF ", etc  */

/*   M e s s a g e s   */
extern const char dc_prog_password_msg[];

extern const char dc_prog_mode_intro_msg[];

extern const char dc_dataLogOutput_msg[];
extern const char dc_using_rs485_msg[];
extern const char dc_my_ctrl_posn_id_msg[];
extern const char dc_my_alt_device_id_msg[];
extern const char dc_dataLoggingEnabled_msg[];
extern const char dc_datalog_content_msg[];
extern const char dc_datalog_trigger_msg[];
extern const char dc_datalog_period_msg[];

extern const char dc_com_stats_msg[];
extern const char dc_autoMondayReport_msg[];
extern const char dc_removeUSB_msg[];
extern const char dc_ok_to_remove_usb_msg[];
extern const char dc_enableLonWorks_msg[];
extern const char please_wait_msg[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */






/*   V A R I A B L E   D E C L A R A T I O N S    */


/* -------------------  " L o c a l "   V a r i a b l e s  -------------------- */
/* These variablesa are declared static to hide them from other routines,    */
/* and to let us use simple names without fear of conflict from other routines. */


static uint8_t		reportType;						//  What type of report to print (to USB drive or 232 port).
static uint16_t 	requestedEventsCount;		//  How many activity log events to report


/*  p r o g _ t r a v e l _ c o d e :
*  When the current step is done, handler assigns a value to "travel_code" to indicate where we need to go next 
*  (fwd, backward, etc.).  The "dispatcher" code can then analyze the travel code and set the new "prog_step"
*  value appropriately.  Note that "stepping forward", for example, doesn't necessarily mean simply increment the
*  prog_step variable from i to i+1:  if doing multiple interval product programming, we might be stepping from the
*  last parameter on the current interval to the first parameter of the next interval, which could mean changing
*  prog_step from 7 back to 4, while incrementing the interval number.
*
*  For example, if the user has programmed the time setting, and then presses the BACK button, the step handler will
*  set prog_substep = THIS_STEP_DONE, and will set travel_code = STEP_BACK.  The dispatcher code at the bottom of the
*  do_prog_user_io routine will then decide what the "previous" step is and set the prog_step appropriately:
*  if we are on a single-interval product, then the step before "time" is probably the "enter product name" step.  
*  However, if we are on the "time" setting of intvl #2 (mult. intvl prod), then the previous step is probably to 
*  circle back around to the LAST step of intvl #1.
*
*  This travel code is also be set by the "menu" system.  If the user presses [*] to call up the "options" menu, 
*  then chooses the "SELECT PRODUCT" option, the menu handling code will set prog_substep = THIS_STEP_DONE to finish
*  the current step, and set travel_code = GO_SELECT_PRODUCT (locally defined).  The dispatcher code will handle the rest.
*  */

/* ................  d e f i n e d   i n   p r o g . h  ................
     uint8_t  prog_travel_code;   

     #define  STEP_FWD        1         / *  Advance to the "next" step  * /
     #define  STEP_BACK       2         / *  Backup to the "previous" step * /
     #define  EXIT_THIS_MODE  3
   ................................................................... */



/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */

#define DL_PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT



#define PROG_COMM_SAVE_DELAY (3*16)


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( DlProg_Code )

// #pragma function=banked

//---------------------------------------------------------------------------------------
//  s e l e c t _ c o m m _ i n t e r f a c e
//
//  Lets the user select a communications interface: RS232, MEMORY CARD, or HPNET
//---------------------------------------------------------------------------------------

void select_comm_interface( void )
{
}

//---------------------------------------------------------------------------------------
//  s e l e c t D a t a L o g O u t p u t
//
//  Lets the user select where the data is output to:  USB or RS232.
//---------------------------------------------------------------------------------------

void selectDataLogOutput( void ) // select output to:
{
	//  I n i t ?
	if (prog_substep == 0)
	{
		//  Reset the id msg stuff
		prog_id_msg_step = 0;

		//  init the data entry parameters
		de_data_entry_step = de_INIT;
		de_orig_data_value = sys2.dataLogOutputTo;

		//  Advance past the "init" step
		prog_substep++;
	}

	//  NOTE: The main loop takes care of monitoring sys2.comm_interface and 
	//  automatically activating or deactivating communications as needed.  If changing
	//  from Memory Card to RS232, for example, the main loop code will ask the
	//  Memory Card interface to shut down, and will wait for it to close files, etc.,
	//  and deactivate itself before the RS232 interface is activated.
	//
	//  All we need to do here is let the user select an interface option, then update
	//  the value in sys2.comm_interface.

	//  User selects option with Left or Right arrow buttons
	de_default_value = default_dataLogOutputTo;
	de_high_limit = dlout_MAX_VALUE;
	de_low_limit = 0;

	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Data Entry handles left/right arrows for option selection.
		//  Main DC Prog block below handles lighting Up/Down/X navigation leds.

		//  Display the ID message sequence and the present Comm Interface setting
		disp_prog_step_id( dc_dataLogOutput_msg, 8 );

		put_ptr = &main_disp.digit[8];
		put_text( dataLogOutputTo_TextPtrs[de_data_entry_value] );
	}

	//  New value entered yet?
	if ( de_got_new_value ) 
	{
		sys2.dataLogOutputTo = (DataLogOutputTo)de_data_entry_value;
		finish_sys2_edit_and_save( PROG_COMM_SAVE_DELAY );   //  new checkvalue; ee save; etc

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}

	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY )
			prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY )
			prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
}


//-----------------------------------------------------------------------------------------------------------
// selectDataLogContent:  Choose Activity Log or Lab Data.
//-----------------------------------------------------------------------------------------------------------

static void selectDataLogContent( void )
{
	//  I n i t ?
	if (prog_substep == 0) 
	{
		//  Reset the id msg stuff 
		prog_id_msg_step = 0;
		//  Init the data entry stuff
		de_data_entry_step = de_INIT;
		de_orig_data_value = sys2.dataLogContent;

		//  Advance past the "init" step 
		prog_substep++;
	}

	de_default_value = default_dataLogContent;
	de_high_limit = dlc_MAX_PROG_VALUE;
	de_low_limit = 0;

	//  User selects option with Left or Right arrow buttons
	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Data Entry handles left/right arrows for option selection, or number btn leds for keypad entry.
		//  Main DC Prog block below handles lighting Up/Down/X navigation leds.

		//  Display the ID message and the current setting 
		//  Display the ID message sequence in first 8 digits
		disp_prog_step_id( dc_datalog_content_msg, 8 );

		//  Display the data log format setting  (typ "1=XXXXX", "2=YYYYY", etc.)
		put_ptr = &main_disp.digit[8];
		put_text( dataLogContent_TextPtrs[de_data_entry_value] );
	}
     

	//  N e w   V a l u e ?
	//  If the original value has been edited, grab the new value as soon as possible and update the 
	//  "sys" system settings record.  This assures that we have applied the changes to the setting,
	//  so that they will be saved if an automatic timeout exit occurs.
	if ( de_got_new_value ) 
   {
		sys2.dataLogContent = (DataLogContent)de_data_entry_value;

      finish_sys2_edit_and_save( PROG_COMM_SAVE_DELAY );   //  new checkvalue; ee save; etc

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;

		//  If we just edited the DataLog Trigger or Period value, reset the trigger variables
//		if ( (com_parm == 'T') || (com_parm == 'S' ) )  >>> old code cjv.  
//			dl_reset_datalog_triggers();
		//  NOTE: Main Loop takes care of automatically activating/deactivating datalog
		//  if we change between "OFF" setting and any non-Off setting.
	}
     
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
}




/*-----------------------------------------------------------------------------
*  s h o w _ c o m _ s t a t s
*
*-----------------------------------------------------------------------------*/

// >>> Set up for USB for now.  cjv.
// >>> Add in check for RS232 or make seperate function for RS232 stats.  cjv.

uint16_t* const com_count_ptr[8] =
{ 
	0, 
	&rs232Stats.txCharCount, 
	&rs232Stats.txLineCount,
	&rs232Stats.rxCharCount, 
	&rs232Stats.rxLineCount,
	&rs232Stats.rxUartOverrunCount,
	&rs232Stats.rxUartFramingErrorCount, 
	&rs232Stats.rxUartNoiseFlagCount
};

//static void show_com_stats( void )
void dcShowRs232ComStats( void )
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		//  reset the id message display
		prog_id_msg_step = 0;
		
		//  Start out on the "ID" step...
		prog_substep = 8;
	}

	//  D I S P L A Y S 
	if (need_disp_update)
	{
		//  Light the option select buttons
		BIT_SET( number_btn_leds,N1_BTN_LED+N2_BTN_LED+N3_BTN_LED+N4_BTN_LED+N5_BTN_LED+N6_BTN_LED+N7_BTN_LED );

		//  Main DC Prog block below handles lighting Up/Down/X navigation leds.
		if ( prog_substep >= 8 )
		{
			//  Display step id
			disp_prog_step_id( dc_com_stats_msg, 8 );
		}

		else {               
			//  User has pressed a button to view a com count... 

			//  Display the appropriate count id and value.
			put_ptr = &main_disp.digit[0];
			switch ( prog_substep )
			{
			case 1:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N1_BTN_LED );
				put_text( "BYTES SENT" );
				break;
			case 2:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N2_BTN_LED );
				put_text( "LINES SENT" );
				break;
			case 3:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N3_BTN_LED );
				put_text( "BYTES RCVD" );
				break;
			case 4:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N4_BTN_LED );
				put_text( "LINES RCVD" );
				break;
			case 5:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N5_BTN_LED );
				put_text( "OVERRUNS" );
				break;
			case 6:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N6_BTN_LED );
				put_text( "FRAME ERRS" );
				break;
			default:  // case 7:
				if ( blink_tmr & BLINK_2HZ )
				BIT_CLEAR( number_btn_leds, N7_BTN_LED );
				put_text( "NOISE ERRS" );
			}

			//  Display the count value -- up to 65535.
			put_ptr = &main_disp.digit[11];
			put_5dig( *(com_count_ptr[prog_substep]), ZBLANK_YES );
		}
	}

	//  K E Y   H A N D L E R
	//  Note: new_key is reset to 0 below -- no keys passed on by this routine
	switch ( new_key )
	{
	case 0:
		/* no key pressed... */
		break;

	case NUMBER_1_KEY:
	case NUMBER_2_KEY:
	case NUMBER_3_KEY:
	case NUMBER_4_KEY:
	case NUMBER_5_KEY:
	case NUMBER_6_KEY:
	case NUMBER_7_KEY:	
		//  Go to the matching comm stat display substep (key 1 = sub 1, key 2 = sub 2, etc.
		prog_substep = new_key - NUMBER_1_KEY + 1;
		//  Reset the ID message display, for when we eventually return to it
		prog_id_msg_step = 0;
		new_key = 0;
		break;               
	}
} 


/*-----------------------------------------------------------------------------
 *  s h o w _ c o m m _ o f f _ s t a t u s
 *
 *-----------------------------------------------------------------------------*/
/* >>> put back in with comms.  cjv.
static void show_comm_off_status( void )
     {
     //  I n i t ?
     if (prog_substep == 0)    
          {
          // reset the message display
          prog_id_msg_step = 0;
          
          prog_tmr = 0;
          prog_substep++;
          }

     //  D I S P L A Y S
     if ( need_disp_update )
          {
          if ( prog_tmr == 0 ) prog_tmr = 64;     //  4 second display sequence

          //  >>> This displays only the Prog Step number.  Fine for INFO mode, 
          //  but not really correct for how we do Program Modes (i.e. should be "DC-8", etc.)
          disp_info_step_id();
          
          if ( prog_tmr > 36 )
               put_text( " DATA  COMM" );
          else if ( (prog_tmr < 32) && (prog_tmr > 4) )
               put_text( " COM IS OFF" );
          }

     //  K E Y   H A N D L E R
     //  No local key functions -- All keys passed back to main block for navigation.

     }
*/

//-------------------------------------------------------------------------------------------------
//  s h o w T r y i n g T o O p e n F i l e
//
//  User IO for the screen that reports the status when trying to open a file.  If the file
//  opens normally, this screen will be very brief.  If we cannot open the file for some reason,
//  we will display an error message here.  This only handles lines 2 and 3 of the display.
//  Handles key presses where appropriate.
//
//  NOTE: If we can't open a file because there is no USB drive, that situation is handled
//  else where -- by transitioning to the "NO DRIVE" screen.  This screen handles situations
//  where the USB drive is present and ready to use, but the file system will not let us open
//  a file.
//-------------------------------------------------------------------------------------------------
static void showTryingToOpenFile( void )
{
	//  D i s p l a y s
	if ( need_disp_update )
	{
		put_ptr = &main_disp.digit[0];
		disp_info_step_id();
		put_text( "REPORTS" );
		
		if ( blink_tmr & BLINK_2SEC )
		{
			put_ptr = &main_disp.digit[8];
			switch ( dataLogInfo.outputStatus )
			{
				case dlos_NO_DRIVE:
					put_text( "NO DRIVE" );		//  (this *should* be handled elsewhere)
					break;

				case dlos_OPENING_FILE:
					put_text( "Opening" );
					break;

				case dlos_CANT_OPEN_FILE:
					put_text( "CantOpen" );
					break;

				case dlos_FILE_ERROR:
					put_text( "File Err" );
					break;

				default:		//  Invalid/Unhandled Output State?
					put_text( "DLOS=" );
					put_xdig( dataLogInfo.outputStatus );
					break;
			}
		}
		else
		{	
			put_ptr = &main_disp.digit[10];
			put_text( "H-" );			//  "h" for "HCC" -- Don't want this to look like an Error Code
			put_2dig( dataLogInfo.hccFileResult, ZBLANK_NO );
		}
/*
		if ( dataLogInfo.usbManualReportOverride == TRUE )
		{
			//  'X' button can be used to cancel the print operation and exit
			BIT_SET( ActionBtnLeds, A6_BTN_LED );
			dmSetPrintPtr( &dmDisp[2], dm_MAX_COL-1 );
			dmPrintTextRight( sX_CANCEL );
      }
*/
	}

/*	
	//  K e y   H a n d l e r
	switch ( NewKey )
	{
		case 0:
			//  No key pressed...
			break;

		case ACTION_6_KEY:        //  Toggle report generator on/off
			//  If already printing -- cancel rest of report
			if ( dataLogInfo.usbManualReportOverride == TRUE )
			{
				start_song( cancel_song );
				dlCancelUsbReport();
			}
			NewKey = 0;
			break;

	//  Else some other key?  Might be "global" key (FWD, BACK, TEMP, etc)
	//  Pass NewKey back to Prog main loop to see if it knows what to do...

	}  // end of switch statement
*/
}


//-----------------------------------------------------------------------------------------------------------
// Report printing status functions:
//-----------------------------------------------------------------------------------------------------------

enum
{
	REPORT_SUMMARY = 0,
	REPORT_ALOG
};	


static void showReportIsPrinting( uint8_t report )
{
	//  D i s p l a y s
	if ( need_disp_update )
	{
		// Light led for button that when pressed displays current data being 'printed'. 
		BIT_SET( number_btn_leds, N10_BTN_LED );		
		// The right side 'X' button (Timer2) can be used to cancel report.
		misc_leds |= (RIGHT_TMR2_BTN_LED | RIGHT_X_LED);
		
		//  Press last product button to see the data being sent to the buffer
		if ( key_is_pressed(NUMBER_10_KEY) ) 
		{
			memmove( &main_disp.digit[0], &dataLogInfo.snapshotText16[0], 16);
		}
		else
		{
			put_ptr = &main_disp.digit[0];
			put_text( "PRINTING" );		
			
			if (report == REPORT_SUMMARY) 
			{	
				put_ptr = &main_disp.digit[8];
				put_text( "REP" );
				// Show number of lines.
				put_ptr = &main_disp.digit[12];
				put_4dig(dataLogInfo.textItemCount, ZBLANK_YES);

			}
			else // Activity Log Report.
			{
				put_ptr = &main_disp.digit[8];
				put_text( "LOG" );
				// Show remaining items to print.
				put_ptr = &main_disp.digit[12];
				put_4dig(alogUnreportedEventsCount, ZBLANK_YES);
			}
		}
	}

	//  K e y   H a n d l e r
	switch ( new_key )
	{
		case 0:
			//  No key pressed...
			break;

		case RIGHT_X_KEY:        //  Toggle report generator on/off
			//  Already printing -- cancel rest of report
			dlCancelCurrentOutputReport();
			new_key = 0;
			break;

		// Press and hold this key to see data being transferred.
		case NUMBER_10_KEY:
			new_key = 0;
			break;

	//  Else some other key?  Might be "global" key (FWD, BACK, TEMP, etc)
	//  Pass NewKey back to Prog main loop to see if it knows what to do...

	}  // end of switch statement
}	

static void showDataLogIsOff( void )
{
	//  D i s p l a y s
	if ( need_disp_update )
	{
		put_ptr = &main_disp.digit[0];
		disp_info_step_id();
		put_text( "REPORTS" );
		put_ptr = &main_disp.digit[8];
		put_text( "DLOG OFF" );
	}	

	//  K E Y   H A N D L E R
	//  No keys handled locally -- all keys passed back to caller
}	

/*	-----------------------------------------------------------------------------
 * Display USB errors in right display.
 * -----------------------------------------------------------------------------	*/

static void putUSBErrorsInRightDisplay ( uint8_t	usbDriveHccResult )
{
	if ( blink_tmr & BLINK_2SEC )
	{
		put_ptr = &main_disp.digit[8];
		if ( usbDriveHccResult == F_ERR_CARDREMOVED ) put_text( "NO DRIVE" );
		else put_text( "USBFAULT" ); 
	}
	else
	{	
		put_ptr = &main_disp.digit[10];
		put_text( "H-" );			//  "h" for "HCC" -- Don't want this to look like an Error Code
		put_2dig( usbDriveHccResult, ZBLANK_NO );
	}	
}	

//-------------------------------------------------------------------------------------------------
//  s h o w D r i v e N o t R e a d y
//
//  data log output is set for USB, but USB drive is not present or is not ready.
//  No keys are handled here.
//-------------------------------------------------------------------------------------------------
static void showDriveNotReady( uint8_t	usbDriveHccResult )
{
	//  D I S P L A Y S
	if ( need_disp_update )
	{
		put_ptr = &main_disp.digit[0];
		disp_info_step_id();
		put_text( "REPORT" );
		
		putUSBErrorsInRightDisplay( usbDriveHccResult );
	}

	//  K E Y   H A N D L E R
	//  No keys handled locally -- all keys passed back to caller

}

//-------------------------------------------------------------------------------------------------
//  o f f e r P r i n t R e p o r t O p t i o n s
//
//  User IO for the "Report" menu screen, which offers the user the opportunity to print a report
//  to the currently open data log output.  This only handles lines 2 and 3 of the screen.
//-------------------------------------------------------------------------------------------------
void offerPrintReportOptions( int printToOption )
{
	if ( need_disp_update )
	{
		//  Display the ID message at the left
		disp_info_step_id();
		
		if ( prog_tmr == 0 ) prog_tmr = 3*16+4;
		if ( prog_tmr > 1.5*16+4 ) put_text( "REPORT" );
		else if ( prog_tmr > 4 ) put_text( repReportTypeText7[reportType] );
		
		put_ptr = &main_disp.digit[8];
		put_text( "PRINT" );
		//  Can use Left Timer1 to select what we include in report
		BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
		//  Blink the LED over the TIMER (print) button
		if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
	}	

	//  K e y   H a n d l e r
	switch ( new_key )
	{
	case 0:
		//  No key pressed... 
		break;

	case LEFT_TMR1_KEY:
		if ( ++reportType > rt_MAX_REPORT_TYPE ) reportType = rt_REPORT_NORMAL;
		prog_tmr = 1.5*16+4;
		new_key = 0;
		break;

	case RIGHT_TMR1_KEY:        //  Start printing report
		start_song( medium_beep_song );

		// Get number of events to report.  This number could change to a user setting in the future.
		// requestedEventsCount = alogTotalEventsCount;
		requestedEventsCount = ALOG_NUM_EE_RECS;
		
		if ( printToOption == PRINT_REPORT_TO_USB )
			dlPrintReportToUsb( reportType, requestedEventsCount );
		else
			dlPrintReportToCurrentOutput( reportType, requestedEventsCount );
		
		//  Start the report -- self-running state machine.  When report is done, it will hit IDLE...
		//  Code in report io module will automatically restore previous data comm mode
		new_key = 0;
		break;
	}	
}	

//-----------------------------------------------------------------------------------------------------------
//  d o _ i n f o _ m o d e _ r e p o r t _ u s e r _ i o
//
//  This routine lets the user generate reports
//-----------------------------------------------------------------------------------------------------------

DataLogReportStatus do_info_mode_report_user_io( int printToOption )
{
	DataLogReportStatus reportStatus;

	//  substeps for this routine
//	#define REPORT_INTRO     1		//  Show "<-Select" briefly and identify report select button
	#define REPORT_NORMAL    1		//  Normal displays
	#define REPORT_COMPLETED 2		//  "complete" message, then return to main menu
	#define REPORT_CANCELED  3		//  Brief "canceled" display if user stopped it

//	#define REPORT_INTRO_16THS  (32)
	#define REPORT_INIT_16THS (52)
	#define REPORT_COMPLETED_16THS  (32)
	#define REPORT_CANCELED_16THS  (32)
	
	//  I n i t ?
	if (prog_substep == 0)
	{

// >>> Need a check here for already printing. cjv.
// >>> Maybe call dlGetReportStatus first thing before this code.		

		//  Reset the id msg stuff
		prog_id_msg_step = 0;
		prog_tmr = REPORT_INIT_16THS;		
		dlResetReportStatus();			//  Clear out any old completed/canceled flags.
		prog_substep = REPORT_NORMAL;	//  Advance past the "init" step.
		// NOTE:  Code below will switch over to printing display if already printing.
	}

	//  Get the current "report status" from the datalogging system.
	//  i.e. Is report already being printed (filed).
	reportStatus = dlGetReportStatus();

	//  "Completed" and "Canceled" statuses are returned ONE TIME ONLY -- must capture here.
	if ( reportStatus == dlrs_REPORT_COMPLETED )
	{
		start_song( medium_beep_song );
		prog_substep = REPORT_COMPLETED;
		prog_tmr = REPORT_COMPLETED_16THS;
	}
	else if ( reportStatus == dlrs_REPORT_CANCELED )
	{
		start_song( cancel_song );
		prog_substep = REPORT_CANCELED;
		prog_tmr = REPORT_CANCELED_16THS;
	}

	//  Just completed or canceled a report?
	//  (There is a REMOTE chance these could be reports that were sent to RS-232...)
	if ( prog_substep == REPORT_COMPLETED )
	{
		if ( need_disp_update )
		{
			put_ptr = &main_disp.digit[0];
			put_text( "*REPORT*" );
			put_ptr = &main_disp.digit[8];
			put_text( "* DONE *" );
		}
		// If done showing message
		if ( prog_tmr == 0 )
		{
			// If USB is output and it is ready, move on to the unmount step.
			if ((dataLogInfo.outputTo == dlout_USB_FILE) && (dataLogInfo.usbDriveReady))
			{
				prog_substep = THIS_STEP_DONE;
				prog_travel_code = STEP_FWD; 
			}
			// else RS232 is output, return to normal "print" step.
			else prog_substep = REPORT_NORMAL;
		}
	}
	else if ( prog_substep == REPORT_CANCELED )
	{
		if ( need_disp_update )
		{
			put_ptr = &main_disp.digit[0];
			put_text( "*REPORT*" );
			put_ptr = &main_disp.digit[8];
			put_text( "CANCELED" );
		}
		if ( prog_tmr == 0 )
		{
			prog_substep = REPORT_NORMAL;
		}
	}
	//  If drive is ready but we can't open file, display the file error code.
	//  (This "opening" display may pop up very briefly even under normal operation)
	else if ( dataLogInfo.state == dls_OPENING )
	{
		showTryingToOpenFile();
	} 
	//  Else show in-progress Summary Report and Activity Log status ONLY if printing to USB!
	//  If regular datalog is set for RS-232, for example, don't show activity going there.
	else if ( reportStatus == dlrs_PRINTING_SUMMARY_REPORT )
	{
		showReportIsPrinting(REPORT_SUMMARY);
	}

	else if ( reportStatus == dlrs_PRINTING_ACTIVITY_LOG )
	{
		showReportIsPrinting(REPORT_ALOG);
	}

	// Check for USB drive availability:
	else if ((dataLogInfo.outputTo == dlout_USB_FILE) && (dataLogInfo.usbDriveReady == FALSE))
	{
		showDriveNotReady(dataLogInfo.usbDriveHccResult);	
	}	

	//  Else offer "Print Report" options to user.
	else
	{
		offerPrintReportOptions( printToOption );
	}	

	return reportStatus;
}

/*-----------------------------------------------------------------------------
 * handleUSBUnmount - Offer to unmount USB if present; otherwise, skip to 
 * next step.
 *-----------------------------------------------------------------------------*/

void handleUSBUnmount( void )
{
#define USB_MAIN 					1
#define USB_REMOVE 				2	
#define USB_ERROR_OR_NO_DRIVE	3
	
	//  I n i t ?
	if (prog_substep == 0)
	{
		//  reset the id message display
		prog_id_msg_step = 0;
		reset_all_msg_disp();
		
		if ( dataLogInfo.usbDriveReady == FALSE )
		{
			//  If drive now missing ==> "no drive" (check this first!)
			prog_substep = USB_ERROR_OR_NO_DRIVE;
		}
		else prog_substep = USB_MAIN;
	}
	
	switch (prog_substep)
	{
	// Main display.
	// "Remove" with blinking left timer 2 led.
	case USB_MAIN:
		
		if ( need_disp_update )
		{
			//  Display the ID message at the left
			if ( prog_mode_active == TWO_BTN_INFO_MODE ) 
         {
				disp_info_step_id();
				disp_msg( dc_removeUSB_msg, &main_disp.digit[2], 6 );
			}
			else 
			{
				//  Display the ID message sequence and the present Comm Interface setting
				disp_prog_step_id( dc_removeUSB_msg, 8 );
			}	
				
			//  Time to repeat message?
			if ( msg_is_done() )
			{	
				reset_all_msg_disp();
			}	
			put_ptr = &main_disp.digit[8];
			put_text( "REMOVE" );
			
			//  Blink the LED over the TIMER (remove usb) button
			if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );		
		}

		//  K e y   H a n d l e r
		switch ( new_key )
		{
		case 0:
			//  No key pressed... 
			break;

		case RIGHT_TMR1_KEY:
			start_song( medium_beep_song );
      	alog_add_to_activity_log( 0, LOG_USB_DRIVE, usb_UNMOUNT_REQ, 0 );
			dlActivateUsbUnmount();
			prog_substep = USB_REMOVE;
			prog_tmr = 32;			//  "Please Wait" for at least two full seconds.
			new_key = 0;
			break;
		}
		break;
		
	// Remove drive display.
	// "Please", "Wait"... (then after 2 seconds)
	// "OK TO" "REMOVE".
	case USB_REMOVE:

		if ( need_disp_update )
		{
			if ( (dataLogInfo.usbOkToRemove == TRUE) && (prog_tmr == 0) )
			{
				disp_msg( dc_ok_to_remove_usb_msg, &main_disp.digit[0], 8 );
				
				// Display unmount time available (counting down in seconds).
				put_ptr = &main_disp.digit[13];
				put_3dig(dataLogInfo.usbUnmountSecs, ZBLANK_YES);
			}
			else
			{	
				disp_msg( please_wait_msg, &main_disp.digit[0], 8 );
				disp_msg( please_wait_msg, &main_disp.digit[8], 8 );
			}
		}
		
		
		//  K e y   H a n d l e r
		switch ( new_key )
		{
		case 0:
			//  No key pressed... 
			break;

		case RIGHT_TMR2_KEY:
			// Cancel unmount which in turn will cause return to main menu below.
			dlCancelUsbUnmount();			// (sets unmount tmr to 0, OkToRemove to FALSE)
			new_key = 0;
			break;
		}


		//  O t h e r   T r a n s i t i o n s ?
		if ( dataLogInfo.usbDriveReady == FALSE )
		{
			//  If drive now missing ==> "no drive" (check this first!)
			prog_substep = USB_ERROR_OR_NO_DRIVE;
		}
		// Time up or user canceled unmount.
		else if ( dataLogInfo.usbUnmountSecs == 0 )
		{
			// Else unmount expired or user canceled ==> back to our main screen
			start_song( cancel_song );
			alog_add_to_activity_log( 0, LOG_USB_DRIVE, usb_UNMOUNT_CANCELED, 0 );
			prog_substep = USB_MAIN;
		}

		break;
		
	// No drive display.
	// "NO DRIVE"  OR if other error "USBFAULT" then "USB H-xx".
	case USB_ERROR_OR_NO_DRIVE:
		
		if ( need_disp_update )
		{
			//  Display the ID message sequence and the present Comm Interface setting
			disp_prog_step_id( dc_removeUSB_msg, 8 );
			putUSBErrorsInRightDisplay( dataLogInfo.usbDriveHccResult );
		}		

		// Exit this step if drive is found or errors go away.
		if ( dataLogInfo.usbDriveReady == TRUE )
		{
			//  Else if drive now present & ready...  back to our main screen
			prog_substep = USB_MAIN;
		}
		break;	
		
	default: prog_substep = 0;		
	}	
}	


/*-----------------------------------------------------------------------------
*  d o _ d c _ p r o g _ m o d e _ u s e r _ i o
*
*  This routine provides data communications (Configuration) mode.
*-----------------------------------------------------------------------------*/

void do_dc_prog_mode_user_io( void )
{
	//  I n i t ?
	if (prog_step == 0) 
	{
		// Move on to the first step (introduction)
		prog_step = 1;
		prog_substep = 0;
		// The report type can be changed in this function by offerPrintReportOptions().
		// Once changed it stays on the new value until code exits and reenters do_dc_prog_mode_user_io().
		reportType = rt_REPORT_NORMAL;	// Default starting value.
//		requestedEventsCount = 300;		// >>> Starter value for debugging.  cjv.  tiger uses 5000.
	}

	//  NOTE: Auto-exit disabled for this mode, since we might be trying to
	//  monitor communications activity and auto-exit would be a nuisance.

	//  Global LED handling: Heat Lights, Navigation Buttons
	if ( need_disp_update )
	{
		upd_outps_leds();
		//  Light the "BACK" and "NEXT" arrows...  
		//  We use UP and DOWN buttons to navigate.  Right-side "X" button to exit.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED + RIGHT_TMR2_BTN_LED+RIGHT_X_LED );
	}

	//  First of all, set the "logical step id number" for user display.
	//  For example, the first real parameter step below is on prog_step == 2,
	//  but the user needs to see this as "DC-1", so we'll set prog_id_num = 1.
	//  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)
	prog_id_num = prog_step - 1;       //  prog step 2  ==>  id num 1, etc.

	//  Now call the user-io handler for the current step...
	switch ( prog_step )
	{
		// ------ I N T R O D U C T I O N ------
	case 1:
		do_prog_mode_intro( dc_prog_mode_intro_msg );
		break;

#define DC 1
		//  Steps 2..N+1 are the actual data log prog items DL-1 to DL-N
	case DC+1:
		//  T h i s   i s   k i n d   o f   t r i c k y :
		//  Device ID can change automatically (in main loop) by plugging
		//  this control's AIF connection onto different AIF ports.

		//  If the sys2.com_my_device_id changes while we are on this step,
		//  but we yet haven't tried to enter a new value, then we want to
		//  update the display to show the new value.  We do this by resetting
		//  the data entry routine to start fresh again so it will re-fetch
		//  the "de_orig_value" from the sys2.my_ctrl_posn_id variable.
		if ((prog_substep > 0) && (de_data_entry_step == de_UNCHANGED) &&
				(sys2.my_ctrl_posn_id != de_orig_data_value) )
		{
			prog_substep = 0;   //  restart with the new value
		}     
		// Note:  Set default to 99.  Value is not currently used; but, 
		// must pass value according to function call parameters.
		prog_sys_numeric_byte_var( &sys2.my_ctrl_posn_id, 1, 255, 99,
		dc_my_ctrl_posn_id_msg, 9, 3 );
		break;
		
	case DC+2:
		//  Same deal as above: original value can change while we are
		//  on this step if we get new position info from AIF board.
		if ( (prog_substep > 0) && (de_data_entry_step == de_UNCHANGED)
				&& (sys2.my_alt_device_id != de_orig_data_value) )
		{
			prog_substep = 0;   //  restart with the new value
		}     
		// Note:  Set default to 99.  Value is not currently used; but, 
		// must pass value according to function call parameters.
		prog_sys_numeric_byte_var( &sys2.my_alt_device_id, 1, 255, 99,
											dc_my_alt_device_id_msg, 9, 3 );
		break;
		
	case DC+3:
		prog_sys_list_var( &sys2.dataLoggingEnabled, LIST_NO_YES, default_dataLoggingEnabled, 1,
								 dc_dataLoggingEnabled_msg );
		break;

	case DC+4:     //  Set DataLog Output. 
		selectDataLogOutput();   
		break;

	case DC+5:     //  Set DataLog Content 
		selectDataLogContent();
		break;

	case DC+6:		//  Enable automatic Monday Morning Report?
		prog_sys_misc_option_no_or_yes( misc_AUTO_MONDAY_REPORT, dc_autoMondayReport_msg );
		break;
		
	case DC+7:     //  Set Timed-auto Logging Period
		prog_sys_numeric_byte_var( &sys2.dataLogPeriodSeconds, 1, DATALOG_MAX_PERIOD_SECS,
											default_dataLogPeriodSeconds, dc_datalog_period_msg, 9, 3 );
		break;

	case DC+8:     //  Display/Reset the communications statistics
		dcShowRs232ComStats();
		break;

	case DC+9:
		do_info_mode_report_user_io( PRINT_REPORT_TO_CURRENT_OUTPUT );
		break;

	case DC+10:		//  Offer to remove USB if present.			
		handleUSBUnmount();
		break;

/* >>> Removed for now, causes reset of WDT on larger USB reads.  cjv.				
	case DC+11:		// View USB status.
		prog_substep = showUSBInfo(prog_substep);	
*/
/*				 
				if ( co_active_comm_interface == CI_MEMORY_CARD )
						mc_show_memory_card_status();
					else if ( co_active_comm_interface == CI_MODBUS )
						mb_show_modbus_status();
					else if ( co_active_comm_application == CAPP_REPORT )
						rp_show_report_status( );
					else if ( co_active_comm_application == CAPP_DATALOG )
						dl_show_datalog_comm_status( );
					else show_comm_off_status();
*/
//		break;

	case DC+11:		// Enable/Disable LonWorks.
		prog_sys_misc_option_no_or_yes( misc_MODBUS_COM_ENABLED, dc_enableLonWorks_msg );
		break;

	default:
		//  Else if not "EXIT" code, step is Invalid!
		if ( prog_step != EXIT_PROG_MODE ) prog_step = 0;     
		break;
	}

#define FIRST_DC_PROG_STEP (DC+1)
#define LAST_DC_PROG_STEP  (DC+11)


	//  - - -  N a v i g a t i o n   K e y s ?  - - -
	//  Individual routines above leave navigation keys in the "new_key" variable.
	//  We handle navigation keys, and any other "unhandled key" here.
	if ( new_key == DOWN_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		prog_travel_code = STEP_FWD;
	}

	else if ( new_key == UP_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		prog_travel_code = STEP_BACK;
	}

	else if ( new_key == RIGHT_X_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		prog_travel_code = EXIT_THIS_MODE;
	}

	else if ( new_key != 0 )
	{
		do_bad_key_sound();
	}

	new_key = 0;


	// ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
	//  This code watches for a signal that the current programming step is
	//  done.  When the current step IS done, this code examines the request
	//  in the "travel_code" variable, and decides what the next "prog_step"
	//  value must be in order to meet that request.
	if ( prog_substep == THIS_STEP_DONE )
	{
		if ( prog_travel_code == EXIT_THIS_MODE )
		{    //  EXIT PROG
			prog_step = EXIT_PROG_MODE;
		}

		else if ( prog_travel_code == STEP_BACK )
		{    //  STEP BACK
			if ( prog_step > FIRST_DC_PROG_STEP )
			prog_step--;
			else prog_step = LAST_DC_PROG_STEP;
		}

		else 
		{    //  STEP FWD
			if ( prog_step < LAST_DC_PROG_STEP )
			prog_step++;
			else prog_step = FIRST_DC_PROG_STEP;
		}

		//  Reset the substep...
		prog_substep = 0;

		//  No "prog_step_letter" subordinate parameters in this prog mode...
		prog_step_letter = 0;
	}


	//  E x i t ?   Step == "EXIT"  ==> time to exit Stats mode.
	if ( prog_step == EXIT_PROG_MODE )
	{
		//  Exit from this menu returns to normal operation?
		if ( prog_menu_depth > 0 )
		{
			return_to_previous_prog_mode();
			start_song( menu_exit_song );
		}
		else 
		{  //  Back to normal operation
			prog_mode_active = 0;
			start_song( general_exit_song );
		}
	}
}

//  end of file


