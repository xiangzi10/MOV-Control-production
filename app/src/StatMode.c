/* *********************************************************************** */
/*                                                                         */
/*                            S t a t M o d e . C                          */
/*                                                                         */
/*  This file provides Statistics viewing mode.                            */
/* *********************************************************************** */

#define  FILE_StatMode_C


#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"
#include "Products.h"
#include "Stats.h"

#include "Defxxxxx.h"

#include "KeyInp.h"
#include "SpkrCtrl.h"

#include "Put.h"

#include "Display_public.h"
#include "Display.h"

#include "Msgs.h"

#include "Misc.h" 

#include "Analog.h"      //  Analog inputs, calibration, etc.

#include "OutpCtrl.h"    //  update_outputs_leds() routine

#include "Errors.h"

#include "Prog.h"        //  prog_mode_active code and definitions; prog_step vars, etc.
#include "ProgMenu.h"   

#include "tk_TimeKeeper.h"

#include "CookMode.h"

// #include "ALogELogIo.h"

#include "pw_Passwords.h"

#include "StatMode.h"



/*  E X T E R N A L   V A R I A B L E S  */



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 




/*  T E X T   a n d   M E S S A G E S  */

extern const char canceled_msg[];

extern const char stats_mode_intro_msg[];

extern const char stats_last_reset_msg[];

extern const char stats_pwr_live_hours_msg[];
extern const char stats_draft_fan_on_hours_msg[];
extern const char stats_gas_modules_on_hours_msg[];
extern const char stats_heat_on_hours_msg[];
extern const char stats_melt_hours_msg[];
extern const char stats_cook_hours_msg[];
extern const char stats_idle_hours_msg[];			// IDLE ADDED:  2/1/2013 JLD
extern const char stats_filter_hours_msg[];
// extern const char stats_filter_lockout_hours_msg[];	// REMOVED PER CJV	2/13/2013 JLD	Not used in LOV

extern const char stats_highest_left_oil_tmp_msg[];
extern const char stats_highest_right_oil_tmp_msg[];
extern const char stats_highest_cpu_tmp_msg[];

extern const char stats_prod_usage_cnts_msg[];
extern const char stats_cook_start_cnts_msg[];
extern const char stats_cook_stop_cnts_msg[];

extern const char stats_pwr_up_cnt_msg[];

extern const char stats_pilot_try_cnt_msg[];
extern const char stats_pilot_success_cnt_msg[];
extern const char stats_xxxx_dropout_cnt_msg[];
extern const char stats_reset_ign_mod_cnt_msg[];
extern const char stats_esave_hours_msg[];

extern const char stats_error_cnt_msg[];

extern const char stats_xxxx_ram_fade_cnt_msg[];

extern const char stats_ram_data_trashed_cnt_msg[];
extern const char stats_data_total_loss_cnt_msg[];

extern const char stats_user_init_cnt_msg[];
extern const char stats_auto_init_cnt_msg[];

extern const char stats_reset_all_stats_id_msg[];
extern const char stats_total_init_id_msg[];



/* Sounds / Song playing */

extern const song_type  general_exit_song[];
extern const song_type  menu_exit_song[];
extern const song_type  good_event_song[];
extern const song_type  short_beep_song[];
extern const song_type  medium_beep_song[];
extern const song_type  cancel_song[];


// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */







/* ---------------- V A R I A B L E   D E C L A R A T I O N S --------------- */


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




/*  " L o c a l "   V a r i a b l e s  */
/* These variablesa are declared static to hide them from other   */
/* routines, and to let us use simple names without fear of conflict */
/* from other routines.                                              */

#define STATS_SAVE_DELAY_16THS  16




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( StatsMode_Code )

// #pragma function=banked


/*-----------------------------------------------------------------------------
 *  s h o w _ l a s t _ s t a t s _ r e s e t _ d a t e
 *
 *-----------------------------------------------------------------------------*/
static void show_last_stats_reset_date( void )
     {
     uint8_t  temp_byte;
	  uint16_t temp_word;
     year_month_date_t temp_ymd;
  	  hour_min_sec_t    temp_hms;

     //  I n i t ?
     if (prog_substep == 0) 
          {
          // reset the message display
          prog_id_msg_step = 0;
          prog_tmr = 0;
          prog_substep++;
          }

     //  D I S P L A Y S  */
     if (need_disp_update)
          {
          //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
          //  We only need to turn on whatever leds/dec pts we actively want on.

          if ( key_is_pressed( last_prod_key ) )
               {
               //  Display how long since last save to EEPROM
               put_ptr = &main_disp.digit[0];
               put_text( "UNSAVED" );
               put_ptr = &main_disp.digit[9];
               temp_word = STATS_AUTOSAVE_SECS - stats_save_delay_tmr_1hz;
               temp_byte = temp_word / 3600;
               if ( temp_byte > 0 )
                    {
                    put_ptr = &main_disp.digit[9];
                    put_1dig( temp_byte );
                    put_text( "Hr" );
                    temp_word = temp_word - 3600*temp_byte;
                    }
               disp_time_xx_xx( temp_word, &main_disp.digit[12] );
               BIT_SET( main_disp.dec_pts, DIG13_COLON );               

               //  When this button is held, can press TIMER to force a save
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, DOWN_ARROW_LED );
               }
          else {    
               //  Display stats ID step
               disp_prog_step_id( stats_last_reset_msg, 8 );
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
               BIT_SET( number_btn_leds, N10_BTN_LED );

               if ( key_is_pressed( RIGHT_TMR1_KEY ) )
                    {
                    //  Display the time-of-day stats were reset...  
                    conv_ctime_to_hms( stats3.reset_ctime, &temp_hms );
                    disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[8] );
                    BIT_SET( main_disp.dec_pts, DIG9_DEC_PT );
                    }
               else {
                    //  Display the date stats were reset...  
                    conv_cdate_to_ymd( stats3.reset_cdate, &temp_ymd );
                    if ( prog_tmr == 0 ) prog_tmr = 4*16;
                    if ( prog_tmr > (2*16) )  
                         {
                         //   JUL-25
                         put_ptr = &main_disp.digit[8];
                         put_text( tod_month_text3[temp_ymd.month] );
                         *put_ptr++ = '-';
                         put_2dig( temp_ymd.date, ZBLANK_NO );
                         }
                    else if ( prog_tmr > (4) )  
                         {
                         //    2001
                         put_ptr = &main_disp.digit[8];
                         put_4dig( 2000+temp_ymd.year, ZBLANK_NO );
                         }
                    }
               }
          }


     //  K E Y   H A N D L E R
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          // no key pressed...
          }
     else if ( new_key == NUMBER_1_KEY )
          {
          //  #1 is push-and-hold to view last reset time-of-day
          new_key = 0;
          }
               
     else if ( new_key == RIGHT_CHECKMARK_KEY )
          {
          //  When viewing "time since saved", can force immediate save.
          //  (Force all 3 stats records to be saved...)
          if ( key_is_pressed( last_prod_key ) )
               {
               if ( stats1_status == ST_OK )
                    stats1_status = ST_OK_UNSAVED;
               if ( stats2_status == ST_OK )
                    stats2_status = ST_OK_UNSAVED;
               if ( stats3_status == ST_OK )
                    stats3_status = ST_OK_UNSAVED;
               stats_save_delay_tmr_1hz = 0;
               start_song( good_event_song );
               }
          else do_bad_key_sound();
          new_key = 0;
          }

     //  Else pass other keys / navigation keys back to outer block below

     }


/*-----------------------------------------------------------------------------
 *  s h o w _ h i g h _ t m p 
 *
 *-----------------------------------------------------------------------------*/
static void show_high_tmp( const char *high_tmp_msg_ptr, int16_t high_tmp_f )
     {
     //  I n i t ?
     if ( prog_substep == 0 )
          {
          //  reset the message display
          prog_id_msg_step = 0;
          
          prog_substep++;
          }

     //  D I S P L A Y S
     if (need_disp_update)
          {
          //  Display stats step id
          disp_prog_step_id( high_tmp_msg_ptr, 8 );

          //  Display the high temp value
          put_ptr = &main_disp.digit[9];
          put_tmp_value( high_tmp_f );
          }

     //  K e y   H a n d l e r
     //  Pass all keys / navigation keys back to outer block below

     }


/*-----------------------------------------------------------------------------
 *  s h o w _ h o u r s _ l o g 
 *
 *-----------------------------------------------------------------------------*/
static void show_hours_log( const char *hours_id_msg_ptr, 
                             uint32_t accumulated_secs, 
                             uint8_t left_right )    // 'L'eft, 'R'ight, or blank for global
     {
     uint16_t hours_part;    // The long accumulated seconds can accumulated over 4 billion seconds,
     uint16_t secs_part;     //  or over 136 years.  We'll break into hours and seconds.
                         //  (But word-size hours here only holds up to 7.5 yrs, then rolls over)
     //  I n i t ?
     if (prog_substep == 0)
          {
          //  reset the message display
          prog_id_msg_step = 0;
                    
          prog_substep++;
          }

     /*  D I S P L A Y S  */
     if (need_disp_update)
          {
          //  Display tech step id
          disp_prog_step_id( hours_id_msg_ptr, 8 );

          // Display the hours count -- up to 65,535 hours
          if ( key_is_pressed(RIGHT_TMR1_KEY) )
               {
               //  Minutes and seconds
               secs_part = accumulated_secs % 3600;
               disp_time_xx_xx( secs_part, &main_disp.digit[8] );
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
               if ( secs_part >= 60 )
                    {
                    main_disp.digit[13] = 'M';
                    main_disp.digit[14] = 'I';
                    main_disp.digit[15] = 'N';
                    }
               else {
                    main_disp.digit[13] = 'S';
                    main_disp.digit[14] = 'E';
                    main_disp.digit[15] = 'C';
                    }
               }
          else {
               //  Whole hours (not rounded up) 
               //   L._99_HR_     L.999_HR_    L.9999_HR  65535_HR   L.65535HR 
               hours_part = accumulated_secs / 3600;
               if ( (hours_part <= 999)
                         || ((hours_part <= 9999) && (left_right == ' ')) )
                    {
                    put_ptr = &main_disp.digit[8];
                    put_4dig( hours_part, ZBLANK_YES );
                    main_disp.digit[13] = 'H';
                    main_disp.digit[14] = 'R';
                    }
               else {
                    if ( (hours_part <= 9999) || (left_right == ' ') )
                         put_ptr = &main_disp.digit[8];
                    else put_ptr = &main_disp.digit[9];
                    put_5dig( hours_part, ZBLANK_YES );
                    main_disp.digit[14] = 'H';
                    main_disp.digit[15] = 'R';
                    }

               //  Push and hold Tmr1 button to view hours & minutes
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );

               //  Display 'L'eft or 'R'ight indicator, if necessary
               if ( left_right != ' ' )
                    {
                    main_disp.digit[8] = left_right;
                    BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
                    }
               }
          }

     //  K e y   H a n d l e r
     //  (new_key is reset to 0 below -- no keys are passed on from this routine)
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }

     else if ( new_key == RIGHT_TMR1_KEY )
          {
          //  Press and hold to view hours
          new_key = 0;
          }

     //  Else pass other keys / navigation keys back to outer block below

     }



/*-----------------------------------------------------------------------------
*  s h o w _ c o u n t s _ l o g 
*
*-----------------------------------------------------------------------------*/
static void show_counts_log( const char *counts_id_msg_ptr, 
									   uint16_t count, 
									   uint8_t left_right )    // 'L'eft, 'R'ight, or blank for global )
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		// reset the id message display
		prog_id_msg_step = 0;
		
		prog_substep++;
	}

	//  D I S P L A Y S
	if (need_disp_update)
	{
		//  Display stats step id
		disp_prog_step_id( counts_id_msg_ptr, 8 );

		// If global value display, left align value on right display.
		if ( left_right == ' '	)
		{
			put_ptr = &main_disp.digit[8];		
			//  Display the count value -- up to 65535...
			if ( count <= 9999 ) put_4dig( count, ZBLANK_YES );
			else put_5dig( count, ZBLANK_YES );
		}	 
		else
		{
			main_disp.digit[8] = left_right;
         BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
			put_ptr = &main_disp.digit[11];		
			//  Display the count value -- up to 65535...
			put_5dig( count, ZBLANK_YES );
		}	
	}

	//  K e y   H a n d l e r
	//  Pass all keys / navigation keys back to outer block below

}




/*-----------------------------------------------------------------------------
 *  s h o w _ p r o d u c t _ u s a g e _ c o u n t s 
 *
 *-----------------------------------------------------------------------------*/
#define  USAGE_VIEW_16THS  (10*16)

static void show_prod_usage_counts( void )
     {
     //  I n i t ?
     if ( prog_substep == 0 )
          {
          //  reset the id message display
          prog_id_msg_step = 0;

          prog_substep++;
          }

     //  D I S P L A Y S
     if (need_disp_update)
          {
          //  Light ALL product leds, (might blink selected product LED below...)
          number_btn_leds = ALL_PROD_LEDS;

          //  If we are currently displaying a count value, is it time to return to legend display?
          if ( (prog_substep >= 2) && (prog_tmr == 0) )
               {
               //  return to the legend display
               prog_id_msg_step = 0;
               prog_substep = 1;
               }

          //  Else substep 1 (no product selected yet): general legend display only...
          if ( prog_substep == 1 )
               {
               //  Display tech step id 
               disp_prog_step_id( stats_prod_usage_cnts_msg, 8 );
               put_ptr = &main_disp.digit[8];
               put_text( "COOKS" );
               }
          //  Substeps 2..11: display cook cnt for button index (substep-2)
          else {
               //  All product leds already lighted above: blink the selected product led...
               if ( blink_tmr & BLINK_2HZ )
                    BIT_CLEAR( number_btn_leds, prod_leds_tbl[prog_substep-2] );

               //  Display the usage count value -- up to 65535...
               //      C O O K E D       B 2:1 2 3 4 5
               //      . . . . . . . . . . . . . . . .
               put_ptr = &main_disp.digit[0];
               put_text( "COOKED" );

               //  Display BUTTON number (not product number)
               main_disp.digit[8] = 'B';
               main_disp.digit[9] = '0';
               if ( prog_substep <= 10 )   //  substep 11 = "B0", substeps 2..10 = "B1".."B9"
                    main_disp.digit[9] += prog_substep-1;
               BIT_SET( main_disp.dec_pts, DIG9_COLON );

               //  Now display the count value 
               put_ptr = &main_disp.digit[11];
               put_5dig( stats2.prod_cook_cnt[prog_substep-2], ZBLANK_YES );
               }

          }


     //  K e y   H a n d l e r
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }

     else if ( (new_key >= first_prod_key) && (new_key <= last_prod_key) )
          {
          //  User pressed one of the product buttons...  
          //  Convert the button to the corresponding product index:
          //  ie "1" button = prod[0], "2" button = prod[1], etc.  
          prog_substep = 2 + new_key - first_prod_key;

          //  Load up the "view" timer... (delay before return to legend step)
          prog_tmr = USAGE_VIEW_16THS;

          new_key = 0;
          }

     //  Else pass all other keys / navigation keys back to outer block below


     }


/*-----------------------------------------------------------------------------
*  s h o w _ s t o p _ c o u n t s 
*
*-----------------------------------------------------------------------------*/

const char stop_id_char[] = { 'A', 'B', 'C', 'D' };   /*  ID letters for parameters...  */

uint16_t * const stop_parm_ptr[4] = {  &stats2.stop_cnt_a, 
                                   &stats2.stop_cnt_b, 
                                   &stats2.stop_cnt_c, 
                                   &stats2.stop_cnt_d  };

#define  STOP_VIEW_16THS  (10*16)

static void show_stop_counts( void )
     {
     //  I n i t ?
     if (prog_substep == 0)
          {
          // reset the id message display
          prog_id_msg_step = 0;

          prog_substep++;
          }

     //  D I S P L A Y S
     if ( need_disp_update )
          {
          //  Light leds 1 through 4 to display parameters A, B, C, or D.
          number_btn_leds = N1_BTN_LED+N2_BTN_LED+N3_BTN_LED+N4_BTN_LED;

          //  If we are currently displaying a count value, is it time to return to legend display?
          if ( (prog_substep >= 2) && ( prog_tmr == 0) )
               {
               //  return to the legend display 
               prog_id_msg_step = 0;
               prog_substep = 1;
               }

          //  Else substep 1 (no parameter selected yet): general legend display only...
          if ( prog_substep <= 1 )
               {
               disp_prog_step_id( stats_cook_stop_cnts_msg, 8 );
               put_ptr = &main_disp.digit[8];
               put_text( "STOPS" );
               }
          //  If we are on the "display counts" substep, display currently selected count
          else {
               //  Validation -- prog_substep 2..5 to select 'a', 'b', 'c', 'd' 

               //  Display the usage count value -- up to 65535...
               //    S T O P S         A:  1 2 3 4 5
               //    . . . . . . . . . . . . . . . .
               put_ptr = &main_disp.digit[0];
               put_text( "STOPS" );

               //  All parameter leds already lighted above: blink the selected product led...
               if ( blink_tmr & BLINK_2HZ )
                    BIT_CLEAR( number_btn_leds, prod_leds_tbl[prog_substep-2] );

               //  Put the 'A', 'B', 'C', or 'D' in the appropriate display digit, turn colon on.
               main_disp.digit[9] = stop_id_char[prog_substep-2];
               BIT_SET( main_disp.dec_pts, DIG9_COLON );

               //  Now display the count value
               put_ptr = &main_disp.digit[11];
               put_5dig( *(stop_parm_ptr[prog_substep-2]), ZBLANK_YES );
               }

          }


     //  K e y   H a n d l e r
     //  (new_key is reset to 0 below -- no keys are passed on from this routine)
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }

     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_4_KEY) )
          {
          //  User pressed one of the product buttons...  Convert the button to the corresponding  
          //  product index:  ie "1" button = prod[0], "2" button = prod[1], etc.
          prog_substep = 2 + new_key - NUMBER_1_KEY;
          //  Load up the "view" timer... (delay before return to legend step)
          prog_tmr = STOP_VIEW_16THS;

          new_key = 0;
          }

     //  Else pass all other keys / navigation keys back to outer block below

     }



/*-----------------------------------------------------------------------------
*  d o _ r e s e t _ a l l _ s t a t s _ s t e p
*
*  This rtn gives the user the option to perform a total init.
*-----------------------------------------------------------------------------*/

#define RESET_HOLD_16THS 23

static void do_reset_all_stats_step( void )
     {
     /*  I n i t ?  */
     /* Set up the template, limits, data entry options, etc */
     if (prog_substep == 0)
          {
          /*  reset the id display stuff  */
          prog_id_msg_step = 0;
          prog_substep++;
          }

     /*  W h a t   S u b s t e p ?   */
     /*   1 -- waiting for user to press a number button.          */
     /*   2 -- user is holding a number button "reset in 3..2..1"  */
     /*   3 -- actually in process of performing the init.         */
     /*   4 -- displaying the "done" message                       */
     
     switch ( prog_substep )
          {
          /* --------------------- S t e p   1 : -------------------- */
          /*  Normal legend display -- not really doing anything yet. */
          case 1:
               /*  W a i t i n g   f o r   b u t t o n   */
               if ( need_disp_update )
                    {
                    //  Light the button used to force the init
                    if ( blink_tmr & BLINK_2HZ )
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED );

                    //  Display the id message
                    disp_prog_step_id( stats_reset_all_stats_id_msg, 8 );
                    
                    put_ptr = &main_disp.digit[8];
                    put_text( "RESET" );
                    }
          
               //  K e y   H a n d l e r
               //  (new_key is reset to 0 below -- no keys are passed on from this routine)
               if ( new_key == 0 )
                    {
                    //  No new keys pressed
                    }

               else if ( new_key == RIGHT_CHECKMARK_KEY )
                    {
                    //  Remember which key we are working with...
                    //   the user must continue to hold it.
                    prog_hold_key = new_key;
                    //  Go the the "init in 3..2..1" substep
                    prog_substep = 2;
                    //  Reset id message so its fresh when we return
                    prog_id_msg_step = 0;
                    //  Start the "press and hold" delay timer
                    prog_tmr = RESET_HOLD_16THS;
                    new_key = 0;
                    }

               //  Else pass all other keys / navigation keys back to outer block below

               break; 
               
               
          /* -------------------- S t e p   2 : ------------------- */
          /*  User is holding button -- counting down "3.. 2.. 1..  */
          case 2:
               /*  "I n i t   i n   3..2..1.. "  */
               /*  Reject any new key presses here... */
               if ( new_key != 0 ) 
                    {
                    do_bad_key_sound();
                    new_key = 0;
                    }
               
               /*  See if the user is still holding the number button  */
               if ( key_is_pressed(prog_hold_key) == FALSE )
                    {
                    /*  User is NOT still holding the number button:     */
                    /*   Cancel pending init, back to "waiting" substep  */
                    prog_substep = 1;
                    }
               
               /*  Else key IS still being held.  Time to do init yet?  */
               else if ( prog_tmr == 0 )
                    {
                    /*  YES!  Timer has counted down to 0.       */
                    /*  Advance to the "initializing" substeps.  */
                    prog_substep = 3;
                    }
               /*  Else still holding the key -- do the "init in 3..2..1.." display  */
               else {
                    if ( need_disp_update )
                         {
                         //  Make sure we TURN OFF any navigation button leds...
                         misc_leds = RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED;
                                                  
                         /*  Display the id message  */          
                         put_ptr = &main_disp.digit[0];
                         put_text( "STATS " );
                    
                         if ( blink_tmr & BLINK_4HZ )                         
                              {
                              /*  "Pending" display -- Blink ON phase...  */
                              put_ptr = &main_disp.digit[8];
                              put_text( "ALL IN x" );
                              main_disp.digit[15] = '1' + (prog_tmr >> 3);
                              /*  Sound speaker in synch with displays  */
                              disp_io_req_spkr_tone = USER_DEF_TONE;
                              }
                         }
                    }
               break;
               

          /* ----------------- S t e p   3 : ------------------- */
          /*  Performing the actual initializations.             */
          case 3:
               /*  Reset the stats information  */
               st_reset_all_stats_and_save();

               /*  Advance to the next substep  */
               prog_substep++;
               prog_tmr = 2*16;   /* Show "* done *" for 2 seconds */

               /*    V  V  V    Fall through to step 4 display stuff...  */
               
          /* ------------------ S t e p   4 : ------------------- */
          /*  Display the "reset is done" indication.             */
          case 4:
               /*  "DONE" Msg display...   */
               if ( need_disp_update )
                    {
                    //  Make sure we TURN OFF any navigation button leds...
                    misc_leds = RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED;
                                                  
                    put_ptr = &main_disp.digit[0];
                    put_text( "STATS" );
                    put_ptr = &main_disp.digit[9];
                    put_text( "*DONE*" );
                    /*  Turn the speaker on...  */
                    disp_io_req_spkr_tone = USER_DEF_TONE;
                    }

               /*  At end of "done" message, go back to 1st step...                */
               /*  (Product fetch will probably be completed before msg is done.)  */
               if ( prog_tmr == 0 )
                    {
                    reset_all_msg_disp();
                    prog_substep = 1;
                    }
               break;

          default:
               /*  Else invalid???  */
               prog_substep = 0;

          }  /* end of switch */
    
     }


/*-----------------------------------------------------------------------------
*  d o _ s t a t s _ m o d e _ u s e r _ i o
*
*  This routine provides Statistics reporting mode.
*-----------------------------------------------------------------------------*/

void do_stats_mode_user_io( void )

     {
     /*  I n i t ?  */
     if (prog_step == 0) 
          {
          /*  Start out on the password access step  */
          prog_step = 1;
          prog_substep = 0;
          }

     //  Global LED handling: Heat Lights, Navigation Buttons
     if ( need_disp_update )
          {
          upd_outps_leds();
          //  Light the "BACK" and "NEXT" arrows...  
          //  We use UP and DOWN buttons to navigate.  Right-side "X" button to exit.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED + RIGHT_TMR2_BTN_LED+RIGHT_X_LED );
          }

     //  "Step = 99" is the "exiting" step (due to auto-exit or user exit).
     //  (Handle separately here to make "switch/case" below more efficient.) 
     if ( prog_step == EXIT_PROG_MODE )
          {
          }

     //  Else handle the current tech mode step 
     else {
          //  First of all, set the "logical step id number" for user display.
          //  For example, the first real parameter step below is on prog_step == 2,
          //  but the user needs to see this as "ST-1", so we'll set prog_id_num = 1.
          //  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)
          prog_id_num = prog_step - 1;       //  prog step 2  ==>  id num 1, etc.

          /*  Now handle the current tech mode step  */
          switch ( prog_step )
               {
               /* ------------ I N T R O D U C T I O N : ------------ */
               /* - - - Introduction Msg on entry to Stats Mode - - - */
               case 1:
                    do_prog_mode_intro( stats_mode_intro_msg );
                    break;
     
#define ST 1
     
               //  First step: show how long its been since stats were last reset
               case ST+1:
                    show_last_stats_reset_date();
                    break;
     
               case ST+2:
                    show_hours_log( stats_pwr_live_hours_msg, stats1.pwr_live_secs, ' ' );    // global value
                    break;
     
               //  L e f t   S i d e   H o u r s
               case ST+3:
                    show_hours_log( stats_melt_hours_msg, stats1.left_melt_secs, 'L' );
                    break;
                    
               case ST+4:
                    show_hours_log( stats_cook_hours_msg, stats1.left_cook_secs, 'L' );
                    break;
                    
               case ST+5:
                    	show_hours_log( stats_idle_hours_msg, stats1.left_idle_secs, 'L' );
							break;

					case ST+6:
							show_hours_log( stats_filter_hours_msg, stats1.left_filter_secs, 'L' );
							break;
							
							//  R i g h t   S i d e   H o u r s
               case ST+7:
                    show_hours_log( stats_melt_hours_msg, stats1.right_melt_secs, 'R' );
                    break;
                    
               case ST+8:
                    show_hours_log( stats_cook_hours_msg, stats1.right_cook_secs, 'R' );
                    break;
                    
               case ST+9:
                    	show_hours_log( stats_idle_hours_msg, stats1.right_idle_secs, 'R' );
							break;

					case ST+10:
							show_hours_log( stats_filter_hours_msg, stats1.right_filter_secs, 'R' );
							break;

                    /*  P o w e r   U p ' s  */
               case ST+11:
							show_counts_log( stats_pwr_up_cnt_msg, stats3.pwr_up_cnt, ' ' );
							break;

  	                 /*  E r r o r s   C o u n t   */
					case ST+12:
							show_counts_log( stats_error_cnt_msg, stats3.err_cnt, ' ' );
							break;		
							
							/*  H e a t   O n   H o u r s  */
		         case ST+13:
		               show_hours_log( stats_heat_on_hours_msg, stats1.left_heat_on_secs, 'L' );
		              break;

               case ST+14:
                    show_hours_log( stats_heat_on_hours_msg, stats1.right_heat_on_secs, 'R' );
                    break;

               /*  R e c o r d   H i g h   T e m p s  */
               case ST+15:
                    show_high_tmp( stats_highest_left_oil_tmp_msg, stats1.highest_left_oil_tmp_f );
                    main_disp.digit[8] = 'L';
                    BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
                    break;
                    
               case ST+16:
                    show_high_tmp( stats_highest_right_oil_tmp_msg, stats1.highest_right_oil_tmp_f );
                    main_disp.digit[8] = 'R';
                    BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
                    break;
                    
               case ST+17:
                    show_high_tmp( stats_highest_cpu_tmp_msg, stats1.highest_cpu_tmp_f );
                    break;

               //  R A M   F a d e   C o u n t s
               case ST+18:
                    put_ptr = &msg_sub_digit[0];
                    put_text( " SYS" );
                    show_counts_log( stats_xxxx_ram_fade_cnt_msg, stats3.sys_ram_fade_cnt, ' ' );
                    break;

               case ST+19:
                    put_ptr = &msg_sub_digit[0];
                    put_text( "COOK" );
                    show_counts_log( stats_xxxx_ram_fade_cnt_msg, stats3.cook_ram_fade_cnt, ' ' );
                    break;

               case ST+20:
                    put_ptr = &msg_sub_digit[0];
                    put_text( "PROD" );
                    show_counts_log( stats_xxxx_ram_fade_cnt_msg, stats3.prod_ram_fade_cnt, ' ' );
                    break;

               case ST+21:
                    put_ptr = &msg_sub_digit[0];
                    put_text( "STAT" );
                    show_counts_log( stats_xxxx_ram_fade_cnt_msg, stats3.stats_ram_fade_cnt, ' ' );
                    break;

               case ST+22:
                    show_counts_log( stats_ram_data_trashed_cnt_msg, stats3.ram_data_trashed_cnt, ' ' );
                    break;

               case ST+23:
                    show_counts_log( stats_data_total_loss_cnt_msg, stats3.data_total_loss_cnt, ' ' );
                    break;

               case ST+24:
                    show_counts_log( stats_user_init_cnt_msg, stats3.user_init_cnt, ' ' );
                    break;

               case ST+25:
                    show_counts_log( stats_auto_init_cnt_msg, stats3.auto_init_cnt, ' ' );
                    break;

               /* - - - Product Usage Logs - - - */
               case ST+26:
                    show_prod_usage_counts();
                    break;

               case ST+27:
                    show_stop_counts();
                    break;

               /* - - - Reset statistics only - - - */
               case ST+28:
                    do_reset_all_stats_step();
                    break;


               default:
                    /* Invalid? Reset to "init" step */
                    prog_step = 0;
                    break;

               } /* end of switch */

#define FIRST_STATS_STEP (ST+1)          /*  prog_step value for first actual test step  */
#define LAST_STATS_STEP  (ST+28)        /*  prog_step value for last actual test step  */

          }
/*
               //  G a s   I g n i t i o n   S t a t s
               case ST+18:
                    show_hours_log( stats_draft_fan_on_hours_msg, stats1.draft_fan_on_secs, ' ' );
                    break;

					// LEFT VAT:
					
					case ST+19:
                    show_hours_log( stats_gas_modules_on_hours_msg, stats1.left_ign_mod_on_secs, 'L' );
                    break;

               case ST+20:     //  Number of times we've started up the modules and tried to ignite pilots
                    show_counts_log( stats_pilot_try_cnt_msg, stats1.left_pilot_try_cnt, 'L' );
                    break;

               case ST+21:     //  Number of times we've succeeded in igniting the pilots
                    show_counts_log( stats_pilot_success_cnt_msg, stats1.left_pilot_success_cnt, 'L' );
                    break;

               case ST+22:     //  Unexpected fan dropouts count
                    put_ptr = &msg_sub_digit[0];
                    put_text( " FAN" );
                    show_counts_log( stats_xxxx_dropout_cnt_msg, stats1.left_fan_dropout_cnt, 'L' );
                    break;

               case ST+23:     //  Unexpected left module dropouts count
                    put_ptr = &msg_sub_digit[0];
                    put_text( " MOD" );
                    show_counts_log( stats_xxxx_dropout_cnt_msg, stats1.left_ign_mod_dropout_cnt, 'L' );
                    break;

               // RIGHT VAT:
					
					case ST+24:
                    show_hours_log( stats_gas_modules_on_hours_msg, stats1.right_ign_mod_on_secs, 'R' );
                    break;
					
					case ST+25:     //  Number of times we've started up the modules and tried to ignite pilots
                    show_counts_log( stats_pilot_try_cnt_msg, stats1.right_pilot_try_cnt, 'R' );
                    break;

               case ST+26:     //  Number of times we've succeeded in igniting the pilots
                    show_counts_log( stats_pilot_success_cnt_msg, stats1.right_pilot_success_cnt, 'R' );
                    break;

               case ST+27:     //  Unexpected fan dropouts count
                    put_ptr = &msg_sub_digit[0];
                    put_text( " FAN" );
                    show_counts_log( stats_xxxx_dropout_cnt_msg, stats1.right_fan_dropout_cnt, 'R' );
                    break;

               case ST+28:     //  Unexpected right module dropouts count
                    put_ptr = &msg_sub_digit[0];
                    put_text( " MOD" );
                    show_counts_log( stats_xxxx_dropout_cnt_msg, stats1.right_ign_mod_dropout_cnt, 'R' );
                    break;
 */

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
               if ( prog_step > FIRST_STATS_STEP )
                    prog_step--;
               else prog_step = LAST_STATS_STEP;
               }

          else {    //  STEP FWD
               if ( prog_step < LAST_STATS_STEP )
                    prog_step++;
               else prog_step = FIRST_STATS_STEP;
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
          else {    //  Back to normal operation
               prog_mode_active = 0;
               start_song( general_exit_song );
               }
          }
          
     
     }    // end of do_stats_mode_user_io


//  Release the "ST" define we were using for case statements
#undef ST




//  end of file


