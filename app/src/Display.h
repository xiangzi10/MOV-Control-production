/* ***************************************************************************
*
*                              D i s p l a y . H
*
*  This file contains the type definitions, constants, function prototypes, 
*  etc, for the Display Updating, Message displays, etc.
*
*
***************************************************************************** */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "DDrvr_public.h"

/*  Colons:  Where digits are flipped to form colons, these bit definitions  */
/*  can be used to turn the appropriate decimal point pairs ON or OFF.       */
#define  DIG1_COLON   DIG1_DEC_PT+DIG2_DEC_PT
#define  DIG5_COLON   DIG5_DEC_PT+DIG6_DEC_PT
#define  DIG9_COLON   DIG9_DEC_PT+DIG10_DEC_PT
#define  DIG13_COLON  DIG13_DEC_PT+DIG14_DEC_PT


/*  o v e r r u n _ c h e c k ' s   */
/*  Note: each of these display structures has a "overrun_check" character    */
/*  following the last digit of the display.  These characters may be used    */
/*  to check for invalid overwrites past the end of display digits  --        */
/*  ie writing a 6-character message into a 5-digit display array.  All of    */
/*  the overrun_checks are set to 0 in the "init_display" routine.  Other     */
/*  than that, no further support is provided.  The intent is to exercise     */
/*  the control program as much as possible -- tech mode, program mode,       */
/*  error routines, etc -- and confirm via the emulator that these bytes      */
/*  never get overwritten (should ALWAYS remain 0).                           */




/*  M A I N   D I S P :  The "main" display is 6 digits of 14-seg alpha-numeric  */
/*                       A colon is available after digit 1.                     */
/*   0. 1: 2 '3  4. 5.                                                           */

extern Display main_disp;




/*   L E D S   ( D I S C R E T E   L E D ' S )  */


/*  Application specific assignments  */

extern uint16_t  number_btn_leds;
extern uint16_t  misc_leds;


#define  N1_BTN_LED      0x8000
#define  N2_BTN_LED      0x4000   
#define  N3_BTN_LED      0x2000
#define  N4_BTN_LED      0x1000
#define  N5_BTN_LED      0x0800
#define  N6_BTN_LED      0x0400
#define  N7_BTN_LED      0x0200
#define  N8_BTN_LED      0x0100
#define  N9_BTN_LED      0x0080
#define  N10_BTN_LED     0x0040


#define  NUMERIC_KEYPAD_LEDS (N1_BTN_LED + N2_BTN_LED + N3_BTN_LED + N4_BTN_LED + N5_BTN_LED + N6_BTN_LED + N7_BTN_LED + N8_BTN_LED + N9_BTN_LED + N10_BTN_LED)

#define  ALPHA_KEYPAD_LEDS (N1_BTN_LED + N2_BTN_LED + N3_BTN_LED + N4_BTN_LED + N5_BTN_LED + N6_BTN_LED + N7_BTN_LED + N8_BTN_LED + N9_BTN_LED + N10_BTN_LED)

#define  LEFT_PROD_LEDS  (N1_BTN_LED + N2_BTN_LED + N3_BTN_LED + N4_BTN_LED  + N5_BTN_LED)
#define  RIGHT_PROD_LEDS (N6_BTN_LED + N7_BTN_LED + N8_BTN_LED + N9_BTN_LED + N10_BTN_LED)

#define  ALL_PROD_LEDS  (LEFT_PROD_LEDS + RIGHT_PROD_LEDS)



//  O T H E R   M I S C E L L A N E O U S   L E D ' S

//  LED's above the timer buttons 
#define  LEFT_TMR1_BTN_LED    0x8000          // These are the LED's above the Timer buttons
#define  LEFT_TMR2_BTN_LED    0x4000

#define  RIGHT_TMR1_BTN_LED   0x2000
#define  RIGHT_TMR2_BTN_LED   0x1000

//  Checkmark (Yes) and X (No) symbols, to lower-right of Timer1 and Timer2 buttons
#define  LEFT_CHECKMARK_LED   0x0800
#define  LEFT_X_LED           0x0400

#define  RIGHT_CHECKMARK_LED  0x0200
#define  RIGHT_X_LED          0x0100

//  Up (incr) and Down (decr) buttons
#define  DOWN_ARROW_LED       0x0080
#define  UP_ARROW_LED         0x0040

//  Left and Right arrows, over the Left and Right Filter buttons
#define  LEFT_ARROW_LED       0x0020
#define  RIGHT_ARROW_LED      0x0010


//  Heat output status led
#define  LEFT_HEAT_ON_LED     0x0008
#define  RIGHT_HEAT_ON_LED    0x0004


//  These LED's on NEW version boards (2nd Generation) -- but currently not used
#define  LEFT_ON_OFF_BTN_LED  0x0002
#define  RIGHT_ON_OFF_BTN_LED 0x0001



/* ========================================================================== */
/*                                                                            */
/*         D I S P L A Y   U P D A T E   &   B L I N K   T I M I N G          */
/*                                                                            */
/* ========================================================================== */

/*  
*  We update the display driver buffers periodically -- as determined by the
*  ticks of the "disp_update_tmr".  When the main loop sees that the
*  disp_update_tmr has ticked to a new value, it sets the "need_disp_update"
*  flag to TRUE (for one main-loop pass), and latches the current timer value 
*  into the "blink_tmr" variable.
*
*  Since the blink timer is a main-loop snapshot of the current value of the 
*  disp_update_tmr (ie blink_tmr is NOT interrupt driven), we can be assured 
*  that it won't change in the middle of the execution of the user-io routine.
*
*  The blink_tmr is used as a reference for display and led blinking activity.
*  Generally, bit values = '1' are used for the "ON" state of the blinking,
*  and bit values = '0' define the "OFF" state of the blinking.
*
*  */

extern uint8_t  disp_update_tmr;   /* 8-Hz free-running timer -- Tmr ISR driven  */

extern uint8_t  blink_tmr;            /* Snapshot of BlinkTmr -- at top of Main Loop */

extern uint8_t  need_disp_update;  /* Flag: <> 0 ==> Everybody needs to update   */
                                   /*  display information for this pass through */
                                   /*  the main loop.  Display Buffers will be   */
                                   /*  updated at the bottom of the Main Loop.   */



//  g l o b a l _ d i s p _ t m r
//  This is a utility timer that can be used by the currently active user-io routine.
//  Generally, it is used to time display messages or sequences.
extern uint16_t  global_disp_tmr;       /*  16 Hz countdown, stops at 0  */



/* B l i n k   T i m i n g 
*  These bit masks may be used with the blink_tmr to determine the
*  blink ON and OFF cycles.  A reference bit = 1 normally indicates 
*  the ON phase for the indicated blink rate.
*
*  Example:  We want to blink the "X" led twice per second.
*  Assuming the led bit is turned off unless we say otherwise:
*
*    if ( blink_tmr & BLINK_2HZ )  BIT_SET( leds, X_LED );
*
*  The values defined below are based on an 8Hz display update rate
*  (ie bln_tmr incremented 8 times per second.)
*  */

#define BLINK_TMR_HZ  8

#define BLINK_4HZ  0x01
#define BLINK_2HZ  0x02
#define BLINK_1HZ  0x04
#define BLINK_1SEC 0x08
#define BLINK_2SEC 0x10
#define BLINK_4SEC 0x20

/* The blink timer CAN be used to generate message sequences,
*  provided the "set_blink_tmr()" routine is used to reset the timer.
*  The following definitions may be used to reload the timer or to
*  test the time remaining in the blink timer.
*
*  REMEMBER... the blink_tmr DOES NOT stop at 0!
*  Code using blink_tmr countdown will have to look for rollover 
*  (--> 0xFF, etc) to detect the "end" of the timed sequence.
*  */

#define BLINK_FOUR_SEC_REM    (BLINK_4SEC-1)
#define BLINK_TWO_SEC_REM     (BLINK_2SEC-1)
#define BLINK_ONE_SEC_REM     (BLINK_1SEC-1)
#define BLINK_HALF_SEC_REM    (BLINK_1HZ-1)
#define BLINK_QTR_SEC_REM     (BLINK_2HZ-1)
#define BLINK_EIGHTH_SEC_REM  (BLINK_4HZ-1)


extern const uint8_t  max_seg_test_step;
extern const uint8_t  max_digit_test_step;
extern const uint8_t  max_dec_pt_test_step;
extern const uint8_t  max_led_test_step;        /*  max test steps supported by the routine...  */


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

void set_blink_tmr( uint8_t new_value );





/* ========================================================================== */
/*                                                                            */
/*               N O R M A L   D I S P L A Y   R O U T I N E S                */
/*                                                                            */
/* ========================================================================== */

/* MOST display operations are actually accomplished using the normal "put"
*  routines to put (ASCII) display data directly into the display digits
*  (main_disp.digit[0]..digit[15]).  However, a few display routines are
*  provided here which are intended for use only with DISPLAY variables --
*  not just the more general "array of characters" destination of the "put"
*  "put" routines, which construct "printable" data results.
*
*  For example, we have a "put_time_xx_xx( aa, bb )" routine, and also a
*  "disp_time_xx_xx( aa, bb )" routine.  Both perform a similar function --
*  receiving binary time values and putting the corresponding zero-blanked ASCII
*  characters into a destination array of chars  -- but with a slight difference:
*
*  The "put_time_xx_xx( aa, bb )" is a general routine that constructs 
*  "printable" output, so the destination result is sent a total of five 
*  characters -- "AA:BB".  In this case, the colon occupies a byte of the
*  destination array.
*
*  The "disp_time_xx_xx( aa, bb )", however, is a specialized routine 
*  that constructs data specifically for digital displays.  In this case,
*  the colon is formed by the decimal points of the displays, so only four
*  characters are sent to the destination array -- "AABB".  The caller
*  is then responsible for turning the colon on (as needed) by turning on
*  the decimal points of the appropriate displays.
*
*  */

void pu_init0_disp_sys( void );





/*---------------------------------------------------------------------------------------------------------------------
*  d o _ p r o g _ m o d e _ i n t r o
*
*  This routine displays the entry message for the current programming mode, then moves on to the next step by setting
*  "prog_substep" = THIS_STEP_DONE, and setting "prog_travel_code" = STEP_FWD.
*----------------------------------------------------------------------------------------------------------------------*/

void do_prog_mode_intro( const char* intro_msg_ptr );




/*-----------------------------------------------------------------------------
*  d i s p l a y _ p r o g _ s t e p _ i d 
*
*  This routine takes care of displaying the step id message in the main 
*  displays.  This generally consists of briefly displaying the current
*  step number as "SP-x" or "T-x", etc., where X is "id_step_num" (1 = "T-1"),
*  and then displaying the non-repeating id message pointed to by
*  "id_msg_ptr".  When the message is complete, the display repeats
*  with the step number again.
*-----------------------------------------------------------------------------*/

void disp_prog_step_id( const char *id_msg_ptr, const uint8_t id_msg_chars );


/*--------------------------------------------------------------------------------------------------------------
 *  d i s p l a y _ i n f o _ s t e p _ i d 
 *
 *  This routine takes care of displaying the current INFO_MODE step number -- as indicated by "prog_id_num" --
 *  in the first one or two digits of the display.  In info mode, we use very simple, static identifiers,
 *  so there is no sequencing of the identifier information.  The calling routine is responsible for
 *  any further identification, beyond the number and a decimal point.
 *
 *  This routine will leave the put_ptr pointing to the display digit following this 1- or 2-digit id.
 *
 *  This routine should only be called when "need_display_update" == TRUE.
 *--------------------------------------------------------------------------------------------------------------*/

void disp_info_step_id( void );


/*  T i m e   D i s p l a y  */

/*  NOTE: These display routines DO NOT handle the decimal points or colons! */


/*-----------------------------------------------------------------------------------------------------------
 *  d i s p _ t i m e _ x x _ x x   (Display Seconds as Minutes:Seconds) routine
 *
 *  This routine displays a Time value as XX:XX in the 4 bytes pointed to by dest_ptr.
 *  If a Seconds value is passed here, the resulting display is mm:ss.
 *  If a Minutes value is passed here, the resulting dipslay is hh:mm.
 *
 *  N O T E :   
 *  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
 *---------------------------------------------------------------------------------------------------------*/

void disp_time_xx_xx( const uint16_t time, char *dest_ptr );


//-----------------------------------------------------------------------------------------------------------
//  d i s p _ t o d _ h h _ m m _ 5 d i g   (Display Time-of-Day Hours and Minutes) routine
//
//  This routine displayes the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys.misc_options MISC_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "12:34A" in the 5 bytes pointed to by dest_ptr.
//
//  N O T E :   
//  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
//-----------------------------------------------------------------------------------------------------------

void disp_tod_hh_mm_5dig( uint8_t hrs, uint8_t min, char *dest_ptr );

     

//-----------------------------------------------------------------------------------------------------------
//  d i s p _ t o d _ h h _ m m _ 7 d i g   (Display Time-of-Day Hours and Minutes) routine
//
//  This routine displayes the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys.misc_options MISC_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "12:34 AM" in the 7 bytes pointed to by dest_ptr.
//
//  N O T E :   
//  This routine DOES NOT turn the colons on or off.  The caller must take care of the colons directly.
//-----------------------------------------------------------------------------------------------------------

void disp_tod_hh_mm_7dig( uint8_t hrs, uint8_t min, char *dest_ptr );




// **************************************************************************************
//
//   These routines and definitions are actually in DDrvr.C

/*  L o w - l e v e l   D i s p l a y   T e s t s   */

/*  Test steps range from 0 to N (maximum) for each test -- ie dig_test_step 0 will light the first digit, etc.  */

void disp_all_on_test( void );

void disp_seg_test( uint8_t seg_test_step );

void disp_digit_test( uint8_t dig_test_step );

void disp_dec_pt_test( uint8_t dec_pt_test_step );

void disp_led_test( uint8_t led_test_step );

uint32_t TranslateLeds (uint16_t, uint16_t);

uint8_t TranslateMoreLeds ( uint16_t misc );

#endif //DISPLAY_H

/*  end of file  */


