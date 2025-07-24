/* *********************************************************************** */
/*                                                                         */
/*                               H e l p . C                               */
/*                                                                         */
/*  This file provides resources for the "Help" systems, which are         */
/*  generally implemented directly in the various modules (ie program      */
/*  mode, special program mode, etc.), using these shared variables.       */
/* *********************************************************************** */

#include "MyDefs.h"

#include "Display.h"
#include "Help.h"
#include "KeyInp.h"
#include "Put.h"
#include "SpkrCtrl.h"


/* ------------------- L E D   H E L P   S Y S T E M --------------------- */

/* The various LED's on the control panel are used to draw the user's
*  attention to buttons that should be pressed.  In general, we'll wait
*  for a short period of time before blinking the LED's.  If there seems
*  to be a lull -- as if the user isn't quite sure what to do -- then
*  we'll blink the LED's a bit to help him along.
*
*  The variables declared here let the active module implement a small
*  state machine for the led help activity.  The leds that are blinked may
*  follow a progression, depending on what buttons the user has already
*  pressed.
*
*  For example, when the user presses the "MENU" button to call up the
*  associated menu, the controller is expecting the user to press the UP 
*  and DOWN buttons to locate the desired option, then press the CHECKMARK
*  button to select it, or press the X button to cancel the menu.  If a
*  few seconds pass with no buttons being pressed, we'll start out by
*  blinking just the UP and DOWN button LED's -- to prompt the user to 
*  press those buttons.  If a lull occurs after we have seen the user
*  make use of the UP and DOWN buttons, then we'll probably want to 
*  blink the CHECKMARK or X buttons -- to help the user realize he needs
*  to press CHECKMARK to activate the option he has chosen.

*  */


/*  l e d _ h e l p _ t m r 
*  This count-down timer stops at 0, but is main-loop driven rather than
*  interrupt-driven.  Its operation is similar to the way the normal
*  "blink_tmr" blink timer operates.  Code at the top of the main loop
*  watches for new ticks of the interrupt-driven "display_update_tmr",
*  and that main loop code then decrements the "led_help_tmr" (if > 0).
*
*  Since the led_help_tmr decrements at the "need_display_update" rate,
*  the normal BLINK_xHZ bit masks normally used with the blink_tmr 
*  may also be used with the led_help_tmr.
*  */

// uint8_t led_help_tmr;          /*  Main-loop managed tmr -- stops at 0.      */
                               /*  Decrements at "need display update" rate. */


/*  These State & SubState variables may be used in       */
/*  any way that the currently-active module sees fit...  */
// uint8_t led_help_state;



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++++

     N O T E :  
 
     At the moment, this module serves only to
 
     declare the various "help"  variables.

   ++++++++++++++++++++++++++++++++++++++++++++++ */

/*  end of file  */