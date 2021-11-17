/* *********************************************************************** */
/*                                                                         */
/*                          C o o k M o d e. H                             */
/*                                                                         */
/* This file supplies the defines and externs for the cook states routine. */
/* *********************************************************************** */

// #define  FILE_CookMode_H

#ifndef COOKMODE_H
#define COOKMODE_H


// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   +++++++++++++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// #pragma memory = dataseg( CookMode_NVRam )

//  A n y   A l a r m   o r   E o c   R i g h t   N o w ?
//  This variable summarizes whether we presently have any alarm or eoc (cook eoc or
//  quality tmr eoc), on any of the four cook timers.  It's purpose is to allow 
//  cook mode display routines to simplify their normally alternating display
//  whenever we have an alarm or end-of-cycle -- to help the alarm/eoc display
//  stand out.

extern uint8_t  cm_any_alarm_or_eoc_right_now;  //  *any* alarm, Cook EOC, QT EOC
 

//  C o o k _ s t a t e s
#define CS_NOT_COOKING      0      /*  Not cooking at the moment  */
#define CS_COOKING          1      /*  cooking...                 */

//  C o o k i n g   S u b s t a t e s
#define CS_COOKING_JUST_STARTED  1
#define CS_COOKING_MIDDLE        2
#define CS_COOKING_NEAR_END      3
#define CS_COOKING_LAST_FEW_SECS 4      // Can cancel with simple push instead of push-and-hold
#define CS_COOKING_COOK_EOC      5

//  Q U A L I T Y   T I M E R S 
//  We have quality timers (hold timers) for each side.  Note that the product we are running the quality
//  timer for might not be the same as the currently selected product.  For example, we could have just
//  cooked fries, and now be running a quality timer for fries, and the user can select "nuggets" at a 
//  different setpoint.  The quality timer continues to run for fries, even though nuggets are currently
//  selected.  If the QT times out for fries, the QT-EOC message must indicates the timer corresponds to 
//  fries.

//  Quality timer states:
#define QT_NOT_IN_USE  0      /*  No quality timer running  */
#define QT_TIMING      1      /*  Currently timing a hold period  */
#define QT_EOC         2      /*  Active hold timer has hit end-of-cycle  */

//  NOTE: The Quality Timers are SIGNED INTEGER values -- keep counting below 0:00 (but stop at some
//  negative value -- they won't wrap around to positive again).  We try to preserve Quality Timers
//  through Idle or Filter Lockout modes, etc.  However, if we power back on, or come out of Melt Mode
//  with 'expired' Quality Timers, we can tell how long ago they expired (if fryer stayed plugged in).
//  If we power up and see Quality Timers at -30 minutes, for example, we will simply discard them.
//  If more than 30 minutes past QT eoc, timers might have been from yesterday, etc.

#define QT_NEG_STOP_SECS      (-60*60)       //  Let QT Tmrs count down to -60 minutes (60 min past EOC)

//  c m _ p r o d _ s e l e c t _ p e n d i n g 
//  c m _ p r o d _ s e l e c t _ p e n d i n g _ t m r _ 1 6 h z
//  c m _ p r o d _ s e l e c t _ p e n d i n g _ p r o d _ n u m
//  For normal cook mode, when a user presses a product button, he must then follow up
//  by pressing the Timer button he wants the product to go to.  We'll display a
//  pending product selection for a limited time, and if no Timer buttons are pressed
//  within the opportunity time period, the pending display will automatically cancel.
//  Since all products are shared by all timers -- even on a split vat -- there is only
//  one, global set of product select variables.

extern uint8_t cm_idle_select_pending;     //  TRUE ==> User has activated the "Idle" key

extern uint8_t cm_prod_select_pending;     //  TRUE ==> User has activated a product key

extern uint8_t cm_prod_select_pending_prod_btn_num;  //  What prod_btn_num (0..9) (corresp to btns #1..#10)

extern uint8_t cm_prod_select_pending_prod_num;      //  What product (0..39) is assigned to this key

//  This timer used by both Idle select pending and Prod select pending
extern uint8_t cm_select_pending_tmr_16hz;      //  16hz down count timer -- stops at 0x00 (15+ secs)

// Set in cm_start_cook_cycle() and used by sv_enter_cook_quantity()
extern uint8_t cm_cook_side;


//  c m _ n e w _ d e d i c a t i o n _ t m r _ 1 6 h z
//  When we dedicate or undedicate a timer, we'll activate this little timer.
//  In case we are in "LOW TEMP" or recovery display, we will momentariy override
//  the display to show the new dedication status, until this timer expires.
extern uint8_t cm_new_dedication_tmr_16hz;
#define NEW_DEDICATION_DISP_16THS (3*16)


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
#define CM_READY_BEFORE_START_OK_SECS  (10)

//  c m _ c o o k _ i d l e _ s e c s
//  This clock is used to trigger automatic transitions from cook mode into standby idle.
//  It is also used in association with the Energy Save mode on Gas fryers.
//
//  The clock may be reset or held at 0 while cooking, or at any event that signals
//  activity that is supposed to hold off the auto-idle transition, like selecting a new
//  product, etc.
//
//  If the auto-idle is enabled, and the clock is allowed to count up past the trip point,
//  then the FryrMode.C code will request transition into Idle.

//  Now declared for each side: fm_left.cook_idle_secs, fm_right.cook_idle_secs
// extern uint16_t  cm_cook_idle_secs;    //  1 hz up-count clock -- held at 0 if below ready range



// #pragma memory = default

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++



/* ---------- F u n c t i o n   P r o t o t y p e s ---------- */

// #pragma function=banked
 
void cm_set_dedicated_mode( cook_group_type *this_side, uint8_t prod_btn_num );

void cm_set_multi_mode( cook_group_type *this_side );

void cm_validate_dedicated_prods_info( void );


void pu_init2_validate_cook_state_ctrl( void );

void reset_cook_state_ctrl( cook_group_type *this_side, uint8_t keep_quality_tmrs );     
#define KEEP_Q_TMRS  (TRUE)               //  TRUE: keep the quality timers, if valid
#define RESET_Q_TMRS (FALSE)              //  FALSE: specifically reset the quality timers


void cm_start_cook_cycle( cook_group_type *this_side, uint8_t tmr_num, uint8_t prod_btn_num, uint8_t prod_num );
                                            //  tmr_num 0 = Timer 1; tmr_num 1 = Timer 2

void cm_change_prod_while_cooking( cook_group_type *this_side, uint8_t tmr_num, 
                                        uint8_t new_prod_btn_num, uint8_t new_prod_num );
                                            //  tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
                                                                                        
void cm_stop_cook_cycle( cook_group_type *this_side, uint8_t tmr_num  );
                                            //  tmr_num 0 = Timer 1; tmr_num 1 = Timer 2

void cm_stop_quality_tmr( cook_group_type *this_side, uint8_t tmr_num  );
                                            //  tmr_num 0 = Timer 1; tmr_num 1 = Timer 2

void do_split_vat_cook_state_ctrl( cook_group_type *this_side );

void do_full_vat_cook_state_ctrl( void );

void keep_left_side_cook_status_disabled( void );

void cm_summarize_cooking_status_each_side_each_vat( void );

void cm_review_dedicated_prods( void );

// #pragma function=default
 

#endif // COOKMODE_H

/*  end of file  */

