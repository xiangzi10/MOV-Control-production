/* *********************************************************************** */
/*                                                                         */
/*                            S p P r o g . c                              */
/*                                                                         */
/*  This file provides "Special Program" (configuration) mode.             */
/* *********************************************************************** */

#define  FILE_SpProg_c

#include "MyDefs.h"

#include "Display_public.h"

#include "CookMode.h"
#include "DataEntr.h"    /*  Data entry routines...  */
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "Display.h"
#include "Filter.h"
#include "FryrMode.h"
#include "HeatCtrl.h"    /*  Need definitions for MIN, MAX limits on PC settings  */
#include "KeyInp.h"
#include "Misc.h"
#include "Msgs.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */
#include "Products.h"    /*  Product record definitions -- for total init  */
#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "Put.h"
#include "pw_Passwords.h"
#include "Stats.h"       /*  user init count  */
#include "SpkrCtrl.h"
#include "SysParms.h"    /*  System settings  */
#include "tk_TimeKeeper.h"


/*  E X T E R N A L   V A R I A B L E S  */
extern const char lcoded_alarm_text5[];



/*  E X T E R N A L   R O U T I N E S   */
//void	finish_sys2_edit_and_save( uint8_t delay_value );




/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

/*   S o n g s    */
extern const song_type  general_exit_song[];
extern const song_type  medium_beep_song[];
extern const song_type  menu_exit_song[];
extern const song_type  user_defined_tone_vol_sample_song[];

/*   T e x t   */
extern const char lcode_key_text8[MAX_LCODE+1][9];     /*  "1=ENGL", "2=FREN", etc  */

/*   M e s s a g e s   */
extern const char setup_world_zone_msg[];

extern const char sp_second_language_code_msg[];

extern const char sp_second_spkr_vol_msg[];

extern const char sp_quick_config_msg[];
extern const char sp_quick_config_done_msg[];

extern const char sp_has_add_oil_port_msg[];

extern const char sp_old_down_up_layout_msg[];

extern const char sp_recovery_test_limit_secs_msg[];

extern const char sp_oil_drain_secs_msg[];
extern const char sp_oil_wash_secs_msg[];
extern const char sp_oil_fill_secs_msg[];
extern const char sp_ok_to_skip_skim_msg[];

/*
extern const char sp_oil_rinse_secs_msg[];
extern const char sp_oil_typ_fill_secs_msg[];
extern const char sp_oil_fill_top_plus_x_secs_msg[];
extern const char sp_oil_repeat_fill_secs_msg[];
extern const char sp_rtd_air_cool_deg_f_per_sec_8f_msg[];
extern const char sp_rtd_cold_oil_surround_deg_f_per_sec_8f_msg[];
extern const char sp_rtd_hot_oil_surround_deg_f_per_sec_8f_msg[];
extern const char sp_level_rtd_air_cool_deg_f_per_sec_8f_msg[];
extern const char sp_level_rtd_oil_surround_deg_f_per_sec_8f_msg[];

extern const char sp_always_ask_is_pot_filled_msg[];
extern const char sp_heat_during_fill_enabled_msg[];

extern const char sp_max_new_pad_fill_secs_msg[];
extern const char sp_max_old_pad_fill_secs_msg[];
extern const char sp_max_fill_to_top_secs_msg[];
extern const char sp_fill_to_empty_pan_secs_msg[];
extern const char sp_pan_out_changed_pad_secs_msg[];
extern const char sp_change_filter_pad_reminder_hrs_msg[];
extern const char sp_af_oil_tmp_x_above_min_f_msg[];
extern const char sp_af_oil_tmp_x_above_min_hit_limit_msg[];
*/

extern const char sp_prog_mode_intro_msg[];

extern const char sp_deg_f_c_msg[];
extern const char sp_language_msg[];
extern const char sp_sys_init_msg[];

extern const char sp_split_vat_fryer_msg[];

extern const char sp_rtd_delta_assert_full_msg[];
extern const char sp_rtd_delta_assert_low_msg[];

extern const char sp_melt_cycle_option_msg[];

extern const char sp_valve_auto_cycle_minutes_msg[];

extern const char misc_usr_polish_enabled_msg[];

extern const char sp_pilot_during_filter_ok_msg[];
extern const char sp_low_heat_on_secs_msg[];
extern const char sp_low_heat_off_secs_msg[];

extern const char misc_heat_err_enabled_msg[];

extern const char sp_dispose_requires_pwd_msg[];

extern const char sp_polish_secs_msg[];

extern const char sp_idle_mode_enabled_msg[];
extern const char sp_idle_btn_enabled_msg[];
extern const char sp_idle_tmp_setpt_f_msg[];
extern const char sp_auto_idle_minutes_msg[];

extern const char dc_enableLonWorks_msg[];

extern const char sp_alarm_auto_cancel_enabled_msg[];
extern const char sp_alarm_auto_cancel_seconds_msg[];

extern const char sp_deep_clean_tmp_setpt_f_msg[];
// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */








/*   V A R I A B L E   D E C L A R A T I O N S    */





/* -------------------  " L o c a l "   V a r i a b l e s  -------------------- */
/* These variablesa are declared static to hide them from other routines,    */
/* and to let us use simple names without fear of conflict from other routines. */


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
*  circle back around to the LAST step of intvl #1.  */

/* ................  d e f i n e d   i n   p r o g . h  ................
     uint8_t  prog_travel_code;   

     #define  STEP_FWD        1         / *  Advance to the "next" step  * /
     #define  STEP_BACK       2         / *  Backup to the "previous" step * /
   ................................................................... */







/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */

/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
 *  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
 *  the user might have more changes coming.  This avoids writing to eeprom for every single increment
 *  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
 *  we have saved an unnecessary write to our limited-write-cycles eeprom chip.  */
#define SP_SYS_SAVE_DELAY_16THS  (3*16)



#define SP_PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT


/* 					-------------- P R O G  S T E P S ------------------
 * This will be used to step through level 3 prog settings. Currently there is a McDonalds feature that is being
 * implemented that will alter with the numbering of the prog settings. In order to keep this matching documentation
 * this enum will allow easier conditional compile.
 */

enum eProgSteps
{
	PROG_START = 0,
	SPROG_INTRO,
	SP_PROG_FIRST_STEP,
	SP_WORLD_ZONE = SP_PROG_FIRST_STEP,		        //1
	SP_TOT_INIT,									//2
	SP_SECOND_LANGUAGE,								//3
	SP_SECOND_VOLUME,								//4
	SP_QUICK_CONFIG,								//5
	SP_FRYER_SERIAL_NUMBER,							//6
	SP_SKIP,										//7
	SP_RECOVERY_TEST,								//8
	SP_MELT_MODE,									//9
	SP_DRAIN_TIME,									//10
	SP_WASH_TIME,									//11
	SP_FILL_TIME,									//12
	SP_HEAT_ERR,									//13
	SP_IDLE_ENABLED,								//14
	SP_IDLE_BTN_ENABLED,							//15
	SP_AUTO_IDLE_MIN,								//16
	SP_IDLE_TMP,									//17
	// ^ ^ ^  McD software only gets the original steps above.
	// v v v  Non-McD software gets a few extra options.
#ifndef McDONALDS_MOV
	SP_ALARM_AUTO_CANCEL,							//18
	SP_ALARM_MAX_TIME,								//19
	SP_DUTY_AUTO_CANCEL_SEC,						//20
	SP_USER_POLISH_ENABLED,							//21
	SP_OK_TO_SKIP_SKIM,								//22
#endif
	SP_DEEP_CLEAN_TMP,								//18 if McDonalds is included
	LAST_STEP=SP_DEEP_CLEAN_TMP									//Last step
};



//---------------------------------------------------------------------------------------
//  d o _ s e c o n d _ l a n g u a g e _ s t e p
//  This routine lets the user select a second language, or select 2nd language "NONE"
//
//---------------------------------------------------------------------------------------

void do_second_language_step( void )

     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          prog_id_msg_step = 0;
          //  Set up for data entry / initialize 
          de_data_entry_step = de_INIT;
          de_orig_data_value = sys3.second_language_code;
          //  If set for "NONE" (0xFF), then shift to MAX_LCODE+1 just for programming.
          //  (When done, we'll shift MAX_LCODE+1 back to 0xFF for storage)
          if ( de_orig_data_value > MAX_LCODE )
               de_orig_data_value = MAX_LCODE+1;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = MAX_LCODE+1;
     de_default_value = default_second_language_code;
     do_option_select_data_entry();

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Can step Up or Down, or press "X" to exit current prog mode.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_prog_step_id( sp_second_language_code_msg, 8 );

          //  Display the current "multiple choice" setting 
          //  If current data entry value is at MAX_LCODE+1, we have a specially
          //  defined string (defined just after lcode_key_text8) that shows "NONE".
          put_ptr = &main_disp.digit[8];
          put_text( lcode_key_text8[de_data_entry_value] );
          }
     
     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy data entry value back into original sys variable.
          //  If set to "none" option (LCODE+1), shift back to 0xFF for storage.
          sys3.second_language_code = de_data_entry_value;
          if ( sys3.second_language_code > MAX_LCODE )
               sys3.second_language_code = SECOND_LANGUAGE_NONE;  //  0xFF

          //  Now calculate new checkvalue; mark for ee save; etc
          finish_sys3_edit_and_save( SP_SYS_SAVE_DELAY_16THS );   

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


//---------------------------------------------------------------------------------------
//  d o _ s e c o n d _ s p k r _ v o l _ s t e p
//  This routine lets the user select a second spkr volume, or select 2nd vol "NONE"
//
//---------------------------------------------------------------------------------------

void do_second_spkr_vol_step( void )

     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
   	  	 reset_all_msg_disp();
   	  	 prog_id_msg_step = 0;
          //  Set up for data entry / initialize 
          de_data_entry_step = de_INIT;
          de_orig_data_value = sys3.second_spkr_vol;
          //  If set for "NONE" (0xFF), then shift to MAX_VOL+1 just for programming.
          //  (When done, we'll shift MAX_VOL+1 back to 0xFF for storage)
          if ( de_orig_data_value > SPKR_MAX_VOL )
               de_orig_data_value = SPKR_MAX_VOL+1;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = SPKR_MAX_VOL+1;    //  MAX+1 is "NONE" setting for programming
     de_default_value = default_second_spkr_vol;

     //  NOTE: We are programming this as a Multiple Choice Selection rather than
     //  a calculator-style entry, so that we can access the "NONE" option.
     //  0 is a legitimate speaker volume, so we can't use '0' for the "NONE" option.
     do_option_select_data_entry();

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Can step Up or Down, or press "X" to exit current prog mode.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          disp_prog_step_id( sp_second_spkr_vol_msg, 8 );

          //  Display the current "multiple choice" setting.
          //  If current data entry value is at MAX_LCODE+1, we show "NONE".
          if ( de_data_entry_value <= SPKR_MAX_VOL )
               {
               put_ptr = &main_disp.digit[8];
               put_text( "VOL " );
               put_2dig( de_data_entry_value, ZBLANK_YES );
               }
          else {
               put_ptr = &main_disp.digit[8];
               put_text( "-NONE-" );
               }
          }
     
     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy data entry value back into original sys variable.
          //  If set to "none" option (MAX_VOL+1), shift back to 0xFF for storage.
          sys3.second_spkr_vol = de_data_entry_value;
          if ( sys3.second_spkr_vol > SPKR_MAX_VOL )
               sys3.second_spkr_vol = SECOND_SPKR_VOL_NONE;  //  0xFF

          //  Now calculate new checkvalue; mark for ee save; etc
          finish_sys3_edit_and_save( SP_SYS_SAVE_DELAY_16THS );   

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




//---------------------------------------------------------------------------------------
//  d o _ q u i c k _ c o n f i g _ s t e p
//  This routine lets the user select a setup profile for the product buttons
//
//---------------------------------------------------------------------------------------

void do_quick_config_step( void )
     {
     static uint8_t q_num;     //  We have various Quick Config's to choose from

     static uint8_t unsaved_q_num;

     //  I n i t ?
     if ( prog_substep == 0 )
          {
          reset_all_msg_disp();
          prog_id_msg_step = 0;
          q_num = sys3.quick_config_num;
          if ( q_num >= numQuickConfigs )
               {    //  Invalid?  Fix it...
               sys3.quick_config_num = 0;
               finish_sys3_edit_and_save( 10*16 );
               q_num = sys3.quick_config_num;
               }
          unsaved_q_num = FALSE;
          prog_substep = 1;
          }

     //  substep 1: initial display - no config shown yet
     //  substep 2: "CONFIG DONE" (then back to 1)
 
     //  D i s p l a y s
     if ( need_disp_update )  
          {
          if ( prog_substep == 2 )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "--> -->" );
               disp_msg( sp_quick_config_done_msg, &main_disp.digit[8], 8 );
               if ( msg_is_done() )
                    {
                    prog_substep = 1;
                    prog_tmr = 0;
                    }
               }
          else { 
               disp_prog_step_id( sp_quick_config_msg, 8 );

               put_ptr = &main_disp.digit[8];
               put_text( quick_config[q_num].id_text8 );                    

               if ( blink_tmr & BLINK_2HZ )
                    {
                    BIT_SET( misc_leds, LEFT_ARROW_LED + RIGHT_ARROW_LED );
                    //  If we have an unsaved selection, blink the Checkmark LEDs
                    if ( unsaved_q_num )
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED + RIGHT_CHECKMARK_LED );
                    }
               }
          }

     //  K e y   H a n d l e r
     //  See if user has pressed a product button yet...  Or some other button.
     //  new_key is reset to 0 below -- no keys passed on by this routine.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( new_key == RIGHT_CHECKMARK_KEY )  
          {
          init_quick_config_settings( q_num );
          finish_sys3_edit_and_save( 0 );
          unsaved_q_num = FALSE;
          start_song( medium_beep_song );
          prog_substep = 2;
          reset_all_msg_disp();

          new_key = 0;
          }
     
     //  Left/Right Arrows:  Select the Quick Config item
     else if ( new_key == RIGHT_ARROW_KEY )
          {
          //  Go to next selection
          if ( q_num >= (numQuickConfigs-1) )
               q_num = 0;
          else q_num++;

          unsaved_q_num = TRUE;
          new_key = 0;
          }

     else if ( new_key == LEFT_ARROW_KEY )
          { 
          //  Go to prev selection
          if ( (q_num == 0) || (q_num > (numQuickConfigs-1)) )  // Check for rollover or out of range.
               q_num = (numQuickConfigs-1);
          else q_num--;
 
          unsaved_q_num = TRUE;
          new_key = 0;
          }


     } 

/*-----------------------------------------------------------------------------
*  d o _ a l a r m _ m a x _ t i m e _ s t e p
*
*-----------------------------------------------------------------------------*/
void do_alarm_max_active_time_step( void )
     {
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          prog_id_msg_step = 0;
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = sys2.alarm_max_active_secs;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D a t a   E n t r y
     de_low_limit = 0;
     de_high_limit = MAX_ALARM_ACTIVE_SECONDS;  //  Max value is overall cook time
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if (need_disp_update)
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

          //  For legend, we'll display "ALARM AUTO CANCEL SECONDS"
          disp_prog_step_id( sp_alarm_auto_cancel_seconds_msg, 8 );

          //  Want colon ON in the time display
          //  (but don't mess up "entry rejected" messages...)
          if ( de_data_entry_step != de_REJECTING )
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
          }

     //  N e w   V a l u e ?
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod alarm time
   	    if(de_data_entry_value > MAX_ALARM_ACTIVE_SECONDS) de_data_entry_value = MAX_ALARM_ACTIVE_SECONDS;
   	    sys2.alarm_max_active_secs = de_data_entry_value;
   	    finish_sys2_edit_and_save( 0 );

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




/*-----------------------------------------------------------------------------
*  d o _ s p _ p r o g _ m o d e _ u s e r _ i o
*
*  This routine provides Special Program (Configuration) mode.
*-----------------------------------------------------------------------------*/

void do_sp_prog_mode_user_io( void )
{
	static uint8_t prev_world_zone;
   uint8_t temp_byte;

	/*  I n i t ?  */
	if (prog_step == 0) 
	{
		/* Move on to the first step (introduction) */
		prog_step = 1;
		prog_substep = 0;
		prog_step_letter = 0;
	}

	//  A u t o - E x i t ?
	//  We will automatically exit from Special Program mode if no key activity is observed for N seconds
	//  (typ. 2 minutes).  We'll give a few warning beeps as the timeout limit nears.  If we haven't had
	//  any keys for N seconds, this routine will call for exit by setting prog_step = EXIT_PROG_MODE.
	check_prog_auto_exit();


	//  N a v i g a t i o n   L E D ' s
	if ( need_disp_update && (prog_step > 1) )
	{
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
	}


	/* ----------  N o r m a l   S p   P r o g   D i s p l a y ---------- */
	/*  First of all, set the "logical step id number" for user display.        */
	/*  For example, the first real parameter step below is on prog_step == 2,  */
	/*  but the user needs to see this as "SP-1", so we'll set prog_id_num = 1. */ 
	/*  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)  */
	prog_id_num = prog_step - 1;       /*  prog step 2  ==>  id num 1, etc.  */

	/*  Now call the user-io handler for the current step...  */
	switch ( prog_step )
	{
		/* ------ I N T R O D U C T I O N ------ */
		case SPROG_INTRO:
			do_prog_mode_intro( sp_prog_mode_intro_msg );
			break;

		case SP_WORLD_ZONE:
			//  World Zone (US, Non-US)
			if ( prog_substep == 0 ) prev_world_zone = sys3.world_zone;

			prog_sys_list_var( &sys3.world_zone, LIST_WORLD_ZONES,
									wz_US, wz_MAX_VALUE, setup_world_zone_msg );

			//  If user changes languages, rename all products to new language
			if ( sys3.world_zone != prev_world_zone )
			{
				sys_record_vat_config_item_changed = TRUE;

				//  Automatically set �F/C, 12/24-hr clock, MM-DD-YY or DD-MM-YY, etc.
				if ( sys3.world_zone == wz_US ) sys_set_USA_defaults_and_save();
				// Handles Europe and other zones.
				else sys_set_NON_USA_defaults_and_save();

				//  Have separate setpoints for various zones Gas and Elec.
				//  This routine only re-inits prods that have default settings to install.
				init_only_default_prods_and_save();

				prev_world_zone = sys3.world_zone;
			}
			break;

		case SP_TOT_INIT:
			do_sys_or_total_init_step( 'S' );       /*  'S' = System init...  */
			break;

		//  ---------------  S e c o n d   L a n g u a g e  ----------------
		case SP_SECOND_LANGUAGE:
			do_second_language_step();
			break;

		//  ------------  S e c o n d   S p k r   V o l u m e  -------------
		case SP_SECOND_VOLUME:
			do_second_spkr_vol_step();
			break;

		//  -------------------  Q u i c k   C o n f i g  -------------------
		case SP_QUICK_CONFIG:
			do_quick_config_step();
			break;

		//  ---------------  F r y e r   S e r i a l   N u m  ---------------
		case SP_FRYER_SERIAL_NUMBER:
			prog_fryer_serial_num();
			break;

			
		//  -------------  O l d   D e c a l ?   (Down/Up vs Up/Down)  -------------
		case SP_SKIP:
      	//  Original decal had DOWN on the left, UP on the right
//       	 prog_sys_misc_option_opt0_or_opt1( misc_OLD_DOWN_UP_LAYOUT,
//                                          " UP-DOWN", "DOWN-UP",
//                                          sp_old_down_up_layout_msg );

			// *** The functionality of this step has been removed because it is not needed
			// on an ARM control which never would have had the HP down up layout.	
			// However, to keep the LOV manual numbering correct this step will display
			// original step message and "SKIP" . ***
			if ( prog_substep == 0 )
			{
				prog_id_msg_step = 0;
				prog_substep++;
			}

			if ( need_disp_update )
			{
				disp_prog_step_id( sp_old_down_up_layout_msg, 8 );
				put_ptr = &main_disp.digit[8];
				put_text( "SKIP..." );
			}
			break;

		//  ------------------  R e c o v e r y   T e s t  ------------------
		case SP_RECOVERY_TEST:
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				if ( sys1.fryer_type & ft_GAS )
					temp_byte = default_split_gas_recovery_test_limit_secs;
				else temp_byte = default_split_gas_recovery_test_limit_secs;
			}     
			else 
			{
				if ( sys1.fryer_type & ft_GAS )
					temp_byte = default_full_gas_recovery_test_limit_secs;
				else temp_byte = default_full_gas_recovery_test_limit_secs;
			}     
			
			prog_sys_numeric_byte_var( &sys3.recovery_test_limit_secs, 60, 240,
												temp_byte, sp_recovery_test_limit_secs_msg, 9, 3 );

			if ( de_data_entry_step != de_REJECTING )
			{
				put_ptr = &main_disp.digit[13];
				put_text( "SEC" );
			}
			break;


			//  ---------------  M e l t   M o d e   S e l e c t  ---------------
		case SP_MELT_MODE:
			prog_sys_list_var( &sys2.melt_cycle_option, LIST_MELT_OPTIONS,
									default_melt_cycle_option, MCO_MAX_VALUE, sp_melt_cycle_option_msg );
			break;
		
         //  ----------  D r a i n ,   W a s h ,   F i l l   t i m e s  ----------
      case SP_DRAIN_TIME:
         if ( sys1.fryer_type & ft_SPLIT_VAT )
             temp_byte = SPLIT_VAT_DRAIN_SECS;
         else temp_byte = FULL_VAT_DRAIN_SECS;

         prog_sys_numeric_byte_var( &sys2.oil_drain_secs, 20, 99,
                                     temp_byte, sp_oil_drain_secs_msg, 9, 3  );
         if ( de_data_entry_step != de_REJECTING )
         {
            put_ptr = &main_disp.digit[13];
            put_text( "SEC" );
         }
         break;

      case SP_WASH_TIME:
         if ( sys1.fryer_type & ft_SPLIT_VAT )
             temp_byte = SPLIT_VAT_WASH_SECS;
         else temp_byte = FULL_VAT_WASH_SECS;

         prog_sys_numeric_byte_var( &sys2.oil_wash_secs, 20, 99,
                                     temp_byte, sp_oil_wash_secs_msg, 9, 3  );
         if ( de_data_entry_step != de_REJECTING )
         {
            put_ptr = &main_disp.digit[13];
            put_text( "SEC" );
         }
         break;

      case SP_FILL_TIME:
         if ( sys1.fryer_type & ft_SPLIT_VAT )
             temp_byte = SPLIT_VAT_FILL_SECS;
         else temp_byte = FULL_VAT_FILL_SECS;

         prog_sys_numeric_byte_var( &sys2.oil_fill_secs, 30, 120,
                                     temp_byte, sp_oil_fill_secs_msg, 9, 3  );
         if ( de_data_entry_step != de_REJECTING )
         {
            put_ptr = &main_disp.digit[13];
            put_text( "SEC" );
         }
         break;

		case SP_HEAT_ERR:
			prog_sys_misc_option_no_or_yes( misc_HEAT_ERR_ENABLED, misc_heat_err_enabled_msg );
			break;

    //  -------------------------  I d l e   M o d e  -------------------------
    case SP_IDLE_ENABLED:                 // Added by JLD   1/9/2013
	 	 prog_sys_misc_option_no_or_yes( misc_IDLE_MODE_ENABLED, sp_idle_mode_enabled_msg );
	 	 break;

    case SP_IDLE_BTN_ENABLED:
	 	 prog_sys_misc_option_no_or_yes( misc_IDLE_BTN_ENABLED, sp_idle_btn_enabled_msg );
	 	 break;

    case SP_AUTO_IDLE_MIN:
	 	 prog_sys_numeric_byte_var( &sys3.auto_idle_minutes, 0, 60,
               sys3.auto_idle_minutes, sp_auto_idle_minutes_msg, 9, 3 );   // IDLE ADDED:  1/11/2013 JLD
	 	 if ( de_data_entry_step != de_REJECTING )
	 	 {
	 		 put_ptr = &main_disp.digit[13];
	 		 put_text( "MIN" );
	 	 }
	 	 break;

    case SP_IDLE_TMP:
	 	 if ( deg_c_mode )
	 		 prog_sys_tmp_var( &sys3.idle_tmp_setpt_f, min_setpt_tmp_c, max_setpt_tmp_c,
	 		 			 	 	 	 	 default_idle_tmp_setpt_c, sp_idle_tmp_setpt_f_msg );
	 	 else
	 		 prog_sys_tmp_var( &sys3.idle_tmp_setpt_f, min_setpt_tmp_f, max_setpt_tmp_f,
	 				 	 	 	 	 	 default_idle_tmp_setpt_f, sp_idle_tmp_setpt_f_msg );
	 	 break;
 			// ^ ^ ^  McD software only gets the original steps above.

 			// v v v  Non-McD software gets a few extra options.

#ifndef McDONALDS_MOV
	    // ALARM AUTO-CANCEL
	    case SP_ALARM_AUTO_CANCEL:
	      prog_sys_misc_option_no_or_yes( misc_ALARM_AUTO_CANCEL, sp_alarm_auto_cancel_enabled_msg );
	      break;

	    case SP_ALARM_MAX_TIME:
		do_alarm_max_active_time_step();
      	break;

 		// Enable User Polish (Separate polish timer via press and release [F] filter button)
		case SP_DUTY_AUTO_CANCEL_SEC:
			prog_sys_misc_option_no_or_yes( misc_USER_POLISH_ENABLED, misc_usr_polish_enabled_msg );
			break;

	   // Even without "User Polish" can still program Polish Time here (used in Maint Filter).
		case SP_USER_POLISH_ENABLED:
			 prog_sys_time_xx_xx_var( &sys3.polish_secs, MIN_POLISH_TIME, MAX_POLISH_TIME,
											default_polish_secs, sp_polish_secs_msg );

			 if ( de_data_entry_step != de_REJECTING )
			 {
				 put_ptr = &main_disp.digit[13];
				 put_text( "MSS" );
				 BIT_SET( main_disp.dec_pts, DIG13_COLON );
			 }
			 break;

	    case SP_OK_TO_SKIP_SKIM:
	      prog_sys_misc_option_no_or_yes( misc_OK_TO_SKIP_SKIM, sp_ok_to_skip_skim_msg );
	      break;
#endif

	    case SP_DEEP_CLEAN_TMP:
			if(deg_c_mode)
	            prog_sys_tmp_var( &sys2.deep_clean_setpt_tmp_f,
	            					degf_to_degc(min_deep_clean_setpt_tmp_f),
									degf_to_degc (max_deep_clean_setpt_tmp_f),
									degf_to_degc (default_deep_clean_setpt_tmp_f), sp_deep_clean_tmp_setpt_f_msg );
			else
	            prog_sys_tmp_var( &sys2.deep_clean_setpt_tmp_f,
	            					min_deep_clean_setpt_tmp_f, max_deep_clean_setpt_tmp_f,
									default_deep_clean_setpt_tmp_f, sp_deep_clean_tmp_setpt_f_msg );
			break;

      default:
			//  Else if not "EXIT" code, step is Invalid!
			if ( prog_step != EXIT_PROG_MODE ) prog_step = 0;
			break;

	} /* end of switch */


	//  - - -  U n h a n d l e d   K e y s  - - -
	if ( new_key == UP_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		prog_travel_code = STEP_BACK;
	}
	else if ( new_key == DOWN_ARROW_KEY )
	{
		prog_substep = THIS_STEP_DONE;
		prog_travel_code = STEP_FWD;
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

	/* ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ---- */
	/*  This code watches for a signal that the current programming step is    */
	/*  done.  When the current step IS done, this code examines the request   */
	/*  in the "travel_code" variable, and decides what the next "prog_step"   */
	/*  value must be in order to meet that request.                           */
	if ( prog_substep == THIS_STEP_DONE )
	{
		//  Where do we go from here?
		if ( prog_travel_code == EXIT_THIS_MODE )
		{
			prog_step = EXIT_PROG_MODE;
		}
		else if ( prog_travel_code == STEP_BACK )
		{
			// STEP BACK
			if (prog_step == SP_PROG_FIRST_STEP)
			{
				prog_step = LAST_STEP;		// If on first step, circle back around to "last" step.
			}
			else
			{
				prog_step--;					// Else simply back up one position.
			}
		}
		else 
		{    
			// STEP FORWARD
			if (prog_step == LAST_STEP)
			{
				prog_step = SP_PROG_FIRST_STEP;	// If on "last" step, circle around to first step.
			}
			else
			{
				prog_step++;							// Else simply advance one position.
			}
		}

		//  In all cases -- FWD, BACK, changed step or just letter, we reset to substep 0.
		prog_substep = 0;
	}

	//  H e a t   L E D
	//  For all normal operating modes -- including menu activations --  we'll update the HEAT_ON_LED 
	//  to indicate status of the heating system.  The "update_heat_led" routine is located in the 
	//  "outputs control" module, since what we do with the HEAT_ON_LED is highly dependent on the 
	//  type of heating system we have, etc.  For example, with a gas system we might blink the LED while
	//  trying to establish the pilot flame.  Once the pilot has been established, we will simply turn 
	//  the HEAT_ON_LED on and off to match the current ON/OFF status of the main burner output.
   if ( need_disp_update ) 
	{
		upd_outps_leds();
	}


	// --------------  E x i t   P r o g   M o d e ?  ----------------
	//  If prog_step == EXIT_PROG_MODE, its time to deactivate
	//  Special Program mode, due to auto-exit, or via user request.
	if ( prog_step == EXIT_PROG_MODE )
	{
		start_song( menu_exit_song );
		
		//  Return to the previous menu (if any)
		return_to_previous_prog_mode();

		//  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
		//  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG -- 
		//  then we need to cancel the "p&h to exit" function right now...
		prog_p_h_code = 0;
	}
}    // end of do_sp_prog_mode_user_io




/*  end of file  */


