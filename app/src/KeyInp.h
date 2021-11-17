/* ***************************************************************************
*
*                              K e y I n p . H
*
*  This file contains the defines for the key input routines
*
*
***************************************************************************** */

#define FILE_KeyInp_H



//   K E Y   C O D E   D E F I N I T I O N S
//  These are the key codes used for the high-level key (pushbutton) interface.
//  Note that the codes themselves are defined for LOGICAL convenience, and are
//  in no way tied to the actual hardware connection order.  Virtually all parts
//  of the application code will work with these key labels.
//
//  For example, the product buttons are all defined here in logical, ascending
//  order, even though the hardware connections could have them in random order
//  and probably not even in adjacent positions.
//
//  The conversion from hardware order to logical order is made via the 
//  "KEY_X1", "KEY_X2", etc. definitions below, which maps logical keys
//  to generic labels for the keys on the board.

// LOV/C8000 layout:
#define   NUMBER_1_KEY        1
#define   NUMBER_2_KEY        2
#define   NUMBER_3_KEY        3
#define   NUMBER_4_KEY        4
#define   NUMBER_5_KEY        5
#define   NUMBER_6_KEY        6
#define   NUMBER_7_KEY        7
#define   NUMBER_8_KEY        8
#define   NUMBER_9_KEY        9
#define   NUMBER_10_KEY       10

//  The four timer keys have multiple functionality
#define   LEFT_TMR1_KEY       11
#define   LEFT_CHECKMARK_KEY  11

#define   LEFT_TMR2_KEY       12
#define   LEFT_X_KEY          12

#define   RIGHT_TMR1_KEY      13
#define   RIGHT_CHECKMARK_KEY 13

#define   RIGHT_TMR2_KEY      14
#define   RIGHT_X_KEY         14

//  The four keys in the middle have multiple functionality
#define   LEFT_FILTER_KEY     15
#define   LEFT_ARROW_KEY      15

#define   TMP_KEY             16
// #define   UP_ARROW_KEY        16     // This would support "new" layout, but see below

#define   INFO_KEY            17
// #define   DOWN_ARROW_KEY      17     // This would support "new" layout, but see below

#define   RIGHT_FILTER_KEY    18
#define   RIGHT_ARROW_KEY     18

//  Soft power switch buttons
#define   LEFT_ON_OFF_KEY     19
#define   RIGHT_ON_OFF_KEY    20


//  S u p p o r t   f o r   o l d   D O W N   K E Y   /   U P   K E Y   l a y o u t
//  Originally, we had the DOWN key on the left, over the TEMP button, and the
//  UP key on the right, over the INFO button.  However, McDonald's and Frymaster
//  had their layouts the opposite way, so we had to change ours.  We started getting
//  the new decals in beginnin January 2008.  However, to support the old fryers that
//  are already in the field, I am now using RAM variables for the UP/DOWN keycodes,
//  so that the value is a run-time configurable item rather than hardcoded.
//
//  I am also adding code to the keyscan routine to keep these two variables updated
//  correctly, based on the current misc_options.misc_OLD_DOWN_UP_LAYOUT bit.
//
//  All key handlers should still test for "UP_ARROW_KEY" and "DOWN_ARROW_KEY".  All
//  existing key handlers will work without modification.  Eventually, if we drop 
//  support for the old control panels, we can eliminate the RAM keycodes and return
//  to the normal #define's above for the UP and DOWN buttons.

extern uint8_t up_arrow_keycode;
extern uint8_t down_arrow_keycode;

#define   UP_ARROW_KEY        (up_arrow_keycode)
#define   DOWN_ARROW_KEY      (down_arrow_keycode)



/*  Note: constants which define "last_product_key", "first_right_side_product_key", etc., are defined
 *  in the defxxxxx.c file, since the values differ between 12-button and 6-button.  By using constants
 *  rather than #define's, we can have more common routines between the two, and make the "last_prod_button"
 *  value a link-time parameter rather than a compile time parameter.  */


extern const uint8_t key_numeric_value[21];


//  n e w _ k e y 
//  To make it easier to share the key inputs, only one main "get_key()" call appears
//  in the whole program*.  The main loop fetches the next key out of the key buffer
//  into the "new_key" variable.  All user io routines can then examine the "new_key"
//  variable.  If the routine determines the key belongs to them, the routine should
//  use it and then clear the new_key variable to 0 to show that the key has been
//  consumed.  Otherwise, if the current routine does not use the key, it should simply
//  leave the value in new_key variable, so some subsequent routine can find it and use it.
//
//  *Note: There are cases where "get_key()" is called elsewhere in the program,
//         but these calls are used simply to discard key inputs when necessary.

extern uint8_t  new_key;   //  Fetched in Main Loop -- available for all callers

//  r p t _ k e y :
//
//  These are general-use variables.
//  Most user-io routines will want to save the result from 
//  "get_key()" or "get_repeat_key()", etc.
//  These variables are available to anyone who wants to use them...
extern uint8_t  rpt_key;   /* Generally, "rpt_key = get_repeat_key()" */



//  k e y _ a u t o _ r e p e a t _ t m r
//  This timer is decremented by the Main loop code at 8 Hz, in synch with the display updating.
//  This assures that auto-repeat increments and decrements are coordinated with the displays,
//  providing consistent appearance.  Without this coordination, we can get a very erratic,
//  jumpy appearance in auto-repeat inc/dec operations.

extern uint8_t key_auto_repeat_tmr;       // Timer used to perform repeat operation


/*  The auto-repeat key timer runs at display buffer update rate (8Hz?)  */
#define INITIAL_KEY_REPEAT 4       /* Typ: 1/2 second delay (4/8) before repeat begins */
#define FAST_KEY_REPEAT    1       /* 8 keys per sec (delay 1/8 sec between repeats) */
#define MEDIUM_KEY_REPEAT  2       /* 4 keys per sec (delay 2/8 sec between repeats) */
#define SLOW_KEY_REPEAT    8       /* 1 key per sec  (delay 8/8 sec between repeats) */





//  k e y _ i n p u t s _ i d l e _ c l k :
//
//  This up-count clock is reset to 0 / held at 0 whenever key activity is 
//  observed (new key pressed, or key currently being held, etc.), and is
//  allowed to count up when no key activity is witnessed here.  The main use
//  of this timer is to assist implementation of auto-exit operations from
//  program mode, configuration modes, etc, when the user has not pressed
//  any keys for a couple of minutes.

extern uint8_t  key_inputs_idle_secs;     /*  Counts UP at 16 Hz, stops at 0xFFFF.  */
                                             /*  max period of 65535 16ths, = 68 min   */
                                   



/*  k e y _ s c a n _ c n t 
*
*  This variable is incremented by the "scan_key_inputs" routine, with no 
*  rollover checking (ie rolls over from 255 to 0...).  This variable 
*  is reset to 0 by the "init_key_inputs" routine.
*
*  This variable may be reset and monitored by other routines as a means
*  of detecting when the key inputs have been sampled again and updated.
*  For example, at startup the main loop will wait until a few scans have
*  been executed before beginning the main loop, so that we know that any
*  keys held at power-up will be indicated by the key variables.
*
*  */
extern uint8_t  key_scan_cnt;   /*  Incremented each time "scan_key_inputs" is called  */







/*   F U N C T I O N   P R O T O T Y P E S  */

// #pragma function=non_banked

void pu_init0_key_input_sys( void );

void scan_key_inps_50hz( void );

uint8_t get_key( void );

uint8_t key_is_pressed( uint8_t keycode );

void reset_key_buf( void );

/*  K e y   a u t o - r e p e a t  */

void enable_key_repeat( uint8_t key_code, uint16_t first_delay_8ths, uint16_t rpt_delay_8ths );

void disable_key_repeat( void );

uint8_t get_repeat_key( void );

// #pragma function=default






/* end of file */

