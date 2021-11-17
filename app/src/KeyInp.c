




/* *********************************************************************** */
/*                                                                         */
/*                           K e y I n p . C                               */
/*                                                                         */
/*      2 n d   G e n e r a t i o n   L O V   C o n t r o l l e r s        */
/*                                                                         */
/*  This file supplies the "keyboard" input interface and reporting        */
/*  routines.                                                              */
/* *********************************************************************** */


#define  FILE_KeyInp_C


#include "MyDefs.h"
#include "SpkrCtrl.h"    // Key Beep sequencing...
#include "KeyInp.h"
#include "KeyInput_public.h"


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

uint8_t up_arrow_keycode;
uint8_t down_arrow_keycode;



//  Note: constants which define "last_product_key", "first_right_side_product_key", etc., are defined
//  in the defxxxxx.c file, since the values differ between 12-button and 6-button.  By using constants
//  rather than #define's, we can have more common routines between the two, and make the "last_prod_button"
//  value a link-time parameter rather than a compile time parameter.  */


const uint8_t key_numeric_value[21] = { 0xFF, 
                                     1,2,3,4,5, 6,7,8,9,0,      // Product Buttons
                                        1,2,       1,2,         // Left Tmr 1&2, Right Tmr 1&2
                                     0xFF,0xFF,0xFF,0xFF,       // Left Filter, Tmp, Info, Right Filter
                                     0xFF,          0xFF };     // Left On/Off, Right On/Off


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

uint8_t  new_key;   //  Fetched in Main Loop -- available for all callers

//  r p t _ k e y :
//
//  These are general-use variables.
//  Most user-io routines will want to save the result from 
//  "get_key()" or "get_repeat_key()", etc.
//  These variables are available to anyone who wants to use them...
uint8_t  rpt_key;   /* Generally, "rpt_key = get_repeat_key()" */


//  k e y _ a u t o _ r e p e a t _ t m r
//  This timer is decremented by the Main loop code at 8 Hz, in synch with the display updating.
//  This assures that auto-repeat increments and decrements are coordinated with the displays,
//  providing consistent appearance.  Without this coordination, we can get a very erratic,
//  jumpy appearance in auto-repeat inc/dec operations.

uint8_t key_auto_repeat_tmr;       // Timer used to perform repeat operation


//  k e y _ i n p u t s _ i d l e _ c l k :
//
//  This up-count clock is reset to 0 / held at 0 whenever key activity is 
//  observed (new key pressed, or key currently being held, etc.), and is
//  allowed to count up when no key activity is witnessed here.  The main use
//  of this timer is to assist implementation of auto-exit operations from
//  program mode, configuration modes, etc, when the user has not pressed
//  any keys for a couple of minutes.

uint8_t  key_inputs_idle_secs;     /*  Counts UP at 16 Hz, stops at 0xFFFF.  */
                                             /*  max period of 65535 16ths, = 68 min   */
                                   
//  k e y _ s c a n _ c n t 
//
//  This variable is incremented by the "scan_key_inputs" routine, with no 
//  rollover checking (ie rolls over from 255 to 0...).  This variable 
//  is reset to 0 by the "init_key_inputs" routine.
//
//  This variable may be reset and monitored by other routines as a means
//  of detecting when the key inputs have been sampled again and updated.
//  For example, at startup the main loop will wait until a few scans have
//  been executed before beginning the main loop, so that we know that any
//  keys held at power-up will be indicated by the key variables.

uint8_t  key_scan_cnt;   /*  Incremented each time "scan_key_inputs" is called  */


//  A U T O   R E P E A T
//  These variables are used to implement auto-repeat operations.  The auto-repeat timer is decremented 
//  by the main loop at the display update rate (8Hz?).  This synchronizes key auto-repeats with the
//  "need_display_update" flag -- provides very uniform auto-repeats.
//
//  Basically, the routines provided below will remember what repeat key is being watched, and will time 
//  the auto-repeat periods.  If the user-io routine continually asks about the auto-repeat key, the routines here
//  will check to see if the key is still being held, and if so, will indicate when the key should be repeated.
//  These auto-repeat operations are completely separate from the key input buffer and the normal getkey()
//  routines, etc.
//
//  See the routines at the bottom of this file for details.

static uint8_t auto_repeat_key_code;		//  0 ==> no repeat in progress
                                          //  Else = key code of repeating key

static uint8_t auto_repeat_delay_period; //  repeat delay periods: 8ths of seconds?


//  K E Y - C O D E   L O G I C A L   O R D E R   V A R I A B L E S :

//  K e y C o d e B i t s
//  32-bit variable holds debounced bits, in keycode logical order, showing the
//  "pressed" (1) or "not pressed" (0) status of each key we monitor.
static uint32_t KeyCodeBits;

#define NUM_KEY_CODES  20 // 32 possible, current only returns 24, this project uses 20 of those keys.
#define MAX_KEY_CODE (NUM_KEY_CODES)      //  (keycodes are 1..N)

// The current BSP will return 24 possible keys.
// Set up the mask for the keys used on this project.
// When the keys are returned from the hardware, only the used keys will be retrieved,
// all unused keys are read as 0.

/*
// C8000 Board:
#define KEYS_USED_ON_THIS_PROJECT (SWITCH_3_MASK + SWITCH_4_MASK + SWITCH_5_MASK + SWITCH_6_MASK +\
SWITCH_7_MASK + SWITCH_8_MASK + SWITCH_9_MASK + SWITCH_10_MASK +\
SWITCH_11_MASK + SWITCH_12_MASK + SWITCH_21_MASK + SWITCH_22_MASK +\
SWITCH_23_MASK + SWITCH_24_MASK + SWITCH_17_MASK + SWITCH_18_MASK +\
SWITCH_19_MASK + SWITCH_20_MASK + SWITCH_1_MASK + SWITCH_14_MASK)  


//  Masks to match keycode to bit.
const uint32_t KeyCodeMask[NUM_KEY_CODES+1] =
   {  0x00000000,                                           					//  mask[0] not used
      SWITCH_3_MASK, SWITCH_4_MASK, SWITCH_5_MASK, SWITCH_6_MASK,  			//  key codes 1..4
      SWITCH_7_MASK, SWITCH_8_MASK, SWITCH_9_MASK, SWITCH_10_MASK,      	//  key codes 5..8
      SWITCH_11_MASK, SWITCH_12_MASK, SWITCH_21_MASK, SWITCH_22_MASK,   	//  key codes 9..12
      SWITCH_23_MASK, SWITCH_24_MASK, SWITCH_17_MASK, SWITCH_18_MASK,   	//  key codes 13..16
      SWITCH_19_MASK, SWITCH_20_MASK, SWITCH_1_MASK, SWITCH_14_MASK     	//  key codes 17..20
*/
/*
		NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK,      //  key codes 21..24
      NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK,      //  key codes 25..28
      NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK */ //}; //  key codes 29..32



// LOV Board:
#define KEYS_USED_ON_THIS_PROJECT (SWITCH_1_MASK + SWITCH_2_MASK + SWITCH_3_MASK + SWITCH_4_MASK +\
SWITCH_5_MASK + SWITCH_6_MASK + SWITCH_7_MASK + SWITCH_8_MASK +\
SWITCH_9_MASK + SWITCH_10_MASK + SWITCH_11_MASK + SWITCH_12_MASK +\
SWITCH_13_MASK + SWITCH_14_MASK + SWITCH_15_MASK + SWITCH_16_MASK +\
SWITCH_17_MASK + SWITCH_18_MASK + SWITCH_19_MASK + SWITCH_20_MASK)  


//  Masks to match keycode to bit.
const uint32_t KeyCodeMask[NUM_KEY_CODES+1] =
   {  0x00000000,                                           					//  mask[0] not used
      SWITCH_3_MASK, SWITCH_4_MASK, SWITCH_6_MASK, SWITCH_7_MASK,  			//  key codes 1..4
      SWITCH_10_MASK, SWITCH_12_MASK, SWITCH_14_MASK, SWITCH_15_MASK,      //  key codes 5..8
      SWITCH_17_MASK, SWITCH_18_MASK, SWITCH_2_MASK, SWITCH_5_MASK,   		//  key codes 9..12
      SWITCH_16_MASK, SWITCH_19_MASK, SWITCH_8_MASK, SWITCH_9_MASK,   		//  key codes 13..16
      SWITCH_11_MASK, SWITCH_13_MASK, SWITCH_1_MASK, SWITCH_20_MASK     	//  key codes 17..20
/*
		NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK,      //  key codes 21..24
      NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK,      //  key codes 25..28
      NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK, NO_SWITCH_MASK */ }; //  key codes 29..32


//  K e y C o d e B i t s S a m p l e
//  This is the most recent individual reading of the key inputs, in keycode bit order.
static uint32_t KeyCodeBitsSample;




//  " N e w   K e y   P r e s s "   b u f f e r :
//
//  This circular FIFO buffer holds new key press information for query via 
//  the "get_key" function.  The "scan_key_inputs" routine puts key codes 
//  into this buffer as it detects new key presses.  The "get_key" function 
//  removes key codes from this buffer (unless the buffer is empty) and 
//  returns the key code to the caller.
//
//  For efficiency, the number of array elements should be a multiple of 2,
//  so that the circular queue pointer increments ("mod bufsize") can be
//  implemented as a simple "mask" operation (ie ptr = ptr++ & 0x07).
//  (The compiler is smart enough to use a bit mask for "mod X" when
//   "X" is an even multiple of 2...)
//
//  The "in" and "out" pointers are index values (not actual memory ptrs).
//  The "in" pointer is the index of the last keycode that the "scan_keys"
//  routine has put into the buffer.  The "out" pointer is the index of
//  the last keycode that the "get_key" routine has removed from the buffer.
//  If "in = out", then all keys put into the buffer have already been
//  taken out, so there are no new key presses to report (buffer is empty).
//
//  Note: "NKP" and "nkp" are abbreviations for "new key press", 
//   (used keep the code a little more readable and manageable).
//
// 

#define NKP_BUF_SZ 8      		// Circular Buffer with 8 elements (0..7).
                              // If multiple of 2, compiler will generate
                              // mod function using an "AND 0x07", etc.

static uint8_t nkp_buf_in;   // Index of the last keycode we put into the buffer.

static uint8_t nkp_buf_out;  // Index of the last keycode we took out of buffer.

static uint8_t new_key_press_buf[NKP_BUF_SZ];



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( KeyInp_Code )

// #pragma function=non_banked



//---------------------------------------------------------------------------------------
//  r e s e t _ k e y _ b u f ( )
//
//  This routine empties the key buffer by setting the input and output pointers to
//  the same index.  Any key codes that were in the buffere are therefore discarded.
//---------------------------------------------------------------------------------------

void reset_key_buf( void )
{
	//  Set the "new_key_press_buf" to indicate "no keys in buffer"
	nkp_buf_in = 0;
	nkp_buf_out = 0;    //  in ptr = out ptr ==> buffer is empty
}


//---------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ k e y _ i n p _ s y s         (called BEFORE interrupts are enabled)
//
//  This routine takes care of initializing the keyboard input system and all 
//  related variables, including initializing the data directions of the key
//  input ports, and initializing buffer values, etc.
//---------------------------------------------------------------------------------------

void pu_init0_key_input_sys( void )
{
	//  Data Directions are initialized in the main module at startup.
	
	//  Initialize the raw and debounced key input arrays.  Set to 0's 
	//  so we don't get any spurious keys at startup due to unitialized arrays.
	KeyCodeBitsSample = 0;        //  Individual reading of key inputs
	KeyCodeBits = 0;              //  Debounced key status
   
	//  Initialize the "new_key_press_buf" to indicate no keys there yet.
	nkp_buf_in = 0;
	nkp_buf_out = 0;    //  in ptr = out ptr ==> buffer is empty
	
	// Intitialize the "auto-repeat" stuff.
	auto_repeat_key_code = 0;
	key_auto_repeat_tmr = 0;
	
	//  This 1 hz clk is allowed to count up when no keys are pressed.
	//  Held at 0 as long as key activity is observed.
	key_inputs_idle_secs = 0;
	
	//  Key scan counter is zeroed at startup, incremented each time
	//  we call the "scan_key_inputs" routine.
	key_scan_cnt = 0;
}







//-----------------------------------------------------------------------------------------------------------------
// uint8_t LogNewKeyPresses ( uint32_t NewKeyCodeBits )
//
// This routine examines the passed in value of NewKeyCodeBits, and logs into the "new key buffer" the corresponding 
// key code for each '1' bit in the variable.  The appropriate hardware bit mask for the key is available through the
// KeyCodeMask table.  The index passed into the KeyCodeMask table is the key code for that switch.
//
// The keycodes logged here are placed into the "new_key_press_buf" FIFO buffer, and the buffer input pointer
// is incremented as appropriate.  If the input pointer has overrun the output pointer, then the output pointer
// is advanced, effectively discarding the oldest key that was in the buffer.  (This should virtually never
// happen in normal circumstances...)
//
// NOTE:  Keys that are available in hardware but not used by this project have already been filtered out of the
// NewKeyCodeBits value.
//-----------------------------------------------------------------------------------------------------------------

static uint8_t LogNewKeyPresses ( uint32_t NewKeyCodeBits )
{
uint8_t i;
uint8_t newKeyPressed;

	// Scan through NewKeyCodeBits value and look for new keys.
	// i represents a key code value.
	// So, when a bit is found ON in NewKeyCodeBits, its corresponding
	// key code value is the index.
	
	// Assume no new keys:
	newKeyPressed = 0;

	if (NewKeyCodeBits != 0)
	{
		for (i=1; i<=NUM_KEY_CODES; i++)
		{
			if (NewKeyCodeBits & KeyCodeMask[i])
			{
				//  F o u n d   a   n e w   k e y   p r e s s !  
            //  We have a '1' bit -- indicating a new key.  Put its key code into the key buffer!

            //  Advance the "in" pointer, then put the new key code into new slot.
            nkp_buf_in++;
            nkp_buf_in %= NKP_BUF_SZ;
          
            new_key_press_buf[ nkp_buf_in ] = i;
          
            //  Check for overrun: if the just-incremented "in" pointer is equal to the "out" pointer, 
            //  then the "out" pointer is a whole buffer behind.  If this is the case, increment the "out" pointer,
            //  effectively discarding the oldest key in the buffer (which we just overwrote).
            if (nkp_buf_out == nkp_buf_in) 
            {
            	nkp_buf_out++;
               nkp_buf_out %= NKP_BUF_SZ;
            }     
          
            //  K e y   B e e p    Sound the "key beep" for this new key press!
				//  Note:  In order to give the user-io routines a "one main loop pass" opportunity to cancel
				//  or override this key beep, we actually have to follow a very specific "key beep sequence"
				//  when generating the key beep.  (See SpkrCtrl.H for further details.)
				//KeyBeepSeq = kbs_WAIT_USER_IO_TOP;
				
				// Signal caller that a new key was pressed.
				newKeyPressed = 1;
				
            //  K e y   A u t o - R e p e a t
            //  Each time a new key is pressed, we automatically discontinue any auto-repeat activity that 
            //  was in progress before the key was pressed.  That is, if user is holding key "A" and getting
            //  auto-repeats from it, then presses key "B", we automatically stop the auto-repeats on "A".
            auto_repeat_key_code = 0;     //  0 ==> no repeat in progress    
			}	
		}	
	}
	return (newKeyPressed);
}	



//-----------------------------------------------------------------------------
//  s c a n _ k e y _ i n p s _ 5 0 h z
//
//  This routine reads the key (button) inputs into the KeyCodeBitsSample variable, calculates
//  new debounced values (KeyCodeBits), then determines if any new keys have been pressed.
//  New key presses are automatically added to the "new key press" key buffer.
//-----------------------------------------------------------------------------  


// >>> Pass this routine the KEYS_USED_ON_THIS_PROJECT mask.
// >>> Return if a new key was pressed.
// >>> if a new key was pressed, set KeyBeepSeq = kbs_WAIT_USER_IO_TOP; in the application.



void scan_key_inps_50hz( void )
{
uint32_t  PrevKeyCodeBits;          //  Previous debounced status
uint32_t  PrevKeyCodeBitsSample;    //  Previous individual reading

	key_scan_cnt++;
	
	//  Keep a copy of previous reading and the previous debounced status.
   PrevKeyCodeBitsSample = KeyCodeBitsSample;
   PrevKeyCodeBits = KeyCodeBits;

	//  G e t   N e w   R e a d i n g
   //  Get a new key inputs reading from hardware inputs and convert data
   //  to logical order "key code bits" (1 or 0 status for each key input).
   KeyCodeBitsSample = (GetNewKeyCodeBitsSample() & KEYS_USED_ON_THIS_PROJECT);

   //  C a l c   D e b o u n c e d   V a l u e s
   //  For each bit:
   //    - if new bit and previous bit are both 0, then set debounced bit = 0.
   //    - if new bit and previous bit are both 1, then set debounced bit = 1.
   //    - otherwise, leave the debounced bit value unchanged from its previous value.
   //
   //  method:
   //  "(new[i] & prev[i])" = mask with 1's only where current and previous both had 1's.
   //                        "OR" this with debounced byte to force 1's into corresp db bits.
   //
   //  "(new[i] | prev[i])" = mask with 0's only where current and previous both had 0's.
   //                        "AND" this with debounced byte to force 0's into corresp db bits.

   KeyCodeBits  |=  ( KeyCodeBitsSample & PrevKeyCodeBitsSample );
   KeyCodeBits  &=  ( KeyCodeBitsSample | PrevKeyCodeBitsSample );

   //  A n y   K e y s   P r e s s e d   R i g h t   N o w ?
   //  Are ANY keys pressed right now?  If so, keep "key_inputs_idle_secs" = 0.  This timer
   //  is allowed to count up when no key activity observed.  Also, if we see any keys pressed
   //  now, we need to check for any *new* keys and log them into the key buffer.
   if ( KeyCodeBits != 0 )
   {
      key_inputs_idle_secs = 0;

      //  A n y   * N e w *   K e y s   O b s e r v e d ?
      //  Debouncing is complete.  See if any NEW keys have been pressed.
      //  A "new key press" is detected when prev debounced bit = 0, and the
      //  current debounced bit = 1 (ie just stepped from 0 to 1).
      //
      //  method:
      //  "~(prev_debounced_bits)" = mask with 1's only where bits were 0.
      //  "AND" this with current debounced_bits to get a result that has 1's only
      //  in bits that were 0 previously and just now changed to 1.

      if (LogNewKeyPresses( KeyCodeBits & (~PrevKeyCodeBits) ) > 0)
		{
			//  K e y   B e e p    Sound the "key beep" for this new key press!
			//  Note:  In order to give the user-io routines a "one main loop pass" opportunity to cancel
			//  or override this key beep, we actually have to follow a very specific "key beep sequence"
			//  when generating the key beep.  (See SpkrCtrl.H for further details.)
			KeyBeepSeq = kbs_WAIT_USER_IO_TOP;			
		}	
   }	
}
	

//-----------------------------------------------------------------------------
//  g e t _ k e y
//
//  This routine returns a key code, if one is waiting in the 
//  new_key_press_buffer, otherwise it returns 0.
//  
//-----------------------------------------------------------------------------

uint8_t get_key( void )
{
	// If the out_ptr = in_ptr, there are no keys in the buffer...
	if ( nkp_buf_out == nkp_buf_in )
	{	
		return( 0 );
	}
		
	// Else remove a key from the buffer and return it to the caller.
	else 
	{
		nkp_buf_out++;
	   nkp_buf_out %= NKP_BUF_SZ;
	
	   return( new_key_press_buf[ nkp_buf_out ] );
	}
}


//-----------------------------------------------------------------------------
//  k e y _ i s _ p r e s s e d 
//
//  This routine returns a TRUE or FALSE indicating whether or not the keycode
//  passed here is currently pressed.
//-----------------------------------------------------------------------------

uint8_t key_is_pressed( uint8_t keyCode )
{
   //  Check the current debounced key inputs to see if "keycode" key is pressed.
   if ( (KeyCodeBits & KeyCodeMask[keyCode]) != 0 )
      return( TRUE );

   else
      return( FALSE );
}




//-----------------------------------------------------------------------------------------------------------
//  e n a b l e _ k e y _ r e p e a t  (  k e y ,   f i r s t _ d e l a y ,   r p t _ d e l a y )
//
//  This routine simply sets the auto_repeat_key_code to the indicated key code, and saves the desired repeat
//  rate delay period (8Hz count) into the auto_repeat_delay_period, and loads the key_auto_repeat_tmr with 
//  the "initial" delay period value -- to begin the first repeat period.
//
//  NOTE: The key_auto_repeat_tmr is decremented by the main loop 8 times per second, in synch with the
//  "need_disp_upd" display update flag.  The fastest key repeat we can request is 8 repeats per second,
//  but the repeats will be nicely synchronized with the displays.  Without this type of coordination, we
//  can get very uneven increments in the displayed value.  For example, at 10hz repeat rate, some of the
//  "visible" increments will jump 2 at a time -- because two of the increments each second will be
//  incremented again before the next display update occurs.  A similar effect can occur even on slower,
//  uncoordinated repeats: a repeat rate of 3 HZ would result in uneven increments -- 3/8 sec for one
//  increment, 3/8 for the next, then 2/8 for the next.  Very apparent -- easily observed. 
// 
//  This routine should be called when the current key handler has just retrieved the desired key from the 
//  new key buf.  Once enabled, the "get_repeat_key()" function can be called to get key repeats at the 
//  appropriate rate.  The key repeat operation cancels itself if the current key is no longer pressed.
//
//  ALSO: The key auto-repeat is canceled automatically (in "log_any_new_keys_in_mask" routine above)
//  anytime a new key is pressed.  For example, if repeating on the DOWN key and the PROG key (or any
//  other key) is then pressed, the "log_any_new_keys_in_mask" routine resets "auto_repeat_key_code" to 0.
//
//  The enable_key_repeat() may be called at any time -- even if a key repeat operation is already in
//  progress -- to change the repeat delay period (ie to speed up after being held for a certain length
//  of time) or to change the key that repeats (ie press and hold UP and begin repeating, then user 
//  presses DOWN -- begin repeating DOWN key instead... ).
//
//         / Any new keys pressed? /
//         key = get_key();
//         if ( key == KEY_UP )
//              {
//              parm++;
//              enable_key_repeat( key, 4, 2 ) / 1st repeat in 1/2 second --            / 
//                                             /    (initial delay period = 4/8 second) /
//                                             / then repeat at 4 rpts per sec          /
//              }                              /    (delay 2/8 sec between rpts)        /
//
//            :
//
//         / any auto-repeat activity? /
//         rpt_key = get_repeat_key();
//         if ( rpt_key == KEY_UP )
//              parm++;
//         else if ( rpt_key == KEY_DOWN )
//              parm--;
//--------------------------------------------------------------------------------------------------------

void enable_key_repeat( uint8_t key_code, uint16_t first_delay_8ths, uint16_t rpt_delay_8ths )
{
	// Save which key we are repeating, and at what rate.
	auto_repeat_key_code = key_code;
	auto_repeat_delay_period = rpt_delay_8ths;
	
	// Start the first repeat delay period.
	key_auto_repeat_tmr = first_delay_8ths;
}


//-----------------------------------------------------------------------------------------------------------
//  d i s a b l e _ k e y _ r e p e a t
// 
//  This routine simply disables the auto-repeat facility by setting auto_repeat_key = 0, and setting 
//  key_auto_repeat_tmr to 0 (just to save processor execution time.)
//
//  NOTE:  Key Repeats are AUTOMATICALLY disabled by the "log_any_new_keys_in_mask" routine (above) 
//  each time a new key input is detected (ie "when a new button is pressed, discontinue any auto-repeat
//  activity currently in progress").
//  
//---------------------------------------------------------------------------------------------------------

void disable_key_repeat( void )
{
	// Set auto_repeat_key_code to 0 to show no repeat in progress.
	auto_repeat_key_code = 0;
}


//-----------------------------------------------------------------------------------------------------------
//  g e t _ r e p e a t _ k e y 
//
//  Basically, this routine returns the key code of the currently enabled "repeat key" only if it is time
//  to repeat that key, otherwise it returns 0.
//
//  The auto_repeat_key_code = 0 if no key is currently enabled for repeat, else it indicates the key code
//  of the currently repeatable key.  At any given moment, only one key may be enabled for auto-repeat.
//
//  If this routine is called when auto_repeat_key_code = 0, then this routine will return 0 (no key to 
//  repeat).  Otherwise, this routine will check to see if the auto_repeat_tmr has counted down to 0 yet.
//  If the time is NOT 0 yet, then this routine returns 0.  Else if the timer has counted down to 0,
//  this routine will check to see if the indicated key is still being held down.  If not still held down, 
//  this routine will set auto_repeat_key_code = 0 (cancels auto-repeat) and will return 0.  Else if the
//  auto-repeat key IS still being held down, then the timer is reloaded for the NEXT repeat, and the
//  auto_repeat_key_code value is returned.
//
//  Note: the auto_repeat_key_code and the auto_repeat_delay_period should be set via the "enable_key_repeat()"
//  routine.  Call "disable_key_repeat()" to specifically cancel the auto-repeat operation.
//----------------------------------------------------------------------------------------------------------

uint8_t get_repeat_key( void )
{
	//  If no repeat is in progress, return 0.
	if ( auto_repeat_key_code == 0 )
	{	
		return( 0 );
	}
		
	//  Else if auto-repeat delay timer still counting down, return 0.
	//  (Timer is decremented by Main Loop in synch w/ display updates.)
	if ( key_auto_repeat_tmr != 0 )
	{	
		return( 0 );
	} 
		
	//  Else if timer *has* hit 0:  Is the repeat key still being held?
	//  If key is no longer pressed, cancel auto-repeat & return 0...
	if ( key_is_pressed(auto_repeat_key_code) == FALSE )
	{
		auto_repeat_key_code = 0;
		return( 0 );
	}
	
	//  Else if we get this far, the key is still held and the timer has 
	//  counted down to 0.  We need to reload the timer (for the next
	//  auto-repeat period) and return the key code of the repeating key.
	key_auto_repeat_tmr = auto_repeat_delay_period;
	
	return( auto_repeat_key_code );
}



/*  end of file  */


