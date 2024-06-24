/* *********************************************************************** */
/*                                                                         */
/*                       H P I n f o M o d e . C                           */
/*                                                                         */
/*  This file supplies the Diagnostic Info display override routines.      */
/* *********************************************************************** */

#define  FILE_HPInfoMode_C

#include <stdio.h>

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"
#include "Products.h"
#include "Defxxxxx.h"

#include "KeyInp.h"
#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "SpkrCtrl.h"
#include "SetPoints.h"

#include "OutpCtrl.h"    /*  Current requested setpoint temperature...  */
#include "HeatCtrl.h"

#include "Misc.h"

#include "Analog.h"      /*  Current temperatures  */
#include "DigInp.h"     /*  Digital Inputs  */
#include "PwrOnOff.h"

//#include "dl_DataLogIo.h"

#include "StatMode.h"

#include "Prog.h"
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.

//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "ActivityLog.h"
#include "ActivityLogIo.h"

#include "tk_TimeKeeper.h"

#include "Stats.h"
#include "Errors.h"
#include "pw_passwords.h"
#include "Msgs.h"
#include "CookMode.h"

#include "om_OilMgmt.h"

// #include "mb_ModBusIo.h"

// #include "rp_ReportIo.h"
#include "repReport.h"

#include "HPInfoMode.h"

#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"

#include "DcProg.h"

#include "api_fat.h" // hcc FAT File System includes

#include "LovBoard.h"
#include "bbbitBangUart.h"
#include "mvcMovCom.h"

/*   V A R I A B L E   D E C L A R A T I O N S    */
void show_mov_com_info( const uint8_t nav_mode );

uint8_t rv_test_step;

typedef struct
{
	char sizeMSB[4];	
	char sizeLSB[5];
	const char * sizeDesignator;
} USBMemory;


/*  E X T E R N A L   R O U T I N E S  */



/*  E X T E R N A L   V A R I A B L E S  */
extern const char hex_char[16];
extern const char tech_movcom_info_msg[];

//extern const char dl_format_text7[DFC_MAX_VALUE+1][8];



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  S o n g s
extern const song_type  general_exit_song[];
extern const song_type  info_mode_entry_song[];
extern const song_type  short_beep_song[];
extern const song_type  medium_beep_song[];

extern const song_type  good_event_song[];

extern const song_type  menu_intro_song[];
extern const song_type  menu_exit_song[];
extern const song_type  menu_choice_song[];

extern const song_type  cancel_song[];

extern const song_type  lower_elements_reminder_song[];


//  T e x t
extern const char lcoded_yes_text4[MAX_LCODE+1][5];
extern const char lcoded_no_text4[MAX_LCODE+1][5];
extern const char lcoded_left_text2[MAX_LCODE+1][3];
extern const char lcoded_right_text2[MAX_LCODE+1][3];

//  M e s s a g e s 
extern const char use_panel_lights_msg[];    //  Selector valve diagnostic mode

extern const char mcinfo_e_log_intro_msg[];

extern const char mcinfo_last_load_xx_intro_msg[];
extern const char mcinfo_last_load_product_msg[];
extern const char mcinfo_last_load_started_msg[];
extern const char mcinfo_last_load_actual_time_msg[];
extern const char mcinfo_last_load_prog_time_msg[];
extern const char mcinfo_last_load_max_temp_msg[];
extern const char mcinfo_last_load_min_temp_msg[];
extern const char mcinfo_last_load_average_temp_msg[];
extern const char mcinfo_last_load_heat_on_msg[];
extern const char mcinfo_last_load_ready_msg[];

extern const char mcinfo_volume_label_msg[];

extern const char show_lonworks_info_msg[];
extern const char showUSBMemory_msg[];

extern const char stats_error_log_msg[];

extern const char tech_ad_ch_x_msg[];
extern const char tech_dig_inputs_msg[];
extern const char tech_heat_outputs_test_msg[];
extern const char tech_aif_info_msg[];

extern const char stats_last_load_msg[];

extern const char stats_daily_stats_msg[];

extern const char stats_review_usage_msg[];
extern const char stats_reset_usage_pwd_msg[];
extern const char stats_usage_was_reset_msg[];

extern const char canceled_msg[];

extern const char heating_elements_must_be_down_msg[];


// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */





/*  Other information variables  */




/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 


/*   S o n g s    */


/*   T e x t  (language coded text)   */


/*   M e s s a g e s   */


/*   O p t i o n s   M e n u   M e s s a g e s     */



// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */





/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( TwoBtnInfoMode_Code )

// #pragma function=banked


/*---------------------------------------------------------------------------------------------------------------
*  d o _ i n f o _ m o d e _ i n t r o
*
*  This routine displays the entry message for Info Mode, then moves on to the next step by setting
*  "prog_substep" = THIS_STEP_DONE, and setting "prog_travel_code" = STEP_FWD.
*--------------------------------------------------------------------------------------------------------------- */

static void do_two_btn_info_mode_intro( void )

{
	/*  I n i t ?  */
	if (prog_substep == 0)
	{
		/*  move on to the first substep  */
		prog_substep++;
		/*  We'll display "INFO MODE" for minimum of 2 seconds  */
		prog_tmr = 24;      // 1.5 seconds
	}          

	/*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
	 *         We only need to turn on whatever leds/dec pts we actively want on.  */

	/*  Substep 1:  Display " * INFO MODE * "  */
	if ( prog_substep == 1 )
	{
		//  D o n e   w i t h   t h i s   s t e p ? 
		//  Is the message done?  If so, this intro step is done -- unless user is STILL holding
		//  in both the INFO key and the PROG key.  We stay in this step indefinitely until the user
		//  releases one or the other.  This is how we keep from immediately exiting again based on
		//  the "INFO+PROG pressed simultaneously" condition (checked at info_mode main block below).
		if ( need_disp_update )
		{
			put_ptr = &main_disp.digit[1];
			// put_text( "*INFO*  *MODE*" );          
			put_text( " *HP*   *INFO*" );     //  Henny Penny info mode
		}
		if ( prog_tmr == 0 )
		{
			//  Advance to "brief blank period"
			prog_substep++;
			prog_tmr = 4;
		}
	}
	else 
	{
		//  else brief blank period for substep 2... no displays to update -- just exit when timer expires.
		if ( prog_tmr == 0 )
		{
			prog_substep = THIS_STEP_DONE;
			prog_travel_code = STEP_FWD;
		}
	}

	/*  K e y   H a n d l e r   */
	/*  Don't take keys from buffer -- we'll let user "type ahead" if he wants...  */

}



// --------------------------------------------------------------------------------------
//  d o _ i n f o _ l i s t _ n a v i g a t i o n _ k e y _ h a n d l e r ( )
//
//  This routine handles stepping up or down through an information list, like the
//  Error Log,  Daily Stats, Usage Stats, AIF info, Pumps and Valves Info, etc.
//
//  All of these information lists are navigated locally using the Up and Down buttons.
//
//  When operating in Left/Right navigation mode -- i.e. Mfg Mode or Old Info Mode --
//  operation is straightforward: Up and Down buttons step up and down through the
//  substeps on the current programming step.
//
//  When operating with Up/Down navigation -- i.e. most other modes -- operation is 
//  slightly more complicated: while on the legend step, Up and Down execute normal
//  navigation functions, stepping to the next or previous program step.  In order to
//  browse the information list, the user must first "go into the submenu" by pressing
//  the right Checkmark button.  Once there, the user can step Up and Down among the
//  information list items, but cannot step back up to the Legend step.  In order to
//  exit the list and return to the legend step, the user must press the "X" button.
//  When back at the Legend step, the Up and Down buttons then perform the higher-
//  level navigation function again, rather than just stepping within the submenu.
// --------------------------------------------------------------------------------------

static void do_info_list_navigation_key_handler( const uint8_t max_substep, const uint8_t nav_mode )
{
	//  K e y   H a n d l e r 
	//  Up/Down Navigation: 
	//       On Legend step, Up/Down not handled here -- passed back.
	//       Press Checkmark to go into "info list" submenu:
	//            Up/Down then navigate the submenu.
	//       Press "X" to return to Legend step:
	//            Up/Down then behave as high-level navigation again.
	//
	//  Left/Right Navigation:
	//       Up/Down always navigate the info list items.

	if ( new_key == 0 )
	{
		//  No new key pressed, or already handled above
	}

	else if ( new_key == DOWN_ARROW_KEY )
	{
		if ( (prog_substep == 1) && (nav_mode == UP_DOWN_NAV_MODE) )
		{
			//  Up/Down Navigation: DOWN button while on *legend* step is a
			//  navigation button.  Leave it in new_key, pass back to caller.
		}
		else 
		{
			//  Else Down button steps down through the Pumps/Valves info
			if ( prog_substep < max_substep ) prog_substep++;
			else do_bad_key_sound();
			new_key = 0;
		}
	}

	else if ( new_key == UP_ARROW_KEY )
	{
		if ( (prog_substep == 1) && (nav_mode == UP_DOWN_NAV_MODE) )
		{
			//  Up/Down Navigation: UP button while on *legend* step is a
			//  navigation button.  Leave it in new_key, pass back to caller.
		}
		else 
		{
			if ( ((nav_mode == UP_DOWN_NAV_MODE) && (prog_substep > 2)) )
			{
				//  Up/Down Nav: Can't arrow up to Legend -- use "X" to exit sub-menu
				prog_substep--;
			}
			else if ( ((nav_mode == LEFT_RIGHT_NAV_MODE) && (prog_substep > 1)) )
			{
				//  Left/Right Nav: *Can* arrow all the way up to Legend
				prog_substep--;
			}
			else do_bad_key_sound();
			new_key = 0;
		}
	}

	else if ( new_key == RIGHT_CHECKMARK_KEY )
	{
		if ( (prog_substep == 1) && (nav_mode == UP_DOWN_NAV_MODE) )
		{
			//  Up/Down Navigation: Must use Checkmark button on the Legend step
			//  to take us "into" the AIF info sub-menu.  Go to substep 2.
			prog_substep = 2;
			new_key = 0;
		}
		//  else leave the key in "new_key" and pass back to the caller
	}

	else if ( new_key == RIGHT_X_KEY )
	{
		if ( (prog_substep > 1) && (nav_mode == UP_DOWN_NAV_MODE) )
		{
			//  Up/Down Navigation: if we've gone "into" the AIF sub-menu,
			//  then the X button takes us back out, to the legend step.
			prog_substep = 1;
			new_key = 0;
		}
		//  else leave the key in "new_key" and pass back to the caller
		//  (Ex: On the Legend step, "X" button will exit out of Tech Mode)
	}


	//  Note: non-local navigation keys are left in the "new_key" variable
	//  and are passed back to the caller for handling.

}




/*-----------------------------------------------------------------------------
*  s h o w _ e r r _ l o g _ i n f o
*
*-----------------------------------------------------------------------------*/

void show_err_log_info( void ) 
{
	static  uint8_t   elog_index;

	static  uint16_t   elog_cdate;
	static  uint16_t   elog_ctime;
	static  uint8_t   elog_l_r_vat;

	static  uint8_t   elog_code;
	static  uint16_t   elog_letter;
	static  uint16_t   elog_data;

	static  year_month_date_t  elog_date;
	static  hour_min_sec_t     elog_time;

	//  I n i t ? 
	if (prog_substep == 0)  
	{
		//  reset the id message display
		prog_id_msg_step = 0;
		elog_index = 0;
		//  For McD Info Menu activation, display *ERROR* *LOG* briefly
		prog_tmr = 12;
		//  Start on the "legend" step 
		prog_substep++;
	}

	//  D I S P L A Y S
	if ( need_disp_update )  
	{
		//  S u b s t e p s : 
		//   0 = init;   1 = legend;   2 = "0. *now*";   3 = display log[0]..log[MAX] 

		//  Light the UP and DOWN button leds: used to step through log records
		BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED );


		// -------------------- Substep 2 = Display "NOW" time -------------------- 
		if ( prog_substep == 2 ) 
		{
			//  Display the INFO STEP NUMBER + the item index letter               
			main_disp.digit[0] = 'A';
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );

			//  Display sequence:  day, hr:min, blank (repeats on a 4-second cycle)
			if ( prog_tmr == 0 ) prog_tmr = 4*16;

			//  Display the "NOW" timestamp (running value)
			//  Logs have timestamp based on day number on current batch of oil
			if ( prog_tmr > ((2*16)+4) )  
			{
				//  First half of sequence -- display day number
				//  1 B. F E B - 2 5   * N O W *
				put_ptr = &main_disp.digit[2];
				// put_2dig( tod_month, ZBLANK_YES );
				put_text( tod_month_text3[tod_date.month] );
				*put_ptr++ = '-';
				put_2dig( tod_date.date, ZBLANK_NO );
			}
			else if ( prog_tmr > (4) )  
			{
				//  Second half -- display the hours and minutes (AM/PM or 24-hr as selected by sys option)
				//  1 B.  1 1:5 9 P    * N O W *
				disp_tod_hh_mm_5dig( tod_time.hour, tod_time.min, &main_disp.digit[3] );
				//  For "NOW" step, we want to blink the colon.  (For log records, leave on steady.) 
				if ( blink_tmr & BLINK_1HZ ) BIT_SET( main_disp.dec_pts, DIG4_DEC_PT );
			}
			put_ptr = &main_disp.digit[10];
			put_text( "*NOW*" );
		}

		// --------------- Substep 3 = Display log record (i.e. data from the log array) -------------------- 
		else if ( prog_substep == 3 ) 
		{
			//  Copy the elog values into more-efficient static, non-array variables
			elog_cdate = stats3.err_log[elog_index].cdate;
			elog_ctime = stats3.err_log[elog_index].ctime;
			elog_l_r_vat = stats3.err_log[elog_index].left_right;
			elog_code = stats3.err_log[elog_index].code;
			elog_letter = stats3.err_log[elog_index].letter;
			elog_data = stats3.err_log[elog_index].data;

			//  - - - - -  L o g   I n d e x   &   T i m e s t a m p  - - - - -
			//  Display the INFO STEP NUMBER + the item index letter               
			main_disp.digit[0] = 'B' + elog_index;
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );

			//  Some Log displays perform a sequence:  day / hr:min.  also error / tmp / blanks...
			if ( prog_tmr == 0 ) prog_tmr = 4*16;

			//  Display the timestamp -- log events have date/time timestamp 
			put_ptr = &main_disp.digit[1];
			if ( (elog_cdate == 0) || (elog_cdate > TK_MAX_VALID_CDATE) )  
			{
				//  This slot empty -- don't confuse user by showing "0-0 / 0:00"
				put_ptr = &main_disp.digit[3];
				put_text( "----" );
			}
			else 
			{
				//  Uncompress the date & time into conventional year-month-date & hour:min:sec
				//  An "empty date" y2kday value of 0 will specifically return y-m-d = "0-0-00".
				conv_cdate_to_ymd( elog_cdate, &elog_date );
				conv_ctime_to_hms( elog_ctime, &elog_time );

				if ( prog_tmr > ((2*16)+4) )  
				{
					//  First half of sequence -- display month and date
					put_ptr = &main_disp.digit[2];
					put_text( tod_month_text3[elog_date.month] );
					*put_ptr++ = '-';
					put_2dig( elog_date.date, ZBLANK_NO );
				}
				else if ( prog_tmr > (4) )   
				{
					//  Second half -- display the hours and minutes (AM/PM or 24-hr as selected by sys option)
					if ( sys2.misc_options & misc_24HR_CLOCK )
					{
						//  B.      1 0:4 5   L:E - 1 5
						disp_tod_hh_mm_5dig( elog_time.hour, elog_time.min, &main_disp.digit[4] );
						BIT_SET( main_disp.dec_pts, DIG5_COLON );
					}
					else 
					{
						//  B.    1 0.4 5 P   L:E - 1 5   (Because of "A"/"P", can't line up w/ colon)
						disp_tod_hh_mm_5dig( elog_time.hour, elog_time.min, &main_disp.digit[3] );
						//  For log records, leave colons on steady (blink colons for "now" display).
						BIT_SET( main_disp.dec_pts, DIG4_DEC_PT );
					}
				}
			}

			//  (Error log should only have codes 0..99)
			put_ptr = &main_disp.digit[10];
			if ( (elog_cdate == 0) || (elog_cdate > TK_MAX_VALID_CDATE) )  
			{
				//  For either log, date == 0  ==>  this must be an empty slot
				put_text( "-----" );
			}
			//  C o d e s   1 . . 9 9   a r e   E r r o r   C o d e s
			else if ( elog_code <= 99 ) 
			{
				//  Convert elog_code & elog_subcode1 to error msgs...

				//  NOTE: Msg1 and Msg2 info are recreated locally here, so that we can put
				//  "L:" or "R:" into the display as needed.  We'll actually use just
				//   msg3 -- the err descr message -- and only if user presses button.

				//  Press button to view descr of error code
				BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );

				//  Press and hold right tmr 1 button to view text description
				if ( key_is_pressed(RIGHT_TMR1_KEY) )
				{
					//  Display Text Descr of error code
					put_ptr = &main_disp.digit[8];
					put_text( err_code_text8( elog_code ) );
				}
				//  Else show error code, and maybe a logged temperature value also
				else 
				{
					//  (If Left or Right, show "-L-" or "-R-".  If global, nothing...)
					if ( elog_l_r_vat != ' ' )
					{
						main_disp.digit[9] = elog_l_r_vat;
						BIT_SET( main_disp.dec_pts, DIG9_COLON );
					}
					//  E r r o r   C o d e
					//  Display the error code:  E-X or E-XX
					//  (This might get overwritten half the time if we have additional data)
					main_disp.digit[11] = 'E';
					main_disp.digit[12] = '-';
					put_ptr = &main_disp.digit[13];

					if ( elog_code <= 9 ) *put_ptr++ = '0' + elog_code;
					else put_2dig( elog_code, ZBLANK_NO );

					main_disp.digit[15] = elog_letter;

					//  S u b c o d e :
					//  Some errors store a Pot Tmp or CPU Tmp (�F) in data field (data = Tmp/2). 
					//  Else for other errors: if subcode > 0, show subcodes 1..N as A,B,C, etc.
					if ( (elog_code == E4_CPU_TOO_HOT) || (elog_code == E5_OIL_TMP_TOO_HOT) ||
						  (elog_code == E10_MECH_HIGH_LIMIT) )
					{
						put_ptr = &main_disp.digit[11];
						//  Auto display temperature value here...
						if ( prog_tmr <= 4 )
						{
							//  Blank for last 1/4 second of countdown sequence... 
							//  (overwrite the E-XX code we just put into the displays)
							put_text( "     " );
						}
						else if ( prog_tmr <= ((2*16)+4) )  
						{
							//  Show logged temperature during middle of countdown sequence...
							put_3dig( elog_data, ZBLANK_YES );
							main_disp.digit[14] = CHAR_DEGREE;
							main_disp.digit[15] = 'F';
						}
					}
				}
			}

			//  C o d e s  >  9 9  ? ? ?
			else {
				//  Invalid error code?  show error code and subcode as 123A-003
				put_ptr = &main_disp.digit[8];
				put_3dig( elog_code, ZBLANK_YES );
				*put_ptr++ = elog_letter;
				*put_ptr++ = '-';
				put_3dig( elog_data, ZBLANK_NO );
			}

		}

		/* --------------- Substep 1 = Display legend -------------------- */
		else 
		{
			BIT_CLEAR( misc_leds, UP_ARROW_LED );   //  Can't go up from here

			//  Display the Info Mode or Stats Mode step ID...
			if ( prog_mode_active == E_LOG_INFO_MODE ) 
			{
				//  If activated from McD Info Menu, then this legend step
				//  is just a brief intro message, then to go substep 2.

				disp_msg( mcinfo_e_log_intro_msg, &main_disp.digit[0], 16 );
				if ( msg_is_done() ) prog_substep = 2;
			}
			else if ( prog_mode_active == TWO_BTN_INFO_MODE ) 
			{
				disp_info_step_id();
				put_text( " E-LOG" );
			}
			else 
			{
				disp_prog_step_id( stats_error_log_msg, 8 );
				put_ptr = &main_disp.digit[11];
				put_text( "E-LOG" );
			}
		}
	}

	//  K e y   H a n d l e r
	//  (new_key is reset to 0 below -- no keys are passed on from this routine)
	if ( new_key == 0 )
	{
		//  No new keys pressed
	}

	else if ( new_key == UP_ARROW_KEY )
	{
		if ( (prog_substep == 3) && (elog_index > 0) ) 
		{
			//  Step back to previous log record 
			elog_index--;
			prog_tmr = 0;
		}
		else if ( prog_substep > 2 ) 
		{
			prog_substep--;
			prog_tmr = 0;
		}
		else if ( (prog_substep > 1) && (prog_mode_active != E_LOG_INFO_MODE) ) 
		{
			//  (On Err Log from McD Info Menu, can't back up to legend step...)
			prog_substep--;
			prog_tmr = 0;
		}
		else do_bad_key_sound();

		new_key = 0;
	}

	else if ( new_key == DOWN_ARROW_KEY )
	{
		if ( prog_substep == 3 )  
		{
			//  Viewing log records: Step ahead to next log record... 
			if ( elog_index < MAX_ERR_LOG_INDEX )
			{
				elog_index++;
				prog_tmr = 0;
			}
			else do_bad_key_sound();
		}
		else if ( prog_substep == 2 ) 
		{
			//  Presently on "now" substep -- advance to log display
			prog_substep++;
			prog_tmr = 0;
			elog_index = 0;
		}
		else 
		{
			//  Still on "legend" substep
			prog_substep++;
			prog_tmr = 0;
		}

		new_key = 0;
	}

	else if ( new_key == RIGHT_TMR1_KEY )
	{
		//  Tmr 1 is press and hold to view text description
		if ( prog_substep == 3 ) new_key = 0;
	}
}


/*-----------------------------------------------------------------------------
*  s h o w _ d a i l y _ s t a t s _ i n f o
*
*-----------------------------------------------------------------------------*/
static uint8_t  ds_day_index;

void show_daily_stats_info( void )      // <<< ONLY SUPPORTING HP NAVIGATION AT THIS TIME
{
	uint8_t  i;
	uint16_t temp_word;
	year_month_date_t temp_ymd;

	/*  I n i t ?  */
	if (prog_substep == 0)
	{
		/* reset the message display */
		prog_id_msg_step = 0;
		ds_day_index = stats_day_of_the_week;   //  Use the stats "logical" day of the week...
		if ( ds_day_index > SATURDAY ) ds_day_index = 0;
		prog_substep = 1;
	}

	// Substep 1 = Legend, 2 = Date, 3 = Hours, 4 = Filtered Cnt, 
	//         5 = Total Cook Cnt, 6 = Quit Ck Early Cnt, 7..7+MAX_PROD_NUM = indiv cook counts
	//  D I S P L A Y S
	if ( need_disp_update )
	{
		//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
		//          We only need to turn on whatever leds/dec pts we actively want on.
		if ( prog_substep == 1 )
			BIT_SET( misc_leds, LEFT_ARROW_LED + RIGHT_ARROW_LED + DOWN_ARROW_LED );
		else BIT_SET( misc_leds, LEFT_ARROW_LED + RIGHT_ARROW_LED + UP_ARROW_LED + DOWN_ARROW_LED
						  + LEFT_TMR1_BTN_LED + RIGHT_TMR1_BTN_LED );

		//  For substeps 2..N: Set all product LED's on, display Day, etc.
		if ( prog_substep >= 2 )  
		{
			number_btn_leds = ALL_PROD_LEDS;
			//  If no keys for a few seconds, blink the "Select Day" button
			if ( (key_inputs_idle_secs >= 2) && (blink_tmr & BLINK_1HZ) ) 
				BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED );
			//  Display the Day (MON, TUE, etc.) at the right side of the display
			put_ptr = &main_disp.digit[8];
			put_text( tod_day_text3[ds_day_index] );
			//  Use a high Dec Pt to indicate "today":  WED'
			if ( ds_day_index == stats_day_of_the_week ) BIT_SET( main_disp.dec_pts, DIG11_DEC_PT );
		}

		put_ptr = &main_disp.digit[0];     //  For legend displays in left side digits

		switch ( prog_substep ) 
		{
		case 1:
			//  Display the "Daily Stats" legend
			if ( prog_mode_active == TWO_BTN_INFO_MODE )  
			{
				disp_info_step_id();
				put_text( " DAILY STATS" );
			}
			else disp_prog_step_id( stats_daily_stats_msg, 8 );
			break;
			
		case 2: 
			//  Uncompress the "cdate" date into conventional year-month-date.
			//  (cdate = 0 ==> this is an empty record)
			temp_word = stats3.day_cdate[ds_day_index];
			if ( temp_word == 0 )  
			{
				if ( language_code == LCODE_ENGLISH ) put_text( " NO DATA");
				else put_text( "---" );
			}
			else 
			{
				put_ptr = &main_disp.digit[1];
				conv_cdate_to_ymd( temp_word, &temp_ymd );
				put_text( tod_month_text3[temp_ymd.month] );
				*put_ptr++ = '-';
				put_2dig( temp_ymd.date, ZBLANK_NO );
			}
			break;
			
		#define DS_FIRST_LEFT_SUBSTEP 3
		//  NOTE: We break out the "L" or "R" at the begining of the messages
		//  and handle separately, so that the rest of the message ("ON HRS",
		//  "FILTRD", "FLT BPS", etc.) is exactly the same between the left
		//  and right sides.  Compiler will share, rather than duplicate, 
		//  these messages, so it saves us some room in our string consts area.
		//  (Also, "R" not used on full vat fryers)
		case 3: //  0.1234567   89012345
			//  L. ON HRS   TUE   14
			put_text( "L " );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "ON HRS" );
			disp_time_xx_xx( stats1.day_left_pwr_on_minutes[ds_day_index], &main_disp.digit[12] );
			BIT_SET( main_disp.dec_pts, DIG13_COLON );
			break;

		case 4: //  0.1234567   89012345 
			//  L.FILTERD   TUE    7
			put_text( "L" );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "FILTERD" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats3.day_left_vat_filtered_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 5: //  0.1234567    89012345 
			//  L.FLT BPS    TUE    2   
			put_text( "L" );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "FLT BPS" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats3.day_left_vat_filter_declined_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 6: //  0.1234567    89012345 
			//  L.ADD OIL    TUE  XXX   
			put_text( "L" );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "ADD OIL" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats1.day_left_auto_add_oil_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 7: //  0.1234567    89012345 
			//  L.DISPOSE    TUE  XXX   
			put_text( "L" );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "DISPOSE" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats3.day_left_vat_disposed_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 8: //  0.1234567    89012345 
			//  L.RECOVRY    TUE  XXX   
			put_text( "L" );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "RECOVRY" );
			put_ptr = &main_disp.digit[12];

			//  NOTE: If top bit = 1, this test was Quit -- did not complete
			temp_word = stats3.day_left_recovery_test_secs[ds_day_index];
			if ( temp_word == 0 ) put_text( " ---" );
			else if ( (temp_word & 0x8000) && (blink_tmr & BLINK_2SEC) )
			{
				put_text( "QUIT" );
			}
			else {
				temp_word = temp_word & 0x7FFF;    //  Get rid of the "Quit" bit
				if ( (temp_word <= sys3.recovery_test_limit_secs) || (blink_tmr & BLINK_2HZ) )
				{    //  Blink if this value exceeds limit
					disp_time_xx_xx( temp_word, &main_disp.digit[12] );
					BIT_SET( main_disp.dec_pts, DIG13_COLON );
				}
			}
			break;

		case 9: 
			put_text( "L " );
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			put_text( "TOT CK" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats2.day_left_vat_cook_cnt[ds_day_index], ZBLANK_YES );
			break;

			#define DS_FIRST_RIGHT_SUBSTEP 10
		case 10: 
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R " );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "ON HRS" );
			disp_time_xx_xx( stats1.day_right_pwr_on_minutes[ds_day_index], &main_disp.digit[12] );
			BIT_SET( main_disp.dec_pts, DIG13_COLON );
			break;

		case 11: //  0.1234567    89012345 
			//  R.FILTERD    TUE  XXX   
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "FILTERD" );
			put_ptr = &main_disp.digit[14];
			put_2dig( stats3.day_right_vat_filtered_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 12: //  0.1234567    89012345 
			//  R.FLT BPS    TUE  XXX   
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "FLT BPS" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats3.day_right_vat_filter_declined_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 13: //  0.1234567    89012345 
			//  R.ADD OIL    TUE  XXX   
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "ADD OIL" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats1.day_right_auto_add_oil_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 14: //  0.1234567    89012345 
			//  R.DISPOSE    TUE  XXX   
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "DISPOSE" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats3.day_right_vat_disposed_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 15: //  0.1234567    89012345 
			//  R.RECOVRY    TUE  XXX   
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "RECOVRY" );
			put_ptr = &main_disp.digit[12];

			//  NOTE: If top bit = 1, this test was Quit -- did not complete
			temp_word = stats3.day_right_recovery_test_secs[ds_day_index];
			if ( temp_word == 0 ) put_text( " ---" );
			else if ( (temp_word & 0x8000) && (blink_tmr & BLINK_2SEC) )
			{
				put_text( "QUIT" );
			}
			else 
			{
				temp_word = temp_word & 0x7FFF;    //  Get rid of the "Quit" bit
				if ( (temp_word <= sys3.recovery_test_limit_secs) || (blink_tmr & BLINK_2HZ) )
				{    //  Blink if this value exceeds limit
					disp_time_xx_xx( temp_word, &main_disp.digit[12] );
					BIT_SET( main_disp.dec_pts, DIG13_COLON );
				}
			}
			break;

		case 16: 
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				put_text( "R " );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			}
			put_text( "TOT CK" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats2.day_right_vat_cook_cnt[ds_day_index], ZBLANK_YES );
			break;

		case 17:
			//  Number of times cook cycle quit early
			put_text( "QUIT CK" );
			put_ptr = &main_disp.digit[13];
			put_3dig( stats2.day_cook_quit_early_cnt[ds_day_index], ZBLANK_YES );
			break;

#define  PROD_BTN_0_SUBSTEP (18)
#define  DS_MAX_PROD_SUBSTEP_12BTN  (PROD_BTN_0_SUBSTEP+MAX_PROD_BTN_NUM)
		default:
			//  Substeps 14..23 are cook counts for product buttons 1..10
			if ( prog_substep <= ( PROD_BTN_0_SUBSTEP + MAX_PROD_BTN_NUM ) )  
			{
				//  Cook count for each product
				put_text( "COOK " );                  
				i = prog_substep - PROD_BTN_0_SUBSTEP;
				put_text( prod_btn_id_text3[i] );   // "-1-", etc
				put_ptr = &main_disp.digit[13];
				put_3dig( stats2.day_cook_cnt[ds_day_index][i], ZBLANK_YES );
				//  Blink the one we're displaying
				if ( blink_tmr & BLINK_2HZ ) BIT_CLEAR( number_btn_leds, prod_leds_tbl[i] );
				//  If we're on last product, get rid of DOWN btn LED...
				if ( prog_substep == DS_MAX_PROD_SUBSTEP_12BTN ) BIT_CLEAR( misc_leds, DOWN_ARROW_LED );
			}
			else prog_substep = 0;
		}  // end of switch
	}

	//  K e y   H a n d l e r
	//  (new_key is reset to 0 below -- no keys are passed on from this routine)
	if ( new_key == 0 )
	{
		//  No new keys pressed
	}

	else if ( new_key == RIGHT_TMR1_KEY )
	{
		if ( prog_substep >= 2 )  
		{
			//  The idle button advances the day while keeping the same item selected
			if ( ds_day_index < SATURDAY ) ds_day_index++;
			else ds_day_index = SUNDAY;
		}
		else prog_substep = 2;
	}

	else if ( new_key == LEFT_TMR1_KEY )
	{
		//  Timer button steps through non-product items -- circular, no end
		//  (If still on legend step, will advance to substep 2...)
		if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == (DS_FIRST_LEFT_SUBSTEP-1)) )
		{
			//  If full vat, skip over all left side stuff
			prog_substep = DS_FIRST_RIGHT_SUBSTEP;
		}
		else prog_substep++;

		//  "Filter Counts" available only on "Filter Lockout" fryers...
		if ( prog_substep >= PROD_BTN_0_SUBSTEP ) prog_substep = 2;
	}

	else if ( new_key == UP_ARROW_KEY )
	{
		//  The UP button steps backward (up) from last substep back toward legend
		if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == DS_FIRST_RIGHT_SUBSTEP) )
		{
			//  If full vat, skip over all left side stuff
			prog_substep = (DS_FIRST_LEFT_SUBSTEP-1);
		}
		else if ( prog_substep > 1 )
		{
			prog_substep--;
		}
		else do_bad_key_sound();
	}

	else if ( new_key == DOWN_ARROW_KEY )
	{
		//  The DOWN button steps forward (down) from "Legend" to the last substep
		if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == (DS_FIRST_LEFT_SUBSTEP-1)) )
		{
			//  If full vat, skip over all left side stuff
			prog_substep = DS_FIRST_RIGHT_SUBSTEP;
		}
		else if ( prog_substep < DS_MAX_PROD_SUBSTEP_12BTN )
		{
			prog_substep++;
		}
		else do_bad_key_sound();
	}

	//  Product keys select cook counts directly
	else if ( (new_key >= first_prod_key) && (new_key <= last_prod_key) )
	{
		prog_substep = PROD_BTN_0_SUBSTEP + (new_key - NUMBER_1_KEY);
	}
	
	//  - - -  E x i t   K e y s  - - -
	else if ( new_key == LEFT_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(RIGHT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_BACK;
	}

	else if ( new_key == RIGHT_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(LEFT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}

	else do_bad_key_sound();

	new_key = 0;
}




/*-----------------------------------------------------------------------------
*  s h o w _ u s a g e _ s t a t s _ i n f o
*
*-----------------------------------------------------------------------------*/

void show_usage_stats_info( void )
{
	uint8_t  i;
	uint16_t temp_word;
	year_month_date_t temp_ymd;
	hour_min_sec_t    temp_hms;

	/*  I n i t ?  */
	if (prog_substep == 0)
	{
		/* reset the message display */
		prog_id_msg_step = 0;
		prog_substep = 1;
	}

	// Substep 1 = Legend, 2 = Since, 3 = Hours, 4 = Filtered Cnt, 
	//         5 = Total Cook Cnt, 6 = Oil Use by Cooks, 7 = Oil Use by Hours
	//         8..8+MAX_PROD_NUM = indiv cook counts
	//         N+1 = "Reset Usage" / "Enter Code"
	//         N+2 = "Reset *Done*"
	//         N+3 = "X Canceled X"

#define  USG_MAX_DATA_SUBSTEP   (18+MAX_PROD_BTN_NUM)
#define  USG_ENTER_CODE_SUBSTEP (USG_MAX_DATA_SUBSTEP+1)
#define  USG_DONE_SUBSTEP       (USG_MAX_DATA_SUBSTEP+2)
#define  USG_CANCELED_SUBSTEP   (USG_MAX_DATA_SUBSTEP+3)

	// ------------------- L e g e n d   a n d   D a t a   S u b s t e p s ------------------
	if ( prog_substep <= USG_MAX_DATA_SUBSTEP )
	{
		//  D I S P L A Y S
		if ( need_disp_update )
		{
			//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
			//          We only need to turn on whatever leds/dec pts we actively want on.
			if ( prog_substep == 1 ) BIT_SET( misc_leds, PROG_BACK_LED + PROG_NEXT_LED + DOWN_ARROW_LED );
			else BIT_SET( misc_leds, PROG_BACK_LED + PROG_NEXT_LED + UP_ARROW_LED
							  + DOWN_ARROW_LED + LEFT_TMR1_BTN_LED );

			//  Set all product LED's on
			if ( prog_substep > 1 )  
			{
				number_btn_leds = ALL_PROD_LEDS;
				//  If no keys for a few seconds, blink the right timer button LED (select item)
				if ( (key_inputs_idle_secs >= 2) && (blink_tmr & BLINK_4HZ) )
					BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED);
			}

			put_ptr = &main_disp.digit[0];
			switch ( prog_substep ) 
			{
			case 1:
				if ( prog_mode_active == TWO_BTN_INFO_MODE )  
				{
					disp_info_step_id();
					put_ptr = &main_disp.digit[2];
					put_text( "REVIEW USAGE" );
				}
				else disp_prog_step_id( stats_review_usage_msg, 8 );
				break;
				
				#define USG_SINCE_SUBSTEP 2
			case 2: 
				put_text( "SINCE" );
				//  Uncompress the "cdate" date into conventional year-month-date.
				//  (cdate = 0 ==> this is an empty record)
				BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
				put_ptr = &main_disp.digit[8];
				if ( key_is_pressed(RIGHT_TMR1_KEY) )
				{
					conv_ctime_to_hms( stats3.usage_since_ctime, &temp_hms );
					disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[8] );
					BIT_SET( main_disp.dec_pts, DIG9_COLON );
				}     
				else 
				{
					conv_cdate_to_ymd( stats3.usage_since_cdate, &temp_ymd );
					if ( blink_tmr & BLINK_2SEC )
					{  
						if ( temp_ymd.month <= 12 ) put_text( tod_month_text3[temp_ymd.month] );
						else put_text( "???" );
						*put_ptr++ = '-';
						put_2dig( temp_ymd.date, ZBLANK_NO );
					}
					else 
					{
						put_ptr = &main_disp.digit[10];
						put_4dig( 2000+temp_ymd.year, ZBLANK_NO );
					}
				}
				break;

				//  NOTE: We break out the "L" or "R" at the begining of the messages
				//  and handle separately, so that the rest of the message ("ON HRS",
				//  "FILTRD", "FLT BPS", etc.) is exactly the same between the left
				//  and right sides.  Compiler will share, rather than duplicate, 
				//  these messages, so it saves us some room in our string consts area.
				//  (Also, "R" not used on full vat fryers)
				#define USG_FIRST_LEFT_SUBSTEP 3
			case 3: 
				put_text( "L " );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "ON HRS" );
				temp_word = stats1.usage_left_pwr_on_hours;
				put_ptr = &main_disp.digit[11];
				put_5dig( temp_word, ZBLANK_YES );
				break;

			case 4:   //  NOTE: This step skipped for "non-filter lockout" fryers
				put_text( "L" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "FILTERD" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_left_vat_filtered_cnt, ZBLANK_YES );
				break;

			case 5:   //  NOTE: This step skipped for "non-filter lockout" fryers
				put_text( "L" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "FLT BPS" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_left_vat_filter_declined_cnt, ZBLANK_YES );
				break;

			case 6: //  0123456789012345 
				//  L ADD OIL  XXXXX   
				put_text( "L" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "ADD OIL" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats1.usage_left_auto_add_oil_cnt, ZBLANK_YES );
				break;

			case 7: //  0.1234567    89012345 
				//  L.DISPOSE       XXXXX   
				put_text( "L" );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "DISPOSE" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_left_vat_disposed_cnt, ZBLANK_YES );
				break;

			case 8: 
				put_text( "L " );
				BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				put_text( "TOT CK" );
				put_ptr = &main_disp.digit[11];
				//  Total up and display the total cook counts
				put_5dig( stats2.usage_left_vat_cook_cnt, ZBLANK_YES );
				break;

				#define USG_FIRST_RIGHT_SUBSTEP 9
			case 9: 
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R " );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "ON HRS" );
				temp_word = stats1.usage_right_pwr_on_hours;
				put_ptr = &main_disp.digit[11];
				put_5dig( temp_word, ZBLANK_YES );
				break;

			case 10:
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R" );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "FILTERD" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_right_vat_filtered_cnt, ZBLANK_YES );
				break;

			case 11:
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R" );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "FLT BPS" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_right_vat_filter_declined_cnt, ZBLANK_YES );
				break;

			case 12:   //  01234567  89012345 
				//  RADD OIL     XXXXX   
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R" );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "ADD OIL" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats1.usage_right_auto_add_oil_cnt, ZBLANK_YES );
				break;

			case 13:   //  01234567  89012345 
				//  RADD OIL     XXXXX   
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R" );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "DISPOSE" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats3.usage_right_vat_disposed_cnt, ZBLANK_YES );
				break;

			case 14: 
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					put_text( "R " );
					BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
				}
				put_text( "TOT CK" );
				put_ptr = &main_disp.digit[11];
				//  Total up and display the total cook counts
				put_5dig( stats2.usage_right_vat_cook_cnt, ZBLANK_YES );
				break;

			case 15:
				//  Number of times cook cycle quit early
				put_text( "QUIT CK" );
				put_ptr = &main_disp.digit[11];
				put_5dig( stats2.usage_cook_quit_early_cnt, ZBLANK_YES );
				break;

#define  USG_PROD_BTN_0_SUBSTEP (16)   //  Changes here? fix USG_MAX_DATA_SUBSTEP above...
#define  USG_MAX_PROD_SUBSTEP  (USG_PROD_BTN_0_SUBSTEP+MAX_PROD_BTN_NUM)
			default:
				//  Substeps 18..27 are cook counts for products 1..10
				if ( prog_substep <= ( USG_PROD_BTN_0_SUBSTEP + MAX_PROD_BTN_NUM ) )  
				{
					//  Cook count for each product
					put_text( "COOK " );                  
					i = prog_substep - USG_PROD_BTN_0_SUBSTEP;
					put_text( prod_btn_id_text3[i] );
					put_ptr = &main_disp.digit[11];
					put_5dig( stats2.usage_cook_cnt[i], ZBLANK_YES );
					//  Blink the one we're displaying
					if ( blink_tmr & BLINK_2HZ ) BIT_CLEAR( number_btn_leds, prod_leds_tbl[i] );
				}
				else prog_substep = 0;
			}  // end of switch
		}

		//  K e y   H a n d l e r
		//  (new_key is reset to 0 below -- no keys are passed on from this routine)
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}

		else if ( new_key == LEFT_TMR1_KEY )
		{
			//  Timer button steps through non-product items -- circular, no end
			//  (If still on legend step, will advance to substep 2...)
			if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == (USG_FIRST_LEFT_SUBSTEP-1)) )
			{
				//  If full vat, skip over all left side stuff
				prog_substep = USG_FIRST_RIGHT_SUBSTEP;
			}
			else 
			{
				prog_substep++;
			}

			if ( prog_substep >= USG_PROD_BTN_0_SUBSTEP )
			prog_substep = 2;

			prog_tmr = 0;
		}

		else if ( (new_key == RIGHT_TMR1_KEY) && (prog_substep == USG_SINCE_SUBSTEP) )
		{
			//  Right tmr used to view H:MM on the "usage since XXX-XX" step - don't do "bad key sound"
		}

		else if ( new_key == UP_ARROW_KEY )
		{
			//  The UP button steps backward (up) from "Reset Usage" to "Review Usage" to "Legend"
			if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == USG_FIRST_RIGHT_SUBSTEP) )
			{
				//  If full vat, skip over all left side stuff
				prog_substep = (USG_FIRST_LEFT_SUBSTEP-1);
			}
			else if ( prog_substep > 1 )
			{
				prog_substep--;
			}
			else do_bad_key_sound();
			prog_tmr = 0;
		}

		else if ( new_key == DOWN_ARROW_KEY )
		{
			//  The DOWN button steps forward (down) from "Legend" to the last substep
			//  If stepping down to the "Reset Usage" step, reset the password entry step.
			if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == (USG_FIRST_LEFT_SUBSTEP-1)) )
			{
				//  If full vat, skip over all left side stuff
				prog_substep = USG_FIRST_RIGHT_SUBSTEP;
			}
			else 
			{
				prog_substep++;
			}

			//  Past last product?  Step down to the Enter Code step...
			if ( prog_substep > USG_MAX_PROD_SUBSTEP )
			{
				prog_substep = USG_ENTER_CODE_SUBSTEP;
				pw_pwd_entry_step = PWD_INIT;
			}

		}

		//  Product keys select cook counts directly
		else if ( (new_key >= first_prod_key) && (new_key <= last_prod_key) )
		{
			prog_substep = USG_PROD_BTN_0_SUBSTEP + (new_key - NUMBER_1_KEY);
		}
		
		//  - - -  E x i t   K e y s  - - -
		else if ( new_key == LEFT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(RIGHT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_BACK;
		}

		else if ( new_key == RIGHT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(LEFT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_FWD;
		}

		else do_bad_key_sound();

		new_key = 0;

	}
	//  ----------------------- R E S E T   U S A G E :   E N T E R   C O D E -----------------------
	else if ( prog_substep == USG_ENTER_CODE_SUBSTEP )  
	{

		BIT_SET( misc_leds, PROG_BACK_LED + PROG_NEXT_LED + UP_ARROW_LED );

		//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
		//          We only need to turn on whatever leds/dec pts we actively want on.

		//  Set up parameters for Usage Programming password 
		pw_pwd_id_msg_ptr = &stats_reset_usage_pwd_msg[0];
		pw_pwd_target_ptr = &sys3.usage_password4[0];

		//  Call the password entry routine.  When password entry complete or terminated,
		//  prog_substep = THIS_STEP_DONE and prog_travel_code indicates accept/reject/timeout.
		pw_do_pwd_entry16( 4 );

		//  P a s s w o r d   E n t r y   D o n e ?
		if ( pw_pwd_entry_step >= PWD_DONE )
		{
			//  Password entry done -- either pwd accepted, or rejected or timeout, etc.
			if ( pw_pwd_entry_step == PWD_ACCEPTED )
			{
				//  Accepted: reset the data then go "*USAGE RESET*" display
				st_reset_usage_data();
				prog_substep = USG_DONE_SUBSTEP;
				reset_all_msg_disp();
			}
			else if ( pw_pwd_entry_step == PWD_REJECTED )
			{
				//  Rejected: already got "-BAD CODE-", return to the "legend" step
				prog_substep = USG_MAX_DATA_SUBSTEP;
				start_song( cancel_song );
			}
			else 
			{                   
				//  Else Time-out...  "canceled", then back to last data step
				prog_substep = USG_CANCELED_SUBSTEP;
				start_song( cancel_song );
				reset_all_msg_disp();
			}
		}

		//  U n h a n d l e d   K e y s ?
		//  Did user press UP to return to legend?  If so, we handle that here.
		if ( new_key == UP_ARROW_KEY )
		{
			prog_substep = USG_MAX_PROD_SUBSTEP;
			new_key = 0;
		}
		//  - - -  E x i t   K e y s  - - -
		else if ( new_key == LEFT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(RIGHT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_BACK;
		}

		else if ( new_key == RIGHT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(LEFT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_FWD;
		}

		else if ( new_key != 0 )
		{
			do_bad_key_sound();
		}
		
		new_key = 0;
	}
	//  ----------------------- * U S A G E   R E S E T *   D i s p l a y -----------------------
	else if ( prog_substep == USG_DONE_SUBSTEP )  
	{

		BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED+UP_ARROW_LED );

		if ( need_disp_update )
		{
			//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
			//          We only need to turn on whatever leds/dec pts we actively want on.
			disp_msg( stats_usage_was_reset_msg, &main_disp.digit[0], 16 );

			if ( msg_is_done() )
			{    //  Return to the "since" step  (i.e. first data item)
				prog_substep = 2;
			}
		}

		//  K E Y   H A N D L E R
		//  Brief "hang time" display -- just leave keys in the buffer for now
	}

	//  -------------------- " X   C A N C E L E D   X "  D i s p l a y -----------------------
	else if ( prog_substep == USG_CANCELED_SUBSTEP )  
	{
		BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED+UP_ARROW_LED );

		if ( need_disp_update )
		{
			//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
			//          We only need to turn on whatever leds/dec pts we actively want on.
			disp_msg( canceled_msg, &main_disp.digit[0], 16 );

			if ( msg_is_done() )
			{    //  Return to the last data item step
				prog_substep = USG_MAX_DATA_SUBSTEP;
			}
		}

		//  K E Y   H A N D L E R
		//  Brief "hang time" display -- just leave keys in the buffer for now
	}

	//  Else invalid...
	else 
	{
		prog_substep = 0;
	}

}  // end of routine


//---------------------------------------------------------------------------------------
//  s h o w _ l a s t _ l o a d _ i n f o
//
//  In 'L', 'R', and 'A' modes, the routine is pre-selected to show only the last load
//  info for the Left side, Right side, or overall last load (ie for a full vat).  In
//  these modes, the "X" button is used to exit and return to the previous menu level.
//  These modes are implemented for the McDonald's Info Mode menu.
//
//  In "*" mode, user can select which "last load" item to view by pressing one of the
//  four Timer buttons.  This mode, intended for Henny Penny two-button Info Mode, 
//  does not need the "X" button to be an exit button, so all four timer buttons can
//  be used to select timers.
//---------------------------------------------------------------------------------------

static last_load_type *last_load_ptr;       //  declare "static" just for efficiency (vs stack based)

void show_last_load_info( uint8_t ll_mode )     //  'L' = last load on left side (split vat)
//  'R' = last load on right side (split vat)
{                                       //  'A' = last load overall (full vat)
	uint8_t  showing_real_time;                //  '*' = allow timer buttons to select any of the four
	uint8_t  ll_max_substep;
   uint16_t temp_word;
   int16_t  TempInt16;
	year_month_date_t temp_ymd;
	hour_min_sec_t    temp_hms;

	//  Both of these variable MUST be static -- retain values from one call to the next
	static cook_tmr_type *cook_tmr_ptr;
	static uint8_t           tmr_posn;         //  0..3: LTmr1=0, LTmr2=1, RTmr1=2, RTmr2=3

	//  NOTE: The "*" option is called from Old Info mode (HP navigation).
	//  "L", "R", and "A" are called from McDonalds Info Menu and use McD Navigation (X = exit).

	//  I n i t ?
	if ( prog_substep == 0 )
	{
		//  reset the message display
		prog_id_msg_step = 0;
		prog_substep = 1;

		//  For McD mode, legend step is a brief Into display...
		prog_tmr = 12;      //  3/4 second
		
		tmr_posn = 0;

		//  Locate the correct timer.
		//  Left side (split vat)
		if ( ll_mode == 'L' )
		{
			tmr_posn = rt_last_load_left_index;
		}
		//  Right side (split vat)
		else if ( ll_mode == 'R' )
		{
			tmr_posn = rt_last_load_right_index;
		}
		else 
		{
			//  Start out displaying most recent overall cook cycle.
			//  If 'A' mode, selection is fixed.  If '*', user can select.
			tmr_posn = rt_last_load_overall_index;
		}

		//  validate
		if ( tmr_posn > 3 ) tmr_posn = 0;

		if ( tmr_posn <= 1 ) cook_tmr_ptr = &left_side.cook_tmr[tmr_posn & 0x01];
		else cook_tmr_ptr = &right_side.cook_tmr[tmr_posn & 0x01];
		
	}

	// Substep 1 = Legend, 2..N = data displays

	//  N O T E :  The "stats2.last_load_xxx" data is only updated at the END of a cook cycle!
	//  If a cook cycle is presently in progress, we need to reference the real-time rt_last_load data.
	if ( ll_mode != '*' )
	{
		if ( (*cook_tmr_ptr).cook_state == CS_COOKING )
		{
			showing_real_time = TRUE;
			last_load_ptr = &rt_last_load[tmr_posn];
		}
		else 
		{
			showing_real_time = FALSE;
			last_load_ptr = &stats2.last_load[tmr_posn];
		}
		ll_max_substep = 10;
	}
	else 
	{
		//  HP mode has a few extra steps: Progress/Done+X/Quit X; Progress %; Load Comp.
		if ( (*cook_tmr_ptr).cook_state == CS_COOKING )
		{
			showing_real_time = TRUE;
			last_load_ptr = &rt_last_load[tmr_posn];
			ll_max_substep = 13;   //  Last step (LComp Data) is available only if cooking
		}
		else 
		{
			showing_real_time = FALSE;
			last_load_ptr = &stats2.last_load[tmr_posn];
			ll_max_substep = 12;
		}
	}


	// ------------------- L e g e n d   a n d   D a t a   S u b s t e p s ------------------
	//  D I S P L A Y S
	if ( need_disp_update )
	{
		//  Up and Down buttons used to navigate the Last Load items
		if ( prog_substep > 1 ) BIT_SET( misc_leds, UP_ARROW_LED );
		if ( prog_substep < ll_max_substep ) BIT_SET( misc_leds, DOWN_ARROW_LED );

		//  For "*" mode (HP two-button Info mode), user can select any of the four timers
		if ( ll_mode == '*' )
		{
			BIT_SET( misc_leds, LEFT_TMR1_BTN_LED+LEFT_TMR2_BTN_LED+RIGHT_TMR1_BTN_LED+RIGHT_TMR2_BTN_LED );

			//  Light all timers, and blink the timer we are presently displaying
			if ( blink_tmr & BLINK_2HZ )
			{
				if ( tmr_posn == 0 ) BIT_CLEAR( misc_leds, LEFT_TMR1_BTN_LED );
				else if ( tmr_posn == 1 ) BIT_CLEAR( misc_leds, LEFT_TMR2_BTN_LED );
				else if ( tmr_posn == 2 ) BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED );
				else BIT_CLEAR( misc_leds, RIGHT_TMR2_BTN_LED );
			}
		}
		else 
		{
			//  "X" button is used to Exit
			BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED+RIGHT_X_LED );
		}
		

		//  What product was cooked (or is cooking)
		// >>> NOTE: if we add prod_btn_num to last_load info, we could light btn LED
		// if ( (*last_load_ptr).started_cdate > 0 )
		//     BIT_SET( number_btn_leds, prod_leds_tbl[(*last_load_ptr).prod_btn_num] );

		put_ptr = &main_disp.digit[0];
		switch ( prog_substep ) 
		{
		case 1:
			//  Legend Step.  For UP/DOWN Navigation, this legend looks
			//  like a menu selection.  Stuck here unless Checkmark pressed
			//  to "select" Last Load from menu and jump into info items.
			if ( ll_mode != '*' )
			{
				//  McDonalds Info Mode   
				if ( ll_mode == 'L' )
				{
					msg_sub_digit[0] = lcoded_left_text2[language_code][0];
					msg_sub_digit[1] = lcoded_left_text2[language_code][1];
				}
				else if ( ll_mode == 'R' )
				{
					msg_sub_digit[0] = lcoded_right_text2[language_code][0];
					msg_sub_digit[1] = lcoded_right_text2[language_code][1];
				}
				else msg_sub_digit[0] = ' ';

				disp_msg( mcinfo_last_load_xx_intro_msg, &main_disp.digit[0], 16 );
				//  For McD mode, Legend step is just a brief into msg
				if ( msg_is_done() ) prog_substep = 2;

			}
			else 
			{
				if ( prog_mode_active == TWO_BTN_INFO_MODE )  
				{
					//  HP Two-button Info Mode (English only ok)
					disp_info_step_id();
					put_ptr = &main_disp.digit[3];
					put_text( "LAST LOAD" );
				}
				else 
				{
					//  HP Stats Mode?
					disp_prog_step_id( stats_last_load_msg, 8 );
				}

				//  Show "L1", "L2", "R1", "R2"
				if (tmr_posn <= 1) main_disp.digit[13] = 'L';
				else main_disp.digit[13] = 'R';
				main_disp.digit[14] = '1' + (tmr_posn & 0x01);
			}
			break;
			
		case 2: 
			disp_msg( mcinfo_last_load_product_msg, &main_disp.digit[0], 8 );

			//  Show what product was cooked (NUG, McC, etc.)
			if ( (*last_load_ptr).started_cdate == 0 )  
			{    //  date = 0  ==>  no data recorded yet
				put_ptr = &main_disp.digit[8];
				put_text( "---" );
			}
			else memcpy( &main_disp.digit[8], prod[(*last_load_ptr).prod_num].abbrev, 3 );

			//  If multi-timer button allowed, show "L1", "L2", "R1", "R2"
			if ( ll_mode == '*' )
			{
				if (tmr_posn <= 1) main_disp.digit[13] = 'L';
				else main_disp.digit[13] = 'R';
				main_disp.digit[14] = '1' + (tmr_posn & 0x01);
			}
			break;

		case 3: 
			disp_msg( mcinfo_last_load_started_msg, &main_disp.digit[0], 8 );
			
			//  Uncompress the "cdate" date into conventional year-month-date.
			//  (cdate = 0 ==> this is an empty record)
			if ( (*last_load_ptr).started_cdate == 0 )  
			{
				put_ptr = &main_disp.digit[8];
				if ( language_code == LCODE_ENGLISH ) put_text( " NO DATA");
				else put_text( "---" );
			}
			//  We display date ONLY if not = today.  If date = today, we just show time.
			else if ( ((*last_load_ptr).started_cdate != tod_cdate) && (blink_tmr & BLINK_1SEC) ) 
			{
				put_ptr = &main_disp.digit[8];
				conv_cdate_to_ymd( (*last_load_ptr).started_cdate, &temp_ymd );
				put_text( tod_month_text3[temp_ymd.month] );
				*put_ptr++ = '-';
				put_2dig( temp_ymd.date, ZBLANK_NO );
			}
			else 
			{
				//  Uncompress the time into conventional hour:min:sec
				conv_ctime_to_hms( (*last_load_ptr).started_ctime, &temp_hms );
				disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[8] );
				BIT_SET( main_disp.dec_pts, DIG9_COLON );
			}
			break;

		case 4:
			disp_msg( mcinfo_last_load_actual_time_msg, &main_disp.digit[0], 8 );
			disp_time_xx_xx( (*last_load_ptr).elapsed_real_secs, &main_disp.digit[8] );
			BIT_SET( main_disp.dec_pts, DIG9_COLON );
			break;

		case 5:
			disp_msg( mcinfo_last_load_prog_time_msg, &main_disp.digit[0], 8 );
			disp_time_xx_xx( (*last_load_ptr).prog_cook_secs, &main_disp.digit[8] );
			BIT_SET( main_disp.dec_pts, DIG9_COLON );
			break;

		case 6:
		case 7:
		case 8:
			switch ( prog_substep )
			{
			case 6:  
				disp_msg( mcinfo_last_load_max_temp_msg, &main_disp.digit[0], 8 );
				temp_word = (*last_load_ptr).max_tmp_f;
				break;
			case 7:  
				disp_msg( mcinfo_last_load_min_temp_msg, &main_disp.digit[0], 8 );
				temp_word = (*last_load_ptr).min_tmp_f;
				break;
			case 8:  
				disp_msg( mcinfo_last_load_average_temp_msg, &main_disp.digit[0], 8 );
				temp_word = (*last_load_ptr).avg_tmp_f;
				break;
			}
			put_ptr = &main_disp.digit[9];
			put_tmp_value( temp_word );
			if ( (showing_real_time) && (blink_tmr & BLINK_4HZ) ) BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
			break;

		case 9:
			disp_msg( mcinfo_last_load_heat_on_msg, &main_disp.digit[0], 8 );
			
			if ( (*last_load_ptr).elapsed_real_secs > 0 )
			{
				//  Since "on secs" accumulation is independent of "elapsed secs",
				//  "elapsed" can lead "on" slightly:  if on == elapsed-1, set on = elapsed.
				temp_word = (*last_load_ptr).heat_on_secs;
				if ( temp_word == ((*last_load_ptr).elapsed_real_secs - 1) ) temp_word++;
				temp_word = ( (int32_t )100 * temp_word ) / (*last_load_ptr).elapsed_real_secs;
				//  Since "on secs" accumulation is independent of "elapsed secs",
				//  heat on secs can lead elapsed slightly:  on 10, elapsed 9 = 111%.
				if ( temp_word > 100 ) temp_word = 100;
			}
			else temp_word = 0;
			
			put_ptr = &main_disp.digit[9];
			put_3dig( temp_word, ZBLANK_YES );
			main_disp.digit[12] = '%';
			break;

		case 10: 
			disp_msg( mcinfo_last_load_ready_msg, &main_disp.digit[0], 8 );
			
			put_ptr = &main_disp.digit[8];

			//  Hidden function: hold last prod btn to display "seconds since ready"
			if ( key_is_pressed(last_prod_key) )
			{
				put_text( "T-" );
				put_xdig( (*last_load_ptr).secs_since_ready );
			}
			//  Normal display: Ready YES or NO
			else 
			{
				if ( (*last_load_ptr).secs_since_ready <= CM_READY_BEFORE_START_OK_SECS )
					put_text( lcoded_yes_text4[language_code] );
				else put_text( lcoded_no_text4[language_code] );
			}

			break;


			// - - - -  T h e s e   s t e p s   n o t   i n   M c D   I n f o  - - - -
		case 11:
			//  In Progress, Quit Early, or Done +X seconds
			if ( showing_real_time )
			{
				//  This LL is still active -- still cooking right now
				if ( (*last_load_ptr).cook_substate == CS_COOKING_COOK_EOC ) put_text( "*DONE*" );
				else put_text( "COOKING" );
				disp_time_xx_xx( (*last_load_ptr).eoc_or_rem_secs, &main_disp.digit[8] );
				BIT_SET( main_disp.dec_pts, DIG9_COLON );
			}
			else if ( (*last_load_ptr).cook_substate == CS_COOKING_COOK_EOC )
			{    //  Reached "DONE" -- how long did it beep before acknowledge?
				put_text( " *DONE* + " );
				if ( (*last_load_ptr).eoc_or_rem_secs <= 99 )
				{
					put_xdig( (*last_load_ptr).eoc_or_rem_secs );
				}
				else {    //  Need to back up 1 place to fit 3-digit number in
					put_ptr--;
					temp_word = (*last_load_ptr).eoc_or_rem_secs;
					if ( temp_word > 999 ) temp_word = 999;
					put_3dig( temp_word, ZBLANK_YES );     
				}
				put_text( " SEC" );
			}
			else 
			{    //  Quit Early, with time left on the clock
				put_text( "QUIT AT" );
				disp_time_xx_xx( (*last_load_ptr).eoc_or_rem_secs, &main_disp.digit[8] );
				BIT_SET( main_disp.dec_pts, DIG9_COLON );
				put_ptr = &main_disp.digit[13];
				put_text( "REM" );
			}
			break;

		case 12:
			if ( showing_real_time ) put_text( "PROGRESS" );
			else put_text( "ACT/PROG" );
			if ( (*last_load_ptr).prog_cook_secs > 0 )
			{
				temp_word = (int32_t )100 * (*last_load_ptr).elapsed_real_secs / (*last_load_ptr).prog_cook_secs;
			}
			else temp_word = 0;
			if ( temp_word > 999 ) temp_word = 999;
			put_ptr = &main_disp.digit[9];
			put_3dig( temp_word, ZBLANK_YES );
			main_disp.digit[12] = '%';
			break;

		case 13:
			//  We should only be able to activate this step if cooking right now!
			//  If we are here and cook cycle stops, jump to the "DONE +3 SECS" display.
			if ( showing_real_time )   
			{
				uint8_t i;
				//  During cook cycle, show actual tmp and load compensation info
				//        3 1 5 � F   L C - X X �   x.x x 
				if ( (sys1.fryer_type & ft_SPLIT_VAT) && (tmr_posn <= 1) ) i = LEFT_TMP;
				else i = RIGHT_TMP;
				put_ptr = &main_disp.digit[0];
				put_tmp_reading( rtd[i].user_value, rtd[i].status );
				
				//  Load Compensation Information:
				//  Temp dif = "deg below reference".  Positive value = below.  
				//  We'll display positive value as "-XX", neg value as "+XX"
				put_ptr = &main_disp.digit[6];
				put_text( "LC" );

				TempInt16 = (*cook_tmr_ptr).deg_f_below_lc_ref;
				main_disp.digit[8] = '-';
				if ( TempInt16 < 0 ) 
				{
					main_disp.digit[8] = '+';
					TempInt16 = -TempInt16;
				}
				put_ptr = &main_disp.digit[9];
				if ( TempInt16 <= 99 ) 
				{
					put_2dig( TempInt16, ZBLANK_NO );
					main_disp.digit[11] = CHAR_DEGREE;
				}
				else put_3dig( TempInt16, ZBLANK_NO );

				//  Display ticks per second as a.bc (nominal 100 ticks = "1.00")
				put_ptr = &main_disp.digit[13];
				put_3dig( (*cook_tmr_ptr).lc_adj_ticks_per_sec, ZBLANK_NO );
				BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
			}
			else 
			{
				prog_substep = 5;
			}
			break;

		}  // end of switch
	}

	//  K e y   H a n d l e r 

	//  For all ll_mode's:
	//     UP/DOWN keys always navigate up and down through the Last Load info items.
	//  
	//  If ll_mode == '*' (HP two-button info mode) 
	//     Timer buttons can be used to select any of the four timers.
	//     Left/Right keys are returned to the caller for navigation handling.
	//
	//  Else ll_mode == 'L', 'R', or 'A':
	//     "X" button is used to escape from Last Load and return to previous menu.
	//     ('X' button handled here locally)     

	if ( new_key != 0 )
	{
		if ( new_key == UP_ARROW_KEY )
		{
			//  The UP button steps backward (up)  (in McD mode, can't back up to legend)
			if ( (prog_substep > 2) || ((ll_mode == '*') && (prog_substep > 1)) )
			{
				prog_substep--;
				set_blink_tmr( 0 );
			}
			else do_bad_key_sound();

			new_key = 0;
		}
		else if ( new_key == DOWN_ARROW_KEY )
		{
			//  The DOWN button steps forward (down) from "Legend" to the last substep
			if ( prog_substep < ll_max_substep )
			{
				prog_substep++;
				set_blink_tmr( 0 );
			}
			else do_bad_key_sound();

			new_key = 0;
		}
	}


	//  If '*' Henny Penny two-button info mode, user can select timers
	//  directly using the four Timer buttons.
	if ( (new_key != 0) && (ll_mode == '*') )
	{
		//  Henny Penny two-button Info Mode lets you select any timer
		if ( new_key == LEFT_TMR1_KEY )
		{
			tmr_posn = 0;
			cook_tmr_ptr = &left_side.cook_tmr[0];
			new_key = 0;
		}
		else if ( new_key == LEFT_TMR2_KEY )
		{
			tmr_posn = 1;
			cook_tmr_ptr = &left_side.cook_tmr[1];
			new_key = 0;
		}
		else if ( new_key == RIGHT_TMR1_KEY )
		{
			tmr_posn = 2;
			cook_tmr_ptr = &right_side.cook_tmr[0];
			new_key = 0;
		}
		else if ( new_key == RIGHT_TMR2_KEY )
		{
			tmr_posn = 3;
			cook_tmr_ptr = &right_side.cook_tmr[1];
			new_key = 0;
		}
	}

	//  If NOT Henny Penny two-button info mode, then "X" exits Last Load info
	//  and returns to the previous menu.
	if ( (new_key == RIGHT_X_KEY) && (ll_mode != '*') )
	{
		//  Exit from this menu returns to normal operation
		return_to_previous_prog_mode();
		start_song( menu_exit_song );
	}


	//  Else pass other keys / navigation keys back to outer block below


}  // end of routine




/*-----------------------------------------------------------------------------
*  s h o w _ i o _ b o a r d _ i n p s _ i n f o
*
*-----------------------------------------------------------------------------*/
void show_io_board_inps_info( const uint8_t nav_mode,
const uint8_t left_side_visible,
const uint8_t show_gas_inps )
// nav mode:  UP_DOWN_NAV_MODE or LEFT_RIGHT_NAV_MODE
{
	static uint16_t prev_dig_inputs;

	//  I n i t ?
	if (prog_substep == 0)
	{
		//  reset the message display
		prog_id_msg_step = 0;

		prev_dig_inputs = dig_inputs;
		
		prog_substep++;
	}

	//  Gas Fryer, or EA or Panel Test mode, we generally show gas inputs,
	//  since the gas fryers have more inputs than the electrics


	//  For MFG MODE Fryer Test mode: We will be testing each high limit with a heat gun
	//  or torch or something to manually trip it out.  Sound a long beep when it trips out,
	//  and sound a "good event" beep when it is reset.
	if ( (dig_inputs != prev_dig_inputs) && (prog_mode_active == MFG_MODE)
			&& (prog_mfg_mode_type == MFG_FRYER_TEST) )
	{
		if ( sys1.fryer_type & ft_SPLIT_VAT )
		{
			if ( (dig_inputs & DINP_LEFT_HIGH_LIMIT_OK)
					!= (prev_dig_inputs & DINP_LEFT_HIGH_LIMIT_OK) )
			{
				if ( dig_inputs & DINP_LEFT_HIGH_LIMIT_OK )
					start_song( good_event_song );   //  HL good now -- just got reset
				else start_song( medium_beep_song );  //  HL just tripped out
			}
		}
		if ( (dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK)
				!= (prev_dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK) )
		{
			if ( dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK )
				start_song( good_event_song );     //  HL good now -- just got reset
			else start_song( medium_beep_song );    //  HL just tripped out
		}
	}     
	prev_dig_inputs = dig_inputs;


	//  D I S P L A Y S 
	if (need_disp_update)
	{
		//  Navigation: 
		//  Tech Mode: Navigate with UP/DOWN.  View substeps here with LEFT/RIGHT.
		//  Old Info Mode: Navigate with LEFT/RIGHT.  View substeps here with UP/DOWN.
		//  Caller should have already taken care of Navigation LED's.

		if ( prog_substep == 3 ) 
		{
			if ( nav_mode == LEFT_RIGHT_NAV_MODE ) BIT_SET( misc_leds, UP_ARROW_LED );
			else if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, LEFT_ARROW_LED );
			
			put_ptr = &main_disp.digit[0];
			put_text( "0000000000000000" );
			if ( shift_reg[0] & 0x80 ) main_disp.digit[0] = '1';
			if ( shift_reg[0] & 0x40 ) main_disp.digit[1] = '1';
			if ( shift_reg[0] & 0x20 ) main_disp.digit[2] = '1';
			if ( shift_reg[0] & 0x10 ) main_disp.digit[3] = '1';
			if ( shift_reg[0] & 0x08 ) main_disp.digit[4] = '1';
			if ( shift_reg[0] & 0x04 ) main_disp.digit[5] = '1';
			if ( shift_reg[0] & 0x02 ) main_disp.digit[6] = '1';
			if ( shift_reg[0] & 0x01 ) main_disp.digit[7] = '1';
			
			if ( shift_reg[1] & 0x80 ) main_disp.digit[8] = '1';
			if ( shift_reg[1] & 0x40 ) main_disp.digit[9] = '1';
			if ( shift_reg[1] & 0x20 ) main_disp.digit[10] = '1';
			if ( shift_reg[1] & 0x10 ) main_disp.digit[11] = '1';
			if ( shift_reg[1] & 0x08 ) main_disp.digit[12] = '1';
			if ( shift_reg[1] & 0x04 ) main_disp.digit[13] = '1';
			if ( shift_reg[1] & 0x02 ) main_disp.digit[14] = '1';
			if ( shift_reg[1] & 0x01 ) main_disp.digit[15] = '1';
			
		}
		else if ( prog_substep == 2 ) 
		{
			if ( nav_mode == LEFT_RIGHT_NAV_MODE ) BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
			else if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );

			/*  Display step id  */
			put_ptr = &main_disp.digit[0];
			put_text( "OPTO" );

			//  4.  I N P      H D E   H D E        (Elec Fryers)
			//  O P T O        / / /   / / /   Checkmark = Full Wave;  Blinking H = Half Wave; 

			//  4.  I N P      H D F M H D F M      (Gas fryers or EA Test Mode)
			//  O P T O        / / / / / / / / 

			//  Display "_" to start with, then change the "active" inputs to
			//  instead show their corresponding single-character abbreviation.

			if ( left_side_visible )
			{
				//  Left side H D E  (or  H D V G for Gas)
				if ( !(dig_inputs & DINP_LEFT_HIGH_LIMIT_OK) ) main_disp.digit[8] = '_';
				else if ( !(dig_inputs_halfwave & DINP_LEFT_HIGH_LIMIT_OK) ) main_disp.digit[8] = CHAR_CHECKMARK;
				else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[8] = 'H';

				if ( !(dig_inputs & DINP_LEFT_DRAIN_SW_IS_CLOSED) ) main_disp.digit[9] = '_';
				else if ( !(dig_inputs_halfwave & DINP_LEFT_DRAIN_SW_IS_CLOSED) ) 
					main_disp.digit[9] = CHAR_CHECKMARK;
				else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[9] = 'H';

				if ( !(dig_inputs & DINP_LEFT_ELEMENTS_ARE_DOWN) ) main_disp.digit[10] = '_';
				else if ( !(dig_inputs_halfwave & DINP_LEFT_ELEMENTS_ARE_DOWN) ) 
					main_disp.digit[10] = CHAR_CHECKMARK;
				else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[10] = 'H';

				if ( show_gas_inps )
				{
					if ( !(dig_inputs & DINP_LEFT_IGN_MV_INP) ) main_disp.digit[11] = '_';
					else if ( !(dig_inputs_halfwave & DINP_LEFT_IGN_MV_INP) ) main_disp.digit[11] = CHAR_CHECKMARK;
					else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[11] = 'H';
				}
			}
			
			//  Right side H D E  (or  H D V G for Gas)
			if ( !(dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK) ) main_disp.digit[12] = '_';
			else if ( !(dig_inputs_halfwave & DINP_RIGHT_HIGH_LIMIT_OK) ) main_disp.digit[12] = CHAR_CHECKMARK;
			else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[12] = 'H';

			if ( !(dig_inputs & DINP_RIGHT_DRAIN_SW_IS_CLOSED) ) main_disp.digit[13] = '_';
			else if ( !(dig_inputs_halfwave & DINP_RIGHT_DRAIN_SW_IS_CLOSED) ) 
				main_disp.digit[13] = CHAR_CHECKMARK;
			else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[13] = 'H';

			if ( !(dig_inputs & DINP_RIGHT_ELEMENTS_ARE_DOWN) ) main_disp.digit[14] = '_';
			else if ( !(dig_inputs_halfwave & DINP_RIGHT_ELEMENTS_ARE_DOWN) )
				main_disp.digit[14] = CHAR_CHECKMARK;
			else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[14] = 'H';
			
			if ( show_gas_inps )
			{
				if ( !(dig_inputs & DINP_RIGHT_IGN_MV_INP) ) main_disp.digit[15] = '_';
				else if ( !(dig_inputs_halfwave & DINP_RIGHT_IGN_MV_INP) ) main_disp.digit[15] = CHAR_CHECKMARK;
				else if ( blink_tmr & BLINK_4HZ ) main_disp.digit[15] = 'H';
			}
		}          
		/*  Normal display: legend & inputs only...  */
		else 
		{
			if ( nav_mode == LEFT_RIGHT_NAV_MODE )
			BIT_SET( misc_leds, DOWN_ARROW_LED );
			else if ( blink_tmr & BLINK_2HZ )
			BIT_SET( misc_leds, RIGHT_ARROW_LED );

			if ( prog_mode_active == TWO_BTN_INFO_MODE )
			{
				disp_info_step_id();
				put_text( " INPS" );
			}
			else {
				disp_prog_step_id( tech_dig_inputs_msg, 8 );
			}

			//  4.  I N P       H D E   H D E       (Elec Fryers)
			//  4.  I N P       H D V M H D V M     (Gas Fryers or EA Test Mode)
			//  - - - - - - - - - - - - - - - -

			//  Display "_" to start with, then change the "active" inputs to
			//  instead show their corresponding single-character abbreviation.
			if ( left_side_visible )
			{
				if ( dig_inputs & DINP_LEFT_HIGH_LIMIT_OK ) 
				main_disp.digit[8]  = 'H';
				else main_disp.digit[8]  = '_';

				if ( dig_inputs & DINP_LEFT_DRAIN_SW_IS_CLOSED ) 
				main_disp.digit[9]  = 'D';
				else main_disp.digit[9]  = '_';

				if ( dig_inputs & DINP_LEFT_ELEMENTS_ARE_DOWN )   //  = Fan Switch on gas fryers
				{
					if ( show_gas_inps )
					{
						main_disp.digit[10]  = 'F';   //  Fan (vacuum)
						if ( (oc_left_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED)
								&& (prog_mode_active != MFG_MODE) )
						BIT_SET( main_disp.dec_pts, DIG10_DEC_PT );
					}
					else main_disp.digit[10]  = 'E';   //  Elements
				}
				else main_disp.digit[10]  = '_';

				if ( show_gas_inps )
				{
					if ( dig_inputs & DINP_LEFT_IGN_MV_INP ) 
					main_disp.digit[11]  = 'M';
					else main_disp.digit[11]  = '_';
				}
			}               

			if ( dig_inputs & DINP_RIGHT_HIGH_LIMIT_OK ) 
			main_disp.digit[12]  = 'H';
			else main_disp.digit[12]  = '_';

			if ( dig_inputs & DINP_RIGHT_DRAIN_SW_IS_CLOSED ) 
			main_disp.digit[13]  = 'D';
			else main_disp.digit[13]  = '_';

			if ( dig_inputs & DINP_RIGHT_ELEMENTS_ARE_DOWN )       //  = Fan Switch on gas fryers
			{
				if ( show_gas_inps )
				{
					main_disp.digit[14]  = 'F';   //  Fan (vacuum)
					if ( (oc_right_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED)
							&& (prog_mode_active != MFG_MODE) )
					BIT_SET( main_disp.dec_pts, DIG14_DEC_PT );
				}
				else main_disp.digit[14]  = 'E';   //  Elements
			}
			else main_disp.digit[14]  = '_';

			if ( show_gas_inps )
			{
				if ( dig_inputs & DINP_RIGHT_IGN_MV_INP ) 
				main_disp.digit[15]  = 'M';   //  MV input from ign module
				else main_disp.digit[15]  = '_';
			}
		}          
	}


	//  K E Y   H A N D L E R
	//  Navigation is different depending on Tech Mode or Old Info Mode
	if ( new_key == 0 )
	{
		//  no new keys pressed...
	}
	
	else if ( ((new_key == DOWN_ARROW_KEY) && (nav_mode == LEFT_RIGHT_NAV_MODE))
			|| ((new_key == RIGHT_ARROW_KEY) && (nav_mode == UP_DOWN_NAV_MODE)) )
	{
		//  advance to "show outputs and inputs" display
		if ( prog_substep < 3 )
		prog_substep++;
		else do_bad_key_sound();
		new_key = 0;
	}

	else if ( ((new_key == UP_ARROW_KEY) && (nav_mode == LEFT_RIGHT_NAV_MODE))
			|| ((new_key == LEFT_ARROW_KEY) && (nav_mode == UP_DOWN_NAV_MODE)) )
	{
		//  return toward normal "show inputs only" display
		if ( prog_substep > 1 )
		{
			prog_substep--;
			prog_id_msg_step = 0;
		}
		else do_bad_key_sound();
		new_key = 0;
	}

	//  Else all other keys -- i.e. for navigation -- are returned to the caller     
}


/*-----------------------------------------------------------------------------
*  s h o w _ e l e c t _ h e a t _ o u t p s _ i n f o
*
*-----------------------------------------------------------------------------*/
static  uint8_t manual_ctrl_active_yn;

void show_elec_heat_outps_info( const uint8_t outp_info_ctrl_code,
const uint8_t left_side_visible )
/*  'A' = Automatic mode ONLY!  (no manual ctrl allowed)  */
/*  'M' = Manual mode ONLY! (always manual -- no auto)    */
{                             /*  'E' = Either mode: Start in Auto -- allow Manual      */

	/*  I n i t ?  */
	if ( prog_substep == 0 )
	{
		/*  reset the message display  */
		prog_id_msg_step = 0;

		/*  If used in 'Always Manual Control' mode -- ie Mfg Test mode -- 
	*  make sure we start out with all output in the OFF position.  */
		if ( outp_info_ctrl_code == 'M' )
		{
			manual_ctrl_active_yn = YN_YES;
			oc_heat_req_direct_io_ctrl = TRUE;
			BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_OUTPS );
			BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_OUTPS );
		}
		/*  Else start out in normal automatic control mode...  */
		else manual_ctrl_active_yn = YN_NO;          

		prog_substep++;
	}

	/*  S a f e t y -- continually review/set the manual control flag.
*  Are we allowed to have manual control of the outputs?  Or do we ALWAYS have manual control? 
*  (If manual control is Optional -- ie in Tech mode -- we'll leave "active" setting as is.)  */
	if ( outp_info_ctrl_code == 'A' )          /*  Automatic only?...  */
	{
		manual_ctrl_active_yn = YN_NO;
	}
	else if ( outp_info_ctrl_code == 'M' )     /*  Manual only?...  */
	{
		manual_ctrl_active_yn = YN_YES;
	}
		
	//  If currently doing MANUAL control -- take direct control of all the HEAT outputs!
	//  (We need to continually re-assert that we are taking control of the outputs)
	if ( manual_ctrl_active_yn == YN_YES )
	{
		oc_heat_req_direct_io_ctrl = TRUE;
		//  Auto-off for HEAT outputs only: 
		//  If heat is ON, and no keys pressed for a long time -- toggle heat back off...
		//  OR Line test of mfg mode has shorter allowable on time per Ken Williams.
		if (( key_inputs_idle_secs >= 30 ) ||
				(( prog_mode_active == MFG_MODE ) && ( prog_mfg_mode_type == MFG_FRYER_TEST ) && 
					(key_inputs_idle_secs >= 16 ))) 
		{
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			{
				/*  turn outputs off after 30 seconds...  */
				BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_ON );
				start_song( short_beep_song );
			}
			if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
			{
				/*  turn outputs off after 30 seconds...  */
				BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_ON );
				start_song( short_beep_song );
			}
		}
	}

	/*  D I S P L A Y S  */
	if ( need_disp_update )
	{
		//  Navigation LED's handled by the caller

		//  If Manual Control is allowed, light the leds above the number buttons
		if ( outp_info_ctrl_code != 'A' )
		{
			if ( left_side_visible )
			BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED );
			BIT_SET( number_btn_leds, N6_BTN_LED+N7_BTN_LED );
		}

		//  Each vat has a Primary heat output and a regulating Heat output
		if ( left_side_visible )
		{
			put_ptr = &main_disp.digit[8];
			put_text( "S-H-" );
		}
		put_ptr = &main_disp.digit[12];
		put_text( "S-H-" );

		/*  Display step id, or indicate which fault status display...  */
		put_ptr = &main_disp.digit[0];
		
		/*  N o r m a l   O n / O f f   S t a t u s :  * if on, _ if off, (* or _ blinking if fault)  */
		/*  Put the Legend at the left side of the display  */
		if ( prog_mode_active == TWO_BTN_INFO_MODE )
		{
			disp_info_step_id();
			put_text( " OUTP" );
		}
		else disp_prog_step_id( tech_heat_outputs_test_msg, 8 );

		//  Left side heat output
		if ( left_side_visible )
		{
			if ( left_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
			main_disp.digit[9] = '*';
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			main_disp.digit[11] = '*';
		}
		if ( right_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
		main_disp.digit[13] = '*';
		if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
		main_disp.digit[15] = '*';

	}


	//  K E Y   H A N D L E R
	//  Now see what new key (if any) was pressed.
	//  (new_key is reset to 0 below -- no keys passed out of this routine)
	switch ( new_key )
	{
	case 0:
		// no key pressed...
		break;

	case NUMBER_1_KEY:  //  Left side heat outputs
	case NUMBER_2_KEY: 
		if ( left_side_visible )
		{
			//  If manual control is allowed but not yet active, activate it now...
			if ( (manual_ctrl_active_yn != YN_YES) && (outp_info_ctrl_code == 'E') )
			{
				//  Begin manual control of the outputs!
				manual_ctrl_active_yn = YN_YES;
				oc_heat_req_direct_io_ctrl = TRUE;
			}
			//  If manual control allowed, toggle the output now...
			if ( manual_ctrl_active_yn == YN_YES )
			{
				if ( new_key == NUMBER_1_KEY )
				left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_HEAT_PRIMARY_ON;
				else left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_HEAT_ON;
			}
			else do_bad_key_sound();
		}
		else do_bad_key_sound();

		new_key = 0;
		break;

	case NUMBER_6_KEY:  //  Right side heat outputs
	case NUMBER_7_KEY:
		//  If manual control is allowed but not yet active, activate it now...
		if ( (manual_ctrl_active_yn != YN_YES) && (outp_info_ctrl_code == 'E') )
		{
			//  Begin manual control of the outputs!
			manual_ctrl_active_yn = YN_YES;
			oc_heat_req_direct_io_ctrl = TRUE;
		}
		//  If manual control allowed, toggle the output now...
		if ( manual_ctrl_active_yn == YN_YES )
		{
			if ( new_key == NUMBER_6_KEY )
			right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_HEAT_PRIMARY_ON;
			else right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_HEAT_ON;
		}
		else do_bad_key_sound();

		new_key = 0;
		break;

		//  Else all other keys -- i.e. for navigation -- passed back to the caller
	} 


}

/*-----------------------------------------------------------------------------
*  s h o w _ g a s _ h e a t _ o u t p s _ i n f o
*
*-----------------------------------------------------------------------------*/

void show_gas_heat_outps_info( const uint8_t outp_info_ctrl_code,
const uint8_t left_side_visible )
/*  'A' = Automatic mode ONLY!  (no manual ctrl allowed)  */
/*  'M' = Manual mode ONLY! (always manual -- no auto)    */
{                             /*  'E' = Either mode: Start in Auto -- allow Manual      */

	//  For Split Vat, we need to use left-side displays.  Initially, these
	//  displays are used by the step ID and the legend message. If split vat,
	//  the legend will display only once, then the outputs will take over
	//  the left display. (We'll set prog_step to 2 after 1st msg cycle complete.)

	/*  I n i t ?  */
	if ( prog_substep == 0 )
	{
		/*  reset the message display  */
		prog_id_msg_step = 0;
		prog_tmr = 40;

		/*  If used in 'Always Manual Control' mode -- ie Mfg Test mode -- 
	*  make sure we start out with all output in the OFF position.  */
		if ( outp_info_ctrl_code == 'M' )
		{
			manual_ctrl_active_yn = YN_YES;
			oc_heat_req_direct_io_ctrl = TRUE;
			BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_OUTPS );
			BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_OUTPS );
		}
		/*  Else start out in normal automatic control mode...  */
		else manual_ctrl_active_yn = YN_NO;          

		prog_substep++;
	}


	/*  S a f e t y -- continually review/set the manual control flag.
*  Are we allowed to have manual control of the outputs?  Or do we ALWAYS have manual control? 
*  (If manual control is Optional -- ie in Tech mode -- we'll leave "active" setting as is.)  */
	if ( outp_info_ctrl_code == 'A' )          /*  Automatic only?...  */
	{
		manual_ctrl_active_yn = YN_NO;
	}
	else if ( outp_info_ctrl_code == 'M' )     /*  Manual only?...  */
	{
		manual_ctrl_active_yn = YN_YES;
	}
		
	//  If currently doing MANUAL control -- take direct control of all the HEAT outputs!
	//  (We need to continually re-assert that we are taking control of the outputs)
	if ( manual_ctrl_active_yn == YN_YES )
	{
		oc_heat_req_direct_io_ctrl = TRUE;
		//  Auto-off for HEAT outputs only: 
		//  If heat is ON, and no keys pressed for a long time -- toggle heat back off...
		if ( key_inputs_idle_secs >= 30 )
		{
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			{
				/*  turn outputs off after 30 seconds...  */
				BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_ON );
				start_song( short_beep_song );
			}
			if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
			{
				/*  turn outputs off after 30 seconds...  */
				BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_ON );
				start_song( short_beep_song );
			}
		}
	}

	/*  D I S P L A Y S  */
	if ( need_disp_update )
	{
		//  Navigation LED's handled by the caller

		//  If Manual Control is allowed, light the leds above the number buttons
		if ( outp_info_ctrl_code != 'A' )
		{
			if ( left_side_visible )
			BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED+N3_BTN_LED+N4_BTN_LED );
			BIT_SET( number_btn_leds, N6_BTN_LED+N7_BTN_LED+N8_BTN_LED+N9_BTN_LED );
		}

		//  Each vat has a Fan, Safety, Ignition, and Heat outputs.
		//  On split vats, there is only one Fan, so the left and right outputs
		//  are logic OR'd to drive the actual fan relay.
		if ( (left_side_visible) && (prog_substep >= 2) )
		{
			put_ptr = &main_disp.digit[0];
			put_text( "F-S-I-H-" );
		}
		put_ptr = &main_disp.digit[8];
		put_text( "F-S-I-H-" );

		//  Display step id, or indicate which fault status display... 
		put_ptr = &main_disp.digit[0];
		
		//  Put the Legend at the left side of the display
		if ( left_side_visible && (prog_substep == 1) )
		{ 
			//  Msg Cycling: On split vat, we only do one cycle on the ID msg, then we need
			//  to take over the left-side display to display the left side outputs.
			if ( prog_tmr == 0 )
			{
				prog_substep = 2;
			}
		}
		//  On full vat, we never leave substep 1.  On split, we display title for a while,
		//  then we advance to substep 2 and we display the left side outputs in the left disp.
		if ( prog_substep == 1 )
		{
			if ( prog_mode_active == TWO_BTN_INFO_MODE )
			{
				disp_info_step_id();
				put_text( " OUTP" );
			}
			else {
				disp_prog_step_id( tech_heat_outputs_test_msg, 8 );
			}
		}

		//  Left side heat output (only if left side visible, & substep >= 2)
		if ( left_side_visible && (prog_substep >= 2) )
		{
			if ( left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON ) 
			main_disp.digit[1] = '*';
			if ( left_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
			main_disp.digit[3] = '*';
			if ( left_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
			main_disp.digit[5] = '*';
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			main_disp.digit[7] = '*';
			//  If we see the pressure switch input, light the DEC PT near "F"
			if ( !(left_vat.input_status & fm_NO_DRAFT) ) 
			BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
			//  If we see the ignition MV input, light the DEC PT near "I"
			if ( left_vat.input_status & fm_GAS_IGN_MV_INP ) 
			BIT_SET( main_disp.dec_pts, DIG4_DEC_PT );
		}

		if ( right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON ) 
		main_disp.digit[9] = '*';
		if ( right_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
		main_disp.digit[11] = '*';
		if ( right_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
		main_disp.digit[13] = '*';
		if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
		main_disp.digit[15] = '*';
		//  If we see the pressure switch input, light the DEC PT near "F"
		if ( !(right_vat.input_status & fm_NO_DRAFT) ) 
		BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
		//  If we see the ignition MV input, light the DEC PT near "I"
		if ( right_vat.input_status & fm_GAS_IGN_MV_INP ) 
		BIT_SET( main_disp.dec_pts, DIG12_DEC_PT );
	}


	//  K E Y   H A N D L E R
	//  Now see what new key (if any) was pressed.
	//  (new_key is reset to 0 below -- no keys passed out of this routine)
	switch ( new_key )
	{
	case 0:
		// no key pressed...
		break;

	case NUMBER_1_KEY:  //  Left side heat outputs
	case NUMBER_2_KEY: 
	case NUMBER_3_KEY: 
	case NUMBER_4_KEY: 
		if ( left_side_visible )
		{
			//  If still on substep 1 (show legend) go immediately to substep 2
			prog_substep = 2;
			//  If manual control is allowed but not yet active, activate it now...
			if ( (manual_ctrl_active_yn != YN_YES) && (outp_info_ctrl_code == 'E') )
			{
				//  Begin manual control of the outputs!
				manual_ctrl_active_yn = YN_YES;
				oc_heat_req_direct_io_ctrl = TRUE;
			}
			//  If manual control allowed, toggle the output now...
			if ( manual_ctrl_active_yn == YN_YES )
			{
				if ( new_key == NUMBER_1_KEY )
				left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_GAS_DRAFT_FAN_ON;
				else if ( new_key == NUMBER_2_KEY )
				left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_HEAT_PRIMARY_ON;
				else if ( new_key == NUMBER_3_KEY )
				left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_GAS_IGN_MOD_ON;
				else left_vat.outp_ctrl_data = left_vat.outp_ctrl_data ^ fm_HEAT_ON;
			}
			else do_bad_key_sound();
		}
		else do_bad_key_sound();

		new_key = 0;
		break;

	case NUMBER_6_KEY:  //  Right side heat outputs
	case NUMBER_7_KEY:
	case NUMBER_8_KEY:
	case NUMBER_9_KEY:
		//  If manual control is allowed but not yet active, activate it now...
		if ( (manual_ctrl_active_yn != YN_YES) && (outp_info_ctrl_code == 'E') )
		{
			//  Begin manual control of the outputs!
			manual_ctrl_active_yn = YN_YES;
			oc_heat_req_direct_io_ctrl = TRUE;
		}
		//  If manual control allowed, toggle the output now...
		if ( manual_ctrl_active_yn == YN_YES )
		{
			if ( new_key == NUMBER_6_KEY )
			right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_GAS_DRAFT_FAN_ON;
			else if ( new_key == NUMBER_7_KEY )
			right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_HEAT_PRIMARY_ON;
			else if ( new_key == NUMBER_8_KEY )
			right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_GAS_IGN_MOD_ON;
			else right_vat.outp_ctrl_data = right_vat.outp_ctrl_data ^ fm_HEAT_ON;
		}
		else do_bad_key_sound();

		new_key = 0;
		break;

		//  Else all other keys -- i.e. for navigation -- passed back to the caller
	} 
}


/*-----------------------------------------------------------------------------
*  s h o w _ a d _ c h _ x _ i n p _ i n f o
*
*-----------------------------------------------------------------------------*/
#define ANALOG_ID_DISP_16THS (30*16)    //  Hang time for Channel ID display
void show_ad_ch_x_inp_info( const uint8_t nav_mode )
{
static uint8_t show_bits;
       uint16_t temp_word;

	//  I n i t ?  
	if (prog_substep == 0)
	{
		//  reset the message display
		prog_id_msg_step = 0;
		if ( ad_ch_x_input.ch_index > AD_MAX_INDEX )
		{
			ad_ch_x_input.ch_index = AD_MAX_INDEX;
		}
		prog_tmr = 0;
		prog_substep = 1;
	}

	//  D I S P L A Y S
	//  Substep 1 -- showing external a-to-d readings
	
	if ( need_disp_update )
	{
		//  Navigation LED's handled by caller.  Blink the channel select LED's.
		if ( nav_mode == LEFT_RIGHT_NAV_MODE )
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
		else if ( blink_tmr & BLINK_2HZ )
		BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
		BIT_SET( number_btn_leds, N10_BTN_LED );
		
		//  Display Info Mode or Tech Mode step
		if ( prog_tmr > 0 )
		{
			//  Display a label identifying the presently selected channel
			put_ptr = &main_disp.digit[0];
			// External A/D channels:
			put_text( ad_ch_x_id_text8[ad_ch_x_input.ch_index] );					
		}
		else if ( prog_mode_active == TWO_BTN_INFO_MODE )
		{
			disp_info_step_id();
			put_ptr = &main_disp.digit[2];
			put_text( "ANALOG" );
		}
		else disp_prog_step_id( tech_ad_ch_x_msg, 8 ); 

		//  m m m m m m m m   < X > 1.2 3 V  (volts)
		//  m m m m m m m m   < X > 1 2 3 4  (bits)
		//  - - - - - - - - - - - - - - - -
		main_disp.digit[8] = '<';
		main_disp.digit[9] = hex_char[ad_ch_x_input.ch_index];
		main_disp.digit[10] = '>';

		//  Display the integer millivolts value in digit[12]..[15],
		//  then turn the dig[12] decimal point on to look like volts.
		put_ptr = &main_disp.digit[12];
		if ( show_bits )
		{
			//  Display as a-to-d bits...
			put_4dig( (ad_ch_x_input.a_to_d_bits_4f+0x08)>>4, ZBLANK_YES );
		}
		else 
		{
			//  Else display as volts: 1.23V (round up, display only two decimal places)
			//  For regular A-to-D, we have 5000 millivolts per 4095 bits.               
			temp_word = (ad_ch_x_input.a_to_d_bits_4f+0x08) >> 4;
			temp_word = (int32_t )AD_VREF_POS_MV * temp_word / AD_MAX_BITS;
			
			//  Round to two decimal places
			put_3dig( (temp_word+5)/10, ZBLANK_NO );
			main_disp.digit[15] = 'V';
			BIT_SET( main_disp.dec_pts, DIG12_DEC_PT );
		}
	}


	//  LEFT/RIGHT keys used to step through substeps shown above
	//  (new_key reset to 0 below -- no keys passed out of this routine)
	if ( new_key == 0 )
	{
		//  No new key pressed
	}
	else if ( ((nav_mode == LEFT_RIGHT_NAV_MODE) && (new_key == UP_ARROW_KEY)) ||
			((nav_mode == UP_DOWN_NAV_MODE) && (new_key == RIGHT_ARROW_KEY)) )
	{
		prog_tmr = ANALOG_ID_DISP_16THS;
		if ( ad_ch_x_input.ch_index < AD_MAX_INDEX ) ad_ch_x_input.ch_index++;
		else ad_ch_x_input.ch_index = 0;
		new_key = 0;
	}

	else if ( ((nav_mode == LEFT_RIGHT_NAV_MODE) && (new_key == DOWN_ARROW_KEY)) ||
			((nav_mode == UP_DOWN_NAV_MODE) && (new_key == LEFT_ARROW_KEY)) )
	{
		prog_tmr = ANALOG_ID_DISP_16THS;
		if ( ad_ch_x_input.ch_index > 0 ) ad_ch_x_input.ch_index--;
		else ad_ch_x_input.ch_index = AD_MAX_INDEX;
		new_key = 0;
	}

	else if ( new_key == NUMBER_10_KEY )
	{
		//  We'll let #10 toggle units between volts and bits
		show_bits = !show_bits;
		prog_tmr = ANALOG_ID_DISP_16THS;
		new_key = 0;
	}
	//  Else all other keys -- i.e. for navigation -- passed back to caller for handling
}


/*-----------------------------------------------------------------------------
*  s h o w _ c p u _ t m p _ a n d _ c p u _ i n f o 
*
*-----------------------------------------------------------------------------*/
static void show_cpu_tmp_and_cpu_info( void )
{
	//  I n i t ?
	if (prog_substep == 0)
	{
		//  reset the message display
		prog_id_msg_step = 0;
		
		prog_substep++;
	}

	//  D I S P L A Y S
	if ( need_disp_update )
	{
		//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
		//         We only need to turn on whatever leds/dec pts we actively want on.

		//  Light the "BACK" and "NEXT" arrows...
		BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED );

		//  Default display is to show the CPU temperature.
		//  User can press and hold buttons to view Software P/N, Version, etc.
		put_ptr = &main_disp.digit[0];
		if ( key_is_pressed(NUMBER_1_KEY) )
		{
			//  Display the Henny Penny Part Number for software
			number_btn_leds = N1_BTN_LED;
			put_text( "HP P/N =" );

			put_ptr = &main_disp.digit[8];
			put_text( software_hp_part_num_text7 );
		}

		else if ( key_is_pressed(NUMBER_2_KEY) )
		{
			//  Display the Customer ID text
			number_btn_leds = N2_BTN_LED;
			put_text( "ID =" );

			put_ptr = &main_disp.digit[8];
			put_text( software_id_text8 );
		}

		else if ( key_is_pressed(NUMBER_3_KEY) )
		{
			//  Display the SRL -- Software Release Level
			number_btn_leds = N3_BTN_LED;
			put_text( "SRL =" );

			put_ptr = &main_disp.digit[8];
			put_text( software_release_text8 );
		}

		else if ( key_is_pressed(NUMBER_10_KEY) )
		{
			//  Display the CPU board hardware type
			number_btn_leds = N10_BTN_LED;
			put_text( "CPU BD =" );

			// First ARM board was version H (ad_cpu_id == CPU_VER_H).  If other revisions occur, 
			// compare against ad_cpu_id > CPU_VER_H.
			put_ptr = &main_disp.digit[8];
			put_text( "VER. H" );				
		}

		else {
			//  N.C P U   T M P          1 2 3 � F 
			//  - - - - - - - -    - - - - - - - - 

			//  Display info step id
			disp_info_step_id();
			put_text( "CPU TMP" );

			//  Now display the temperature
			put_ptr = &main_disp.digit[11];
			put_tmp_reading( cpu_tmp.user_value, cpu_tmp.status );

			//  Buttons 1..3 and 10 are active here for "push-and-hold" displays.
			number_btn_leds = N1_BTN_LED+N2_BTN_LED+N3_BTN_LED + N10_BTN_LED;

		}
		
	}


	//  K E Y   H A N D L E R
	//  (new_key is reset to 0 below -- no keys passed out of this routine)

	//  - - -  E x i t   K e y s  - - -
	if ( new_key == 0 )
	{
		//  No new keys pressed
	}
	else if ( (new_key == NUMBER_1_KEY) || (new_key == NUMBER_2_KEY)
			|| (new_key == NUMBER_3_KEY) || (new_key == NUMBER_10_KEY) )
	{
		//  These buttons used for push-and-hold
		new_key = 0;
	}
	
	else if ( new_key == LEFT_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(RIGHT_ARROW_KEY) )
		prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_BACK;
	}

	else if ( new_key == RIGHT_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(LEFT_ARROW_KEY) )
		prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}

	else do_bad_key_sound();

	new_key = 0;

}




/*-----------------------------------------------------------------------------
*  s h o w _ l o n w o r k s _ i n f o 
*
*-----------------------------------------------------------------------------*/
#define LW_GOOD_MSG_RATE_16THS (30*16)  //  If msg in last 30 seconds, show Chkmark
#define LW_BAD_MSG_RATE_16THS (55*16)   //  If no msg in last 50 seconds, blinking "X"


// >>> To get started assume that LONWorks is always enabled.  cjv.



void show_lonworks_info( void )
{
	uint8_t		rcvdGoodPacket;			//  Set TRUE when good packet rcvd (for us w/ good checksum)
	uint8_t		rcvdGoodPacketCmd;		//  Command code from the last "good" packet.   (See Note 4)
	uint16_t		rcvdGoodPacket16Hz;		//  Reset to 0 when good packet rcvd. Clock incr's at 16 hz.

	//  I n i t ?
	if (prog_substep == 0)
	{
		// reset the message display
		prog_id_msg_step = 0;
		global_disp_tmr = 0;          
		tmp_info_disp_code = 0;       //  Monitored for code = 99 ==> Lonworks "WINK" display
		prog_substep++;
	}

	//  Substep 1 = main display:  "9. COMM  LONWORK".
	//  Substep 2 = LonWorks last msg display
	//  Substep 3 = LonWorks service pin display
	//  Substep 4 = Transmit test packet

// ----------------------------------------------------------------------------------	
// >>> Assume LONWorks is always available for now.  cjv.
// ----------------------------------------------------------------------------------	

	getRcvdGoodPacketStats(&rcvdGoodPacket, &rcvdGoodPacketCmd, &rcvdGoodPacket16Hz); 

	//  ---------- L o n W o r k s   " W I N K "   f u n c t i o n ?  ---------------
	if ( tmp_info_disp_code == LONWORKS_WINK )
	{
		//  Note: In regular operation, the normal tmp info wink display will take
		//  over and this routine won't even be called.  In Tech or Mfg mode, however,
		//  wink display is handled right here.

		//  D I S P L A Y S
		if ( need_disp_update )
		{
			put_ptr = &main_disp.digit[0];
			put_text( "LONWORKS" );
			
			if ( blink_tmr & BLINK_4HZ )
			{
				put_ptr = &main_disp.digit[8];
				put_text( "*WINK*" );
			}
			BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED );
			//  Self-cancel after a certain time (60 seconds?) or user presses button to cancel
			if ( tmp_info_disp_tmr == 0 ) tmp_info_disp_code = 0;
		}

		//  K E Y   H A N D L E R
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}
		else if ( (new_key == RIGHT_TMR1_KEY) || (new_key == RIGHT_TMR2_KEY) )
		{
			//  Code = 99 ==> "*WINK*" display: cancel it
			if ( tmp_info_disp_code == LONWORKS_WINK )
			{
				tmp_info_disp_code = 0;
				new_key = 0;
			}
		}
	}

	//  ----------  Substep 1:  I n i t i a l   s t e p  ----------
	else if ( prog_substep == 1 )
	{
		//  D I S P L A Y S
		if ( need_disp_update )
		{
			//  Light the "BACK" and "NEXT" arrows...
			BIT_SET( misc_leds, DOWN_ARROW_LED );

			//  Display info step id

			if ( prog_mode_active == TWO_BTN_INFO_MODE )
			{
				disp_info_step_id();
				put_ptr = &main_disp.digit[2];
				put_text( "COMM" );      //  Communications status
			}
			else disp_prog_step_id( show_lonworks_info_msg, 8 ); 

			//  9. COMM  LONWORK/
			put_ptr = &main_disp.digit[8];
			put_text( "LONWORK" );

			if ( (rcvdGoodPacket16Hz <= LW_GOOD_MSG_RATE_16THS)
					&& (rcvdGoodPacketCmd != 0) )
			{    
				//  Cmd code set to 0 at startup, but not a valid cmd...
				main_disp.digit[15] = CHAR_CHECKMARK;
			}
			else if ( rcvdGoodPacket16Hz > LW_BAD_MSG_RATE_16THS )
			{
				if ( blink_tmr & BLINK_4HZ ) main_disp.digit[15] = 'X';
			}
			else 
			{
				//  Longer than "good" rate, but not yet timed out to "bad" rate
				main_disp.digit[15] = '-';
			}
		}

		//  K E Y   H A N D L E R
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}

		else if ( new_key == LEFT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(RIGHT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_BACK;
			new_key = 0;
		}

		else if ( new_key == RIGHT_ARROW_KEY )
		{
			prog_substep = THIS_STEP_DONE;
			if ( key_is_pressed(LEFT_ARROW_KEY) ) prog_travel_code = EXIT_THIS_MODE;
			else prog_travel_code = STEP_FWD;
			new_key = 0;
		}

		else if ( new_key == DOWN_ARROW_KEY )
		{
			//  Step down to the next LonWorks sub-item
			prog_substep = 2;
			//  Clear out this flag before going to "Last Msg" display
			mbAckPacket();
			new_key = 0;
		}

	}

	//  ----------  Substep 2:  L a s t   M s g   D i s p l a y  ----------
	else if ( prog_substep == 2 )
	{
		//  D I S P L A Y S
		if ( need_disp_update )
		{
			//  Light the up arrow...
			BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+RIGHT_TMR1_BTN_LED );

			put_ptr = &main_disp.digit[0];
			put_text( "LAST MSG" );

			put_ptr = &main_disp.digit[8];
			//  Hold button for explanation -- else get opcode & "time since"
			if ( key_is_pressed( RIGHT_TMR1_KEY ) )
			{
				switch ( rcvdGoodPacketCmd )
				{
				case 3:   //  0x03 = Read Holding Registers 
					put_text( "RD H REG" );
					break;
				case 4:   //  0x04 = Read Input Registers
					put_text( "RD INP R" );
					break;

				case 16:  // 0x10: Write Multiple Registers
					put_text( "WR MLT R" );
					break;

				case 81:  // 0x51:  Get Vat Runtime Data
					put_text( "G VT RTM" );
					break;
					
				case 82:  // 0x52:  Get Fryer Configuration
					put_text( "G FR CFG" );
					break;
					
				case 83:  // 0x53:  Set Vat Menu Configuration
					put_text( "S VT MNU" );
					break;
					
				case 84:  // 0x54:  Get Event Queue
					put_text( "G EVNT Q" );
					break;
					
				case 85:  // 0x55:  Get Vat Menu Configuration
					put_text( "G VT MNU" );
					break;               

				case 86:  // 0x56:  Set Fryer Configuration
					put_text( "S FR CFG" );
					break;
					
				case 87:  // 0x57:  Wink
					put_text( "WINK" );
					break;

				default:
					put_text( "???" );
					break;
				}
			}
			else 
			{
				//  Show cmd code (hex), time since rcvd:  "X55* 0:00"
				main_disp.digit[8] = 'X';
				put_ptr = &main_disp.digit[9];
				put_hex( rcvdGoodPacketCmd );
				if ( rcvdGoodPacket == TRUE ) main_disp.digit[11] = '*';

				disp_time_xx_xx( (rcvdGoodPacket16Hz >> 4), &main_disp.digit[12] );
				BIT_SET( main_disp.dec_pts, DIG13_COLON );                     
			}

			//  Want the beep either way, but "*" only for numeric display
			if ( rcvdGoodPacket == TRUE )
			{
				pip();
				mbAckPacket();
			}
		}


		//  K E Y   H A N D L E R
		//  (new_key is reset to 0 below -- no keys passed out of this routine)

		//  - - -  E x i t   K e y s  - - -
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}
		else if ( new_key == RIGHT_TMR1_KEY )
		{
			// Press and hold to view text info for last opcode
			new_key = 0;
		}
		else if ( new_key == UP_ARROW_KEY )
		{
			// Step back up to the top item
			prog_substep = 1;
			new_key = 0;
		}
		else if ( new_key == DOWN_ARROW_KEY )
		{
			// Step down to the next LonWorks sub-item
			prog_substep++;
			new_key = 0;
		}

	}

	//  ----------  Substep 3:  S e r v i c e   P i n   s t e p  ----------
	else if ( prog_substep == 3 )
	{
		//  D I S P L A Y S
		if ( need_disp_update )
		{
			BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

			put_ptr = &main_disp.digit[0];
			put_text( "LW  SENDSRVC PIN" );
			BIT_SET( main_disp.dec_pts, DIG1_COLON );

			if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
		}


		//  K E Y   H A N D L E R
		//  (new_key is reset to 0 below -- no keys passed out of this routine)

		//  - - -  E x i t   K e y s  - - -
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}
		else if ( new_key == RIGHT_TMR1_KEY )
		{
			//  Tell ModBus routines to send the "Service Pin" action
			_queue_gateway_event( VE_LONWORKS_SERVICE_PIN, 0 );
			start_song( medium_beep_song );
			new_key = 0;
		}

		else if ( new_key == UP_ARROW_KEY )
		{
			// Step up to the previous LonWorks sub-item
			prog_substep--;
			//  Clear out this flag before going to "Last Msg" display
			mbAckPacket();
			new_key = 0;
		}

		else if ( new_key == DOWN_ARROW_KEY )
		{
			// Step down to the next LonWorks sub-item (send test packet)
			prog_substep++;
			new_key = 0;
		}
	}


	//  ----------  Substep 4:  Transmit test packet  ----------
	else if ( prog_substep == 4 )
	{
		//  D I S P L A Y S
		if ( need_disp_update )
		{
			BIT_SET( misc_leds, UP_ARROW_LED );

			put_ptr = &main_disp.digit[0];
			put_text( "SND TESTPACKET" );

			if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
		}


		//  K E Y   H A N D L E R
		//  (new_key is reset to 0 below -- no keys passed out of this routine)

		//  - - -  E x i t   K e y s  - - -
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}
		else if ( new_key == RIGHT_TMR1_KEY )
		{
			//  This forces the state machine to send out an UNSOLICITED packet
			modbus_send_unsolicited_test_packet( &sys2.my_alt_device_id );
			start_song( medium_beep_song );
			new_key = 0;
		}

		else if ( new_key == UP_ARROW_KEY )
		{
			// Step down to the next LonWorks sub-item
			prog_substep--;
			new_key = 0;
		}

	}

	//  else invalid substep...
	else 
	{
		prog_substep = 0;
	}
}


//---------------------------------------------------------------------------------------
//  d o _ t w o _ b t n_ i n f o _ m o d e _ u s e r _ i o (  )
//
//  This routine manages "info mode" display and key handling.
//
//  NOTE: This routine operates like an *OLD* Henny Peny style routine -- use Left/Right
//  buttons to step to next category, use Up/Down to step to items in current category.
//---------------------------------------------------------------------------------------

void do_two_btn_info_mode_user_io( void )

{
	/*  I n i t ?  */
	if (prog_step == 0) 
	{
		/*  Play the "info mode activated" song  */
		start_song( info_mode_entry_song );

		/* Move on to the first step (introduction) */
		prog_step = 1;
		prog_substep = 0;
	}


	/*  A u t o - E x i t ?
*  We will automatically exit from 2 button info mode if no key activity is observed for N seconds
*  (typ. 2 minutes).  We'll give a few warning beeps as the timeout limit nears.  If we haven't had
*  any keys for N seconds, this routine will call for exit by setting prog_step = EXIT_PROG_MODE.  */

	//     10/28/10 Auto exit has been disabled for 2 button info mode.  Power on/off or pressing both filter
	//     buttons will disable.
	//     check_prog_auto_exit();
	// 

	/*  I N F O + P R O G    t o   E x i t ?
*  Since user presses INFO+PROG to get *into* info mode, we will also allow that combination to
*  get us back out of info mode.  This exit method is handled below in the "unhandled key" handler.  */

	/*  M a n u a l   E x i t ?  (Push and Hold PROG to exit?)
*  Since other programming modes let the user exit by pressing and holding the PROG button, we will
*  also support that option here -- especially since it takes almost no extra code to do it.
*  We can make use of the same "press and hold" mechanism used by other programming modes.
*
*  NOTE: To save code, the Main Loop will call the "monitor_prog_p_h_function()" routine anytime
*  the "prog_p_h_code" function has been activated.  If the user holds PROG long enough, the 
*  "monitor_prog_p_h_function()" routine will call for exit by setting prog_step = EXIT_PROG_MODE.  */

	/*  if ( prog_p_h_code != 0) monitor_prog_p_h_function();  <<< called in Main to avoid duplicate code  */


	//  Heat LED, Navigation buttons
	if ( need_disp_update )
	{
		upd_outps_leds();
		//  Light the navigation button leds
		if ( prog_step > 1 )
		BIT_SET( misc_leds, LEFT_ARROW_LED + RIGHT_ARROW_LED );
	}


	/* ----------  N o r m a l   I n f o   M o d e   D i s p l a y ----------
*  First of all, set the "logical step id number" for user display.
*  For example, the first real parameter step below is on prog_step == 2,
*  but the user needs to see this as "DL-1", so we'll set prog_id_num = 1.
*  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)  */
	prog_id_num = prog_step - 1;       /*  prog step 2  ==>  id num 1, etc.  */

	/*  Now call the user-io handler for the current step...  */
	switch ( prog_step )
	{

		/* ------ I N T R O D U C T I O N ------ */
	case 1:
		do_two_btn_info_mode_intro();
		break;

#define INFO 1
		/*  Steps 2..N+1 are the actual data log prog items DL-1 to DL-N  */
	case INFO+1:
		show_err_log_info();
		break;

	case INFO+2:
		//  View the info for any of the four timers, Left/Right navigation
		show_last_load_info( '*' );
		break;

	case INFO+3:
		//  View the Daily stats info (have stats for each of the last seven days)
		show_daily_stats_info();
		break;

	case INFO+4:
		//  View the Usage stats info (long term accumulation)
		show_usage_stats_info();
		break;

	case INFO+5:
		//  View the interlock monitor inputs (High Limit, Drain, Fan/Elements, MV, etc.)
		show_io_board_inps_info( LEFT_RIGHT_NAV_MODE,     //  Show Left?  Show Gas?
		(sys1.fryer_type & ft_SPLIT_VAT), (sys1.fryer_type & ft_GAS) );
		break;

	case INFO+6:
		//  View outputs...
		if ( sys1.fryer_type & ft_GAS )
		show_gas_heat_outps_info( 'A', (sys1.fryer_type & ft_SPLIT_VAT) ); 
		else show_elec_heat_outps_info( 'A', (sys1.fryer_type & ft_SPLIT_VAT) ); 
		//  'A' ==> Auto control ONLY!  Manual ctrl NOT allowed
		break;

	case INFO+7:
		//  View current Oil Temperatures (or status)...   8. OIL  111� 222�

		//  I n i t ?
		if (prog_substep == 0)
		{
			//  reset the message display
			prog_id_msg_step = 0;
			prog_substep++;
		}

		//  Display info step id 
		BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
		disp_info_step_id();
		put_text( "OIL TMP" );
		if ( sys1.fryer_type & ft_SPLIT_VAT )
		{
			//  We want each temp with deg symbol only -- no room for F/C:  111�222�
			//  Risplay right side tmp first: 222�F.  Then slide right and overwrite
			//  the "F".
			put_ptr = &main_disp.digit[11];
			put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
			//  Now slide 222� to the right one char posn (move 4 characters):
			memmove ( &main_disp.digit[12], &main_disp.digit[11], 4);  
			
			//  Now do a similar thing for the left side temperature:
			//  Display 111�F, then slide right one place and overwrite the F
			put_ptr = &main_disp.digit[7];
			put_tmp_reading( left_vat.oil_tmp_f, left_vat.oil_tmp_status );
			memmove ( &main_disp.digit[8], &main_disp.digit[7], 4);  
			
			//  Finally, restore the "P" from "OIL TMP"
			main_disp.digit[7] = 'P';
		}
		else 
		{
			//  Else if full vat, just display normal "222�F" temperature
			put_ptr = &main_disp.digit[11];
			put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
		}
		break;

	case INFO+8:
		//  View current CPU Temperature (or status)... 
		//  Also, can view software version, part number, etc.
		show_cpu_tmp_and_cpu_info();
		break;

	case INFO+9:
		//  L o n W o r k s   o r   M M C   s t a t u s
		show_lonworks_info( );
		break;

	case INFO+10:
		//  View any a-to-d channel in volts or bits
		show_ad_ch_x_inp_info( LEFT_RIGHT_NAV_MODE);
		break;

	case INFO+11:
		show_activity_log_info();     //  Activity Log
		break;

	case INFO+12:
		//  View information about MOV comms
		show_mov_com_info( (LEFT_RIGHT_NAV_MODE) );
		break;

	case INFO+13:
		do_info_mode_report_user_io( PRINT_REPORT_TO_USB );
		break;

	case INFO+14:
		usbInfoMenuHandler();
		break;

	case INFO+15:
		handleUSBUnmount();
		break;
		
	default:
		/*  Else if not "EXIT" code, step is Invalid!  */
		if ( prog_step != EXIT_PROG_MODE )
		prog_step = 0;     
		break;

	} /* end of switch */

#define FIRST_INFO_STEP (INFO+1)       /*  prog_step of first info item  */
#define LAST_INFO_STEP  (INFO+15)      /*  prog_step of last info item  */


	//  K E Y   H A N D L E R
	//  Unhandled navigation keys are taken care of here.
	//  (new_key is reset to 0 below. no keys passed out of this routine)
	switch ( new_key )
	{
	case 0:
		/* no key pressed... */
		break;

		//  - - -  E x i t   K e y s  - - -
	case LEFT_ARROW_KEY:
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(RIGHT_ARROW_KEY) )
		prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_BACK;
		break;               
		
	case RIGHT_ARROW_KEY:
		prog_substep = THIS_STEP_DONE;
		if ( key_is_pressed(LEFT_ARROW_KEY) )
		prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
		break;               

	default:
		do_bad_key_sound();
	}

	new_key = 0;


	// ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
	//  This code watches for a signal that the current programming step is done.  
	//  When the current step IS done, this code examines the request in the 
	//  "travel_code" variable, and decides what the next "prog_step" value must be
	//  in order to meet that request.
	if ( prog_substep == THIS_STEP_DONE )
	{
		//  Where do we go from here?
		if ( prog_travel_code == EXIT_THIS_MODE )
		{
			prog_step = EXIT_PROG_MODE;
			get_key();
			get_key();
		}
		else if ( prog_travel_code == STEP_BACK )
		{
			//  STEP BACK...
			if ( prog_step > FIRST_INFO_STEP )
			prog_step--;
			else prog_step = LAST_INFO_STEP;
		}
		else if ( prog_travel_code == STEP_FWD )
		{
			//  STEP_FWD...
			if ( prog_step < LAST_INFO_STEP )
			prog_step++;
			else prog_step = FIRST_INFO_STEP;
		}
		else {
			//  EXIT_THIS_MODE?
			//  Else exit out of this menu/mode
			prog_step = EXIT_PROG_MODE;
		}

		/*  Reset the substep...  */
		prog_substep = 0;

		/*  No "prog_step_letter" subordinate parameters in this prog mode...  */
		prog_step_letter = 0;
	}


	/* --------------  E x i t   P r o g   M o d e ?  ---------------- */
	/*  If prog_step == EXIT_PROG_MODE, its time to deactivate         */
	/*  Special Program mode, due to auto-exit, or via user request.   */
	if ( prog_step == EXIT_PROG_MODE )
	{
		/* Time to exit Special Program mode */
		prog_mode_active = FALSE;
		start_song( general_exit_song );
		/*  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
	*  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG -- 
	*  then we need to cancel the "p&h to exit" function right now...  */
		prog_p_h_code = 0;
	}
	

}


/*-----------------------------------------------------------------------------
 *  s h o w _ m o v _ c o m _ i n f o
 *
 *-----------------------------------------------------------------------------*/
void show_mov_com_info( const uint8_t nav_mode )
               // nav mode:  UP_DOWN_NAV_MODE or LEFT_RIGHT_NAV_MODE
{
  static uint8_t info_disp_code;

  uint8_t prev_prog_substep;

  //  I n i t ?
  if (prog_substep == 0)
  {
    // Reset the message display.
    prog_id_msg_step = 0;
    // Reset the various comm flags as we enter here.  Don't want an old "good packet processed" flag
    // from hours ago to briefly pop up as we start here and make it look like we *just* got a packet.
	 info_disp_code = 0;
	 mvcPacketSentInfoFlag = 0;
	 mvcPacketRcvdInfoFlag = 0;
	 mvcPacketProcessedInfoFlag = 0;
    prog_substep++;
  }

  //  Global Display stuff
  if ( need_disp_update )
  {
    //  Light the "BACK" and "NEXT" arrows...
    if ( nav_mode == UP_DOWN_NAV_MODE )
    {
      //  If we already navigate with Up/Down, we have to "go into"
      //  the Aif Info sub-menu (with Checkmark) before we can go up/down.
      //  Need to then exit using the "X" button to return to legend.
      if ( prog_substep == 1 )
      {
        if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED );
      }
      //  NOTE: Caller already turns on the UP, DOWN, and X led's
    }
    else
    {
      //  For left/right navigation, we can immediately just step
      //  Up/Down through the info steps here -- no checkmark needed.
      BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
    }
  }

  //  What item are we currently on?
  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  if ( prog_substep == 1 )
  {
    //  D i s p l a y s
    if ( need_disp_update )
    {
      //  X X.M O V C O M     R X /       T X
      //  - - - - - - - -     - - - - - - - -

      //  Display info step id
      if ( prog_mode_active == TWO_BTN_INFO_MODE )
      {
        disp_info_step_id();
        put_ptr = &main_disp.digit[2];
        put_text( "MOVCOM" );
      }
      else
      {
        disp_prog_step_id( tech_movcom_info_msg, 8 );
      }

      //  Display Packet Info
      put_ptr = &main_disp.digit[8];
      if (mvcIncomingPacketStatus == ips_RECEIVING)
      {
      	put_text( "RX" );
      }
      else
      {
      	put_text( "--" );
      }

      // Here we display a Good or Bad only for PROCESSED packets.
      if (mvcPacketProcessedInfoFlag == MVC_INFO_GOOD_PACKET_PROCESSED)
      {
      	main_disp.digit[11] = CHAR_CHECKMARK;
      }
      else if (mvcPacketProcessedInfoFlag == MVC_INFO_BAD_PACKET_PROCESSED)
      {
      	main_disp.digit[11] = 'X';
      }
      mvcPacketProcessedInfoFlag = 0;
      mvcPacketRcvdInfoFlag = 0;

      put_ptr = &main_disp.digit[14];
      if ( mvcOutgoingPacketStatus == ops_SENDING )
      {
      	put_text( "TX" );
      }
      else
      {
      	put_text( "--" );
      }
    }
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  else if ( prog_substep == 2 )
  {
    //  D i s p l a y s
    if ( need_disp_update )
    {
      put_ptr = &main_disp.digit[0];
      put_text( "FLTR USR" );

      if (mvcFilterUserVatId == 0)
      {
      	put_ptr = &main_disp.digit[9];
      	put_text("0");
      }
      else
      {
      	// Display the "Vat ID" (typically 1..10).
      	put_ptr = &main_disp.digit[9];
      	put_xdig(mvcFilterUserVatId);

      	// Display also as Control and Left or Right: "1L", "1R", "2L", "2R", etc.
      	put_ptr = &main_disp.digit[12];
      	put_2dig( (mvcFilterUserVatId+1) / 2, ZBLANK_YES );
      	main_disp.digit[14] = ( mvcFilterUserVatId & 0x01 ) ? 'L' : 'R';
      }
    }

    //  K e y s :
    //  Navigation keys handled globally below
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  else if ( prog_substep == 3 )
  {
    //  D i s p l a y s
    if ( need_disp_update )
    {
      put_ptr = &main_disp.digit[0];
      put_text( "CommTime" );

      // 12-byte packet takes 1.2 seconds to send via bit-bang UART.
      // On a 4-well fryer, should receive a packet about every 4.8 seconds.
      if ( (mvcReceivedValidPacketClk16Hz/16) < 8 )
      {
      	// Valid packet recently received.
         if (mvcPacketProcessedInfoFlag == MVC_INFO_GOOD_PACKET_PROCESSED)
         {
         	main_disp.digit[8] = CHAR_CHECKMARK;
         	chirp();
         }
         else if (mvcPacketProcessedInfoFlag == MVC_INFO_BAD_PACKET_PROCESSED)
         {
         	main_disp.digit[8] = 'X';
         }
         mvcPacketProcessedInfoFlag = 0;
         mvcPacketRcvdInfoFlag = 0;

      	// Recent valid packets. Update time between packets each time received.
      	put_ptr = &main_disp.digit[10];
      	put_2dig( (mvcRingTravelTime16ths/16), ZBLANK_YES );
      	put_text( " SEC" );
      }
      else
      {
      	// No valid packet for a long time -- show how long.
      	if ( (mvcReceivedValidPacketClk16Hz/16) < 60 )
      	{
      		main_disp.digit[8] = 'X';		// No packet for a while -- show a 'X'.
      	}
      	else if (blink_tmr & BLINK_2HZ)
      	{
      		main_disp.digit[8] = 'X';		// No packet for a very long time -- blinking 'X'.
      	}

        	put_ptr = &main_disp.digit[9];
      	put_3dig( (mvcReceivedValidPacketClk16Hz/16), ZBLANK_YES );
      	put_text( " SEC" );

      }
    }

    //  K e y s :
    //  Navigation keys handled globally below
  }

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 4 )
          {
   	  	 uint8_t	i;

   	  	uint8_t	t;   //  total number of groups
   	  	uint8_t	j,k; //  first and last indices we are displaying (up to 6 items)

          //  NOTE: This display routine displays the last message sent, whether
          //  good or bad, fully sent or partial (partial bytes not shown...).
          //  The message buffers are much longer than currently needed, in order
          //  to accommodate and display longer messages that a future version of
          //  AIF board might implement.  If msg transmission is longer than our buffer,
          //  though, we can't show the end of the message -- just show XX's.

          if ( info_disp_code == 0 )
               {
               prog_tmr = 16;
               set_blink_tmr( 0 );
               info_disp_code = 1;
               }

          //  How many groups of 6 do we have?  1..6 bytes = 1 group; 7..12 bytes = 2 groups; etc.
          //  (Note: If < 1 whole byte rcvd, rcvd_byte_xfer_cnt could be 0, ==> total 't' = 0)
          t =  (mvcQueuedPacket.NumBytes+5) / 6;

          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  We can buffer up to 18 bytes received.  Display 0..5, 6..11, 12..17.

               //  S N T  |F F.F F    F F.F F|F F.F F
               //  - - - - - - - -    - - - - - - - -
               put_ptr = &main_disp.digit[0];
               if ( blink_tmr & BLINK_1SEC )
                    {
                    put_text( "SNT" );
                    }
               else {
                    main_disp.digit[0] = '0' + info_disp_code;   // displayed group num
                    main_disp.digit[1] = '/';
                    main_disp.digit[2] = '0' + t;           // max group num
                    }

               if (mvcPacketSentInfoFlag)
               {
               	main_disp.digit[3] = '*';
               	mvcPacketSentInfoFlag = FALSE;
               }

               if ( mvcQueuedPacket.NumBytes > 0 )
                    {
                    //  At least one byte to display:
                    //  What is the first index in this group?  What is the last?
                    //  Display up to six bytes in each group, but not past end of message
                    //  (info_disp_code keeps track of which group "x" we are showing -- x/t)
                    j = 6 * (info_disp_code - 1);
                    k = j + 5;
                    if ( k > (mvcQueuedPacket.NumBytes-1) )
                         k = (mvcQueuedPacket.NumBytes-1);

                    put_ptr = &main_disp.digit[4];
                    for ( i = j; i <= k; i++ )
                         {
                         if ( i < sizeof(mvcQueuedPacket.Data) )
                              put_hex( mvcQueuedPacket.Data[i] );
                         else put_text( "XX" );   //  sent/rcvd but not in buffer (buffer too short)
                         }
                    }

               BIT_SET( main_disp.dec_pts, DIG5_DEC_PT+DIG9_DEC_PT+DIG13_DEC_PT );

               //  If more than one group, left Tmr1 button selects 1/2, 2/2, etc
               if ( t > 1 ) BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
               }

          //  K e y s :
          //  Navigation keys handled globally below
          if ( new_key == LEFT_CHECKMARK_KEY )
               {
               if ( t > 1 )
                    {
                    info_disp_code++;
                    if ( info_disp_code > t )
                         info_disp_code = 1;
                    }
               new_key = 0;
               }
          }
     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 5 )
          {
   	  	 uint8_t	i;

   	  	 uint8_t	t;   //  total number of groups
   	  	 uint8_t	j,k; //  first and last indices we are displaying (up to 6 items)

          //  NOTE: This display routine displays the last message rcvd, whether
          //  good or bad, fully sent or partial (partial bytes not shown...).
          //  The message buffers are much longer than currently needed, in order
          //  to accommodate and display longer messages that a future version of
          //  AIF board might implement.  If msg transmission is longer than our buffer,
          //  though, we can't show the end of the message -- just show XX's.

          if ( info_disp_code == 0 )
               {
               prog_tmr = 16;
               set_blink_tmr( 0 );
               info_disp_code = 1;
               }

          //  How many groups of 6 do we have?  1..6 bytes = 1 group; 7..12 bytes = 2 groups; etc.
          //  (Note: If < 1 whole byte rcvd, rcvd_byte_xfer_cnt could be 0, ==> total 't' = 0)
          t =  (mvcRcvdPacket.NumBytes+5) / 6;

          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  We can buffer up to 18 bytes received.  Display 0..5, 6..11, 12..17.

               //  R C V  |F F.F F    F F.F F|F F.F F
               //  - - - - - - - -    - - - - - - - -
               put_ptr = &main_disp.digit[0];
               if ( blink_tmr & BLINK_1SEC )
                    {
                    put_text( "RCV" );
                    }
               else {
                    main_disp.digit[0] = '0' + info_disp_code;   // displayed group num
                    main_disp.digit[1] = '/';
                    main_disp.digit[2] = '0' + t;           // max group num
                    }

               if (mvcPacketRcvdInfoFlag)
               {
               	main_disp.digit[3] = '*';
               	mvcPacketRcvdInfoFlag = FALSE;
               }

               if ( mvcRcvdPacket.NumBytes > 0 )
                    {
                    //  At least one byte to display:
                    //  What is the first index in this group?  What is the last?
                    //  Display up to six bytes in each group, but not past end of message
                    //  (info_disp_code keeps track of which group "x" we are showing -- x/t)
                    j = 6 * (info_disp_code - 1);
                    k = j + 5;
                    if ( k > (mvcRcvdPacket.NumBytes-1) )
                         k = (mvcRcvdPacket.NumBytes-1);

                    put_ptr = &main_disp.digit[4];
                    for ( i = j; i <= k; i++ )
                         {
                         if ( i < sizeof(mvcRcvdPacket.Data) )
                              put_hex( mvcRcvdPacket.Data[i] );
                         else put_text( "XX" );   //  sent/rcvd but not in buffer (buffer too short)
                         }
                    }

               BIT_SET( main_disp.dec_pts, DIG5_DEC_PT+DIG9_DEC_PT+DIG13_DEC_PT );

               //  If more than one group, left Tmr1 button selects 1/2, 2/2, etc
               if ( t > 1 ) BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
               }

          //  K e y s :
          //  Navigation keys handled globally below
          if ( new_key == LEFT_CHECKMARK_KEY )
               {
               if ( t > 1 )
                    {
                    info_disp_code++;
                    if ( info_disp_code > t )
                         info_disp_code = 1;
                    }
               new_key = 0;
               }
          }
     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 6 )
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "PKT-GOOD" );
               put_5dig( mvcPacketGoodCnt, ZBLANK_YES );

               }

          //  K e y s :
          //  Navigation keys handled globally below
          }
     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 7 )
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "P-OVRRUN" );
               put_5dig( mvcPacketOverrunCnt, ZBLANK_YES );

               }

          //  K e y s :
          //  Navigation keys handled globally below
          }
     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 8 )
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "SIG/LEN " );
               put_5dig( mvcPacketBadSigOrLengthCnt, ZBLANK_YES );

               }

          //  K e y s :
          //  Navigation keys handled globally below
          }

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 9 )
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "TOO BIG " );
               put_5dig( mvcPacketTooBigCnt, ZBLANK_YES );

               }

          //  K e y s :
          //  Navigation keys handled globally below
          }

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     else if ( prog_substep == 10 )
          {
          //  D i s p l a y s
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "BAD CKSM" );
               put_5dig( mvcPacketBadChksumCnt, ZBLANK_YES );

               }

          //  K e y s :
          //  Navigation keys handled globally below
          }


     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
#define LAST_MOVCOM_INFO_SUB 10

     //  Else invalid substep
     else {
          prog_substep = 0;
          }

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -


     //  K e y   H a n d l e r
     //  If left-right navigation mode:
     //     UP/DOWN keys always navigate up and down through the AIF info items.
     //     Left/Right keys are returned to the caller for navigation handling.
     //
     //  If up-down navigation mode:
     //     If we are on Legend step, UP/DOWN keys are *menu* navigation keys and are
     //     returned to the caller for handling.  Checkmark "selects" AIF Info
     //     from the menu and jumps us to substep 2 (the first AIF info item)
     //
     //     If > legend step, Up/Down navigates the AIF info items, and the "X"
     //     button is used to escape from AIF info items and return to Legend (menu).


     //  Navigate to a new AIF info substep?  Or to a new prog_step?
     prev_prog_substep = prog_substep;

     do_info_list_navigation_key_handler( LAST_MOVCOM_INFO_SUB, nav_mode );

     //  If we just moved on to a new step, reset the info code and the Info Flags.
     if ( prog_substep != prev_prog_substep )
     {
   	  info_disp_code = 0;
   	  mvcPacketSentInfoFlag = 0;
   	  mvcPacketRcvdInfoFlag = 0;
   	  mvcPacketProcessedInfoFlag = 0;
     }

}

//  end of file 


