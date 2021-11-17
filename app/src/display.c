/* *********************************************************************** */
/*                                                                         */
/*                           D i s p l a y . C                             */
/*                                                                         */
/*  This file supplies general-use display routine, which receive data in  */
/*  program form (binary numbers, etc) and convert that information into   */
/*  standard ASCII display values.                                         */
/*                                                                         */
/* *********************************************************************** */

#define  FILE_Display_C


#include "MyDefs.h"
#include "Put.h"         /*  Data conversion routines, etc.  */
#include "SysParms.h"    //  sys2.misc_options setting MISC_24HR_CLOCK preference
#include "Defxxxxx.h"    /*  Product led's table defined in defxxxxx.C file...  (12-btn / 6-btn)  */
#include "Prog.h"
#include "Msgs.h"
#include "KeyInp.h"

#include "Display_public.h"
#include "Display.h"     /* Display routines, data structures, etc */

#include "DDrvr_public.h"

#include "LovBoard.h"

/*  M A I N   D I S P :  The "main" display is 16 digits of 14-seg alpha-numeric  */
/*                       A colon is available after digit 1.                     */
/*   0. 1: 2 '3  4. 5.                                                           */
Display main_disp;


/*   L E D S   ( D I S C R E T E   L E D ' S )  */

/*  Application specific assignments  */
uint16_t	number_btn_leds;
uint16_t misc_leds;
uint8_t  disp_update_tmr;		/* 8-Hz free-running timer -- Tmr ISR driven  */
uint8_t  blink_tmr;           /* Snapshot of BlinkTmr -- at top of Main Loop */
uint8_t  need_disp_update;  	/* Flag: <> 0 ==> Everybody needs to update   */
                            	/*  display information for this pass through */
                            	/*  the main loop.  Display Buffers will be   */
                            	/*  updated at the bottom of the Main Loop.   */


//  g l o b a l _ d i s p _ t m r
//  This is a utility timer that can be used by the currently active user-io routine.
//  Generally, it is used to time display messages or sequences.
uint16_t  global_disp_tmr;       /*  16 Hz countdown, stops at 0  */


/*  These constants define the number of steps in each of the various display test sequences.  */
const uint8_t  max_seg_test_step = { 14 };

const uint8_t  max_digit_test_step = { 15 };

const uint8_t  max_dec_pt_test_step = { 15 };

//  1st Generation Boards
// const uint8_t  max_led_test_step = { 21 };    /*  max test steps supported by the routine...  */

//  2nd Generation Boards
const uint8_t  max_led_test_step = { 23 };    /*  max test steps supported by the routine...  */



/* External Variables:*/

extern uint8_t  deg_c_mode;



/*  E X T E R N A L   R O U T I N E S   */

extern int16_t degf_to_degc( uint16_t tmp_degf );

// extern void upd_ddrvr_bufs( uint8_t interrupt_ctrl_allowed );



/*  T E X T   a n d   M E S S A G E S  */



/*   V A R I A B L E   D E C L A R A T I O N S    */




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( Display_Code )

// #pragma function=banked


/*---------------------------------------------------------------------------------------
*  p u _ i n i t 0 _ d i s p _ s y s               (called BEFORE interrupts are enabled)
*
*  This routine takes care of the power-up initialization of the display system,
*  including the initial blanking of the displays and forcing the first buffer 
*  update (so data is ready to go for the 5450 hardware updates),
*  and also resetting the "overrun_check" characters for each display.
*
*--------------------------------------------------------------------------------------*/
void pu_init0_disp_sys( void )
{
	put_ptr = &main_disp.digit[0];
	put_fill_char( ' ', NUM_MAIN_DIGITS );     
	main_disp.dec_pts = 0;
	main_disp.overrun_check = 0;
	
	//  Zero out the discrete leds.
	number_btn_leds = 0;
	misc_leds = 0;
	
	//  Force the first buffer update...  So first display driver update has the new 
	//  "zeroed out" display data -- not data from the last time we were powered up.  
	UpdateDisplayDriverBuffers(&main_disp, TranslateLeds(number_btn_leds, misc_leds), TranslateMoreLeds(misc_leds));  
}



/*---------------------------------------------------------------------------------------------------------------
 *  d o _ p r o g _ m o d e _ i n t r o
 *
 *  This routine displays the entry message for the current programming mode, then moves on to the next step
 *  by setting "prog_substep" = THIS_STEP_DONE, and setting "prog_travel_code" = STEP_FWD.
 *--------------------------------------------------------------------------------------------------------------- */

void do_prog_mode_intro( const char* intro_msg_ptr )
{
	/*  I n i t ?  */
	if (prog_substep == 0)
	{
		/* reset the message display */
		reset_all_msg_disp();          
		
		/* move on to the first substep */
		prog_substep++;
	}          
	
	/*  U p d a t e   D i s p l a y s  */
	
	if ( need_disp_update )
	{
		/*  NOTE:  ALL leds and decimal points are turned OFF   */
		/*  at the top of the Main Loop.  We only need to turn  */
		/*  on whatever leds/dec pts we actively want on.       */
		
		disp_msg( intro_msg_ptr, &main_disp.digit[0], 16 );
		
		/*  D o n e   w i t h   t h i s   s t e p ?  */
		/*  Is the message done?  If so, this intro step is done.     */
		if ( msg_is_done() )
		{
			prog_substep = THIS_STEP_DONE;
			prog_travel_code = STEP_FWD;
		}
	}
	
	/*  K e y   H a n d l e r   */
	/*  Don't take keys from buffer -- we'll let user "type ahead" if he wants...  */

}




/*-----------------------------------------------------------------------------
*  d i s p _ p r o g _ s t e p _ i d 
*
*  This routine takes care of displaying the step id message in the main 
*  displays.  This generally consists of briefly displaying the current
*  step number as "SP-x" or "T-x", etc., where X is "id_step_num" (1 = "T-1"),
*  and then displaying the non-repeating id message pointed to by
*  "id_msg_ptr".  When the message is complete, the display repeats
*  with the step number again.
*
*  The current routine must supply the value of the prog_id_num, id_msg_ptr, 
*  and id_msg_chars (number of characters to use for scrolling msg display),
*  and should reset the id_msg_step to 0 when a new step begins,
*  or whenever the id message display needs to be started fresh again.
*  The prog_id_msg_step can actually be held at 0 (continuously reset to 0
*  by the application routine) in order to force the "SP-x", "T-x", display.
*
*  This routine should only be called when "need_disp_update" == TRUE.
*-----------------------------------------------------------------------------*/

#define  ID_STEP_NUM_HANG_16THS 16
#define  ID_BRIEF_BLANK_16THS 4


void disp_prog_step_id( const char *id_msg_ptr, const uint8_t id_msg_chars )

{
	//  ID Message Display Steps:
	//  ----------------------------------------------------------------------
	//  ID & Msg sequence for Henny Penny modes (Mfg, Tech, etc)
	//   0 -- init -- start display at beginning
	//   1 -- display "T-x" ("SP-x", etc) step number
	//   2 -- brief blank period
	//   3 -- display scrolling ID message
	//   4 -- brief blank period
	//  ----------------------------------------------------------------------
	//   5 -- Else simple (no ID) message display for McD Spec'd modes
	//  ----------------------------------------------------------------------
	
	//  Note:  All displays, leds, and dec-pts are blanked at the top
	//  of the Main Loop.  We only need to turn on what we need on...
	switch ( prog_id_msg_step )
   {
   	case 0:
      	prog_id_msg_tmr = ID_STEP_NUM_HANG_16THS;
      	prog_id_msg_step = 1;
      	//  V  V  V   Fall through to case 1... 

     	case 1:
      	//  S t e p   N u m b e r   D i s p l a y
      	//  Display "T-1", "T-2", etc, into main display digits.
      	//  (Lead characters indicate what mode were in...) 
      	put_ptr = &main_disp.digit[0];
      	switch ( prog_mode_active )
      	{
      		case SPECIAL_PROG_MODE:
      			put_text( "SP-" );
      			break;
		
      		case CLOCK_SET_MODE:
      			put_text( "CS-" );
      			break;
		
      		case TECH_MODE:
      			put_text( "T-" );
      			break;
		
      		case DATA_COM_PROG_MODE:
      			put_text( "DC-" );       // Data Comm (Data & Communications)
      			break;
		
      		case HEAT_CTRL_PROG_MODE:
      			put_text( "HC-" );
      			break;
		
      		case MFG_MODE:
      			if ( prog_mfg_mode_type == MFG_FRYER_TEST )
      				  put_text( "FT-" );  //  Fryer Test
      			else if ( prog_mfg_mode_type == MFG_PANEL_TEST )
      				  put_text( "PT-" );  //  Panel Test
      			else put_text( "EA-" );  //  Elec Assy board test
      			break;
		
      		case STATS_MODE:
      			put_text( "ST-" );
      			break;
		
      		default:
      			//  If not one of the above routines, we must be doing a McD 
      			//  spec'd program mode -- do simple message, no "XX-2" step ID.
      			prog_id_msg_step = 5;
		
			}
	
      	if ( prog_id_msg_step != 5 )
      	{
      		//  Now display the logical ID number
      		if ( prog_id_num <= 9 )
      		     put_1dig( prog_id_num );
      		else put_2dig( prog_id_num, ZBLANK_NO );
		
      		//  If "prog step letter" > 0, display the corresponding letter code
      		//  (exc. Mfg test -- see above)
      		if ( (prog_step_letter > 0) && (prog_mode_active != MFG_MODE) )
      			*put_ptr++ = prog_step_letter + ('A'-1);     
      		   //  ie prog_step_letter = 1 ==> 'A';  2 ==> 'B'
		
      		//  Time for next step?
      		if ( prog_id_msg_tmr == 0 )
      		{
      			prog_id_msg_tmr = ID_BRIEF_BLANK_16THS;
      			prog_id_msg_step = 2;
      		}
      	}
      	break;
     
		case 2:
			//  B r i e f   B l a n k   D i s p l a y 
			// (note: displays already blanked out by Main Loop)
			
			//  Time for next step?
			if ( prog_id_msg_tmr == 0 )
			{
				reset_all_msg_disp();
				prog_id_msg_step = 3;
			}
			break;
		
		case 3:
			//  I D   M e s s a g e   D i s p l a y 
			disp_msg( id_msg_ptr, &main_disp.digit[0], id_msg_chars );
			
			//  Time for next step?  (ie is message done yet?)
			if ( msg_is_done() )
			{
				prog_id_msg_tmr = ID_BRIEF_BLANK_16THS;
				prog_id_msg_step = 4;
			}
			break;
		
		case 4:
			//  B r i e f   B l a n k   D i s p l a y 
			//  (note: displays already blanked out by Main Loop)
			
			//  Time for next step?  (Start over again...)
			if ( prog_id_msg_tmr == 0 )
			     prog_id_msg_step = 0;
			break;
		
		// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
		
		case 5:
			//  M e s s a g e   D i s p l a y   O n l y
			disp_msg( id_msg_ptr, &main_disp.digit[0], id_msg_chars );
			
			//  Time to repeat message?
			if ( msg_is_done() )
			     reset_all_msg_disp();
			
			break;
		
		// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
		
		default:
		     //  Else invalid???  -- reset to 0
		     prog_id_msg_step = 0;
         
	}
}



/*--------------------------------------------------------------------------------------------------------------
 *  d i s p _ i n f o _ s t e p _ i d 
 *
 *  This routine takes care of displaying the current INFO_MODE step number -- as indicated by "prog_id_num" --
 *  in the first one or two digits of the display.  In info mode, we use very simple, static identifiers,
 *  so there is no sequencing of the identifier information.  The calling routine is responsible for
 *  any further identification, beyond the number and a decimal point.
 *
 *  This routine will leave the put_ptr pointing to the display digit following this 1- or 2-digit id.
 *
 *  This routine should only be called when "need_disp_update" == TRUE.
 *--------------------------------------------------------------------------------------------------------------*/

void disp_info_step_id( void )
{
	/*  Display the step id number in the first 1 or 2 digits  */
	put_ptr = &main_disp.digit[0];
	
	/*  Now display the logical ID number  */
	if ( prog_id_num <= 9 )
	{
		put_1dig( prog_id_num );
		BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
	}
	else 
	{
		put_2dig( prog_id_num, ZBLANK_NO );
	   BIT_SET( main_disp.dec_pts, DIG1_DEC_PT );
	}

	/*  On exit, put_ptr is pointing to the digit immediately after the number we just displayed.  */
}



/*-----------------------------------------------------------------------------
*  s e t _ b l i n k _ t m r ( )   routine
*
*  This routine is used to force the blink timer to a specific value --
*  generally, to synchronize the blinking with other display activity.
*
*  Because of the way the disp_update_tmr and the blink_tmr operate,
*  neither should ever be altered directly by application code.
*
*  However, the values of both may be changed freely, and as frequently
*  as desired, provided the change is made through this routine.
*
*  The disp_update_tmr is an interrupt-driven, free-running, countdown
*  timer (does NOT stop at 0).  The blink_tmr is basically a "latched" copy 
*  (snapshot) of the disp_update_tmr -- it is NOT interrupt-driven.
*
*  Generally, blink_tmr and disp_update_tmr will hold identical values.
*  At the top of the main loop, the disp_update_tmr is examined to see if
*  it has ticked ahead of the latched "blink_tmr" value yet.  If it has,
*  the "need_disp_update" flag is set to true (for one Main Loop pass),
*  and the blink_tmr is set equal to the new disp_update_tmr value.
*
*  If the blink_tmr value was altered directly, it would force a false
*  "need_disp_update" flag at the top of the next Main Loop, since
*  the disp_update_tmr and the blink_tmr would be found to be unequal.
*  However, the blink_tmr would then be set to match the "new" 
*  disp_update_tmr value -- most of the time setting it back to the value
*  it just had, and effectively cancelling the value just assigned to it.
*  
*-----------------------------------------------------------------------------*/

void set_blink_tmr( uint8_t new_value )
{
	/*  Don't really need to worry about disabling interrupts here.  */
	/*  Only the "disp_update_tmr" is interrupt driven.           */
	disp_update_tmr = new_value;
	blink_tmr = new_value;
}



/*-----------------------------------------------------------------------------------------------------------
*  d i s p _ t i m e _ x x _ x x   (Display Seconds as Minutes:Seconds) routine
*
*  This routine displays a Time value as XX:XX in the 4 bytes pointed to by dest_ptr.
*  If a Seconds value is passed here, the resulting display is mm:ss.
*  If a Minutes value is passed here, the resulting dipslay is hh:mm.
*
*  N O T E :   
*  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
*----------------------------------------------------------------------------------------------------------*/

void disp_time_xx_xx( const uint16_t time, char *dest_ptr )
{
	bta_uns_int_value = time / 60;
	bta_zbs_options = ZBLANK_YES;
	bin_to_ascii_2dig();
	
	*(dest_ptr+0) = bta_ascii_digit[0];
	*(dest_ptr+1) = bta_ascii_digit[1];
	
	bta_uns_int_value = time % 60;
	bta_zbs_options = ZBLANK_NO;
	bin_to_ascii_2dig();
	
	*(dest_ptr+2) = bta_ascii_digit[0];
	*(dest_ptr+3) = bta_ascii_digit[1];
}
     


//-----------------------------------------------------------------------------------------------------------
//  d i s p _ t o d _ h h _ m m _ 5 d i g   (Display Time-of-Day Hours and Minutes) routine
//
//  This routine displayes the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys2.misc_options MISC_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "12:34A" in the 5 bytes pointed to by dest_ptr.
//
//  N O T E :   
//  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
//-----------------------------------------------------------------------------------------------------------

void disp_tod_hh_mm_5dig( uint8_t hrs, uint8_t min, char *dest_ptr )
{
	//  NOTE: If Mfg Mode, do AM/PM dislay even if set for 24-hour clock!
	if ( (sys2.misc_options & misc_24HR_CLOCK) && (prog_mode_active != MFG_MODE) ) 
	{
	     bta_uns_int_value = hrs;
	}
	else 
	{
		if ( hrs < 12 )
			*(dest_ptr+4) = 'A';
		else 
		{
			*(dest_ptr+4) = 'P';
		   hrs -= 12;     //  13->1, 22->10, etc.  Note: 12PM conv to 0 here
		}
		if ( hrs == 0 )
		     bta_uns_int_value = 12;
		else bta_uns_int_value = hrs;
	}          
	
	//  Now display the hours and minutes values.  'A' or 'P', if needed, already displayed above.
	bta_zbs_options = ZBLANK_YES;
	bin_to_ascii_2dig();
	
	*(dest_ptr+0) = bta_ascii_digit[0];
	*(dest_ptr+1) = bta_ascii_digit[1];
	
	bta_uns_int_value = min;
	bta_zbs_options = ZBLANK_NO;
	bin_to_ascii_2dig();
	
	*(dest_ptr+2) = bta_ascii_digit[0];
	*(dest_ptr+3) = bta_ascii_digit[1];
}
     

//-----------------------------------------------------------------------------------------------------------
//  d i s p _ t o d _ h h _ m m _ 7 d i g   (Display Time-of-Day Hours and Minutes) routine
//
//  This routine displayes the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys2.misc_options misc_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "12:34 AM" in the 7 bytes pointed to by dest_ptr.
//
//  N O T E :   
//  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
//-----------------------------------------------------------------------------------------------------------

void disp_tod_hh_mm_7dig( uint8_t hrs, uint8_t min, char *dest_ptr )

     {
     //  NOTE: If Mfg Mode, do AM/PM dislay even if set for 24-hour clock!
     if ( (sys2.misc_options & misc_24HR_CLOCK) && (prog_mode_active != MFG_MODE) ) 
          {
          bta_uns_int_value = hrs;
          }
     else {
          if ( hrs < 12 )
               *(dest_ptr+5) = 'A';
          else {
               *(dest_ptr+5) = 'P';
               hrs -= 12;     //  13->1, 22->10, etc.  Note: 12PM conv to 0 here
               }
          *(dest_ptr+6) = 'M';
          if ( hrs == 0 )
               bta_uns_int_value = 12;
          else bta_uns_int_value = hrs;
          }          

     //  Now display the hours and minutes values.  'A' or 'P', if needed, already displayed above.
     bta_zbs_options = ZBLANK_YES;
     bin_to_ascii_2dig();

     *(dest_ptr+0) = bta_ascii_digit[0];
     *(dest_ptr+1) = bta_ascii_digit[1];
     
     bta_uns_int_value = min;
     bta_zbs_options = ZBLANK_NO;
     bin_to_ascii_2dig();

     *(dest_ptr+2) = bta_ascii_digit[0];
     *(dest_ptr+3) = bta_ascii_digit[1];
     }
     




/* ****************************************************************************
*******************************************************************************
*
*       L O W - L E V E L   D I S P L A Y   T E S T   R O U T I N E S 
*
*******************************************************************************
**************************************************************************** */




/*-----------------------------------------------------------------------------
*  d i s p _ a l l _ o n _ t e s t   (Display "All On" Test) routine
*
*  This routine updates all of the 14-seg and 7-seg display digits to generate
*  and discrete leds to turn ALL DISPLAY OUTPUTS ON.
*
*  This routine should only be called when "need_disp_update == TRUE".
*
*-----------------------------------------------------------------------------*/

void disp_all_on_test( void )
{
	/*  Note: In this case, there is only a single test step:  */
	/*  Everything is turned on at the same time.              */
	
	/*  We'll turn on all digit segments using the ASCII 127 "ALL SEGS ON" code  */
	put_ptr = &main_disp.digit[0];
	put_fill_char( CHAR_ALL_SEGS_ON, NUM_MAIN_DIGITS );
	
	/*  Turn on ALL the decimal points  */
	main_disp.dec_pts = 0xFFFF;
	               
	/*  Turn on ALL the status, key, and product leds  */
	number_btn_leds = 0xFFFF;
	misc_leds = 0xFFFF;
}



/*-----------------------------------------------------------------------------
*  d i s p _ s e g _ t e s t   (Display Segments Test) routine
*
*  This routine updates all of the 14-seg and 7-seg display digits to generate
*  the indicated display test step (0..MAX_SEG_TEST_STEP).
*  All decimal points and leds are turned off each pass through main loop
*  (when a display update is required) and are assumed to be off still. 
*  This routine does not alter the values of any of the leds or decimal points.
*
*  This routine should only be called when "need_disp_update == TRUE".
*
*  For the first 7 steps, the normal 7-segment test pattern is displayed in
*  ALL digits -- including the 14-seg displays.  For the remaining 8 steps,
*  the inner 8 segments of the 14-seg displays are tested individually.
*  During these last 8 steps, all segments are kept OFF in the 7-seg displays.
*
*  These test patterns are generated by putting the ASCII code 0x80 -- which 
*  the display driver routines handle specially as a "user-defined character"
*  -- into each of the display digits, then generating segment patterns via the
*  correponding character-generator ram table entries.
*-----------------------------------------------------------------------------*/

void disp_seg_test( uint8_t seg_test_step )
{
	//  All decimal points and discrete leds are already turned off by Main Loop.
	
	//  Doing the 14-segment test pattern (15 steps total...)
	
	//  First 15 characters in the character-generator table (0..14)
	//  hold the segments test patterns that we want for our sequence. 
	put_ptr = &main_disp.digit[0];
	put_fill_char( seg_test_step, NUM_MAIN_DIGITS );
}


/*-----------------------------------------------------------------------------
*  d i s p _ d i g i t  _ t e s t   (Display Digit Test) routine
*
*  This routine updates all of the 14-seg and 7-seg display digits to generate
*  the indicated display test step (0..MAX_DIGIT_TEST_STEP).
*  All decimal points and leds are turned off each pass through main loop
*  (when a display update is required) and are assumed to be off still. 
*  This routine does not alter the values of any of the leds or decimal points.
*
*  This routine should only be called when "need_disp_update == TRUE".
*
*  For the first 7 steps, the normal 7-segment test pattern is displayed in
*  ALL digits -- including the 14-seg displays.  For the remaining 8 steps,
*  the inner 8 segments of the 14-seg displays are tested individually.
*  During these last 8 steps, all segments are kept OFF in the 7-seg displays.
*
*  These test patterns are generated by putting the ASCII code 0x80 -- which 
*  the display driver routines handle specially as a "user-defined character"
*  -- into each of the display digits, then generating segment patterns via the
*  correponding character-generator ram table entries.
*-----------------------------------------------------------------------------*/

void disp_digit_test( uint8_t dig_test_step )
{
	/* All decimal points and discrete leds are already turned off by Main Loop.  */
	
	/*   TOP: [0] [1] [2] [3] [4] [5] ... [15]   <--  14-segment displays  */
	
	/*  First of all, blank all the display digits...  */
	put_ptr = &main_disp.digit[0];
	put_fill_char( ' ', NUM_MAIN_DIGITS );
	
	/*  Now put the dummy ALL_SEGS_ON character into the current digit  */
	if ( dig_test_step < NUM_MAIN_DIGITS )
	     main_disp.digit[dig_test_step] = CHAR_ALL_SEGS_ON;
}


/*-----------------------------------------------------------------------------
*  d i s p _ d e c _ p t  _ t e s t   (Display Decimal Point Test) routine
*
*  This routine updates all of the 14-seg and 7-seg display digits to generate
*  the indicated decimal-point display test step (0..MAX_DIGIT_TEST_STEP).
*  All decimal points and leds are turned off each pass through main loop
*  (when a display update is required) and are assumed to be off still. 
*  This routine specifically blanks all the 14-seg and 7-seg displays.
*  This routine does not alter the values of any of the discrete leds.
*
*  This routine should only be called when "need_disp_update == TRUE".
*
*-----------------------------------------------------------------------------*/

void disp_dec_pt_test( uint8_t dec_pt_test_step )
{
	/* All decimal points and discrete leds are already turned off by Main Loop.  */
	
	/*   TOP: [0]  [1]  [2]  [3]  [4]  [5]      <--  14-segment displays  */
	
	/*  First of all, blank all the display digits...  */
	put_ptr = &main_disp.digit[0];
	put_fill_char( ' ', NUM_MAIN_DIGITS );
	
	/*  Now turn on the decimal point of the current digit  */
	switch ( dec_pt_test_step )
	{
		case 0:
		     main_disp.dec_pts = DIG0_DEC_PT;
		     break;          
		case 1:
		     main_disp.dec_pts = DIG1_DEC_PT;
		     break;          
		case 2:
		     main_disp.dec_pts = DIG2_DEC_PT;
		     break;          
		case 3:
		     main_disp.dec_pts = DIG3_DEC_PT;
		     break;          
		case 4:
		     main_disp.dec_pts = DIG4_DEC_PT;
		     break;          
		case 5:
		     main_disp.dec_pts = DIG5_DEC_PT;
		     break;          
		
		case 6:
		     main_disp.dec_pts = DIG6_DEC_PT;
		     break;          
		case 7:
		     main_disp.dec_pts = DIG7_DEC_PT;
		     break;          
		case 8:
		     main_disp.dec_pts = DIG8_DEC_PT;
		     break;          
		case 9:
		     main_disp.dec_pts = DIG9_DEC_PT;
		     break;          
		case 10:
		     main_disp.dec_pts = DIG10_DEC_PT;
		     break;          
		
		case 11:
		     main_disp.dec_pts = DIG11_DEC_PT;
		     break;          
		case 12:
		     main_disp.dec_pts = DIG12_DEC_PT;
		     break;          
		case 13:
		     main_disp.dec_pts = DIG13_DEC_PT;
		     break;          
		case 14:
		     main_disp.dec_pts = DIG14_DEC_PT;
		     break;          
		case 15:
		     main_disp.dec_pts = DIG15_DEC_PT;
		     break;          
	}
}


/*-----------------------------------------------------------------------------
*  d i s p _ l e d _ t e s t   (Display LED Test) routine
*
*  This routine updates the appropriate led variables to generate
*  the indicated LED display test step (0..MAX_LED_TEST_STEP).
*  All decimal points and leds are turned off each pass through main loop
*  (when a display update is required) and are assumed to be off still. 
*  This routine specifically blanks all the 14-seg and 7-seg displays.
*  This routine does not alter the values of any of the display decimal points.
*
*  This routine should only be called when "need_disp_update == TRUE".
*
*-----------------------------------------------------------------------------*/

void disp_led_test( uint8_t led_test_step )
{
	//  All decimal points and discrete leds are already turned off by Main Loop. 
	misc_leds = 0;      //  we'll reset to 0 again in case heat light turned on.
	number_btn_leds = 0;
	
	//  Now turn on just the appropriate led
	switch ( led_test_step )
	{
	//  Top row -- heat lights, timer buttons, and prog buttons
	case 0:
	     BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
	     break;          
	
	case 1:
	     BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
	     break;          
	case 2:
	     BIT_SET( misc_leds, LEFT_TMR2_BTN_LED );
	     break;          
	
	case 3:
	     BIT_SET( misc_leds, LEFT_ARROW_LED );
	     break;          
	case 4:
			// We swap Down & Up buttons in EA test mode so they match "normal" HP button order.
			// LegacyMain defines UP, DOWN buttons at the top, swaps UP, DOWN leds at the bottom.
			if ( (prog_mode_active == MFG_MODE) && (prog_mfg_mode_type = MFG_ELEC_ASSY_TEST) )
				BIT_SET( misc_leds, DOWN_ARROW_LED );
			else
				BIT_SET( misc_leds, UP_ARROW_LED );
			break;          
	case 5:
			// We swap Down & Up buttons in EA test mode so they match "normal" HP button order.
			// LegacyMain defines UP, DOWN buttons at the top, swaps UP, DOWN leds at the bottom.
			if ( (prog_mode_active == MFG_MODE) && (prog_mfg_mode_type = MFG_ELEC_ASSY_TEST) )
				BIT_SET( misc_leds, UP_ARROW_LED );
			else
				BIT_SET( misc_leds, DOWN_ARROW_LED );
				break;
	case 6:
	     BIT_SET( misc_leds, RIGHT_ARROW_LED );
	     break;          
	
	case 7:
	     BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
	     break;          
	case 8:
	     BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );
	     break;          
	
	case 9:
	     BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
	     break;          
	
	
	//  Middle Row: Checkmark and X lights
	case 10:
	     BIT_SET( misc_leds, LEFT_CHECKMARK_LED );
	     break;          
	
	case 11:
	     BIT_SET( misc_leds, LEFT_X_LED );
	     break;          
	
	case 12:
	     BIT_SET( misc_leds, RIGHT_CHECKMARK_LED );
	     break;          
	
	case 13:
	     BIT_SET( misc_leds, RIGHT_X_LED );
	     break;          
	
	
	//  Product Buttons LEDs
	case 14:
	     BIT_SET( number_btn_leds, N1_BTN_LED );
	     break;          
	case 15:
	     BIT_SET( number_btn_leds, N2_BTN_LED );
	     break;          
	case 16:
	     BIT_SET( number_btn_leds, N3_BTN_LED );
	     break;          
	case 17:
	     BIT_SET( number_btn_leds, N4_BTN_LED );
	     break;          
	case 18:
	     BIT_SET( number_btn_leds, N5_BTN_LED );
	     break;          
	case 19:
	     BIT_SET( number_btn_leds, N6_BTN_LED );
	     break;          
	case 20:
	     BIT_SET( number_btn_leds, N7_BTN_LED );
	     break;          
	case 21:
	     BIT_SET( number_btn_leds, N8_BTN_LED );
	     break;          
	case 22:
	     BIT_SET( number_btn_leds, N9_BTN_LED );
	     break;          
	case 23:
	     BIT_SET( number_btn_leds, N10_BTN_LED );
	     break;          
	
	}
}


//----------------------------------------------------------------------------------
//  TranslateLEDS
//
//  This functions takes the information from the misc_leds and number_btn_leds
//  and translates them into a single uint32_t variable
//----------------------------------------------------------------------------------

uint32_t TranslateLeds (uint16_t numb, uint16_t misc)
{

union
{	
	LEDDrvrData1 Data1; 
	uint16_t Data1a;
} Translate1;

union
{
	LEDDrvrData2 Data2;
	uint16_t Data2a;
} Translate2;
	
	Translate1.Data1a = 0;
	Translate2.Data2a = 0;

// DRVR1

/*
typedef struct 
{
	uint16_t	LED18:1;				// LED18  			b8	* Driver bit order.
	uint16_t	LED20:1;				// LED20				b9
	uint16_t	LED22:1;				// LED22				b10
	uint16_t	LED24:1;				// LED24				b11
	uint16_t	:1;					// NC   				b12
	uint16_t	:1;    				// NC   				b13
	uint16_t	LED27:1;				// LED27				b14
	uint16_t	LED28:1;				// LED28				b15
	uint16_t	LED26:1;				// LED26 			b0
	uint16_t	LED17:1;				// LED17				b1
	uint16_t	LED19:1;				// LED19				b2
	uint16_t	LED15:1;				// LED15				b3
	uint16_t	LED13:1;				// LED13				b4
	uint16_t	LED23:1;				// LED23				b5
	uint16_t	LED11:1;				// LED11				b6
	uint16_t	:1;					// NC   				b7
} LEDDrvrData1;	
*/
	
	
	// DRVR1	
	
	if (numb & N7_BTN_LED) Translate1.Data1.LED18 = 1;
	if (numb & N8_BTN_LED) Translate1.Data1.LED20 = 1;
	if (numb & N9_BTN_LED) Translate1.Data1.LED22 = 1;
	if (numb & N10_BTN_LED) Translate1.Data1.LED24 = 1;
		
// if () Translate1.Data1.LED27 = 1;
	if (misc & RIGHT_HEAT_ON_LED) Translate1.Data1.LED28 = 1;
	if ( misc & RIGHT_X_LED ) Translate1.Data1.LED26 = 1;
	if (misc & RIGHT_ARROW_LED) Translate1.Data1.LED17 = 1;
// if ()	Translate1.Data1.LED19 = 1;
	if (misc & DOWN_ARROW_LED) Translate1.Data1.LED15 = 1;
	if (misc & UP_ARROW_LED) Translate1.Data1.LED13 = 1;
	if (misc & RIGHT_CHECKMARK_LED ) Translate1.Data1.LED23 = 1; 
	if (misc & LEFT_ARROW_LED) Translate1.Data1.LED11 = 1; 

/*	
typedef struct 
{
	uint16_t	:1;					// NC          	b8 * Driver bit order.
	uint16_t	:1;					// NC          	b9
	uint16_t	:1;					// NC          	b10
	uint16_t	:1;					// NC          	b11
	uint16_t	:1;					// NC          	b12
	uint16_t	:1;					// NC          	b13
	uint16_t	LED16:1;				// LED16          b14
	uint16_t	LED14:1;				// LED14			   b15
	uint16_t	LED7:1;				// LED7 				b0
	uint16_t	LED2:1;				// LED2           b1
	uint16_t	LED4:1;				// LED4           b2
	uint16_t	LED5:1;				// LED5           b3
	uint16_t	LED6:1;				// LED6           b4
	uint16_t	LED9:1;				// LED9           b5
	uint16_t	LED12:1;				// LED12          b6
	uint16_t	LED8:1;				// LED8           b7
} LEDDrvrData2;
*/	

	// DRVR2	 
	if (numb & N6_BTN_LED) Translate2.Data2.LED16 = 1; 
	if (numb & N5_BTN_LED) Translate2.Data2.LED14 = 1;
	if (misc & LEFT_TMR2_BTN_LED) Translate2.Data2.LED7 = 1;
//	if ()	Translate2.Data2.LED2 = 1;
	if (misc & LEFT_CHECKMARK_LED ) Translate2.Data2.LED4 = 1;
	if (numb & N1_BTN_LED) Translate2.Data2.LED5 = 1;
	if (numb & N2_BTN_LED) Translate2.Data2.LED6 = 1;
	if (numb & N3_BTN_LED) Translate2.Data2.LED9 = 1;
	if (numb & N4_BTN_LED) Translate2.Data2.LED12 = 1;
	if ( misc & LEFT_X_LED ) Translate2.Data2.LED8 = 1;

	return ((Translate2.Data2a<<16) + Translate1.Data1a);
}

// >>> cjv.  need a version of translate for the leds that are tied in with the alpha numeric displays (4 leds).

uint8_t TranslateMoreLeds ( uint16_t misc )
{
uint8_t moreLeds;

	moreLeds = 0;
	if (misc & LEFT_HEAT_ON_LED) moreLeds |= LED1;
	if (misc & LEFT_TMR1_BTN_LED) moreLeds |= LED3;
	if (misc & RIGHT_TMR1_BTN_LED) moreLeds |= LED21;
	if (misc & RIGHT_TMR2_BTN_LED) moreLeds |= LED25;

	return (moreLeds);
}	
		

/*
// C8000 support:
// DRVR1	
	
	if (misc & RIGHT_ON_OFF_BTN_LED) Translate1.Data1.LED11A1 = 1;
//	if (misc & LED53) Translate1.Data1.LED53 = 1;
	if (misc & RIGHT_ARROW_LED) Translate1.Data1.LED58 = 1;
	if (misc & LEFT_ARROW_LED) Translate1.Data1.LED34 = 1;
//	if (misc & LED37) Translate1.Data1.LED37 = 1;
	if (misc & UP_ARROW_LED) Translate1.Data1.LED43 = 1;
//	if (misc & LED54) Translate1.Data1.LED54 = 1;
	if (misc & DOWN_ARROW_LED) Translate1.Data1.LED50 = 1;
	if (numb & N9_BTN_LED) Translate1.Data1.LED44 = 1;
	if (numb & N10_BTN_LED) Translate1.Data1.LED49 = 1;
//	if () Translate1.Data1.LED55 = 1;
//	if (misc & YES_READY_LED) Translate1.Data1.GREENBARLED = 1;
//	if (misc & NOT_READY_LED) Translate1.Data1.YELLOWBARLED = 1;
//	if (misc & LED59) Translate1.Data1.LED59 = 1;

// DRVR2

	if (numb & N4_BTN_LED) Translate2.Data2.LED23 = 1;
//	if (misc & LED20) Translate2.Data2.LED20 = 1;
	if (numb & N3_BTN_LED) Translate2.Data2.LED16 = 1;
	if (numb & N5_BTN_LED) Translate2.Data2.LED26 = 1;
	if (numb & N8_BTN_LED) Translate2.Data2.LED38 = 1;
//	if (misc & LED35) Translate2.Data2.LED35 = 1;
	if (numb & N7_BTN_LED) Translate2.Data2.LED30 = 1;
	if (numb & N6_BTN_LED) Translate2.Data2.LED28 = 1;
	if (misc & RIGHT_HEAT_ON_LED) Translate2.Data2.LED18 = 1;
	if (misc & LEFT_HEAT_ON_LED) Translate2.Data2.LED11 = 1;
//	if (misc & LEFT_TIMER_BTN_LED) Translate2.Data2.LED2A1 = 1;
	if (misc & LEFT_ON_OFF_BTN_LED) Translate2.Data2.LED3 = 1;
//	if (misc & LED1) Translate2.Data2.LED1 = 1;
//	if () Translate2.Data2.LED2 = 1;
	if (numb & N1_BTN_LED) Translate2.Data2.LED7 = 1;
	if (numb & N2_BTN_LED) Translate2.Data2.LED14 = 1;
*/


/*  end of file  */


