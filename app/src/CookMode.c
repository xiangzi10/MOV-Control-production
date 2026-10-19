/* *********************************************************************** */
/*                                                                         */
/*                          C o o k M o d e. C                             */
/*                                                                         */
/*  This file supplies the Cooking related state routines and definitions, */
/*  which includes cook idle and paused modes, etc., not just the active   */
/*  cooking process.  This module controls all cooking related steps.      */
/* *********************************************************************** */

#include "MyDefs.h"

#include "mbModbusPacketHandler_public.h"

#include "ActivityLog.h"
#include "Analog.h"        /*  Current temperatures -- monitor "ready" status  */
#include "CookMode.h"
#include "DefXXXXX.h"      /*  Default and Customer-specific settings  */
#include "Display.h"       /*  Re-synch the blink timer when we hit alarms or eoc...  */
#include "Filter.h"        /*  Filter status variables, cycle accumulator, etc.  */
#include "FryrMode.h"      /*  Fryer Mode (Melt, Cook, Standby-Idle, Filter)  */
#include "GatewayDataCollector.h"
#include "Misc.h"
#include "OutpCtrl.h"      /*  Air and Radiant heaters, Rotor, and Fan control  */
#include "Products.h"      /*  Product definitions & routines  */
#include "spkrctrl.h"
#include "Stats.h"         /*  Cook counts, etc  */
#include "stdlib.h"
#include "SysParms.h"      /*  System configuration settings  */
#include "tk_TimeKeeper.h"


// ------------------------------- C O O K   M O D E   v a r i a b l e s -----------------------------------
//  These "cm_" (cook mode) variables are used throughout the general "cook" mode of the fryer (ie not in
//  melt mode, filter mode, etc.)   These variables are not limited to just the actual "cooking" operation.

//  p r i o r i t y _ p r o d _ n u m
//  This variable indicates which product -- and implicitly which side, left or right -- is the priority
//  product.  This variable is automatically monitored and updated by the cook mode routines.  When only
//  one product is cooking, it will be set to that product's number.  When no products are cooking, it
//  will generally be set to the most recently selected side.
//
//  The main utility of this variable is in handling temperature-mismatched product selections for each side.
//  For example, if neither side is cooking, we light the product led's of all products matching the
//  current setpoint temperature.  In this case, we use the "priority_prod_num" as the reference for what
//  the current setpoint temperature is.


//  c m _ c o o k i n g _ r i g h t _ n o w 
//  This boolean flag -- updated by the "do_cook_mode_ctrl" routine -- summarizes whether or not we are
//  currently cooking something (on either side).
//
//  This flag may be examined by other routines (heat control, etc.) to determine whether we are currently
//  cooking or not.  By consulting this flag, these other routines don't need to know anything about whether
//  we are cooking on the left or right side, or what the specific cook_state variables are, etc. 


//  c m _ c o o k i n g _ m a x _ r e m _ s e c s
//  We track the highest time remaining of all products cooking right now.  This info
//  is used by heat control routines to estimate when we will finish cooking and return
//  to an "un-loaded" frypot (i.e. no product in oil).  Heat control routines will try
//  to throttle back *before* the end of the cook cycle, to avoid overshoots.


//  A n y   A l a r m   o r   E o c   R i g h t   N o w ?
//  This variable summarizes whether we presently have any alarm or eoc (cook eoc or
//  quality tmr eoc), on any of the four cook timers.  It's purpose is to allow 
//  cook mode display routines to simplify their normally alternating display
//  whenever we have an alarm or end-of-cycle -- to help the alarm/eoc display
//  stand out.

uint8_t  cm_any_alarm_or_eoc_right_now;  //  *any* alarm, Cook EOC, QT EOC
 

//  C o o k _ s t a t e s
//#define CS_NOT_COOKING      0      /*  Not cooking at the moment  */
//#define CS_COOKING          1      /*  cooking...                 */

#define CS_MAX_VALUE  1       /*  for validation of cook_state value  */

//  C o o k i n g   S u b s t a t e s
//#define CS_COOKING_JUST_STARTED  1
//#define CS_COOKING_MIDDLE        2
//#define CS_COOKING_NEAR_END      3
//#define CS_COOKING_LAST_FEW_SECS 4      // Can cancel with simple push instead of push-and-hold
//#define CS_COOKING_COOK_EOC      5

#define COOKING_JUST_STARTED_16THS    (30*16)   /*  Consider "just started" for first 30 seconds of cook cycle  */
#define COOKING_NEAR_END_SECS   (0*60 + 30)     /*  "Near end" when less than 30 seconds in the cooking timer   */


//  Q U A L I T Y   T I M E R S 
//  We have quality timers (hold timers) for each side.  Note that the product we are running the quality
//  timer for might not be the same as the currently selected product.  For example, we could have just
//  cooked fries, and now be running a quality timer for fries, and the user can select "nuggets" at a 
//  different setpoint.  The quality timer continues to run for fries, even though nuggets are currently
//  selected.  If the QT times out for fries, the QT-EOC message must indicates the timer corresponds to 
//  fries.

//  Quality timer states:
//#define QT_NOT_IN_USE  0      /*  No quality timer running  */
//#define QT_TIMING      1      /*  Currently timing a hold period  */
//#define QT_EOC         2      /*  Active hold timer has hit end-of-cycle  */

#define QT_MAX_VALUE   2      /*  for validation of cook_state value  */


//  NOTE: The Quality Timers are SIGNED INTEGER values -- keep counting below 0:00 (but stop at some
//  negative value -- they won't wrap around to positive again).  We try to preserve Quality Timers
//  through Idle or Filter Lockout modes, etc.  However, if we power back on, or come out of Melt Mode
//  with 'expired' Quality Timers, we can tell how long ago they expired (if fryer stayed plugged in).
//  If we power up and see Quality Timers at -30 minutes, for example, we will simply discard them.
//  If more than 30 minutes past QT eoc, timers might have been from yesterday, etc.

// #define QT_NEG_STOP_SECS      (-60*60)       //  Let QT Tmrs count down to -60 minutes (60 min past EOC)

#define QT_NEG_DISCARD_SECS   (-30*60)       //  Discard QT at pwr up if 30 minutes past QT EOC



/*  r e a d y _ s t a t u s _ c o d e 
 *  This variable is used to indicate the current "ready" / "not ready" status of the fryer.
 *  The status code can be forced to INIT by any routine that might determine the ready status 
 *  needs to be re-evaluated: as when the user selects a new product, or changes the temperature
 *  setpoint, etc, or when a power-loss/resume occurs, etc.  */

// 5/4/2018:  Changed by Eric Raderer, Max Chen and Sam Bailey.
// These defines are used to determine if the seconds since ready for button[x] clk is
// allowed to increment based on the current oil temperature relative to the ready range.
// They are not used for any other purpose such as displaying the ready status.
// If oil temperature is within the ready range, seconds since ready is reset to 0.
// If oil temperature is outside the ready range, seconds since ready increments.
// The seconds since ready clock maxes out at 0xFF.

#ifdef KFC_MOV
#define READY_RANGE_BELOW_F  2     /*  Ready range starts x deg F below setpoint  */
#define READY_RANGE_ABOVE_F  10    /*  Ready range up to y deg F above setpoint  */
#else
#define READY_RANGE_BELOW_F  5     /*  Ready range starts 5 deg F below setpoint  */
#define READY_RANGE_ABOVE_F  50    /*  Ready range up to 50 deg F above setpoint  */
#endif


//  c m _ p r o d _ s e l e c t _ p e n d i n g 
//  c m _ p r o d _ s e l e c t _ p e n d i n g _ t m r _ 1 6 h z
//  c m _ p r o d _ s e l e c t _ p e n d i n g _ p r o d _ n u m
//  For normal cook mode, when a user presses a product button, he must then follow up
//  by pressing the Timer button he wants the product to go to.  We'll display a
//  pending product selection for a limited time, and if no Timer buttons are pressed
//  within the opportunity time period, the pending display will automatically cancel.
//  Since all products are shared by all timers -- even on a split vat -- there is only
//  one, global set of product select variables.

uint8_t cm_idle_select_pending;     //  TRUE ==> User has activated the "Idle" key

uint8_t cm_prod_select_pending;     //  TRUE ==> User has activated a product key

uint8_t cm_prod_select_pending_prod_btn_idx; //  What prod_btn_idx (0..9) (corresp to btns #1..#10)

uint8_t cm_prod_select_pending_prod_idx; //  What product index (0..39) is assigned to this key

//  This timer used by both Idle select pending and Prod select pending
uint8_t cm_select_pending_tmr_16hz;      //  16hz down count timer -- stops at 0x00 (15+ secs)

//  c m _ n e w _ d e d i c a t i o n _ t m r _ 1 6 h z
//  When we dedicate or undedicate a timer, we'll activate this little timer.
//  In case we are in "LOW TEMP" or recovery display, we will momentariy override
//  the display to show the new dedication status, until this timer expires.
uint8_t cm_new_dedication_tmr_16hz;
//#define NEW_DEDICATION_DISP_16THS (3*16)

//  Our "Last Load" statistics will display whether or not the fryer was Ready before the
//  cook cycle was started.  As illustrated above, the fryer might be ready when the user
//  starts loading product, and then drop out of the ready range by the time the Start
//  button is pressed (though this is more of an issue on a pressure fryer, where the lid
//  has to be closed and locked, etc.)  This constant defines how far back from the start
//  of a cook cycle the "Ready" status will be accepted.  If set to 10, for example, then
//  the last load will be noted as READY = YES if the fryer was ready for this product
//  at any time up to 10 seconds before the start button was pressed.  (Could have been
//  out of ready range for 10 seconds by the time the Start button was pressed to begin
//  the cycle.)
//#define CM_READY_BEFORE_START_OK_SECS  (10)


//#define	MAX_ALARM_SECONDS	10

// Set in cm_start_cook_cycle() and used by sv_enter_cook_quantity()
// WARNING: This only works because you cannot start a second cook until the cook quantity is entered or dismissed.
uint8_t cm_cook_side;

//  Temporary use pointers.  For "local" use only, as a called routine might use it also.
cook_tmr_type *cook_tmr_ptr;          //  Pointer to a "cook_tmr[i]" record

prod_type *prod_ptr;


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// --------------------------------------------------------------------------------------
//  s e t p t s _ m a t c h ,   s e t p t s _ d o n t _ m a t c h
//
//  This routine should be called anytime we are comparing two setpoints or temperatures
//  to see if they match.  Due to the mapping between �F and �C some quirks arise, and
//  the easiest way to accomodate them is to allow any two setpoints that are within
//  1�F of each other to be considered a match.
//
//  Internally all setpoint temperatures are stored as �F values and all temperature
//  regulation is performed in �F.  If a control is set to operate in �C mode, it is
//  simply instructing the *display* routines to show �C values even though everything
//  internally is still handled as �F.
//
//  A problem arises due to the fact that �F <--> �C is not a one-to-one mapping in
//  both directions.  If a fryer is in �F mode and a product is set to 350�F, then the 
//  fryer is changed to �C mode, the setpoint is shown as 177�C.  However, a different
//  product that is programmed from scratch in �C mode as 177�C is stored internally
//  as 351�F.  So if we compare for exact setpoint match these two products -- which
//  both show as 177�C -- would be considered mismatched.  If cooking the first
//  product, the control would not allow the user to cook the second product.
//
//  An easy way around this is to simply allow a +/-1�F tolerance when comparing two
//  setpoints.  This routine would consider 350�F and 351�F to be a setpoint match.
//  On the other hand, 176�C maps to 349�F, and it would consider a 349�F product and
//  a 350�F product to be a match -- even though they show two different C values:
//  176�C and 177�C.
//
// --------------------------------------------------------------------------------------

// static char setpts_match( int16_t temp1f, int16_t temp2f )
//     {
//     //  Are the two values within 1�F of each other?
//     if ( (temp1f >= temp2f-1) && (temp1f <= temp2f+1) )
//          return( TRUE );
//     else return( FALSE );          
//     }

static char setpts_dont_match( int16_t temp1f, int16_t temp2f )
     {
     //  Are the two values more than 1�F away from each other?
     if ( (temp1f < temp2f-1) || (temp1f > temp2f+1) )
          return( TRUE );
     else return( FALSE );          
     }


//---------------------------------------------------------------------------------------
//  c m _ s e t _ d e d i c a t e d _ m o d e
// 
//  Dedicate this side to the product assigned to the indicated product btn
//
//  Input:  prod_btn_idx is an index of 0-9 for the 10 product keys on control.
//---------------------------------------------------------------------------------------
void cm_set_dedicated_mode( cook_group_type *this_side, uint8_t prod_btn_idx )
     {
     uint8_t prod_index;
     int16_t new_cook_tmp_setpt_f;
     uint8_t otherSideProdIdx;

     // Get the product index owned by the pressed product button.
     // NOTE:  Use product button index (0-9) for array look up table.
     prod_index = sys3.buttonToProductIdx[prod_btn_idx];

#ifdef COOK_INTERVALS_SUPPORTED
     new_cook_tmp_setpt_f = prod[prod_index].intvl[0].oil_tmp_setpt_f;
#else
     new_cook_tmp_setpt_f = prod[prod_index].oil_tmp_setpt_f;
#endif

     //  Update the tmr_mode in the left_side/right_side data structure
     if ( (sys1.fryer_type & ft_SPLIT_VAT) && (this_side == &left_side) )
          {
          left_vat.cook_tmp_setpt_f = new_cook_tmp_setpt_f;
          sys3.left_vat_cook_tmp_setpt_f = new_cook_tmp_setpt_f;
          }
     else {
          right_vat.cook_tmp_setpt_f = new_cook_tmp_setpt_f;
          sys3.right_vat_cook_tmp_setpt_f = new_cook_tmp_setpt_f;
          }

     //  Now update the "dedicated" settings
     if ( this_side == &left_side )
          {
          left_side.tmr_mode = TM_DEDICATED;
          sys3.left_side_tmr_mode = TM_DEDICATED;
          left_side.dedicated_prod_btn_idx = prod_btn_idx;
          sys3.left_side_dedicated_prod_btn_idx = prod_btn_idx;

          //  If full-vat and opposite side is dedicated with an incompatible
          //   product, then change other side to this product as well.
          if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (sys3.right_side_tmr_mode == TM_DEDICATED) )
               {
               otherSideProdIdx = sys3.buttonToProductIdx[sys3.right_side_dedicated_prod_btn_idx];

#ifdef COOK_INTERVALS_SUPPORTED
               if ( setpts_dont_match(prod[otherSideProdIdx].intvl[0].oil_tmp_setpt_f,new_cook_tmp_setpt_f) )
#else
               if ( setpts_dont_match(prod[otherSideProdIdx].oil_tmp_setpt_f,new_cook_tmp_setpt_f) )
#endif
                    {
                    right_side.dedicated_prod_btn_idx = prod_btn_idx;
                    sys3.right_side_dedicated_prod_btn_idx = prod_btn_idx;
                    }
               }
          //  Else if full-vat and right side is NOT in dedicated mode, then update the
          //  right side dedicated product number (btn).  We sometimes consult this product
          //  to determine new vat setpoint if we've updated the setpoints due to changing
          //  between gas and elec, or changing between US and Non-US setpoints, etc.
          else if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (sys3.right_side_tmr_mode == TM_MULTI) )
               {
               right_side.dedicated_prod_btn_idx = prod_btn_idx;
               sys3.right_side_dedicated_prod_btn_idx = prod_btn_idx;
               }
          }
     else if ( this_side == &right_side )
          {
          right_side.tmr_mode = TM_DEDICATED;
          sys3.right_side_tmr_mode = TM_DEDICATED;
          right_side.dedicated_prod_btn_idx = prod_btn_idx;
          sys3.right_side_dedicated_prod_btn_idx = prod_btn_idx;

          //  If full-vat and opposite side is dedicated with an incompatible
          //   product, then change other side to this product as well.
          if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (sys3.left_side_tmr_mode == TM_DEDICATED) )
               {
               otherSideProdIdx = sys3.buttonToProductIdx[sys3.left_side_dedicated_prod_btn_idx];

#ifdef COOK_INTERVALS_SUPPORTED
               if ( setpts_dont_match(prod[otherSideProdIdx].intvl[0].oil_tmp_setpt_f,new_cook_tmp_setpt_f) )
#else
               if ( setpts_dont_match(prod[otherSideProdIdx].oil_tmp_setpt_f,new_cook_tmp_setpt_f) )
#endif
                    {
                    left_side.dedicated_prod_btn_idx = prod_btn_idx;
                    sys3.left_side_dedicated_prod_btn_idx = prod_btn_idx;
                    }
               }
          }

     //  Note for LonWorks that we just changed a "Vat Config" item
     sys_record_vat_config_item_changed = TRUE;
     finish_sys3_edit_and_save( 0 );          
     }

//---------------------------------------------------------------------------------------
//  c m _ s e t _ m u l t i _ m o d e
// 
//---------------------------------------------------------------------------------------
void cm_set_multi_mode( cook_group_type *this_side )
     {
     //  First, update the value in the left_vat/right_vat data structure
     (*this_side).tmr_mode = TM_MULTI;
     //  Now update the permanent copy in the Sys record (saved to eeprom)
     if ( this_side == &left_side )
          sys3.left_side_tmr_mode = TM_MULTI;
     else sys3.right_side_tmr_mode = TM_MULTI;

     //  Note for LonWorks that we just changed a "Vat Config" item
     sys_record_vat_config_item_changed = TRUE;
     finish_sys3_edit_and_save( 0 );          
     }

// --------------------------------------------------------------------------------------
//  c m _ v a l i d a t e _ d e d i c a t e d _ p r o d s _ i n f o
//
//  This routine reviews, validates, and corrects, if necessary, all of the dedicated
//  vat timers -- i.e. vats operating in dedicated mode.  This routine would be
//  appropriate to call anytime we exit product programming mode, probably at each hard
//  power up, and maybe even at each soft power up.  Also, any changes to product settings
//  or the assign array via the LonWorks communications system would also require a call
//  to this routine.
//
//  However, it shouldn't be necessary to call this routine all the time, as only changes
//  to the product settings or product button assignment array, or some kind of RAM fade,
//  etc., can alter the data that we already have for the vat.
//
//  Vats are dedicated to product *buttons*, not dedicated to products directly.  So this
//  routine checks to make sure that the dedicated button does have an assigned product,
//  then assures that the vat temperature is set correctly to match that product, and -- 
//  if this is a full vat -- that the other side of the control is likewise compatible
//  with this side.  If the dedicated product button no longer has a product assigned
//  to it, then the vat is reset to normal "Multi" (non-dedicated) mode, retaining the
//  same setpoint temperature as before.
// --------------------------------------------------------------------------------------
void cm_validate_dedicated_prods_info( void )
     {
     uint8_t prod_index;
     
     //  NOTE: The "RAM" copies (left_side.xxx, left_vat.xxx) of the dedicated info
     //  variables are continually copied from the sys.xxx variables to the left_side.xxx
     //  variables by the do_fryer_mode_ctrl() routine.  As long as we take care of the
     //  sys.xxx validations here, the rest will follow automatically.

     //  --- LEFT SIDE ---
     if ( sys3.left_side_tmr_mode == TM_DEDICATED ) 
          {
          prod_index = sys3.buttonToProductIdx[ sys3.left_side_dedicated_prod_btn_idx ];

          //  Does dedicated button have a valid product assigned?...
          if ( prod_index > MAX_PROD_INDEX )
               {
               //  No product assigned -- change to multi mode...
               cm_set_multi_mode( &left_side );
               }
          //  Product looks good -- make sure vat temperature matches prod temperature
          else if ( sys1.fryer_type & ft_SPLIT_VAT )
               {    //  SPLIT VAT -- left side timers belong to left vat
#ifdef COOK_INTERVALS_SUPPORTED
               // Check left vat's set point against product's first interval set point.
               if ( sys3.left_vat_cook_tmp_setpt_f != prod[prod_index].intvl[0].oil_tmp_setpt_f )
#else
               if ( sys3.left_vat_cook_tmp_setpt_f != prod[prod_index].oil_tmp_setpt_f )
#endif
                    {
                    //  Setpoint changed? Simply re-dedicate to get things back in order.
                    cm_set_dedicated_mode( &left_side, sys3.left_side_dedicated_prod_btn_idx );
                    }
               }
          else {    //  FULL VAT -- left side timers belong to right vat
#ifdef COOK_INTERVALS_SUPPORTED
               // Check right vat's set point against product's first interval set point.
               if ( sys3.right_vat_cook_tmp_setpt_f != prod[prod_index].intvl[0].oil_tmp_setpt_f )
#else
               if ( sys3.right_vat_cook_tmp_setpt_f != prod[prod_index].oil_tmp_setpt_f )
#endif
                    {
                    //  Setpoint changed? Simply re-dedicate to get things back in order.
                    //  On full vat, this will also assure right side compatible with left.
                    cm_set_dedicated_mode( &left_side, sys3.left_side_dedicated_prod_btn_idx );
                    }
               }
          }
     
     //  --- RIGHT SIDE ---
     if ( sys3.right_side_tmr_mode == TM_DEDICATED ) 
          {
          prod_index = sys3.buttonToProductIdx[ sys3.right_side_dedicated_prod_btn_idx ];
          //  Does dedicated button have a valid product assigned?...
          if ( prod_index > MAX_PROD_INDEX )
               {
               //  No product assigned -- change to multi mode...
               cm_set_multi_mode( &right_side );
               }
          //  Product looks good -- make sure vat temperature matches prod temperature
          //  (Note: right-side timers always belong to right vat, regardless split or full)
#ifdef COOK_INTERVALS_SUPPORTED
          // Compare right vat against product's interval 1 temperature set point.
          else if ( sys3.right_vat_cook_tmp_setpt_f != prod[prod_index].intvl[0].oil_tmp_setpt_f )
#else
          else if ( sys3.right_vat_cook_tmp_setpt_f != prod[prod_index].oil_tmp_setpt_f )
#endif
               {
               //  Setpoint changed? Simply re-dedicate to get things back in order.
               cm_set_dedicated_mode( &right_side, sys3.right_side_dedicated_prod_btn_idx );
               }
          }
     
     //  Go ahead and update RAM variables now, rather than wait for next do_fryer_mode_ctrl()
     left_side.tmr_mode = sys3.left_side_tmr_mode;
     left_side.dedicated_prod_btn_idx = sys3.left_side_dedicated_prod_btn_idx;

     right_side.tmr_mode = sys3.right_side_tmr_mode;
     right_side.dedicated_prod_btn_idx = sys3.right_side_dedicated_prod_btn_idx;
     
     left_vat.cook_tmp_setpt_f = sys3.left_vat_cook_tmp_setpt_f;
     right_vat.cook_tmp_setpt_f = sys3.right_vat_cook_tmp_setpt_f;

     }



// --------------------------------------------------------------------------------------
//  c m _ s u m m a r i z e _ c o o k i n g _ s t a t u s _ e a c h _ s i d e _ e a c h _ v a t
//
//       >  CALLED EVERY PASS THROUGH MAIN -- WHETHER IN COOK MODE OR NOT  <
//
//  This routine summarizes for each vat whether any cook cycles are in progress,
//  and summarizes globally whether any cook alarms or eoc's, or quality tmr eocs
//  are currently in progress.  This routine is called every pass through main loop
//  (except if Mfg mode...), so that the status flags below can be referrenced at 
//  any time, without checking to see if the vat is in Cook or Melt mode, etc.
//
//  This routine also monitors the "need load anticipation heat" requirements for 
//  each cook cycle and each vat.
//
//  ALSO: When a particular vat is NOT in Cook_mode, this routine will force its
//  cook state variables to the NOT_COOKING state, and will for the xxx_side.cooking_cnt
//  to 0.  This assures that we can check the cooking states and cooking_cnt variables
//  *at any time* and see if a particular timer is cooking, without having to first
//  confirm that the vat itself is in cook mode.
// --------------------------------------------------------------------------------------

void cm_summarize_cooking_status_each_side_each_vat( void )
     {
     //  V a t   P t r s
     //  If Split-vat mode, left side timers belong to left vat.
     //  If Full-vat mode, left side timers belong to right vat. 
     if ( sys1.fryer_type & ft_SPLIT_VAT )
          left_side.vat_ptr = &left_vat;
     else left_side.vat_ptr = &right_vat;
     //  Right side timers ALWAYS belong to right vat, whether Split or Full mode.
     right_side.vat_ptr = &right_vat;

     //  S u m m a r i z e   L e f t   S i d e / R i g h t   S i d e   T i m e r s
     left_side.any_alarm_or_eoc_right_now = FALSE;
     right_side.any_alarm_or_eoc_right_now = FALSE;

     left_side.cooking_cnt = 0;
     right_side.cooking_cnt = 0;

     left_side.quality_tmr_cnt = 0;
     right_side.quality_tmr_cnt = 0;

     left_side.load_anticip_heat_required = FALSE;
     right_side.load_anticip_heat_required = FALSE;

     //  Left Side Timers: Is the associated vat in COOK MODE?    
     if ( (*(left_side.vat_ptr)).fryer_mode == fm_COOK_MODE )
          {
          //  Check left side "Timer 1"
          if ( left_side.cook_tmr[0].cook_state == CS_COOKING )
               {
               //  This timer IS cooking right now
               left_side.cooking_cnt++;
               if ( (left_side.cook_tmr[0].cook_substate == CS_COOKING_COOK_EOC)
                              || (left_side.cook_tmr[0].alarm_active) )
                    left_side.any_alarm_or_eoc_right_now = TRUE;
               if ( (left_side.cook_tmr[0].cooking_clk_16hz_real_time) >> 4
                         < prod[left_side.cook_tmr[0].prod_idx].load_anticip_secs )
                    left_side.load_anticip_heat_required = TRUE;
               }
          else {
               //  This timer is NOT cooking right now
               if ( left_side.cook_tmr[0].quality_tmr_state != QT_NOT_IN_USE )
                    left_side.quality_tmr_cnt++;
               if ( left_side.cook_tmr[0].quality_tmr_state == QT_EOC )
                    left_side.any_alarm_or_eoc_right_now = TRUE;
               }
          //  Check left side "Timer 2"
          if ( left_side.cook_tmr[1].cook_state == CS_COOKING )
               {
               //  This timer IS cooking right now
               left_side.cooking_cnt++;
               if ( (left_side.cook_tmr[1].cook_substate == CS_COOKING_COOK_EOC)
                              || (left_side.cook_tmr[1].alarm_active) )
                    left_side.any_alarm_or_eoc_right_now = TRUE;
               if ( (left_side.cook_tmr[1].cooking_clk_16hz_real_time) >> 4
                         < prod[left_side.cook_tmr[1].prod_idx].load_anticip_secs )
                    left_side.load_anticip_heat_required = TRUE;
               }
          else {
               //  This timer is NOT cooking right now
               if ( left_side.cook_tmr[1].quality_tmr_state != QT_NOT_IN_USE )
                    left_side.quality_tmr_cnt++;
               if ( left_side.cook_tmr[1].quality_tmr_state == QT_EOC )
                    left_side.any_alarm_or_eoc_right_now = TRUE;
               }
          }
     //  Else this vat is NOT even in Cook Mode (maybe Melt or Idle, etc.)
     //  Make sure cook states and cooking_cnt variables show NOT cooking...
     else {
          left_side.cook_tmr[0].cook_state = CS_NOT_COOKING;
          left_side.cook_tmr[1].cook_state = CS_NOT_COOKING;
          left_side.cook_tmr[0].tmr_btn_activated = FALSE;
          left_side.cook_tmr[1].tmr_btn_activated = FALSE;
          }


     //  Right Side Timers: Is the associated vat in COOK MODE?    
     if ( right_vat.fryer_mode == fm_COOK_MODE )
          {
          //  Check right side "Timer 1"
          if ( right_side.cook_tmr[0].cook_state == CS_COOKING )
               {
               //  This timer IS cooking right now
               right_side.cooking_cnt++;
               if ( (right_side.cook_tmr[0].cook_substate == CS_COOKING_COOK_EOC)
                              || (right_side.cook_tmr[0].alarm_active) )
                    right_side.any_alarm_or_eoc_right_now = TRUE;
               if ( (right_side.cook_tmr[0].cooking_clk_16hz_real_time) >> 4
                         < prod[right_side.cook_tmr[0].prod_idx].load_anticip_secs )
                    right_side.load_anticip_heat_required = TRUE;
               }
          else {
               //  This timer is NOT cooking right now
               if ( right_side.cook_tmr[0].quality_tmr_state != QT_NOT_IN_USE )
                    right_side.quality_tmr_cnt++;
               if ( right_side.cook_tmr[0].quality_tmr_state == QT_EOC )
                    right_side.any_alarm_or_eoc_right_now = TRUE;
               }
          //  Check right side "Timer 2"
          if ( right_side.cook_tmr[1].cook_state == CS_COOKING )
               {
               //  This timer IS cooking right now
               right_side.cooking_cnt++;
               if ( (right_side.cook_tmr[1].cook_substate == CS_COOKING_COOK_EOC)
                              || (right_side.cook_tmr[1].alarm_active) )
                    right_side.any_alarm_or_eoc_right_now = TRUE;
               if ( (right_side.cook_tmr[1].cooking_clk_16hz_real_time) >> 4
                         < prod[right_side.cook_tmr[1].prod_idx].load_anticip_secs )
                    right_side.load_anticip_heat_required = TRUE;
               }
          else {
               //  This timer is NOT cooking right now
               if ( right_side.cook_tmr[1].quality_tmr_state != QT_NOT_IN_USE )
                    right_side.quality_tmr_cnt++;
               if ( right_side.cook_tmr[1].quality_tmr_state == QT_EOC )
                    right_side.any_alarm_or_eoc_right_now = TRUE;
               }
          }
     //  Else this vat is NOT even in Cook Mode (maybe Melt or Idle, etc.)
     //  Make sure cook states and cooking_cnt variables show NOT cooking...
     else {
          right_side.cook_tmr[0].cook_state = CS_NOT_COOKING;
          right_side.cook_tmr[1].cook_state = CS_NOT_COOKING;
          right_side.cook_tmr[0].tmr_btn_activated = FALSE;
          right_side.cook_tmr[1].tmr_btn_activated = FALSE;
          }

     //  S u m m a r i z e   f o r   L e f t   V a t   /   R i g h t   V a t
     //  Now summarize cooking status/counts for each vat
     cm_any_alarm_or_eoc_right_now = left_side.any_alarm_or_eoc_right_now 
                                        || right_side.any_alarm_or_eoc_right_now;

     if ( sys1.fryer_type & ft_SPLIT_VAT )
          {
          //  Left vat gets left_side timers; right vat gets right side timers.
          left_vat.cooking_cnt = left_side.cooking_cnt;
          left_vat.hc_load_anticip_heat_required = left_side.load_anticip_heat_required;
          right_vat.cooking_cnt = right_side.cooking_cnt;
          right_vat.hc_load_anticip_heat_required = right_side.load_anticip_heat_required;
          }
     else {
          //  Full Vat Mode: right_vat gets both sets of timers, left vat disabled
          left_vat.cooking_cnt = 0;
          left_vat.hc_load_anticip_heat_required = FALSE;
          right_vat.cooking_cnt = left_side.cooking_cnt + right_side.cooking_cnt;
          right_vat.hc_load_anticip_heat_required = 
               left_side.load_anticip_heat_required || right_side.load_anticip_heat_required;
          }

     if ( left_vat.cooking_cnt > 0 )
          left_vat.cooking_right_now = TRUE;
     else left_vat.cooking_right_now = FALSE;

     if ( right_vat.cooking_cnt > 0 )
          right_vat.cooking_right_now = TRUE;
     else right_vat.cooking_right_now = FALSE;

     
     }




/*------------------------------------------------------------------------------------------------------------------
 *  p u _ i n i t 2 _ v a l i d a t e _ c o o k _ s t a t e _ c t r l 
 *
 *  This routine performs power-up initialization/validationof the cooking states control system.
 *  This routine is called from the "pwr up init fryer-mode" routines, not from Main.
 *
 *  N O T E :  The purpose of this routine is to validate the cooking state data that *MAY* have survived in the
 *  capacitor-backed-up RAM -- in the event that we want to resume a cook cycle through a power down.
 *  THIS ROUTINE DOES NOT DECIDE TO RESUME COOKING!  It may, however, decide to "cancel" cooking if it looks
 *  like any of the data is trashed.  For example, if the product number is bad, we don't really want to trust
 *  *any* of the data in the cook state variables -- even if it happens to look like we are in a valid cooking
 *  state.
 *
 *  BOTTOM LINE: If any data looks bad, we'll reset all of it.  So if pwr up intro decides temperature is
 *  warm enough to "resume" cooking mode, we'll resume with no timers running, valid product selected, etc.
 *------------------------------------------------------------------------------------------------------------------ */
void pu_init2_validate_cook_state_ctrl( void )

     {
     //  This routine is called at power up, after Sys and Prod records have been loaded!
	  uint8_t  temp_byte;

     //  E A C H   P W R   U P : 
     cm_prod_select_pending = FALSE;
     cm_select_pending_tmr_16hz = 0;
     cm_prod_select_pending_prod_idx = 0;

     left_vat.ready_status_code = RSC_INIT;
     if ( sys1.fryer_type & ft_SPLIT_VAT )
          left_side.vat_ptr = &left_vat;
     else left_side.vat_ptr = &right_vat;

     right_vat.ready_status_code = RSC_INIT;
     right_side.vat_ptr = &right_vat;
          
     //  C o o k   V a r i a b l e s   V a l i d a t i o n :   N e e d   t o   r e s e t ?
     //  If ANYTHING is messed up, reset it all.  Force selection of default product & setpoint.
     
     temp_byte = FALSE;       //  We'll use temp_byte to track whether we need a reset or not

     if ( (left_side.tmr_mode > TM_MAX_VALUE) || (right_side.tmr_mode > TM_MAX_VALUE)
               || (left_side.dedicated_prod_btn_idx > MAX_PROD_BTN_NUM)
               || (right_side.dedicated_prod_btn_idx > MAX_PROD_BTN_NUM) )
          temp_byte = TRUE;

     //  Check cook_tmr[0] (Timer1) and cook_tmr[1] (Timer2) on each side
     if ( (left_side.cook_tmr[0].cook_state > CS_MAX_VALUE)
               || (left_side.cook_tmr[0].prod_idx > MAX_PROD_INDEX)
               || (left_side.cook_tmr[0].quality_tmr_state > QT_MAX_VALUE)
               || (left_side.cook_tmr[0].quality_tmr_prod_num > MAX_PROD_INDEX)  )
          temp_byte = TRUE;

     if ( (left_side.cook_tmr[1].cook_state > CS_MAX_VALUE)
               || (left_side.cook_tmr[1].prod_idx > MAX_PROD_INDEX)
               || (left_side.cook_tmr[1].quality_tmr_state > QT_MAX_VALUE)
               || (left_side.cook_tmr[1].quality_tmr_prod_num > MAX_PROD_INDEX)  )
          temp_byte = TRUE;

     if ( (right_side.cook_tmr[0].cook_state > CS_MAX_VALUE)
               || (right_side.cook_tmr[0].prod_idx > MAX_PROD_INDEX)
               || (right_side.cook_tmr[0].quality_tmr_state > QT_MAX_VALUE)
               || (right_side.cook_tmr[0].quality_tmr_prod_num > MAX_PROD_INDEX)  )
          temp_byte = TRUE;

     if ( (right_side.cook_tmr[1].cook_state > CS_MAX_VALUE)
               || (right_side.cook_tmr[1].prod_idx > MAX_PROD_INDEX)
               || (right_side.cook_tmr[1].quality_tmr_state > QT_MAX_VALUE)
               || (right_side.cook_tmr[1].quality_tmr_prod_num > MAX_PROD_INDEX)  )
          temp_byte = TRUE;

     //  If we found any problems above, reset *all* the cook state variables (including Quality Timers)
     if ( temp_byte )
          {
          //  Tally another cook ram fade 
          rt_cook_ram_fade_cnt = 1;

          //  Any problem found ==> Reset *everything* in cook mode...
          reset_cook_state_ctrl( &left_side, RESET_Q_TMRS );
          reset_cook_state_ctrl( &right_side, RESET_Q_TMRS );
          }

     //  Else if we are preserving Cook State variables:
     //  If any Quality Timers are more than 30 minutes past EOC, simply discard them.
     //  NOTE: This really only works on "stays live" controllers.
     else {
          //  Left Side: Discard old Quality Timers...
          if ( left_side.cook_tmr[0].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               {
               left_side.cook_tmr[0].quality_tmr_state = QT_NOT_IN_USE;
               left_side.cook_tmr[0].quality_tmr_substate = 0;
               }
          if ( left_side.cook_tmr[1].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               {
               left_side.cook_tmr[1].quality_tmr_state = QT_NOT_IN_USE;
               left_side.cook_tmr[1].quality_tmr_substate = 0;
               }
          //  Right Side: Discard old Quality Timers...
          if ( right_side.cook_tmr[0].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               {
               right_side.cook_tmr[0].quality_tmr_state = QT_NOT_IN_USE;
               right_side.cook_tmr[0].quality_tmr_substate = 0;
               }
          if ( right_side.cook_tmr[1].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               {
               right_side.cook_tmr[1].quality_tmr_state = QT_NOT_IN_USE;
               right_side.cook_tmr[1].quality_tmr_substate = 0;
               }
          }

     //  Validate our "dedicated product" settings
     cm_validate_dedicated_prods_info();
     
     }



/*-----------------------------------------------------------------------------------------------------------------
 *  r e s e t _ c o o k _ s t a t e _ c t r l 
 *
 *  This routine performs initialization of the cooking states control system, typically when the cook state data
 *  was found to be messed up at power up, or when we have been in some other mode (ie melt, filter, etc.) and then
 *  transition into cooking mode.
 *
 *  NOTE: This routine DOES NOT support any kind of timing resume.  
 *        All cook timers and quality timers are specifically reset (canceled) by this routine.
 *
 *  If "last chosen product" is valid, its value will be retained; else it will be reset to default product.
 *
 *----------------------------------------------------------------------------------------------------------------- */
void reset_cook_state_ctrl( cook_group_type *this_side,
                              uint8_t keep_quality_tmrs )     //  TRUE: keep the quality timers, if valid
                                                           //  FALSE: specifically reset the quality timers
     {
     //  V a l i d a t e   S e l e c t e d   P r o d u c t s
     //  Validate the cook products selected on each side.  If current product numbers are valid,
     //  we will leave them as is -- effectively reselecting the same products we had last time.
     //  If *either* product number is invalid, we will reset *both* to first product on each side.

     if ( (*this_side).tmr_mode > TM_MAX_VALUE )
          (*this_side).tmr_mode = TM_MULTI;          

     //  reset cook states to "not cooking"
     //  "Timer 1"
     (*this_side).cook_tmr[0].cook_state = CS_NOT_COOKING;
     (*this_side).cook_tmr[0].cook_substate = 0;

     if ( (*this_side).cook_tmr[0].prod_idx > MAX_PROD_INDEX )
          (*this_side).cook_tmr[0].prod_idx = 0;
          
     if ( (keep_quality_tmrs == FALSE) 
               || ((*this_side).cook_tmr[0].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               || ((*this_side).cook_tmr[0].quality_tmr_state > QT_MAX_VALUE) 
               || ((*this_side).cook_tmr[0].quality_tmr_prod_num > MAX_PROD_INDEX))
          {
          (*this_side).cook_tmr[0].quality_tmr_state = QT_NOT_IN_USE;
          (*this_side).cook_tmr[0].quality_tmr_substate = 0;
          (*this_side).cook_tmr[0].quality_tmr_prod_num = 0;
          }

     //  "Timer 2"
     (*this_side).cook_tmr[1].cook_state = CS_NOT_COOKING;
     (*this_side).cook_tmr[1].cook_substate = 0;

     if ( (*this_side).cook_tmr[1].prod_idx > MAX_PROD_INDEX )
          (*this_side).cook_tmr[1].prod_idx = 0;
          
     if ( (keep_quality_tmrs == FALSE) 
               || ((*this_side).cook_tmr[1].quality_tmr_secs <= QT_NEG_DISCARD_SECS )
               || ((*this_side).cook_tmr[1].quality_tmr_state > QT_MAX_VALUE) 
               || ((*this_side).cook_tmr[1].quality_tmr_prod_num > MAX_PROD_INDEX))
          {
          (*this_side).cook_tmr[1].quality_tmr_state = QT_NOT_IN_USE;
          (*this_side).cook_tmr[1].quality_tmr_substate = 0;
          (*this_side).cook_tmr[1].quality_tmr_prod_num = 0;
          }

     }


/*-----------------------------------------------------------------------------------------------------------------
 *  c m _ r e s e t _ a l l _ q u a l i t y _ t m r s
 *
 *----------------------------------------------------------------------------------------------------------------- */

/*  Never referenced.  cjv.
static void cm_reset_all_quality_tmrs( void )
     {
     left_side.cook_tmr[0].quality_tmr_state = QT_NOT_IN_USE;
     left_side.cook_tmr[0].quality_tmr_substate = 0;

     left_side.cook_tmr[1].quality_tmr_state = QT_NOT_IN_USE;
     left_side.cook_tmr[1].quality_tmr_substate = 0;

     right_side.cook_tmr[0].quality_tmr_state = QT_NOT_IN_USE;
     right_side.cook_tmr[0].quality_tmr_substate = 0;

     right_side.cook_tmr[1].quality_tmr_state = QT_NOT_IN_USE;
     right_side.cook_tmr[1].quality_tmr_substate = 0;
     }
*/

/*-----------------------------------------------------------------------------------------------------------
 *  c a l c d _ l c _ t i c k s _ p e r _ s e c ( load_comp, deg_below_lc_ref )
 *
 *  This function returns the appropriate load comp adjusted "ticks per second" for the load comp setting
 *  and the "degrees below load comp reference" value passed here.
 *
 *----------------------------------------------------------------------------------------------------------- */

static int16_t calcd_lc_ticks_per_sec( const uint8_t load_comp, const int16_t deg_below_lc_ref )
     {
  	  //year_month_date_t temp_ymd;
     int16_t          TempInt16;

	  //  Multiply "degrees under reference" by Load Comp setting (0..20), then divide by 10
     //  Pot tmp above lc_ref gives us negative adj value (smaller ticks value, clock runs fast).
     //  Pot tmp below lc_ref gives us positive adj value (bigger ticks value, clock runs slow).
     TempInt16 =  (deg_below_lc_ref * load_comp) / 10; 

     //  Clip to range -50 to +100  (at most, cut time in half to 50/100, or double to 200/100)
     if ( TempInt16 < -50 )         TempInt16 = -50;
     else if ( TempInt16 > 100 )    TempInt16 = 100;

     //  Now add the adjustment value to the nominal value of 100/100ths.
     //  (If actual tmp is below reference tmp, we'll be setting ticks_per_second > 100...)
     return( 100 + TempInt16 );
     }



//---------------------------------------------------------------------------------------
//  u p d a t e _ r e a d y _ s t a t u s _ c o d e s _ 1 h z
//---------------------------------------------------------------------------------------
static void update_ready_status_codes_1hz( vat_data_type *this_vat )
     { 
     uint8_t b;        //  "b" indexes product buttons (buttons #1 to #10 indexed 0..9)
      
     //  Each time we reset the Ready status (entry to cook mode, etc.) we'll
     //  max out the "seconds since ready" timer for each product.
     if ( (*this_vat).ready_status_code == RSC_INIT )
          {
          for ( b = 0; b <= MAX_PROD_BTN_NUM; b++ )
               (*this_vat).secs_since_ready_for_btn[b] = 0xFF;
          }

     //  G l o b a l   " R e a d y "   s t a t u s
     //  How does actual oil tmp compare to current setpt?

     //  Tmp is below the lower limit of the ready range
     if ( (*this_vat).oil_tmp_f < (((*this_vat).cook_tmp_setpt_f) - READY_RANGE_BELOW_F) )
          (*this_vat).ready_status_code = RSC_BELOW_READY;

     //  Else tmp is above upper limit of the ready range
     else if ( (*this_vat).oil_tmp_f > (((*this_vat).cook_tmp_setpt_f) + READY_RANGE_ABOVE_F) )
          (*this_vat).ready_status_code = RSC_ABOVE_READY;

     //  Else must actually be IN the ready range!
     else (*this_vat).ready_status_code = RSC_READY;


     //  O n c e   E a c h   S e c o n d  --  " S e c o n d s   s i n c e   R e a d y "
     //  Update the "Seconds since ready" variables for each product button.
     for ( b = 0; b <= MAX_PROD_BTN_NUM; b++ )
          {
          uint8_t p;   //  Product index
          
          p = sys3.buttonToProductIdx[b];
          
          if ( p > MAX_PROD_INDEX )
               {
               //  No product assigned to this button -- force dummy value
               (*this_vat).secs_since_ready_for_btn[b] = 0xFF;
               }
          else {
               //  Else look up the prod assigned to this button, get setpt tmp, evaluate
               int16_t prod_setpt_tmp_f;
     
#ifdef COOK_INTERVALS_SUPPORTED
               // Get product's interval 1 set point.
               prod_setpt_tmp_f = prod[p].intvl[0].oil_tmp_setpt_f;
#else
               prod_setpt_tmp_f = prod[p].oil_tmp_setpt_f;
#endif

               //  If present temp is IN ready range for prod[i] (assigned to btn b), 
               //  keep its "seconds since ready" held at 0.
               if ( ((*this_vat).oil_tmp_f >= (prod_setpt_tmp_f - READY_RANGE_BELOW_F))
                 && ((*this_vat).oil_tmp_f <= (prod_setpt_tmp_f + READY_RANGE_ABOVE_F)) )
                    {
                    (*this_vat).secs_since_ready_for_btn[b] = 0;
                    }
               
               //  Else add another second to the accumulating "seconds since ready" clock
               else if ( (*this_vat).secs_since_ready_for_btn[b] < 0xFF )
                    {
                    (*this_vat).secs_since_ready_for_btn[b]++;
                    }
               }
          }

     }



//  Forward declarations needed below...
static void do_not_cooking_state( cook_group_type *this_side, uint8_t tmr_num );
static void do_cooking_state( cook_group_type *this_side, uint8_t tmr_num );


/*-----------------------------------------------------------------------------------------------------------
 *  c m _ s t a r t _ c o o k _ c y c l e ( this_side, tmr_num, prod_idx )
 *
 *  This routine is called from the cook-mode user-io routine to ask that we begin cooking the indicated
 *  product.  This routine will start the cook cycle by changing the xxx_cook_state to "COOKING", and 
 *  managing other related activities as well.
 *
 *  Note: The init code for the "COOKING" state will actually take care of loading up the timer and 
 *  starting it running, etc.
 *
 *-------------------------------------------------------------------------------------------------------- */
void cm_start_cook_cycle( cook_group_type *this_side, uint8_t tmr_num, uint8_t prod_btn_num, uint8_t prod_idx )
{
    static uint8_t  tmr_posn;        //  Convert to posn 0..3: LTmr1 = 0, LTmr2 = 1, RTmr1 = 2, RTmr2 = 3
    uint8_t i;

    cook_tmr_ptr = &((*this_side).cook_tmr[tmr_num]);  // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2

    if ( this_side == &left_side )   //  tmr_posn used for logging "Last Load" data
    {
        cm_cook_side = LEFT_SIDE;
        tmr_posn = 0 + tmr_num;       //  LeftTmr1 = 0, LeftTmr2 = 1
    }
    else
    {
        cm_cook_side = RIGHT_SIDE;
        tmr_posn = 2 + tmr_num;       //  RightTmr1 = 2, RightTmr2 = 3
    }

    //  Switch over to the COOKING state.  The init code in the "do_xxx_cooking_state()"
    //  routine will take care of loading up the cooking timer and starting it, etc.
    (*cook_tmr_ptr).prod_btn_num = prod_btn_num;  // (Need to know btn num for stats cook cycle cnts)
    (*cook_tmr_ptr).prod_idx = prod_idx;
    (*cook_tmr_ptr).cook_state = CS_COOKING;
    (*cook_tmr_ptr).cook_substate = 0;

    // NOTE: For the COOK_INTERVALS_SUPPORTED variables:
    // Interval index and pointer is set in the do_cooking_state init area (cook_substate = 0).

    //  Restart the "new cook" clock (used for load anticipation, last load elapsed time)
    (*cook_tmr_ptr).cooking_clk_16hz_real_time = 0;

    //  Cancel any hold timing that was in progress (might already be "not in use"...)
    (*cook_tmr_ptr).quality_tmr_state = QT_NOT_IN_USE;
    (*cook_tmr_ptr).quality_tmr_substate = 0;

    //  F i l t e r   c y c l e s
    //  Accrue filter use at the start of the cook cycle.  If we later cancel early or change to
    //  a different product, we will remove these counts from the filter usage accumulators.
#ifdef COOK_INTERVALS_SUPPORTED
    if ( prod[prod_idx].intvl[0].secs > 0 )
#else
    if ( prod[prod_idx].cook_secs > 0 )
#endif
    {
        cook_start_add_to_filter_use( (prod[prod_idx].product_flags & PRODUCT_FLAG_AIF_DISABLE), (*this_side).vat_ptr );
    }

    //  L a s t   L o a d   S t a t s
    //  Update "most recent" cook index for overall, and for left or right side.
    rt_last_load_overall_index = tmr_posn;       //  0, 1, 2, 3
    if ( this_side == &left_side )
    {
        rt_last_load_left_index = tmr_posn;
    }
    else
    {
        rt_last_load_right_index = tmr_posn;
    }

    //  Date/Time started
    rt_last_load[tmr_posn].started_cdate = tod_cdate;
    rt_last_load[tmr_posn].started_ctime = tod_ctime;
    //  Note what product.  Also do this if we change products during cooking.
    rt_last_load[tmr_posn].prod_idx = prod_idx;
    rt_last_load[tmr_posn].btn_num = prod_btn_num;

#ifdef COOK_INTERVALS_SUPPORTED
    // Get product's interval 1 set point.
    rt_last_load[tmr_posn].prog_cook_secs = prod[prod_idx].intvl[0].secs;
#else
    rt_last_load[tmr_posn].prog_cook_secs = prod[prod_idx].cook_secs;
#endif

    //  How long has it been since this product was in Ready Range?
    rt_last_load[tmr_posn].secs_since_ready = (*((*this_side).vat_ptr)).secs_since_ready_for_btn[prod_btn_num];
    //  The heat on seconds will be accumulated by the stats routine!
    rt_last_load[tmr_posn].heat_on_secs = 0;

    //  Avg temp & accumulators
    rt_avg_tmp_accumulator[tmr_posn] = 0;
    rt_avg_tmp_samples[tmr_posn] = 0;

    //  Min/Max tmp tracking
    if ( (*this_side).vat_ptr == &left_vat )
    {
        i = LEFT_TMP;
    }
    else
    {
        i = RIGHT_TMP;
    }

    if ( rtd[i].status == AINP_NORMAL )
    {
        rt_last_load[tmr_posn].min_tmp_f = rtd[i].user_value;
        rt_last_load[tmr_posn].max_tmp_f = rtd[i].user_value;
        rt_last_load[tmr_posn].avg_tmp_f = rtd[i].user_value;
    }
    else
    {
        rt_last_load[tmr_posn].min_tmp_f = 0;   //  This won't capture real min if probe later reads good,
        rt_last_load[tmr_posn].max_tmp_f = 0;   //  but having min=0 indicates bad probe at start...
        rt_last_load[tmr_posn].avg_tmp_f = 0;
    }

    //  Log "Start of Cook Cycle" into the Activity Log
    //  Note:  Added cpu temp in place of a 0 value for the time remaining.
    alog_add_to_activity_log_cook_tmr_event( this_side, log_START_CK,
                                               tmr_num, prod_btn_num, cpu_tmp.user_value );
    /* TT -> capture cook signal */
    if ( this_side == &left_side )
    {
        ck_signal.left_side_signal = COOK_SIGNAL_START;
        ck_signal.left_timer = tmr_num;
        ck_signal.left_prod_num = prod_btn_num;
    }
    else
    {
        ck_signal.right_side_signal = COOK_SIGNAL_START;
        ck_signal.right_timer = tmr_num;
        ck_signal.right_prod_num = prod_btn_num;
    }
     
    //  I n   c a s e   w e   c h a n g e   p r o d u c t s . . .
    //  In case we change this timer to a different product during the first 30 seconds
    //  of the cook cycle, we need to freeze a copy of the "seconds since ready" for
    //  each product that we could change to -- ie all products for *this* basket.

    //  >>> WILL NEED TO FIGURE THIS OUT -- SAVE EACH PROD "SECONDS SINCE READY" FOR EACH TIMER?

    //  C a l l   t h e   S t a t e   M a c h i n e . . .
    //  This makes sure the quality timer and other variables get loaded and start timing right away.
    do_cooking_state( this_side, tmr_num );
}

/*-----------------------------------------------------------------------------------------------------------
 *  c m _ s t o p _ c o o k _ c y c l e ( this_side, tmr_num ) 
 *
 *  This routine is called from the cook-mode user-io routine to ask that we STOP the indicated cook cycle --
 *  typically because the user has acknowledged the End-of-cycle alarm.  Note, however, that this routine can
 *  be called to stop (cancel) a cook cycle at any point during the countdown -- not just at eoc. 
 *
 *  This routine will take care of changing the cook state to "NOT COOKING", and will update statistics and
 *  start the quality timer, if appropriate.
 *----------------------------------------------------------------------------------------------------------- */
void cm_stop_cook_cycle( cook_group_type *this_side, uint8_t tmr_num )
     {
     uint8_t  stop_code;         // 'a' = first 30 sec, 'b' = past 30, but > 30 rem, etc
     static uint8_t  tmr_posn;   //  Convert to posn 0..3: LTmr1 = 0, LTmr2 = 1, RTmr1 = 2, RTmr2 = 3
     uint8_t  left_right_vat;    //  'L' or 'R' for VAT (not left, right side)

     cook_tmr_ptr = &((*this_side).cook_tmr[tmr_num]);   // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
     prod_ptr = &prod[ (*cook_tmr_ptr).prod_idx ];

     if ( this_side == &left_side )     //  tmr_posn used for logging "Last Load" data
          tmr_posn = 0 + tmr_num;       //  LeftTmr1 = 0, LeftTmr2 = 1
     else tmr_posn = 2 + tmr_num;       //  RightTmr1 = 2, RightTmr2 = 3
     
     if ( (*this_side).vat_ptr == &left_vat )
          left_right_vat = 'L';         //  Used for logging cook counts
     else left_right_vat = 'R';
          

     //  Stop the Cook Timer -- 
     (*cook_tmr_ptr).cooking_tmr.status = 0;  
     (*cook_tmr_ptr).cooking_tmr.elapsed_secs = 0;  

     //  Cancel the alarm signal flag anytime we quit cooking.
     (*cook_tmr_ptr).alarm_active = 0;  

     //  Classify how far we got in this cycle...     
     //  Check for "EOC" first, before checking for "cooked < 30 seconds".
     //  Otherwise, very short cook cycles (< 30 sec) that are stopped in EOC would
     //  end up as being stopped in the "just started" phase ('a') instead of "done".
     if ( (*cook_tmr_ptr).cook_substate >= CS_COOKING_COOK_EOC )
          stop_code = 'd';        //  Done
     else if ( (*cook_tmr_ptr).cook_substate <= CS_COOKING_JUST_STARTED )
          stop_code = 'a';        //  First 30 seconds
     else if ( (*cook_tmr_ptr).cook_substate >= CS_COOKING_NEAR_END )
          stop_code = 'c';        //  Last 30 seconds
     else stop_code = 'b';        //  Somewhere in the middle

     //  L a s t   L o a d   I n f o
     //  We have a dedicated "last load" record for each of the four timer positions
#ifdef COOK_INTERVALS_SUPPORTED
     // Get product's interval 1 set point.
     rt_last_load[tmr_posn].prog_cook_secs = (*prod_ptr).intvl[0].secs;
#else
     rt_last_load[tmr_posn].prog_cook_secs = (*prod_ptr).cook_secs;
#endif

     //  Final substate, Elapsed time, Time remaining, Min/Max temperatures
     rt_last_load[tmr_posn].elapsed_real_secs = ((*cook_tmr_ptr).cooking_clk_16hz_real_time + 0x08) >> 4;
     rt_last_load[tmr_posn].cook_substate = (*cook_tmr_ptr).cook_substate;
     if ( rt_last_load[tmr_posn].cook_substate == CS_COOKING_COOK_EOC )
          rt_last_load[tmr_posn].eoc_or_rem_secs = (rt_eoc_clk_16hz[tmr_posn] + 0x08) >> 4;
     else rt_last_load[tmr_posn].eoc_or_rem_secs = (*cook_tmr_ptr).cooking_tmr.secs;

     //  "Heat On" seconds: since it is accumulated independently by the stats routines
     //  using the 50hz rt accumulators, we might be off by a second or two.  If the 
     //  "on" time is 1 second less than the elapsed cook time, we'll round up.
     //  If "on" time is somehow > elapsed cook time, we'll round down.
     if ( rt_last_load[tmr_posn].heat_on_secs >= (rt_last_load[tmr_posn].elapsed_real_secs-1) )
          rt_last_load[tmr_posn].heat_on_secs = rt_last_load[tmr_posn].elapsed_real_secs;

     //  F i l t e r   c y c l e s
     //  We counted filter use on this product as soon as we started it.  If user 
     //  cancelled cooking in the "just started cooking" phase, we DON'T want to
     //  count this cycle -- take counts back out!  Else accrue another "cook end" count.

#ifdef COOK_INTERVALS_SUPPORTED
	 if ( (*prod_ptr).intvl[0].secs != 0 )
#else
	 if ( (*prod_ptr).cook_secs != 0 )
#endif
          {
          if ( stop_code == 'a' )
               {
               remove_from_filter_use( (*prod_ptr).product_flags & PRODUCT_FLAG_AIF_DISABLE, (*this_side).vat_ptr );
               }
          else
               {
               cook_end_add_to_filter_use( (*prod_ptr).product_flags & PRODUCT_FLAG_AIF_DISABLE, (*this_side).vat_ptr );
               }
          }    


     //  C o o k   c y c l e   s t a t i s t i c s :
     //  Daily and Usage cook counts, stop counts, quit_early count, etc.  
     //  Also saves corresponding "Last Load" data into stats2.last_load[x].
     //  NOTE: Cook counts are indexed by prod_BTN_num 0..9, not by prod_idx 0..39!
     st_update_cook_cycle_stats( (*cook_tmr_ptr).prod_btn_num, stop_code, left_right_vat, tmr_posn );

     //  S t a r t   Q u a l i t y   T i m e r ?
     //  If we are at EOC -- or at least close to it -- start the quality timer (if any)
     if ( stop_code >= 'c' )  
          {
          //  Start the Quality Timer (if QT > 0:00)
          if ( (*prod_ptr).quality_secs > 0 )
               {
               //  Start the Quality Timer state machine -- 
               //  the QT_TIMING state "init" code will load the timer, etc.
               (*cook_tmr_ptr).quality_tmr_prod_num = (*cook_tmr_ptr).prod_idx;
               (*cook_tmr_ptr).quality_tmr_state = QT_TIMING;
               (*cook_tmr_ptr).quality_tmr_substate = 0;
               }
          }

     //  Finally, transition to the "NOT COOKING" state.
     (*cook_tmr_ptr).cook_state = CS_NOT_COOKING;
     (*cook_tmr_ptr).cook_substate = 0;

     //  Tell the Activity Log we just stopped this cook cycle.
     //    'a' = just started, 'b' = middle, 'c' = near end, 'd' = eoc.
     alog_add_to_activity_log_cook_tmr_event( this_side, (log_STOP_CK_A + stop_code - 'a'), 
                                            tmr_num, (*cook_tmr_ptr).prod_btn_num, 
                                            rt_last_load[tmr_posn].eoc_or_rem_secs );

     /* TT -> capture cook signal*/
     if ( this_side == &left_side )
     {

    	 ck_signal.left_side_signal = COOK_SIGNAL_STOP_A + stop_code - 'a';
    	 ck_signal.left_timer = tmr_num;
    	 ck_signal.left_prod_num = (*cook_tmr_ptr).prod_btn_num;
     }
     else
     {

    	 ck_signal.right_side_signal = COOK_SIGNAL_STOP_A + stop_code - 'a';
    	 ck_signal.right_timer = tmr_num;
    	 ck_signal.right_prod_num = (*cook_tmr_ptr).prod_btn_num;
     }

     //  Reset the Cook Timer -- used as a utility timer for not-cooking state.
     //  "Not Cooking" mode will start it to time how long in not cooking mode
     //  (i.e. to keep displays blank for first second after cook cycle stopped)
     (*cook_tmr_ptr).cooking_tmr.elapsed_secs = 0;
     (*cook_tmr_ptr).cooking_clk_16hz_real_time = 0;

     //  C a l l   t h e   S t a t e   M a c h i n e . . .
     //  This makes sure the cook timer and other variables get loaded and start timing right away.
     do_not_cooking_state( this_side, tmr_num );     
     }


 //--------------------------------------------------------------------------------------
 //  c m _ c h a n g e _ p r o d _ w h i l e _ c o o k i n g
 //
 //  This routine is called from the cook-mode user-io routine to ask that we change to
 //  a different product for the existing cook cycle.  The elapsed time of the existing
 //  cook cycle will be noted, and the new cycle will be started with that much time
 //  already taken off the clock.
 //--------------------------------------------------------------------------------------
void cm_change_prod_while_cooking( cook_group_type *this_side, uint8_t tmr_num, 
                                        uint8_t new_prod_btn_num, uint8_t new_prod_idx )
     {
     static uint8_t  tmr_posn;   //  Convert to posn 0..3: LTmr1 = 0, LTmr2 = 1, RTmr1 = 2, RTmr2 = 3

     cook_tmr_ptr = &((*this_side).cook_tmr[tmr_num]);   // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
     prod_ptr = &prod[ (*cook_tmr_ptr).prod_idx ];

     if ( this_side == &left_side )     //  tmr_posn used for logging "Last Load" data
          tmr_posn = 0 + tmr_num;       //  LeftTmr1 = 0, LeftTmr2 = 1
     else tmr_posn = 2 + tmr_num;       //  RightTmr1 = 2, RightTmr2 = 3
     
     //  Stop the Cook Timer -- cooking_tmr.elapsed_secs holds elapsed *countdown* seconds
     (*cook_tmr_ptr).cooking_tmr.status = 0;  

     //  Cancel the alarm signal flag
     (*cook_tmr_ptr).alarm_active = 0;  

     //  Filter Cycles
     //  We counted filter use on this product as soon as we started it.
     //  We need to take those counts back out!
#ifdef COOK_INTERVALS_SUPPORTED
     if ( (*prod_ptr).intvl[0].secs != 0 )
#else
     if ( (*prod_ptr).cook_secs != 0 )
#endif
     {
        remove_from_filter_use( (*prod_ptr).product_flags & PRODUCT_FLAG_AIF_DISABLE, (*this_side).vat_ptr );
     }

     //  N e w   P r o d u c t
     //  Switch over to the COOKING state.  The init code in the "do_xxx_cooking_state()" 
     //  routine will take care of loading up the cooking timer and starting it, etc.
     (*cook_tmr_ptr).prod_btn_num = new_prod_btn_num;  // (Need to know btn num for stats cook cycle cnts)
     (*cook_tmr_ptr).prod_idx = new_prod_idx;
     prod_ptr = &prod[ new_prod_idx ];

     //  R e v i s e   t h e   C o o k   T i m e r 
     //  Need to reload countdown seconds with new prod's programmed time,
     //  minus the elapsed seconds we had from the previous cook cycle.
#ifdef COOK_INTERVALS_SUPPORTED
     if ( (*prod_ptr).intvl[0].secs > (*cook_tmr_ptr).cooking_tmr.elapsed_secs )
          (*cook_tmr_ptr).cooking_tmr.secs = (*prod_ptr).intvl[0].secs - (*cook_tmr_ptr).cooking_tmr.elapsed_secs;
     else (*cook_tmr_ptr).cooking_tmr.secs = 0;   //  <== New prod cook time is less than elapsed time
#else
     if ( (*prod_ptr).cook_secs > (*cook_tmr_ptr).cooking_tmr.elapsed_secs )
          (*cook_tmr_ptr).cooking_tmr.secs = (*prod_ptr).cook_secs - (*cook_tmr_ptr).cooking_tmr.elapsed_secs;
     else (*cook_tmr_ptr).cooking_tmr.secs = 0;   //  <== New prod cook time is less than elapsed time
#endif

     //  Start the cook timer running again
     (*cook_tmr_ptr).cooking_tmr.status = TMR_RUNNING;

     //  F i l t e r   c y c l e s
     //  Accrue filter use at the start of the cook cycle.  If we later cancel early or change to
     //  a different product, we will remove these counts from the filter usage accumulators.
#ifdef COOK_INTERVALS_SUPPORTED
     if ( (*prod_ptr).intvl[0].secs > 0 )
#else
     if ( (*prod_ptr).cook_secs > 0 )
#endif
     {
        cook_start_add_to_filter_use( (*prod_ptr).product_flags & PRODUCT_FLAG_AIF_DISABLE, (*this_side).vat_ptr );
     }

     //  L a s t   L o a d
     //  Note what product.  Also do this if we change products during cooking.
     rt_last_load[tmr_posn].prod_idx = new_prod_idx;
     rt_last_load[tmr_posn].btn_num = new_prod_btn_num;
#ifdef COOK_INTERVALS_SUPPORTED
     rt_last_load[tmr_posn].prog_cook_secs = (*prod_ptr).intvl[0].secs;
#else
     rt_last_load[tmr_posn].prog_cook_secs = (*prod_ptr).cook_secs;
#endif

     //  Log "Product Changed while Cooking" into the Activity Log (log shows NEW time remaining)
     alog_add_to_activity_log_cook_tmr_event( this_side, log_PROD_CHANGED_COOKING,
                                             tmr_num, new_prod_btn_num, (*cook_tmr_ptr).cooking_tmr.secs );

		 /* TT -> capture cook signal*/
		 if ( this_side == &left_side )
		 {

			 ck_signal.left_side_signal = COOK_SIGNAL_START;
			 ck_signal.left_timer = tmr_num;
			 ck_signal.left_prod_num = new_prod_btn_num;
		 }
		 else
		 {

			 ck_signal.right_side_signal = COOK_SIGNAL_START;
			 ck_signal.right_timer = tmr_num;
			 ck_signal.right_prod_num = new_prod_btn_num;
		 }

     }


 

/*-----------------------------------------------------------------------------------------------------------
 *  c m _ s t o p _ q u a l i t y _ t m r ( this_vat, tmr_num )
 *
 *-------------------------------------------------------------------------------------------------------- */
void cm_stop_quality_tmr( cook_group_type *this_side, uint8_t tmr_num  )
     {
     cook_tmr_ptr = &( (*this_side).cook_tmr[tmr_num] );   //  tmr_num 0 = Timer 1, tmr_num 1 = Timer 2
     
     //  Cancel any hold timing that was in progress (might already be "not in use"...)
     (*cook_tmr_ptr).quality_tmr_state = QT_NOT_IN_USE;
     (*cook_tmr_ptr).quality_tmr_substate = 0;

     (*cook_tmr_ptr).quality_tmr_secs = 0;    //  Stop the quality timer, just to save CPU time

     }


//---------------------------------------------------------------------------------------
//  d o _ n o t _ c o o k i n g _ s t a t e ( this_vat, tmr_num )
//
//---------------------------------------------------------------------------------------
static void do_not_cooking_state( cook_group_type *this_side, uint8_t tmr_num )
{
     cook_tmr_ptr = &( (*this_side).cook_tmr[tmr_num] );   // t0 = Timer 1, t1 = Timer 2

     //  I n i t ?
     //  See if we just arrived at this state
     if ( (*cook_tmr_ptr).cook_substate == 0 )
          {
          //  Reset the Cook Timer -- used as a utility timer for not-cooking state.
          //  "Not Cooking" mode will use it to time how long in not cooking mode
          //  (i.e. to keep displays blank for first second after cook cycle stopped)
          (*cook_tmr_ptr).cooking_tmr.status = 0;  
          (*cook_tmr_ptr).lc_adj_ticks_per_sec = 100;   //  run "true" time -- not ld comp
          (*cook_tmr_ptr).cooking_tmr.secs = 10;
          (*cook_tmr_ptr).cooking_tmr.elapsed_secs = 0;
          (*cook_tmr_ptr).cooking_tmr.ticks = 99;
          (*cook_tmr_ptr).cooking_tmr.new_ss_flag = TRUE;
          //  Start the cook timer (utility timer) running
          (*cook_tmr_ptr).cooking_tmr.status = TMR_RUNNING;

          //  Move on past the init step
          (*cook_tmr_ptr).cook_substate = 1;
          }

     //  We don't have alarms in "not cooking" mode -- keep this reset to FALSE
     (*cook_tmr_ptr).alarm_active = 0;  

     //  Q u a l i t y   T i m e r ?
     //  See if we are running a hold timer...  Watch for EOC
     switch ( (*cook_tmr_ptr).quality_tmr_state )
          {
          case QT_NOT_IN_USE:
               //  Nothing to init here...  Nothing to do here...
               if ( (*cook_tmr_ptr).quality_tmr_substate == 0 )
                    (*cook_tmr_ptr).quality_tmr_substate = 1;

               //  Note: the transition from NOT_IN_USE to TIMING is performed by the        
               //  "stop_cp_cook_cycle" routine when the user stops a cook cycle (at eoc or near eoc).
               break;     
          
          case QT_TIMING:
               //  Init?  If timer was just put into operation, we need to load up the timer value
               if ( (*cook_tmr_ptr).quality_tmr_substate == 0 )
                    {
                    //  Load up the quality timer 
                    (*cook_tmr_ptr).quality_tmr_secs = prod[(*cook_tmr_ptr).quality_tmr_prod_num].quality_secs;

                    //  TO ACCOMODATE QUALITY TIMERS > 99 MINUTES:
                    //  Any Qual Time prog'd as 1:xx or 2:xx is interpreted as Hr:Min instead of Min:Sec.
                    //  So 2:00 prog'd will show "2:00 HRS".  1:15 will show as "1:15 HRS".
                    //  3:00 prog'd will show as "3:00    " and will be min:sec like normal.
                    //  Setting still saved like normal setting: 2:00 HRS saved as 120 (seconds).
                    //  Code here will check setting when starting QTmr and will
                    //  adjust all 1:xx and 2:xx times by multiplying by 60.
                    //  "120 seconds" will be mult by 60 so it counts down as 120 *minutes*.
                    if ( ((*cook_tmr_ptr).quality_tmr_secs >= 60)
                          && ((*cook_tmr_ptr).quality_tmr_secs <= 179) )  // 60 = 1:00, 179 = 2:59
                         (*cook_tmr_ptr).quality_tmr_secs *= 60;  //  Count down X minutes, not X seconds

                    //  Move on past our "init" substate...
                    (*cook_tmr_ptr).quality_tmr_substate = 1;
                    }

               //  Counting Down: Check for Quality Timer EOC
               if ( (*cook_tmr_ptr).quality_tmr_secs <= 0 )
                    {
                    //  Timer hit 0:00!  Transition to "EOC" state
                    (*cook_tmr_ptr).quality_tmr_state = QT_EOC;
                    (*cook_tmr_ptr).quality_tmr_substate = 0;
                    }
               break;     
          
          case QT_EOC:
               //  Init? (Just hit EOC...)
               if ( (*cook_tmr_ptr).quality_tmr_substate == 0 )
                    {
                    //  Reset the Alarm/EOC auto-cancel clock
                    (*cook_tmr_ptr).alarm_eoc_signal_cnt = 0;
                    //  Re-synch the blink timer (if no other alarms/eoc already in progress)
                    if ( cm_any_alarm_or_eoc_right_now == FALSE )
                         set_blink_tmr( 0 );
                    //  Advance past the init substate
                    (*cook_tmr_ptr).quality_tmr_substate = 1;

                    // Removed per McDonalds.
						  // queue a Quality timer EOC
                    // _queue_event(VE_QUALITY_EVENT, cook_tmr_ptr);

                    }

               //  Note: the transition from EOC back to NOT_IN_USE is performed by the 
               //  "stop_xxx_quality_tmr()" routine, which is called by the user-io routine
               //  when the user acknowledges the quality timer end-of-cycle display.
               break;     

          default:
               //  Invalid??? 
               (*cook_tmr_ptr).quality_tmr_state = QT_NOT_IN_USE;
               (*cook_tmr_ptr).quality_tmr_substate = 0;
          
          }

    
     //  A n y t h i n g   U r g e n t ? 
     if ( ((*cook_tmr_ptr).quality_tmr_state == QT_EOC) 
               && ( (*((*this_side).vat_ptr)).fryer_on_off_mode == fm_FRYER_ON )  )
          {
          (*((*this_side).vat_ptr)).fryer_mode_urgent_flag = TRUE;
          }
     //  S t a t e   T r a n s i t i o n ?
     //  No automatic transitions.  I/O routine will call "start_cooking" rtn.
     
     }

//---------------------------------------------------------------------------------------
//  d o _ c o o k i n g _ s t a t e ( this_side, tmr_num )
//
//---------------------------------------------------------------------------------------
static void do_cooking_state( cook_group_type *this_side, uint8_t tmr_num )
{
    uint8_t  tmr_posn;     //  Position 0..3: LTmr1, LTmr2 RTmr1, RTmr2
    uint8_t  i;
    int16_t  TempInt16;

    cook_tmr_ptr = &( (*this_side).cook_tmr[tmr_num] ); // tmr_num: 0=Timer1, 1=Timer2.
    prod_ptr = &prod[(*cook_tmr_ptr).prod_idx];

    if ( this_side == &left_side ) //  tmr_posn used for logging "Last Load" data
    {
        tmr_posn = 0 + tmr_num;    //  LeftTmr1 = 0, LeftTmr2 = 1
    }
    else
    {
        tmr_posn = 2 + tmr_num;    //  RightTmr1 = 2, RightTmr2 = 3
    }

    //  I n i t ?
    //  See if we just arrived at this state (& need to start cook tmr, etc)
    if ( (*cook_tmr_ptr).cook_substate == 0 )
    {
        //  S t a r t   C o o k   T i m e r
        //  Load the Cook Timer with programmed interval settings.
        //  Set Status = 0 to make sure timer is stopped during load.
        (*cook_tmr_ptr).cooking_tmr.status = 0;
        (*cook_tmr_ptr).lc_adj_ticks_per_sec = 100;   //  Start with "true" time

#ifdef COOK_INTERVALS_SUPPORTED
        // Start out on first interval...
        // Init this timer's cook interval index to 0.  Used to track current cooking interval.
        cook_tmr_ptr->cook_intvl_index = 0;
		// Point to the first interval of the timer's chosen product.
        cook_tmr_ptr->cook_intvl_ptr = &prod_ptr->intvl[0];
        // Init this timer's cooking time.
        cook_tmr_ptr->cooking_tmr.secs = cook_tmr_ptr->cook_intvl_ptr->secs;
#else
        (*cook_tmr_ptr).cooking_tmr.secs = (*prod_ptr).cook_secs;
#endif
        (*cook_tmr_ptr).cooking_tmr.elapsed_secs = 0;
        (*cook_tmr_ptr).cooking_tmr.ticks = 99;
        (*cook_tmr_ptr).cooking_tmr.new_ss_flag = TRUE;

        //  Start the cook timer running
        (*cook_tmr_ptr).cooking_tmr.status = TMR_RUNNING;

        //  Start the "Just Started" timer.  We use the Quality Timer to time the first 30 seconds
        //  (real-time!) of the cook cycle.  After first 30 seconds, we move from the
        //  "JUST_STARTED" substate to the "MIDDLE" substate.
        (*cook_tmr_ptr).quality_tmr_secs = 30;

        //  Reset the alarm signal flag
        (*cook_tmr_ptr).alarm_active = 0;
        (*cook_tmr_ptr).alarm_active_secs = 0;

        //  move on past the "init" substep
        (*cook_tmr_ptr).cook_substate = CS_COOKING_JUST_STARTED;

        _queue_event(VE_COOK_START, cook_tmr_ptr);
    }


    //  -----  A l r e a d y   i n   E O C ?  -----
    if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_COOK_EOC )
    {
        //  if already EOC, nothing more to do
    }

    //  -----  J u s t   n o w   h i t   0 : 0 0   /   E O C ?  -----
    else if ( (*cook_tmr_ptr).cooking_tmr.secs == 0 )
    {
        //  Timer has hit 00:00 -- signal End-of-cycle.
        //  Stop the cooking timer... (all done)
        (*cook_tmr_ptr).cooking_tmr.status = 0;
        //  Reset the alarm/eoc auto-cancel clock
        (*cook_tmr_ptr).alarm_eoc_signal_cnt = 0;
        //  This clock will track how long we beep done (record in "last load" info)
        rt_eoc_clk_16hz[tmr_posn] = 0;

        //  Re-synch the blink timer (if no other alarms/eoc already in progress)
        if ( cm_any_alarm_or_eoc_right_now == FALSE)
        {
            set_blink_tmr( 0 );
        }
        //  Cancel any alarm that might be in progress.
        //  The timer pointer picks one timer from left or right side based on passed in side, timer.
        (*cook_tmr_ptr).alarm_active = 0;

        //  Transition into the EOC substate
        (*cook_tmr_ptr).cook_substate = CS_COOKING_COOK_EOC;

        // Queue Cook Cycle Complete
        _queue_event(VE_CYCLE_COMPLETE, cook_tmr_ptr);
    }

    //  -----  E l s e   s t i l l   a c t i v e l y   c o o k i n g . . .  -----
    else
    {
        //  Still need to do cook stuff: watch for alarms, keep up on load comp...

        //  Make sure the cooking timer keeps counting down
        (*cook_tmr_ptr).cooking_tmr.status = TMR_RUNNING;

        //  Watch for our other substate transitions...
        if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_JUST_STARTED )
        {
            //  During "JUST_STARTED" phase, we use Quality Timer to time the first 30 seconds real-time
            //  of the cook cycle.  After 30 seconds, we transition to the "MIDDLE" phase of the cycle.
            if ( (*cook_tmr_ptr).quality_tmr_secs <= 0 )
            {
                //  We just finished the "just started" phase -- looks like we're really cooking
                (*cook_tmr_ptr).cook_substate = CS_COOKING_MIDDLE;
            }
        }
        //  Have we hit the last 30 seconds (typical) of the cycle yet?
        else if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_MIDDLE )
        {
            //  If in "Middle" section, we transition to "Near End" when we hit 0:30 remaining
            if ( (*cook_tmr_ptr).cooking_tmr.secs <= COOKING_NEAR_END_SECS )
            {
                (*cook_tmr_ptr).cook_substate = CS_COOKING_NEAR_END;
            }
        }
        else if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_NEAR_END )
        {
            //  Depending on definition of "close_enough_to_consider_done_secs", we may transition
            //  to a "last few seconds" state just before EOC.  This state will let user stop the cycle
            //  a little early (ie 5 seconds or less remaining) with just a one-touch button press rather
            //  than a press-and-hold-to-stop.  Also, cycles stop in this "last few seconds" will be
            //  recorded in the stats records the same as if they made it to the "done" indication.
            if ( (*cook_tmr_ptr).cooking_tmr.secs <= close_enough_to_consider_done_secs )
            {
                (*cook_tmr_ptr).cook_substate = CS_COOKING_LAST_FEW_SECS;
            }
        }

        //  O n c e   e a c h   s e c o n d . . .  check alarms & recalc load comp...
        //  Only need to check for a new alarm when we change to a new MM:SS.
        //  Only need to calculate load comp adjustments once each second.
        if ( (*cook_tmr_ptr).cooking_tmr.new_ss_flag )
        {
            //  First of all, reset the "new second" flag
            (*cook_tmr_ptr).cooking_tmr.new_ss_flag = FALSE;

            //  C o o k   A l a r m ?
            //  See if current elapsed time matches either of our two alarms

            if ( ((*cook_tmr_ptr).cooking_tmr.elapsed_secs  == (*prod_ptr).alarm[0].secs) &&
                 ((*prod_ptr).alarm[0].secs != 0) )
            {
                (*cook_tmr_ptr).alarm_active = 1;         // Duty-1 Alarm
                // Code below increments the alarm active seconds, so set value here to MAX,
                // then when leaving this function alarm seconds = 0.
                (*cook_tmr_ptr).alarm_active_secs = ALARM_ACTIVE_SECS_MAX;
                (*cook_tmr_ptr).alarm_eoc_signal_cnt = 0;
                //  Re-synch the blink timer (if no other alarms/eoc already in progress)
                if ( cm_any_alarm_or_eoc_right_now == FALSE )
                {
                    set_blink_tmr( 0 );
                }
            }
            else if ( ((*cook_tmr_ptr).cooking_tmr.elapsed_secs == (*prod_ptr).alarm[1].secs) &&
                      ((*prod_ptr).alarm[1].secs != 0) )
            {
                (*cook_tmr_ptr).alarm_active = 2;         // Duty-2 Alarm
                // Code below increments the alarm active seconds, so set value here to MAX,
                // then when leaving this function alarm seconds = 0.
                (*cook_tmr_ptr).alarm_active_secs = ALARM_ACTIVE_SECS_MAX;
                (*cook_tmr_ptr).alarm_eoc_signal_cnt = 0;
                //  Re-synch the blink timer (if no other alarms/eoc already in progress)
                if ( cm_any_alarm_or_eoc_right_now == FALSE )
                {
                    set_blink_tmr( 0 );
                }
            }
#ifndef McDONALDS_MOV
            else if ( ((*cook_tmr_ptr).cooking_tmr.elapsed_secs == (*prod_ptr).alarm[2].secs) &&
                      ((*prod_ptr).alarm[2].secs != 0) )
            {
                (*cook_tmr_ptr).alarm_active = 3;         // Duty-3 Alarm
                // Code below increments the alarm active seconds, so set value here to MAX,
                // then when leaving this function alarm seconds = 0.
                (*cook_tmr_ptr).alarm_active_secs = ALARM_ACTIVE_SECS_MAX;
                (*cook_tmr_ptr).alarm_eoc_signal_cnt = 0;
                //  Re-synch the blink timer (if no other alarms/eoc already in progress)
                if ( cm_any_alarm_or_eoc_right_now == FALSE )
                {
                    set_blink_tmr( 0 );
                }
            }
#endif

#ifdef COOK_INTERVALS_SUPPORTED
            // N e x t   S t a g e ?
            // If any intervals left, see if time for next one.
            // (if next interval index is an allowable index for this timer's assigned product...)
            if ( (cook_tmr_ptr->cook_intvl_index + 1) < prod_ptr->num_of_intvls)
            {
                // See if its time to begin next interval...
                // Cooking timers are down counters.
                // Interval times are ordered [index 0] highest to [index n] lowest time.
                // Is the current cooking time <= the next intervals programmed time.
                if ( cook_tmr_ptr->cooking_tmr.secs <= (cook_tmr_ptr->cook_intvl_ptr + 1)->secs )
                {
                    // YES!  Time to advance this timer's cook interval to "i+1".
                    cook_tmr_ptr->cook_intvl_index++;
                    cook_tmr_ptr->cook_intvl_ptr++;
                    alog_add_to_activity_log(this_side->vat_ptr, log_NEW_INTVL, cook_tmr_ptr->cook_intvl_index,
                                             prod_ptr->intvl[cook_tmr_ptr->cook_intvl_index].oil_tmp_setpt_f);
                }
            }
#endif

            //  L o a d   C o m p e n s a t i o n
            //  calculate new value for "lc_adj_ticks_per_sec"
            //  How far below LC Reference?  (i.e. +5 ==> oil tmp is 5F below LC Ref)
#ifdef COOK_INTERVALS_SUPPORTED
            // Get product's interval 1 set point to be used to calculate load comp. reference.
            (*cook_tmr_ptr).deg_f_below_lc_ref =
                         ((*prod_ptr).intvl[0].oil_tmp_setpt_f + (*prod_ptr).load_comp_ofs_f)
                                   - (*((*this_side).vat_ptr)).oil_tmp_f;
#else
            (*cook_tmr_ptr).deg_f_below_lc_ref =
                         ((*prod_ptr).oil_tmp_setpt_f + (*prod_ptr).load_comp_ofs_f)
                                   - (*((*this_side).vat_ptr)).oil_tmp_f;
#endif

            //  Calculate ticks-per-second for this deg-below-ref value
            (*cook_tmr_ptr).lc_adj_ticks_per_sec =
                        calcd_lc_ticks_per_sec( (*prod_ptr).load_comp, (*cook_tmr_ptr).deg_f_below_lc_ref );

            // Check if this timer's alarm is active.  If so, increment time active.
            if ( ((*cook_tmr_ptr).alarm_active == 1) ||
                 ((*cook_tmr_ptr).alarm_active == 2) ||
                 ((*cook_tmr_ptr).alarm_active == 3))    //  Duty Alarm
            {
                // Note: allow rollover per design.  cjv.
                (*cook_tmr_ptr).alarm_active_secs++;
            }

            /* >>> ********************************************************************
            //  Update these for Last Load real time display of LC info while cooking
            if ( (this_vat == &left_vat)
                      && (rt_last_load_left.prod_idx == (*cook_tmr_ptr).prod_idx) )
            {
                left_vat.last_load_lc_adj_ticks_per_sec = (*cook_tmr_ptr).lc_adj_ticks_per_sec;
                left_vat.last_load_deg_f_below_lc_ref = deg_below_lc_ref;
            }
            else if ( (this_vat == &right_vat)
                      && (rt_last_load_right.prod_idx == (*cook_tmr_ptr).prod_idx) )
            {
                right_vat.last_load_lc_adj_ticks_per_sec = (*cook_tmr_ptr).lc_adj_ticks_per_sec;
                right_vat.last_load_deg_f_below_lc_ref = deg_below_lc_ref;
            }
            *************************************************************************** */
        } // end of "once each second"...
    }

    //  K e e p   L a s t   L o a d   I n f o   U p d a t e d  (real-time)
    //  Cooking substate, Elapsed time, Time remaining, Min/Max temperatures
    rt_last_load[tmr_posn].cook_substate = (*cook_tmr_ptr).cook_substate;
    rt_last_load[tmr_posn].elapsed_real_secs = (*cook_tmr_ptr).cooking_clk_16hz_real_time >> 4;
    if ( rt_last_load[tmr_posn].cook_substate == CS_COOKING_COOK_EOC )
    {
        rt_last_load[tmr_posn].eoc_or_rem_secs = rt_eoc_clk_16hz[tmr_posn] >> 4;
    }
    else
    {
        rt_last_load[tmr_posn].eoc_or_rem_secs = (*cook_tmr_ptr).cooking_tmr.secs;
    }

    if ( (*this_side).vat_ptr == &left_vat )
        i = LEFT_TMP;
    else i = RIGHT_TMP;      //  What Vat/Probe belongs to this cook cycle...

    if ( rtd[i].status == AINP_NORMAL )
    {
        if ( rtd[i].user_value < rt_last_load[tmr_posn].min_tmp_f )
        {
            rt_last_load[tmr_posn].min_tmp_f = rtd[i].user_value;
        }
        if ( rtd[i].user_value > rt_last_load[tmr_posn].max_tmp_f )
        {
            rt_last_load[tmr_posn].max_tmp_f = rtd[i].user_value;
        }

        if ( rt_need_to_update_avg_tmp[tmr_posn] && (rt_avg_tmp_samples[tmr_posn] < 3600) )
        {
            //  Add current temperature into the sum.  Sum has 1 fraction bit...
            rt_avg_tmp_accumulator[tmr_posn] += (rtd[i].user_value << 1);
            rt_avg_tmp_samples[tmr_posn]++;
            //  Calculate the current average value -- first retaining 1 fract bit after division
            TempInt16 = rt_avg_tmp_accumulator[tmr_posn] / rt_avg_tmp_samples[tmr_posn];
            //  Now round and convert to a pure integer (add 1 to fract msb before shift)
            rt_last_load[tmr_posn].avg_tmp_f = (TempInt16 + 1) >> 1;
            rt_need_to_update_avg_tmp[tmr_posn] = FALSE;
        }
    }


    /*  A n y t h i n g   U r g e n t ?
     *  If we are doing an alarm right now or cook eoc, set the "urgent" flag.
     *  Note: we need to keep setting urgent flag each pass here -- not just when we start the alarm or eoc.  */
    if ( ( ((*cook_tmr_ptr).cook_substate == CS_COOKING_COOK_EOC) || ((*cook_tmr_ptr).alarm_active) ) &&
         ( (*((*this_side).vat_ptr)).fryer_on_off_mode == fm_FRYER_ON )  )
    {
        (*((*this_side).vat_ptr)).fryer_mode_urgent_flag = TRUE;
    }

    /*  S t a t e   T r a n s i t i o n ?   */
    /*  No automatic transitions.  Must be forced by "stop_cooking" routine.  */
}


/*---------------------------------------------------------------------------------------
*  d o _ s p l i t _ v a t _ c o o k _ s t a t e _ c t r l
*
*  SPLIT VAT MODE: 
*  Must be called for each timer group (left_side/left vat, right_side/right vat)
*
*  Note: this procedure handles the entire cooking system -- not just the
*  actively cooking state.  This includes CS_NOT_COOKING, CS_COOKING, etc.
*--------------------------------------------------------------------------------------*/

void do_split_vat_cook_state_ctrl( cook_group_type *this_side )
     {
     uint16_t pc_factor_sum;           //  To calc avg pc factor of cooking products
     uint8_t pc_factor_cnt;
     
     vat_data_type *vat_ptr;     
     
     vat_ptr = (*this_side).vat_ptr;

     //  C o o k i n g   S e t p t
     //  cook_tmp_setpt_f -- changes when new dedicated product selected,
     //  or by going into Prod Prog mode and selecting a product for each vat.
     if ( (*vat_ptr).cook_tmp_setpt_f != (*vat_ptr).prev_cook_tmp_setpt_f )
          {
          (*vat_ptr).secs_since_ok_to_cook = 0xFF;
          (*vat_ptr).prev_cook_tmp_setpt_f = (*vat_ptr).cook_tmp_setpt_f;
          }

     //  R e g u l a t i n g   S e t p t
     //  If Off, request special "off" setpt, else request cooking setpoint
     if ( (*vat_ptr).fryer_on_off_mode == fm_FRYER_OFF )
          (*vat_ptr).req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
     else (*vat_ptr).req_oil_tmp_setpt_f = (*vat_ptr).cook_tmp_setpt_f;
               
     //  C o l d   S t a r t ?
     //  Set the Cold Start flag anytime we see really low temperature
     if ( (*vat_ptr).oil_tmp_f < COLD_START_TMP_F )
          (*vat_ptr).cold_start_heatup = TRUE;
     //  Else if already doing a cold start heatup, have we hit Setpt-5?
     else if ( (*vat_ptr).oil_tmp_f >= ((*vat_ptr).cook_tmp_setpt_f-COLD_START_OK_TMP_RANGE) )
          (*vat_ptr).cold_start_heatup = FALSE;
     
     //  " L O W   T E M P "   C o n d i t i o n ?
     //  Now analyze "Low Temp" condition, based on whether or not we are doing cold start
     if ( (*vat_ptr).cold_start_heatup )
          {    //  Cold start, or after filter
          if ( (*vat_ptr).oil_tmp_f < (*vat_ptr).cook_tmp_setpt_f-COLD_START_OK_TMP_RANGE )
               (*vat_ptr).low_tmp_condition = TRUE;
          else (*vat_ptr).low_tmp_condition = FALSE;
          }
     else if ( (*vat_ptr).cooking_cnt > 0 )
          {    //  Cooking (at least one timer is cooking for this VAT)
          if ( (*vat_ptr).oil_tmp_f < (*vat_ptr).cook_tmp_setpt_f-COOKING_OK_TMP_RANGE )
               (*vat_ptr).low_tmp_condition = TRUE;
          else (*vat_ptr).low_tmp_condition = FALSE;
          }
     else {    //  Normal mode
#if READY_CHECK_FEATURE
              //  Ready check enabled, and oil temperature below normal range.
              //  NOTE:  Other exception cases for low temperature conditions are handled above.
              if ( (sys2.misc_options & misc_READY_CHECK_ENABLED) &&
                   ((*vat_ptr).oil_tmp_f < (*vat_ptr).cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE) )
               {
                    (*vat_ptr).low_tmp_condition = TRUE;
               }
               // Ready check not enabled or oil temperature above normal range or both.
               // If ready check is not enabled it doesn't matter what the oil temperature is.
               else
               {
                    (*vat_ptr).low_tmp_condition = FALSE;
               }
#else
          if ( (*vat_ptr).oil_tmp_f < (*vat_ptr).cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE )
               (*vat_ptr).low_tmp_condition = TRUE;
          else (*vat_ptr).low_tmp_condition = FALSE;
#endif
          }
     
     //  1 H z :   Monitor "Ready" status, etc.
     if ( (*vat_ptr).ready_status_1hz_tick )
          {
          (*vat_ptr).ready_status_1hz_tick = 0;
          update_ready_status_codes_1hz( vat_ptr );

          //  Normally, if "LOW TEMP" condition user is not allowed to start a cook cycle.
          //  However, if it *was* okay when user dropped basket and then we dropped into LOW TEMP
          //  before the user pressed the button to start the cook cycle, then we want to be lenient
          //  and still let him start the cook even though we actually have LOW TEMP right now.
          //  User IO will reference "secs_since_ok_to_cook" to determine if we should be lenient.
          
          //  Cold Start: definitely NOT okay to cook right now -- need to hit setpt-5 first.
          //  (Stuff the "seconds since" clock with a high value...)
          if ( (*vat_ptr).cold_start_heatup == TRUE )
               (*vat_ptr).secs_since_ok_to_cook = 0xFF;
          //  Else if at or above setpt-15, okay to cook *right now* (hold clk at 0)
          else if ( (*vat_ptr).oil_tmp_f >= ((*vat_ptr).cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE) )
               (*vat_ptr).secs_since_ok_to_cook = 0;
          //  Else tmp now below setpt-15 -- let clock count up (1hz) to show how long
          //  it has been since we were above the setpt-15 point.
          else if ( (*vat_ptr).secs_since_ok_to_cook < 0xFF )
               (*vat_ptr).secs_since_ok_to_cook++;
          }

    //  R u n   S t a t e   M a c h i n e s
    //  For each of the 2 timers, run the cooking/not cooking state machine
    switch( (*this_side).cook_tmr[0].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( this_side, 0 );
            break;

        case CS_COOKING:
            do_cooking_state( this_side, 0 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the vat setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            vat_ptr->cook_tmp_setpt_f = this_side->cook_tmr[0].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            (*this_side).cook_tmr[0].cook_state = CS_NOT_COOKING;
            (*this_side).cook_tmr[0].cook_substate = 0;
    }

    switch( (*this_side).cook_tmr[1].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( this_side, 1 );
            break;

        case CS_COOKING:
            do_cooking_state( this_side, 1 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the vat setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            vat_ptr->cook_tmp_setpt_f = this_side->cook_tmr[1].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            (*this_side).cook_tmr[1].cook_state = CS_NOT_COOKING;
            (*this_side).cook_tmr[1].cook_substate = 0;
    }

#ifdef COOK_INTERVALS_SUPPORTED
    // When using cook intervals the vat set point can change on the fly while cooking.
    // Part of the rules of using cook intervals is that only 1 timer can be running at a time.
    // Only timers with products that have the same set point as the vat set point can be run.

    // Once all timers have stopped, revert back to intvl[0] set point value.
    if ( vat_ptr->fryer_on_off_mode == fm_FRYER_ON )
    {
        if ( (this_side->cook_tmr[0].cook_state == CS_NOT_COOKING) &&
             (this_side->cook_tmr[1].cook_state == CS_NOT_COOKING) )
        {
            // Use the dedicated product button index for this side to determine the vat
            // set point for left or right vat.
            uint8_t prod_index;
            prod_index = sys3.buttonToProductIdx[this_side->dedicated_prod_btn_idx];
            vat_ptr->cook_tmp_setpt_f = prod[prod_index].intvl[0].oil_tmp_setpt_f;
        }

        // On change in vat set point, update requested set point and mirrored copy.
        // Vat set point changes on new cook interval or when transitioning from cooking
        // to not cooking.
        if ( vat_ptr->req_oil_tmp_setpt_f != vat_ptr->cook_tmp_setpt_f )
        {
            vat_ptr->req_oil_tmp_setpt_f = vat_ptr->cook_tmp_setpt_f;

            // Save mirrored copy used for when power cycling control.
            if ( vat_ptr == &left_vat)
            {
                sys3.left_vat_cook_tmp_setpt_f = vat_ptr->req_oil_tmp_setpt_f;
            }
            else // Right Vat.
            {
                sys3.right_vat_cook_tmp_setpt_f = vat_ptr->req_oil_tmp_setpt_f;
            }
            // Vat config. changed.  Update sys3 checksum protection.
            finish_sys3_edit_and_save( 0 );
        }
    }
#endif

     //  Figure the current PC factor
     pc_factor_sum = 0;       //  Calculate avg PC factor of all cooking products
     pc_factor_cnt = 0;
     //  Timer 1
     if ( (*this_side).cook_tmr[0].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[ (*this_side).cook_tmr[0].prod_idx].cooking_pc_factor;
          }

     //  Timer 2
     if ( (*this_side).cook_tmr[1].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[ (*this_side).cook_tmr[1].prod_idx].cooking_pc_factor;
          }

     //  >>> NOTE: TO ASSIST BOIL-OUT, WHICH IS JUST IMPLEMENTED AS A PRODUCT RIGHT NOW,
     //            IF THE PROGRAMMED SETPOINT IS < 212�F, WE FORCE PC-FACTOR = 1.
     if ( (*vat_ptr).req_oil_tmp_setpt_f < 212 )
          (*vat_ptr).req_pc_factor = 1;
     //  If any cooking, set req PC factor to average of PC factors of cooking products.
     else if ( pc_factor_cnt >= 1 )
          (*vat_ptr).req_pc_factor = pc_factor_sum / pc_factor_cnt;
     //  Else use the programmed "non-cooking" pc factor setting
     else (*vat_ptr).req_pc_factor = sys2.hc_not_cooking_pc_factor;

     }


/*---------------------------------------------------------------------------------------
*  d o _ f u l l _ v a t _ c o o k _ s t a t e _ c t r l
*
*  FULL VAT MODE: 
*  Both timer groups (left_side, right_side) belong to right vat.
*  One call here takes care of both sides for right vat.  (Left vat should be disabled)
*
*  Note: this procedure handles the entire cooking system -- not just the
*  actively cooking state.  This includes CS_NOT_COOKING, CS_COOKING, etc.
*--------------------------------------------------------------------------------------*/

void do_full_vat_cook_state_ctrl( void )
     {
     uint16_t pc_factor_sum;           //  To calc avg pc factor of cooking products
     uint8_t pc_factor_cnt;


     //  C o o k i n g   S e t p t
     //  cook_tmp_setpt_f -- changes when new dedicated product selected,
     //  or by going into Prod Prog mode and selecting a product for each vat.
     if ( right_vat.cook_tmp_setpt_f != right_vat.prev_cook_tmp_setpt_f )
          {
          right_vat.secs_since_ok_to_cook = 0xFF;
          right_vat.prev_cook_tmp_setpt_f = right_vat.cook_tmp_setpt_f;
          }

     //  R e g u l a t i n g   S e t p t
     //  If Off, request special "off" setpt, else request cooking setpoint
     if ( right_vat.fryer_on_off_mode == fm_FRYER_OFF )
          right_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
     else right_vat.req_oil_tmp_setpt_f = right_vat.cook_tmp_setpt_f;

     //  C o l d   S t a r t ?
     //  Set the Cold Start flag anytime we see really low temperature
     if ( right_vat.oil_tmp_f < COLD_START_TMP_F )
          right_vat.cold_start_heatup = TRUE;
     //  Else if already doing a cold start heatup, have we hit Setpt-5?
     else if ( right_vat.oil_tmp_f >= (right_vat.cook_tmp_setpt_f-COLD_START_OK_TMP_RANGE) )
          right_vat.cold_start_heatup = FALSE;
     
     //  " L O W   T E M P "   C o n d i t i o n ?
     //  Now analyze "Low Temp" condition, based on whether or not we are doing cold start
     if ( right_vat.cold_start_heatup )
          {    //  Cold start, or after filter
          if ( right_vat.oil_tmp_f < right_vat.cook_tmp_setpt_f-COLD_START_OK_TMP_RANGE )
               right_vat.low_tmp_condition = TRUE;
          else right_vat.low_tmp_condition = FALSE;
          }
     else if ( right_vat.cooking_cnt > 0 )
          {    //  Cooking (at least one timer is cooking for this VAT)
          if ( right_vat.oil_tmp_f < right_vat.cook_tmp_setpt_f-COOKING_OK_TMP_RANGE )
               right_vat.low_tmp_condition = TRUE;
          else right_vat.low_tmp_condition = FALSE;
          }
     else {    //  Normal mode
#if READY_CHECK_FEATURE
              //  Ready check enabled, and oil temperature below normal range.
              //  NOTE:  Other exception cases for low temperature conditions are handled above.
              if ( (sys2.misc_options & misc_READY_CHECK_ENABLED) &&
                   (right_vat.oil_tmp_f < right_vat.cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE) )
               {
                    right_vat.low_tmp_condition = TRUE;
               }
               // Ready check not enabled or oil temperature above normal range or both.
               // If ready check is not enabled it doesn't matter what the oil temperature is.
               else
               {
                    right_vat.low_tmp_condition = FALSE;
               }
#else
          if ( right_vat.oil_tmp_f < right_vat.cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE )
               right_vat.low_tmp_condition = TRUE;
          else right_vat.low_tmp_condition = FALSE;
#endif
          }
     
     //  1 H z :   Monitor "Ready" status, etc.
     if ( right_vat.ready_status_1hz_tick )
          {
          right_vat.ready_status_1hz_tick = 0;
          update_ready_status_codes_1hz( &right_vat );

          //  Normally, if "LOW TEMP" condition user is not allowed to start a cook cycle.
          //  However, if it *was* okay when user dropped basket and then we dropped into LOW TEMP
          //  before the user pressed the button to start the cook cycle, then we want to be lenient
          //  and still let him start the cook even though we actually have LOW TEMP right now.
          //  User IO will reference "secs_since_ok_to_cook" to determine if we should be lenient.
          
          //  Cold Start: definitely NOT okay to cook right now -- need to hit setpt-5 first.
          //  (Stuff the "seconds since" clock with a high value...)
          if ( right_vat.cold_start_heatup == TRUE )
               right_vat.secs_since_ok_to_cook = 0xFF;
          //  Else if at or above setpt-15, okay to cook *right now* (hold clk at 0)
          else if ( right_vat.oil_tmp_f >= (right_vat.cook_tmp_setpt_f-NORMAL_OK_TMP_RANGE) )
               right_vat.secs_since_ok_to_cook = 0;
          //  Else tmp now below setpt-15 -- let clock count up (1hz) to show how long
          //  it has been since we were above the setpt-15 point.
          else if ( right_vat.secs_since_ok_to_cook < 0xFF )
               right_vat.secs_since_ok_to_cook++;
          }

    //  R u n   S t a t e   M a c h i n e s
    //  Left Side: For each of the 2 timers, run the cooking/not cooking state machine
    switch( left_side.cook_tmr[0].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( &left_side, 0 );
            break;

        case CS_COOKING:
            do_cooking_state( &left_side, 0 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the right vat's setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            right_vat.cook_tmp_setpt_f = left_side.cook_tmr[0].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            left_side.cook_tmr[0].cook_state = CS_NOT_COOKING;
            left_side.cook_tmr[0].cook_substate = 0;
    }

    switch( left_side.cook_tmr[1].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( &left_side, 1 );
            break;

        case CS_COOKING:
            do_cooking_state( &left_side, 1 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the right vat's setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            right_vat.cook_tmp_setpt_f = left_side.cook_tmr[1].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            left_side.cook_tmr[1].cook_state = CS_NOT_COOKING;
            left_side.cook_tmr[1].cook_substate = 0;
    }

    //  Right Side: For each of the 2 timers, run the cooking/not cooking state machine
    switch( right_side.cook_tmr[0].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( &right_side, 0 );
            break;

        case CS_COOKING:
            do_cooking_state( &right_side, 0 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the right vat's setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            right_vat.cook_tmp_setpt_f = right_side.cook_tmr[0].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            right_side.cook_tmr[0].cook_state = CS_NOT_COOKING;
            right_side.cook_tmr[0].cook_substate = 0;
    }

    switch( right_side.cook_tmr[1].cook_state )
    {
        case CS_NOT_COOKING:
            do_not_cooking_state( &right_side, 1 );
            break;

        case CS_COOKING:
            do_cooking_state( &right_side, 1 );
#ifdef COOK_INTERVALS_SUPPORTED
            // Set the right vat's setpoint to the product assigned to this timer.
            // Update based on current cook interval.
            // Since only 1 timer is allowed to run while using cook intervals,
            // no extra code is needed here to figure out which timer is running.
            right_vat.cook_tmp_setpt_f = right_side.cook_tmr[1].cook_intvl_ptr->oil_tmp_setpt_f;
            // NOTE:  Requested set point and mirrored set point are updated below
            // on change in value.
#endif
            break;

        default:
            //  Invalid?  Set to "not cooking"...
            right_side.cook_tmr[1].cook_state = CS_NOT_COOKING;
            right_side.cook_tmr[1].cook_substate = 0;
    }

#ifdef COOK_INTERVALS_SUPPORTED
    // When using cook intervals the vat set point can change on the fly while cooking.
    // Part of the rules of using cook intervals is that only 1 timer can be running at a time.
    // Find the running timer and use its current interval set point.

    // Once all timers have stopped, revert back to intvl[0] set point value.
    // After this function, the right_vat.cooking_right_now flag is updated to FALSE in another function.
    // So, can't use that one yet.

    if ( right_vat.fryer_on_off_mode == fm_FRYER_ON )
    {
        if ( (left_side.cook_tmr[0].cook_state == CS_NOT_COOKING) &&
             (left_side.cook_tmr[1].cook_state == CS_NOT_COOKING) &&
             (right_side.cook_tmr[0].cook_state == CS_NOT_COOKING) &&
             (right_side.cook_tmr[1].cook_state == CS_NOT_COOKING) )
        {
            // The right_side.dedicated_prod_btn_idx is managed when dedicating products to timers.
            // It holds the button index which is used to get the product index assigned to that button.
            // When product set points differ, then dedications are used to set new product set points.
            uint8_t prod_index;
            prod_index = sys3.buttonToProductIdx[right_side.dedicated_prod_btn_idx];
            right_vat.cook_tmp_setpt_f = prod[prod_index].intvl[0].oil_tmp_setpt_f;
        }

        // On change in vat set point, update requested set point and mirrored copy.
        // Vat set point changes on new cook interval or when transitioning from cooking
        // to not cooking.
        if ( right_vat.req_oil_tmp_setpt_f != right_vat.cook_tmp_setpt_f )
        {
            right_vat.req_oil_tmp_setpt_f = right_vat.cook_tmp_setpt_f;

            // Save mirrored copy used for when power cycling control.
            sys3.right_vat_cook_tmp_setpt_f = right_vat.cook_tmp_setpt_f;
            finish_sys3_edit_and_save( 0 );
        }
    }
#endif

     //  Figure the current PC factor
     pc_factor_sum = 0;       //  Calculate avg PC factor of all cooking products
     pc_factor_cnt = 0;
     //  Timer 1
     if ( left_side.cook_tmr[0].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[left_side.cook_tmr[0].prod_idx].cooking_pc_factor;
          }

     //  Timer 2
     if ( left_side.cook_tmr[1].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[left_side.cook_tmr[1].prod_idx].cooking_pc_factor;
          }

     //  Timer 1
     if ( right_side.cook_tmr[0].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[right_side.cook_tmr[0].prod_idx].cooking_pc_factor;
          }

     //  Timer 2
     if ( right_side.cook_tmr[1].cook_state == CS_COOKING )
          {
          pc_factor_cnt++;
          pc_factor_sum += prod[right_side.cook_tmr[1].prod_idx].cooking_pc_factor;
          }

     //  If any cooking, set req PC factor to average of PC factors of cooking products.
     if ( pc_factor_cnt >= 1 )
          right_vat.req_pc_factor = pc_factor_sum / pc_factor_cnt;
     else right_vat.req_pc_factor = sys2.hc_not_cooking_pc_factor;


     }

/*  end of file  */


