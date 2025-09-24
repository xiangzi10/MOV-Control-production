/* *********************************************************************** */
/*                                                                         */
/*                  s v _ S p l i t V a t U s e r I o . C                  */
/*                                                                         */
/*                 1 2 - b u t t o n   C o n t r o l l e r                 */
/*                                                                         */
/*  This file supplies the normal operation mode user-io (cooking, etc).   */
/*  and error mode user io, which on the split vat fryer is independent    */
/*  on each side.  For example, one side of the fryer could have an error, */
/*  while the other side is doing a cook cycle.                            */
/* *********************************************************************** */

#include "MyDefs.h"

#include "Display_public.h"

#include "ActivityLog.h"
#include "CookMode.h"
#include "DataEntr.h"
#include "DefXXXXX.h"    /*  Default values, programming limits, etc  */
#include "DigInp.h"      /*  Digital Inputs  */
#include "Display.h"
#include "Errors.h"
#include "Filter.h"
#include "FryrMode.h"
#include "GatewayDataCollector.h"	// TT code.
#include "HeatCtrl.h"
#include "KeyInp.h"
#include "LegacyMain.h"
#include "Misc.h"
#include "Msgs.h"
#include "mvcMovCom.h"
#include "om_OilMgmt.h"
#include "OutpCtrl.h"    /*  Current requested setpoint temperature...  */
#include "Products.h"
#include "Prog.h"        //  "prog_mode_active" variable and definitions
#include "ProgMenu.h"    //  push-and-hold to activate Level 1 or 2, or Info Mode
#include "Put.h"
#include "PwrOnOff.h"
#include "Songs.h"
#include "SpkrCtrl.h"
#include "Stats.h"
#include "sv_SplitVatUserIo.h"
#include "SysParms.h"
#include "Text.h"
#include "tk_TimeKeeper.h"

/*  Other information variables  */

uint8_t lr_filter_key;

/*   V A R I A B L E   D E C L A R A T I O N S    */

uint8_t need_start_now_prompt;
uint8_t leftPromptUserPolish  = FALSE;
uint8_t rightPromptUserPolish = FALSE;
uint8_t up_substate           = 0;

/*  " L o c a l "   V a r i a b l e s   */
/*  These variablesa are declared static to hide them from other    */
/*  routines, and to let us use simple names without fear of conflict  */
/*  from other routines.                                               */

#if COOK_QUANTITY_ENABLED

/* Cook Quantity inputs */
static uint8_t sv_qty_substate;  // Defines the substates needed for having the user input the cook quantity when starting a new cook cycle.
enum eQTY_STATES
{
        QTY_STATE_INIT = 0,
        QTY_STATE_REQUESTING_INPUT,
#if HAS_SCK_COMMS
        QTY_STATE_SEND_RESULT,
#endif
        QTY_STATE_FINISHED,
        NUM_QTY_STATE
};

uint8_t cook_quantity;
uint8_t sv_cook_quantity_tmr_16hz;
#define COOK_QTY_REMINDER_ALARM_16Hz_DEFAULT  (16*3)  // Default time of 3 seconds before alerting the user to enter cook quantity.

enum eDisplayPopupSide
{
        NO_POPUP_DISPLAY_SIDE = 0,
        LEFT_SIDE_ONLY,
        RIGHT_SIDE_ONLY,
        LEFT_THEN_RIGHT_SIDE,
        RIGHT_THEN_LEFT_SIDE,
        NUM_SIDE_FLAGS
} sv_qty_input_side;
uint8_t sv_cook_qty_input_side;
uint8_t sv_cook_qty_timer_started_index;

#endif   //COOK_QUANTITY_ENABLED


/*  P r e s s   a n d   H o l d   t o   E x i t   M e l t   o r   C a n c e l   C o o k . . .
*
*  While in melt mode, we use one of the normal "p_h_function_xxx" variables to
*  implement the "push and hold a product button to exit melt mode" function.
*
*  While in Cook mode, we require the user to push and hold the TIMER button to
*  cancel a cook cycle early.  User does NOT have to hold button to cancel cook
*  when at the "*DONE*" indication, or within the first N seconds of the cook cycle,
*  when the user may be trying to cancel a wrong-product selection cook cycle, etc.  */


//  Melt Mode:  Press and hold Product Button to activate "Exit Melt?  Yes/No"
#define  P_H_EXIT_MELT 1                //  Melt Mode p&h function #1
#define  P_H_EXIT_MELT_16THS (4*16)     //  Press and hold 4 seconds to activate "Exit Melt?" prompt

//  Cook Mode: Press and hold Timer button to cancel a cook cycle
#define  P_H_CANCEL_COOK 1              //  Cook Mode p&h function #1
#define  P_H_CANCEL_16THS  16           //  Normal: Press and hold 1 second to kill cook cycle


/*  q t _ m i n u t e s 
*  This variable simply assists in the quality timer displays.  */
uint8_t  qt_minutes;

uint8_t    prod_btn_num;


#define  REMINDER_DELAY_SECS  (4)      //  Hold off for 4 seconds after cook start, after info display, etc.
#define  FILTER_TONES_SLOW_REPEAT_SECS  (10*60)   //  Repeat every 10 minutes if no cook cycles...
#define  FILTER_TONES_YES_NO_REPEAT_SECS  (10)   //  Repeat every 10 seconds until user responds Yes/No


// --------------------------------------------------------------------------------------
//   F u n c t i o n   P r o t o t y p e s
// --------------------------------------------------------------------------------------

#if COOK_QUANTITY_ENABLED
void sv_enter_cook_quantity( cook_group_type *this_side );
void sv_init_cook_quantity_state( uint8_t tmr_num, prod_type * prod_ptr );
#endif


// --------------------------------------------------------------------------------------
//  s e t p t s _ m a t c h ,   s e t p t s _ d o n t _ m a t c h
//
//  This routine should be called anytime we are comparing two setpoints or temperatures
//  to see if they match.  Due to the mapping between °F and °C some quirks arise, and
//  the easiest way to accomodate them is to allow any two setpoints that are within
//  1°F of each other to be considered a match.
//
//  Internally all setpoint temperatures are stored as °F values and all temperature
//  regulation is performed in °F.  If a control is set to operate in °C mode, it is
//  simply instructing the *display* routines to show °C values even though everything
//  internally is still handled as °F.
//
//  A problem arises due to the fact that °F <--> °C is not a one-to-one mapping in
//  both directions.  If a fryer is in °F mode and a product is set to 350°F, then the 
//  fryer is changed to °C mode, the setpoint is shown as 177°C.  However, a different
//  product that is programmed from scratch in °C mode as 177°C is stored internally
//  as 351°F.  So if we compare for exact setpoint match these two products -- which
//  both show as 177°C -- would be considered mismatched.  If cooking the first
//  product, the control would not allow the user to cook the second product.
//
//  An easy way around this is to simply allow a +/-1°F tolerance when comparing two
//  setpoints.  This routine would consider 350°F and 351°F to be a setpoint match.
//  On the other hand, 176°C maps to 349°F, and it would consider a 349°F product and
//  a 350°F product to be a match -- even though they show two different C values:
//  176°C and 177°C.
//
// --------------------------------------------------------------------------------------
static char setpts_match( int16_t temp1f, int16_t temp2f )
{
        //  Are the two values within 1°F of each other?
        if ( (temp1f >= temp2f-1) && (temp1f <= temp2f+1) ) return( TRUE );
        else return( FALSE );          
}

static char setpts_dont_match( int16_t temp1f, int16_t temp2f )
{
        //  Are the two values more than 1°F away from each other?
        if ( (temp1f < temp2f-1) || (temp1f > temp2f+1) ) return( TRUE );
        else return( FALSE );          
}


// --------------------------------------------------------------------------------------
//  s h o w _ r e c o v e r y _ t i m e 
//
//  If a recovery test is currently in progress, this routine shows the current running
//  time.  Otherwise, it shows the time from the most recent recovery test.
// --------------------------------------------------------------------------------------

static void show_recovery_time( uint8_t left_right )   //  'L'eft or 'R'ight
{
        uint16_t temp_word;

        //  We'll blink the recovery time if it exceeds the allowed time limit
        //  If recovery was Quit early, we'll alternate time with "QUIT"
        if ( left_right == 'L' )
        {
                put_ptr = &main_disp.digit[0];
                put_text( lcoded_recovery_text4[language_code] );

                //  NOTE: last_recovery_test_secs MSB == 1 ==> test was Quit -- did not complete
                if ( sys1.fryer_type & ft_SPLIT_VAT )
                        temp_word = left_vat.last_recovery_test_secs;
                else temp_word = right_vat.last_recovery_test_secs;

                if ( temp_word == 0 )
                        put_text( " ---" );
                else if ( (temp_word & 0x8000) && (blink_tmr & BLINK_2SEC) )
                        put_text( "QUIT" );
                else 
                {
                        temp_word = temp_word & 0x7FFF;    //  Get rid of the "Quit" bit
                        if ( (temp_word <= sys3.recovery_test_limit_secs) || (blink_tmr & BLINK_2HZ) )
                        {
                                disp_time_xx_xx( temp_word, &main_disp.digit[4] );
                                BIT_SET( main_disp.dec_pts, DIG5_COLON );
                        }
                }
        }

        else 
{
                put_ptr = &main_disp.digit[8];
                put_text( lcoded_recovery_text4[language_code] );

                //  NOTE: last_recovery_test_secs MSB == 1 ==> test was Quit -- did not complete
                temp_word = right_vat.last_recovery_test_secs;

                if ( temp_word == 0 ) put_text( " ---" );
                else if ( (temp_word & 0x8000) && (blink_tmr & BLINK_2SEC) ) put_text( "QUIT" );
                else 
                {
                        temp_word = temp_word & 0x7FFF;    //  Get rid of the "Quit" bit
                        if ( (temp_word <= sys3.recovery_test_limit_secs) || (blink_tmr & BLINK_2HZ) )
                        {
                                disp_time_xx_xx( temp_word, &main_disp.digit[12] );
                                BIT_SET( main_disp.dec_pts, DIG13_COLON );
                        }
                }
        }
}


//---------------------------------------------------------------------------------------
//  d o _ f i l t e r _ p r o m p t _ u s e r _ i o
//
//  This routine handles displaying a filter prompt message to the user
//---------------------------------------------------------------------------------------

void do_filter_prompt_user_io( vat_data_type *this_vat )
{
        // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
        //  " F I L T E R   N O W ? "  prompt.
        //  This routine includes the "Filter Now? Yes No" prompt and waits for the
        //  user's response.
        if ( (*this_vat).filter_prompt_code == fpc_ASK_FILTER_NOW )
        {
                //  Init ?
                if ( (*this_vat).filter_prompt_subcode == 0 )
                {
                        reset_msg_disp( (*this_vat).disp8_ptr );
                        start_song( filter_mode_song );

                        alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_NOW_YES_NO, (*this_vat).cooks_ended_since_filtered );

                        (*this_vat).filter_prompt_subcode = 1;
                }

                //  Displays: "Filter Now?" / "Yes No".
                //  Sound filter song again every other message.
                if ( need_disp_update )
                {
                        blink_yes_no_btn_leds( this_vat );

                        disp_msg( ask_filter_now_yes_no_msg, (*this_vat).disp8_ptr, 8 );
                        if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
                        {
                                //  Repeat the Filter Song every other message
                                start_song( filter_mode_song );
                                (*msg_mgr_ptr).displayed_cnt = 0;
                        }
                }
                //  Key Handlers:
                if ( new_key == (*this_vat).yes_btn )
                {
                        (*this_vat).filter_prompt_code = 0;

                        // >>> First attempt at MOV.  Turn off.
                        // Vat is turned off for filter operation.
                        //(*this_vat).virtual_on_off_switch = VIRTUAL_SW_OFF;

                        // >>> Current attempt.  Enter auto filter.

                        // These two steps are needed so oil mgmt io routine is seen.
                        //(*this_vat).filter_menu_code = fmc_ASK_AUTO_FILTER;
                        //(*this_vat).filter_menu_subcode = 0;

                        //  Activate "Quick Filter" for this side
                        om_set_oil_mgmt_mode( this_vat, QUICK_FILTER );
                        (*this_vat).af_activated_from_filter_now_prompt = TRUE;
                        (*this_vat).oil_mgmt_clk_16hz = 0;

                        start_song( medium_beep_song );
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
                                                 log_FILTER_NOW_YES_NO, log_YES );
                        new_key = 0;
                }
                else if ( new_key == (*this_vat).no_btn )
                {
                        (*this_vat).filter_prompt_code = 0;

                        //  Declined: give user a "filter counts" extension
                        decline_filter( this_vat );
                        start_song( good_entry_song );
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
                                                 log_FILTER_NOW_YES_NO, log_NO );
                        new_key = 0;
                }
        }

        // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

        //  "FILTER IN USE":  This item is activated if the user tries to activate
        //  the filter menu on this vat when the other vat on this control already
        //  has the Filter Menu activated, or is already filtering.
        else if ( (*this_vat).filter_prompt_code == fpc_FILTER_IN_USE )
        {
                if ( (*this_vat).filter_prompt_subcode == 0 )
                {
                        reset_msg_disp( (*this_vat).disp8_ptr );
                        tmp_info_disp_code = 0;
                        (*this_vat).filter_prompt_subcode = 1;
                }

                //  Displays
                if ( need_disp_update )
                {
                        disp_msg( filter_in_use_msg, (*this_vat).disp8_ptr, 8 );

                        if ( (*msg_mgr_ptr).displayed_cnt >= 1 )
                        {
                                (*this_vat).filter_prompt_code = 0;
                        }
                }

                //  Key Handlers:  No key handler here.  Exit when message is done.

        }

        // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
        //  "OPEN PURGE VALVE":  This item is activated if the user has run a filter
        //  operation that has closed the purge valve.  After a time delay, if no other
        //  control runs a filter requiring the purge valve be closed, a prompt is
        //  displayed to tell the user to reopen the purge valve.
        else if ( (*this_vat).filter_prompt_code == fpc_ASK_OPEN_PURGE_VALVE )
        {
                //  Init ?
                if ( (*this_vat).filter_prompt_subcode == 0 )
                {
                        reset_msg_disp( (*this_vat).disp8_ptr );
                        start_song( open_purge_valve_song );

                        (*this_vat).filter_prompt_subcode++;
                }
                else
                {
                        //  Displays: "OPEN PURGE VALVE" / "CONFIRM".
                        //  Sound filter song again every other message.
                        if ( need_disp_update )
                        {
                                if ( blink_tmr & BLINK_2HZ )
                                        BIT_SET( misc_leds, (*this_vat).yes_btn_led );

                                disp_msg( open_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
                                if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
                                {
                                        //  Repeat the Open Purge Valve Song every other message
                                        start_song( open_purge_valve_song );
                                        (*msg_mgr_ptr).displayed_cnt = 0;
                                }
                        }

                        //  Key Handlers:
                        if ( new_key == (*this_vat).yes_btn )
                        {
                                (*this_vat).filter_prompt_code = fpc_INACTIVE;
                                //        start_song( good_entry_song );

                                this_vat->filter_open_purge_valve_msg_status = PURGE_MSG_USER_ACKNOWLEDGED;

                                alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_OPENED_PURGE_VALVE, 0 );
                                new_key = 0;  // consume key
                        }
                }
        }
#endif

        // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

        //  Invalid?  Reset the menu
        else (*this_vat).filter_prompt_code = 0;

        //  J u s t   C a n c e l e d   T h e   P r o m p t ?
        //  If we were doing one of the above prompts and we just canceled it,
        //  kill the "filter display active" flag right now.  Otherwise, at the
        //  next display pass -- if we don't call the filter state machine first --
        //  we might end up calling the display routine for Idle or Topoff, for
        //  example, which really don't have anything to display UNLESS we have
        //  a prompt or filter menu, etc.  (could get brief "OM-IDLE" display, etc.)
        //  if ( (*this_vat).filter_prompt_code == 0 )
        //       (*this_vat).filter_disp_active = FALSE;

}


/*-----------------------------------------------------------------------------
*  d o _ t m p _ i n f o _ d i s p _ u s e r _ i o (  )
*
*  This routine ONLY updates the main display digits.
*-----------------------------------------------------------------------------*/
#define TMP_INFO_HANG_16THS  (5*16)
#define FILTER_INFO_HANG_16THS  (5*16)

#define TMP_INFO_EXIT_16THS  (1)        //  Brief exit display

static void do_tmp_info_disp_user_io( void )
{
        int16_t           TempInt16;
        hour_min_sec_t    temp_hms;

        //  (Main loop clears all display digits and turns off all leds/dec pts.)

        if ( need_disp_update )
        {
                //  If we are in "latched on " mode, blink the LED above the down button --  
                //  thats the button the user can press to "unlatch" info mode...
                if ( tmp_info_latched_on && (blink_tmr & BLINK_4HZ) )
                        BIT_SET( misc_leds, DOWN_ARROW_LED );

                //  Now update the main display according to current info step...
                switch ( tmp_info_disp_code )
                {

#define TMP_BTN_DISP_FIRST_STEP   1
                        case 1:
                                //  ------------------- T E M P E R A T U R E -------------------
                                //  Display actual pot temperature
                                put_ptr = &main_disp.digit[2];
                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                        put_tmp_reading( left_vat.oil_tmp_f, left_vat.oil_tmp_status );
                                else put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
                                put_ptr = &main_disp.digit[10];
                                put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );

                                break;

                        case 2:
                                //  ---------------------- S E T P O I N T ----------------------
                                //  Display the current regulating setpoint 
                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                        TempInt16 = left_vat.req_oil_tmp_setpt_f;
                                else TempInt16 = right_vat.req_oil_tmp_setpt_f;

                                put_ptr = &main_disp.digit[0];
                                put_text( "SP " );
                                if ( TempInt16 == REQ_OIL_TMP_HEAT_OFF ) put_text( " OFF" );
                                else put_tmp_value( TempInt16 );

                                put_ptr = &main_disp.digit[8];
                                put_text( "SP " );
                                if ( right_vat.req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF ) put_text( " OFF" );
                                else put_tmp_value( right_vat.req_oil_tmp_setpt_f );
                                break;

#define TMP_BTN_DISP_LAST_STEP   2


#define INFO_BTN_DISP_FIRST_STEP   3
                        case 3:
                                //  ---------------------- R E C O V E R Y ----------------------
                                //  Display the most recent recovery test info
                                show_recovery_time( 'L' );
                                show_recovery_time( 'R' );
                                break;

#define INFO_BTN_LANGUAGE_SELECT_STEP 4
                        case 4:
                                //  ---------------------- L A N G U A G E ----------------------
                                //  Let the user select between Primary and Secondary Language
                                put_ptr = &main_disp.digit[0];
                                if ( sys3.language_code <= MAX_LCODE )
                                {
                                        put_text( lcode_key_text8[sys3.language_code] );
                                        if ( blink_tmr & BLINK_2HZ )
                                                BIT_SET( misc_leds, LEFT_CHECKMARK_LED+LEFT_TMR1_BTN_LED );
                                }

                                put_ptr = &main_disp.digit[8];
                                if ( sys3.second_language_code <= MAX_LCODE )
                                {
                                        put_text( lcode_key_text8[sys3.second_language_code] );
                                        if ( blink_tmr & BLINK_2HZ )
                                                BIT_SET( misc_leds, RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED );
                                }
                                break;

#define INFO_BTN_SPKR_VOL_SELECT_STEP 5
                        case 5:
                                //  ---------------------  S P K R   V O L  --------------------
                                //  Let the user select between Primary and Secondary Volume Setting
                                put_ptr = &main_disp.digit[0];
                                put_text( "VOL= " );
                                put_xdig( sys3.user_defined_spkr_vol );
                                if ( blink_tmr & BLINK_2HZ )
                                        BIT_SET( misc_leds, LEFT_CHECKMARK_LED+LEFT_TMR1_BTN_LED );

                                put_ptr = &main_disp.digit[8];
                                put_text( "VOL= " );
                                put_xdig( sys3.second_spkr_vol );
                                if ( blink_tmr & BLINK_2HZ )
                                        BIT_SET( misc_leds, RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED );
                                break;

#define INFO_BTN_DISP_LAST_STEP  5


#define FILTER_BTN_DISP_FIRST_STEP  6
                        case 6:
                                //  ---------------------  F I L T E R S   R E M  -----------------------
                                {
                                        //  Display filter cycles accumulation 
                                        uint8_t  left_rem;
                                        uint8_t  left_reason;
                                        uint8_t  right_rem;
                                        uint8_t  right_reason;
                                        uint8_t  final_reason;

                                        //  NOTE: These definitions are used only locally by this display routine
#define x_NFP     5
#define x_PAD     4      //  NOTE: PAD / BSY / AFR do NOT match dar_REASON values!
#define x_BSY     3      //  (Add 1 to dar_REASON to convert to x_RSN)
#define x_AFR     2
#define x_TMP     1

                                        //  Reset the reasons for each side.
                                        left_reason = 0;
                                        right_reason = 0;                    

                                        //  Get filter cycles remaining for each side
                                        if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                left_rem = filter_cycles_rem( &left_vat );
                                        else left_rem = 0;

                                        right_rem = filter_cycles_rem( &right_vat );


                                        //  If "NO FILTER PERIOD" (AIF Clock) we ALWAYS show "NFP" -- 
                                        //  even if we aren't down to 0 cook cycles left on either side
                                        if ( fl_DoNotDisturbPeriod )
                                        {
                                                //  "No Filter Period" always overrides other reasons.
                                                final_reason = x_NFP;
                                        }

                                        else 
                                {
                                                //  ---  L E F T   V A T  ---
                                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                {
                                                        //  We don't display reason if the fryer is off or is cooking, 
                                                        //  or not down to 0 counts remaining yet, etc.
                                                        if ( (left_rem > 0) || (left_vat.cooking_right_now)
                                                                || (left_vat.fryer_on_off_mode == fm_FRYER_OFF)
                                                                || (left_vat.fryer_mode != fm_COOK_MODE) )
                                                        {
                                                                //  Keep left_reason = 0. 
                                                        }
                                                        else if ( left_vat.low_tmp_condition )
                                                        {
                                                                //  Else no global reason, but don't ask until we're back to temp
                                                                left_reason = x_TMP;
                                                        }
                                                }

                                                //  ---  R I G H T   V A T  ---
                                                //  We don't display reason if the fryer is off or is cooking, 
                                                //  or not down to 0 counts remaining yet, etc.
                                                if ( (right_rem > 0) || (right_vat.cooking_right_now)
                                                        || (right_vat.fryer_on_off_mode == fm_FRYER_OFF)
                                                        || (right_vat.fryer_mode != fm_COOK_MODE) )
                                                {
                                                        //  Keep right_reason = 0. 
                                                }
                                                else if ( right_vat.low_tmp_condition )
                                                {
                                                        //  Else no global reason, but don't ask until we're back to temp
                                                        right_reason = x_TMP;
                                                }

                                                //  Get a final reason for display based on left, right reasons.
                                                //  (If full vat, left_reason will always be 0 at this point...)
                                                if ( left_reason == 0 )
                                                        final_reason = right_reason;  //  right reason could also be 0...
                                                else if ( right_reason == 0 )
                                                        final_reason = left_reason;   //  already know left reason != 0
                                                else 
                                                {
                                                        //  Both left and right have a reason -- pick the higher priority
                                                        final_reason = left_reason;
                                                        if ( right_reason > left_reason ) final_reason = right_reason;
                                                }

                                        }                              

                                        //  D i s p l a y   C y c l e s   R e m a i n i n g ,   o p t i o n a l   R e a s o n
                                        disp_msg( info_filter_rem_msg, &main_disp.digit[0], 8 );

                                        if ( final_reason == 0 )
                                        {
                                                //  Show just the cycles rem.  We don't have a reason to display.

                                                //  If split vat, show left vat cycles remaining 
                                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                {
                                                        put_ptr = &main_disp.digit[8];
                                                        put_2dig( left_rem, ZBLANK_YES );
                                                }
                                                //  Always show right vat cycles remaining
                                                put_ptr = &main_disp.digit[12];
                                                put_2dig( right_rem, ZBLANK_YES );
                                        }
                                        else {
                                                //  Else we have a "reason" to display.  Show cycle rem scrunched up at left.

                                                //  If split vat, show left vat and right vat both scrunched up
                                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                {
                                                        put_ptr = &main_disp.digit[8];
                                                        if ( right_rem <= 9 )
                                                        {
                                                                put_2dig( left_rem, ZBLANK_YES );
                                                                put_2dig( right_rem, ZBLANK_YES );
                                                        }
                                                        else 
                                                {
                                                                put_xdig( left_rem );
                                                                *put_ptr++ = ' ';
                                                                put_xdig( right_rem );
                                                        }
                                                }
                                                //  Else only need to show right vat (use left half of display)
                                                else 
                                        {
                                                        put_ptr = &main_disp.digit[10];
                                                        put_2dig( right_rem, ZBLANK_YES );
                                                }

                                                //  Now show the "reason" in the last three digits                         
                                                if ( blink_tmr & BLINK_1HZ )
                                                {
                                                        if ( final_reason == x_BSY )
                                                        {
                                                                //  Filter already in use somewhere else
                                                                main_disp.digit[13] = 'B';
                                                                main_disp.digit[14] = 'S';
                                                                main_disp.digit[15] = 'Y';
                                                        }

                                                        else if ( final_reason == x_AFR )
                                                        {
                                                                //  Some other vat just filtered and not back to setpoint yet
                                                                main_disp.digit[13] = 'A';
                                                                main_disp.digit[14] = 'F';
                                                                main_disp.digit[15] = 'R';
                                                        }

                                                        else if ( final_reason == x_NFP )
                                                        {
                                                                //  This vat blocked by Time Period (only affects this control)
                                                                main_disp.digit[13] = 'N';
                                                                main_disp.digit[14] = 'F';
                                                                main_disp.digit[15] = 'P';
                                                        }

                                                        else if ( final_reason == x_TMP )
                                                        {
                                                                //  0 cycles but must heat back to temp before asking to filter
                                                                main_disp.digit[13] = 'T';
                                                                main_disp.digit[14] = 'M';
                                                                main_disp.digit[15] = 'P';
                                                        }
                                                }


                                        }

                                }    //  <-- need this one because local variables are declared in this block     
                                break;

                        case 7:
                                //  Time and Date of most recent filter cycle
                                if ( tmp_info_disp_tmr > 32 )
                                {    //  Left Time, Right Time initially
                                        if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                conv_ctime_to_hms( left_vat.last_filter_ctime, &temp_hms );
                                        else conv_ctime_to_hms( right_vat.last_filter_ctime, &temp_hms );

                                        disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[0] );
                                        BIT_SET( main_disp.dec_pts, DIG1_COLON );

                                        conv_ctime_to_hms( right_vat.last_filter_ctime, &temp_hms );
                                        disp_tod_hh_mm_5dig( temp_hms.hour, temp_hms.min, &main_disp.digit[8] );
                                        BIT_SET( main_disp.dec_pts, DIG9_COLON );
                                }
                                else {    //  Left Date, Right Date for last two seconds
                                        put_ptr = &main_disp.digit[0];
                                        if ( sys1.fryer_type & ft_SPLIT_VAT )
                                                put_date_xx_xx_xx( left_vat.last_filter_cdate );
                                        else put_date_xx_xx_xx( right_vat.last_filter_cdate );

                                        put_ptr = &main_disp.digit[8];
                                        put_date_xx_xx_xx( right_vat.last_filter_cdate );
                                }
                                break;

#define FILTER_BTN_DISP_LAST_STEP  7

#define TMP_INFO_EXIT_STEP 97
                        case 97:      //  Auto exit: no button pressed for X seconds...
                                put_ptr = &main_disp.digit[0];
                                put_text( "                " );
                                break;

                        case 98:
                                //  MAIN LOOP'S PER SECOND
                                put_ptr = &main_disp.digit[0];
                                put_text( "MAIN LPSxxxx/SEC" );
                                put_ptr = &main_disp.digit[8];
                                put_4dig( main_loops_per_sec, ZBLANK_YES );
                                break;

                        case 99:
                                //  LONWORKS   WINK
                                put_ptr = &main_disp.digit[0];
                                if (blink_tmr & BLINK_4HZ) put_text( "LONWORKS  WINK" );
                                break;



                        default:
                                /*  Else invalid?  */
                                tmp_info_disp_code = 0;
                }               
        }

        //  ----------------  K E Y   H A N D L E R  -----------------
        //  Most keys simply left unhandled so global handler gets them
        if ( (tmp_info_disp_code == INFO_BTN_LANGUAGE_SELECT_STEP)
                || (tmp_info_disp_code == INFO_BTN_SPKR_VOL_SELECT_STEP) )
        {
                if ( (new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY) )
                {
                        if ( tmp_info_disp_code == INFO_BTN_LANGUAGE_SELECT_STEP )
                                use_second_language = FALSE;
                        else use_second_spkr_vol = FALSE;
                        start_song( good_event_song );

                        tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                        tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
                        new_key = 0;
                }
                else if ( (new_key == RIGHT_TMR1_KEY) || (new_key == RIGHT_TMR2_KEY) )
                {
                        if ( tmp_info_disp_code == INFO_BTN_LANGUAGE_SELECT_STEP )
                                use_second_language = TRUE;
                        else use_second_spkr_vol = TRUE;
                        start_song( good_event_song );

                        tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                        tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
                        new_key = 0;
                }
        }

        //  --------  T m p / I n f o   D i s p l a y   d o n e ?  ---------
        if ( (tmp_info_disp_tmr == 0) && (tmp_info_latched_on == FALSE) )
        {
                //  Info mode done -- reset the code to "inactive"
                if ( tmp_info_disp_code != TMP_INFO_EXIT_STEP )
                {
                        tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                        tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
                }
                else
                {
                        tmp_info_disp_code = 0;

                        //  Reset msg display to start fresh at whatever mode we return to
                        reset_all_msg_disp();
                        global_disp_tmr = 0;
                }
        }
}


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ n e x t _ t m p _ b t n _ d i s p _ s t e p
//
//  This routine advances to the "next" step of the temperature info display.
//  If the tmp/info display override is not currently active, for example,
//  then this routine activates the first tmp/info step.  If the tmp/info display 
//  IS already active, then this routine advances to the next item.
//---------------------------------------------------------------------------------------
static void activate_next_tmp_btn_disp_step( void )
{
        //  If on LonWorks "WINK" display, simply toggle it off
        if ( tmp_info_disp_code == LONWORKS_WINK )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  If Tmp Btn Display not currently active, or already on last step, 
        //  then start on the first Tmp Btn Display step
        else if ( (tmp_info_disp_code < TMP_BTN_DISP_FIRST_STEP)
                || (tmp_info_disp_code > TMP_BTN_DISP_LAST_STEP) )
        {
                tmp_info_disp_code = TMP_BTN_DISP_FIRST_STEP;
                tmp_info_disp_tmr = TMP_INFO_HANG_16THS;
        }
        //  Else if ON last step for this button, toggle tmp disp off again
        else if ( tmp_info_disp_code == TMP_BTN_DISP_LAST_STEP )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  Else already active: advance to next step in Tmp Btn Display
        else {
                tmp_info_disp_code++;
                tmp_info_disp_tmr = TMP_INFO_HANG_16THS;
        }

        //  Reset the "latched" flag to OFF each time INFO button is pressed???
        tmp_info_latched_on = FALSE;

        global_disp_tmr = 0;    //  reset the normal display timer when tmp_info mode activated
        reset_all_msg_disp();

        //  Reset the blink timer...  (important for time/date display, used to alternate formats)
        set_blink_tmr( 0xFF );
}


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ n e x t _ i n f o _ b t n _ d i s p _ s t e p
//
//  This routine advances to the "next" step of the temperature info display.
//  If the tmp/info display override is not currently active, for example,
//  then this routine activates the first tmp/info step.  If the tmp/info display 
//  IS already active, then this routine advances to the next item.
//---------------------------------------------------------------------------------------
static void activate_next_info_btn_disp_step( void )
{
        //  If on LonWorks "WINK" display, simply toggle it off
        if ( tmp_info_disp_code == LONWORKS_WINK )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  If Info Btn Display not currently active, or already past last step, 
        //  then start on the first Info Btn Display step
        else if ( (tmp_info_disp_code < INFO_BTN_DISP_FIRST_STEP)
                || (tmp_info_disp_code > INFO_BTN_DISP_LAST_STEP) )
        {
                tmp_info_disp_code = INFO_BTN_DISP_FIRST_STEP;
                tmp_info_disp_tmr = TMP_INFO_HANG_16THS;
        }
        //  Else if ON last step for this button, toggle info disp off again
        else if ( tmp_info_disp_code == INFO_BTN_DISP_LAST_STEP )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  Else already active: advance to next step in Tmp Btn Display
        else {
                tmp_info_disp_code++;
                tmp_info_disp_tmr = TMP_INFO_HANG_16THS;
        }

        //  OVERRIDE: If we just landed on the "Language Select" step, but second language
        //  is disabled (ie "none"), then exit info button display (Language Select is 2nd last step)
        if ( (tmp_info_disp_code == INFO_BTN_LANGUAGE_SELECT_STEP)
                && (sys3.second_language_code > MAX_LCODE) )    // 0xFF ==> feature disabled
        {
                tmp_info_disp_code++;
                tmp_info_disp_tmr = TMP_INFO_HANG_16THS;
        }

        //  OVERRIDE: If we just landed on the "Volume Select" step, but second volume
        //  is disabled (ie "none"), then exit info button display (Volume Select is last step)
        if ( (tmp_info_disp_code == INFO_BTN_SPKR_VOL_SELECT_STEP)
                && (sys3.second_spkr_vol > SPKR_MAX_VOL) )   // 0xFF ==> feature disabled
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }

        //  Reset the "latched" flag to OFF each time INFO button is pressed???
        tmp_info_latched_on = FALSE;

        global_disp_tmr = 0;    //  reset the normal display timer when tmp_info mode activated
        reset_all_msg_disp();

        //  Reset the blink timer...  (important for time/date display, used to alternate formats)
        set_blink_tmr( 0xFF );
}


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ n e x t _ f i l t e r _ b t n _ d i s p _ s t e p
//
//  This routine advances to the "next" step of the temperature info display.
//  If the tmp/info display override is not currently active, for example,
//  then this routine activates the first tmp/info step.  If the tmp/info display 
//  IS already active, then this routine advances to the next item.
//---------------------------------------------------------------------------------------
static void activate_next_filter_btn_disp_step( void )
{
        //  If on LonWorks "WINK" display, simply toggle it off
        if ( tmp_info_disp_code == LONWORKS_WINK )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  If Filter Btn Display not currently active, or already on last step, 
        //  then start on the first Filter Btn Display step
        else if ( (tmp_info_disp_code < FILTER_BTN_DISP_FIRST_STEP)
                || (tmp_info_disp_code > FILTER_BTN_DISP_LAST_STEP) )
        {
                tmp_info_disp_code = FILTER_BTN_DISP_FIRST_STEP;
                tmp_info_disp_tmr = FILTER_INFO_HANG_16THS;
        }
        //  Else if ON last step for this button, toggle filter disp off again
        else if ( tmp_info_disp_code == FILTER_BTN_DISP_LAST_STEP )
        {
                tmp_info_disp_code = TMP_INFO_EXIT_STEP;
                tmp_info_disp_tmr = TMP_INFO_EXIT_16THS;
        }
        //  Else already active: advance to next step in Filter Btn Display
        else {
                tmp_info_disp_code++;
                tmp_info_disp_tmr = FILTER_INFO_HANG_16THS;
        }

        //  Reset the "latched" flag to OFF each time INFO button is pressed???
        tmp_info_latched_on = FALSE;

        global_disp_tmr = 0;    //  reset the normal display timer when tmp_info mode activated
        reset_all_msg_disp();

        //  Reset the blink timer...  (important for time/date display, used to alternate formats)
        set_blink_tmr( 0xFF );
}


// **************************************************************************************
// **************************************************************************************
//                      E R R O R   M O D E   R O U T I N E S
// **************************************************************************************
// **************************************************************************************


//---------------------------------------------------------------------------------------
//  d o _ c o n f i r m _ p o t _ f i l l e d _ i o
//
//  This routine provides handling for when the "vat.is_pot_filled_code" is > 0,
//  indicating that we need the user to confirm for us that the pot is filled
//  before we will resume heating.
//---------------------------------------------------------------------------------------
static void do_confirm_pot_filled_io( vat_data_type *this_vat )
{
        if ( (*this_vat).is_pot_filled_code == ipf_NEED_CONFIRMATION )
        {
                (*this_vat).is_pot_filled_code = ipf_ASK_IS_POT_FILLED;
                alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_POT_FILLED, 0 );
        }


        //  S u b s t e p   2 :  User told us NO -- pot is NOT filled!
        if ( (*this_vat).is_pot_filled_code == ipf_KEEP_OFF_UNTIL_FILLED )
        {
                //  Locked out!  User told us NO, pot was NOT filled.  We now lock 
                //  out in a mode that tells the user to turn the power off until filled.
                if ( need_disp_update )
                {
                        disp_msg( keep_off_until_filled_msg, (*this_vat).disp8_ptr, 8 );

                        //  Once message has been displayed, we will turn this vat to -OFF- mode
                        if ( msg_is_done() )
                        {
                                //  Turning OFF will also cancel this display
                                //  (This display routine called only when vat is on...)
                                (*this_vat).virtual_on_off_switch = VIRTUAL_SW_OFF;
                        }
                }
        }

        //  S u b s t e p   1 :   Still prompting "IS POT FILLED?  YES NO"
        else 
{
                //  Alternate "IS POT FILLED ?"  and "YES NO" messages
                if ( need_disp_update )
                {
                        //  Query beeps encoded directly in the message
                        disp_msg( is_pot_filled_yes_no_with_beeps_msg, (*this_vat).disp8_ptr, 8 );

                        //  Want user to confirm with the [1] (Yes) or the [2] (Cancel) button
                        blink_yes_no_btn_leds( this_vat );
                }

                //  K e y   H a n d l e r
                if ( new_key == 0 )
                {
                        //  no key received
                }
                else if ( new_key == (*this_vat).yes_btn )   //  Timer #1 (YES) button
                {
                        //  User just TOLD US that the pot IS filled.  Clear the error and proceed.
                        (*this_vat).is_pot_filled_code = 0;
                        start_song ( short_beep_song );
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_YES );

                        //  User said "YES" to "Is Pot Filled?" prompt -- hope he was right
                        (*this_vat).possible_high_limit_cause_code = 'Y'; // 'Y'es
                        (*this_vat).possible_high_limit_cause_secs = 0;

                        //  If last thing seen was that user did a Drain To Pan, but did NOT do
                        //  a subsequent Fill Pot From Pan, and he now tells us pot is full, and we
                        //  see "cool" oil temp, then we'll presume he did a drain to pan and disposed
                        //  of the old oil, and refilled with new oil (either by bulk or manual fill).
                        //  If oil is hot, maybe he removed pan and poured it back in??? (don't count)
                        if ( ((*this_vat).drained_to_pan_but_not_yet_returned == TRUE)
                                && ((*this_vat).oil_tmp_f <= dtpbnyr_NEW_OIL_MAX_TMP_F) )
                        {
                                //  Looks like he did a "Drain to Pan" dispose operation -- count it!
                                //  (But not on a brand new fryer with < 1 hr of use -- see below)
                                if ( (this_vat == &left_vat) && (stats1.left_cook_secs >= 60*60) )
                                        rt_left_vat_disposed_event_yn = YN_YES;
                                else if ( (this_vat == &right_vat) && (stats1.right_cook_secs >= 60*60) )
                                        rt_right_vat_disposed_event_yn = YN_YES;

                                //  Note: Don't tally a dispose on a brand new fryer ( < 1 hr of cook time).
                                //  Drain to Pan might have been from mfg mode drain left open, or
                                //  maybe tech messing with new fryer and testing it, etc.
                                //  First power up in the field with new oil should not tally a dispose.
                        }

                        (*this_vat).drained_to_pan_but_not_yet_returned = FALSE;  

                        new_key = 0;
                }
                else if ( new_key == (*this_vat).no_btn )   //  Timer #2 (NO) button
                {
                        //  User just TOLD US that the pot IS NOT filled.  Go to substep 3, where we
                        //  basically lock out and tell him to turn the fryer off until filled.
                        (*this_vat).is_pot_filled_code = ipf_KEEP_OFF_UNTIL_FILLED;
                        start_song ( long_beep_song );
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_NO );
                        new_key = 0;
                }
        }

        //  Else pass other keys back to main user-io block below
}


//---------------------------------------------------------------------------------------
//  d o _ r e c o v e r y _ f a u l t _ r e m i n d e r _ i o
//
//  This routine provides handling for the sys_err_code value that indicates we need 
//  to signal the reminder message (every hour) after having two, consec bad recoveries
//---------------------------------------------------------------------------------------
static void do_recovery_fault_reminder_io( vat_data_type *this_vat )
{
        if ( (*this_vat).err_report_substep == 0 )
        {
                alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_RECOVERY_FAULT_REMINDER, 0 );
                (*this_vat).err_report_substep = 1;
        }

        //  "RECOVERY FAULT", "CALL SERVICE"
        if ( need_disp_update )
        {
                //  Query beeps encoded directly in the message
                disp_msg( recovery_fault_reminder_msg, (*this_vat).disp8_ptr, 8 );

                //  Want user to confirm with the [1] (Yes) button
                if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  K e y   H a n d l e r
        if ( new_key == 0 )
        {
                //  no key received
        }
        else if ( new_key == (*this_vat).yes_btn )   //  Timer #1 (YES) button
        {
                //  Load up the delay timer again (this effectively cancels the error)
                (*this_vat).recovery_fault_msg_delay_secs = RECOVERY_FAULT_REPEAT_SECS;
                //  And reset the error code
                (*this_vat).sys_err_code = E0_NO_ERROR;

                start_song ( good_event_song );
                //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.
                alog_add_to_activity_log( this_vat, log_USER_RESPONSE, 
                                         log_RECOVERY_FAULT_REMINDER, log_YES );
                new_key = 0;
        }

}


/*-----------------------------------------------------------------------------
*  p l a y _ e r r _ s i r e n
*
*  This routine provides system error reporting mode.
*-----------------------------------------------------------------------------*/
void play_err_siren( void )
{
        /*  Typical error response:  periodic siren until error acknowledged or vanishes  */

        /*  We want to play the error song every 4th time the error message is played.
        *  If the current message has been played 4 times, time to reset and play siren again.  */

        /*  >>> FOR NOW -- repeat siren every 15 seconds...  */
        if ( song_repeat_tmr_16hz == 0 )
        {
                start_song( error_siren_song );
                song_repeat_tmr_16hz = (15<<4);
        }
}


/*-------------------------------------------------------------------------------------------------------------
*  d i s p _ s y s _ e r r _ c o d e _ a n d _ m s g 
*
*  This routine simply displays the error code and the associated message.  No xxxkey handling is performed here.
*  This routine should only be called when "need_disp_update" is TRUE.
*
*  The main purpose of splitting this out into a separate routine is to let mfg mode share the normal
*  error display code while running the final test fryer operation.
*------------------------------------------------------------------------------------------------------------- */
void disp_sys_err_code_and_msg( vat_data_type *this_vat )
{
        uint8_t temp_byte;

        //  Report the error message...  "E-6", for example, is included in the xxx_error_msg
        switch ( (*this_vat).sys_err_code )
        {
                case E4_CPU_TOO_HOT:
                        disp_msg( cpu_too_hot_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E5_OIL_TMP_TOO_HOT: 
                        put_ptr = &msg_sub_digit[0];
                        put_tmp_reading( (*this_vat).oil_tmp_f, (*this_vat).oil_tmp_status );
                        disp_msg( oil_tmp_too_hot_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E6_OIL_TMP_SENSOR_FAILED:
                        //  E-6A = OPEN;  E-6B = SHORTED
                        msg_sub_digit[0] = (*this_vat).sys_err_letter;
                        disp_msg( oil_tmp_sensor_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E10_MECH_HIGH_LIMIT:
                        //  E-10x:  'x' identifies circumstances that might have lead to H/L trip
                        //  msg_sub_digit[0] = (*this_vat).sys_err_letter;

                        //  E-10: *hide* the "cause" letter (A, B, C, D, M, Y, etc) for live display!
                        //  We *do* log the letter and show it in the E-Log display, but we'll
                        //  keep the live error display simple here and just show "E-10".
                        msg_sub_digit[0] = ' ';

                        if ( sys1.fryer_type & ft_GAS )
                                disp_msg( mech_high_limit_error_gas_msg, (*this_vat).disp8_ptr, 8 );
                        else disp_msg( mech_high_limit_error_elec_s100_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E15_DRAIN_OPEN_ERR:
                        disp_msg( drain_open_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E20_GAS_CTRL_FAILURE: 
                        if ( (*this_vat).sys_err_letter == E20A_FAN_SW_STUCK_CLOSED )
                                disp_msg( fan_sw_stuck_closed_error_msg, (*this_vat).disp8_ptr, 8 );
                        else if ( (*this_vat).sys_err_letter == E20B_FAN_FAILURE )
                                disp_msg( no_draft_error_msg, (*this_vat).disp8_ptr, 8 );
                        else disp_msg( ignition_failure_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E21_SLOW_RECOVERY: 
                        if ( (*this_vat).consec_recovery_faults_cnt >= 2 ) 
                                disp_msg( recovery_fault_call_service_error_msg, (*this_vat).disp8_ptr, 8 );
                        else disp_msg( recovery_fault_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E22_HEAT_FAILURE: 
                        if ( sys1.fryer_type & ft_GAS )
                                disp_msg( gas_heat_failure_error_msg, (*this_vat).disp8_ptr, 8 );
                        else disp_msg( elec_heat_failure_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E31_ELEMENTS_ARE_UP:
                        disp_msg( elements_are_up_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E41_DATA_LOSS:
                        //  Could be product data we lost, could be system data we lost...
                        if ( (*this_vat).sys_err_letter == E41S_SYS_DATA )
                                disp_msg( sys_data_total_loss_error_msg, (*this_vat).disp8_ptr, 8 );
                        else 
                        {
                                //  Looks like product data!  "sys_err_data" gives us index 0..39  
                                //  Calculate product number 1..40 for message display.
                                temp_byte = (*this_vat).sys_err_data + 1;
                                //  Message substitution digits 0..3 should be product number + dash:  
                                //    "1- ",   "2- ",   "3- ",    "9- ",   "10-",   "11-",   "12-"
                                put_ptr = &msg_sub_digit[0];
                                if ( temp_byte <= 9 )
                                        put_1dig( temp_byte );
                                else put_2dig( temp_byte, ZBLANK_NO );
                                *put_ptr++ = '-';
                                *put_ptr++ = ' ';   /*  Won't hurt to blank msg_sub[3] here if p-nbr was 2 digits...  */
                                disp_msg( prod_data_total_loss_error_msg, (*this_vat).disp8_ptr, 8 );
                        }
                        break;

                /*
        case E46_EEPROM_WRITE_FAILED:
                disp_msg( eeprom_write_error_msg, (*this_vat).disp8_ptr, 8 );
                break;
*/

                case E46_EEPROM_ERROR:
                        switch ( this_vat->sys_err_letter )
                        {
                                case 'C':
                                        disp_msg( E46C_memoryCardMissingErrorMsg, this_vat->disp8_ptr, 8 );
                                        break;

                                case 'W':
                                        disp_msg( E46W_eepromWriteErrorMsg, this_vat->disp8_ptr, 8 );
                                        break;

                                default:
                                        disp_msg( E46_eepromErrorMsg, this_vat->disp8_ptr, 8 );
                                        break;
                        }
                        break;

                case E47_A_TO_D_FAILURE:
                        disp_msg( a_to_d_failure_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E48_INPUTS_FAILURE:      // Shift register problems -- buttons, opto's
                        disp_msg( inputs_failure_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E61_COMM_FAILED:
                        disp_msg( comm_failed_error_msg, (*this_vat).disp8_ptr, 8 );
                        break;

                case E70_WIRING_ERR:
                        if ( (*this_vat).sys_err_letter == E70C_DRAIN_JUMPER )
                                disp_msg( drain_jumper_missing_error_msg, (*this_vat).disp8_ptr, 8 );
                        else 
                        {
                                put_ptr = (*this_vat).disp8_ptr;
                                put_text( "WIRE ERR" );
                        }
                        break;

                default:
                        //  HUH?  Print something here... 
                        put_ptr = (*this_vat).disp8_ptr;
                        put_text( "E-" );
                        if ( (*this_vat).sys_err_code <= 99 )
                                put_2dig( (*this_vat).sys_err_code, ZBLANK_NO );
                        else put_3dig( (*this_vat).sys_err_code, ZBLANK_NO );

                        *put_ptr++ = (*this_vat).sys_err_letter;
                        break;
        }

}


/*-----------------------------------------------------------------------------
*  d o _ e r r _ c o d e _ i o
*
*  This routine provides system error reporting mode.  For a split vat
*  fryer, this routine only updates that vat's display.  For a full vat
*  fryer, the error code display appears in the right side, and the left
*  side display shows arrows which direct the user's attention to the
*  right side display.
*
*  If the vat is currently in Off mode, the display alternates between showing
*  "-OFF-" and showing the error code and message.
*-----------------------------------------------------------------------------*/
static void do_err_code_io( vat_data_type *this_vat )
{
        /*  Typical error response:  periodic siren until error acknowledged or vanishes  */

        /*  A c k n o w l e d g e d   Y e t ?     P l a y   t h e   S i r e n . . .  */
        if ( (*this_vat).err_report_step == ERS_NEW_ERROR ) play_err_siren();

        /*  D i s p l a y   U p d a t e  */
        if ( need_disp_update )
        {
                //  NOTE: ALL leds and decimal points are turned off at the top of the Main Loop.  
                //  We only need to turn ON the leds or decimal points that we currently want to be on...

                //  If this error has not yet been acknowledged, blink the led's over the TIMER buttons
                //  to prompt the user to press one of those buttons to acknowledge the error. 
                if ( (*this_vat).err_report_step == ERS_NEW_ERROR )
                {
                        /*  Blink the "TIMER" led's -- buttons for user to press to acknowledge  */
                        if (blink_tmr & BLINK_4HZ)
                        {
                                BIT_SET( misc_leds, (*this_vat).yes_btn_led );
                        }
                }

                if ( ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF)
                        && ((*this_vat).err_report_step >= ERS_USER_ACKD)
                        && ((*this_vat).disp_tmr > 0) )
                {
                        //  If this vat is off: Display -OFF- alternating with error message
                        memcpy( (*this_vat).disp8_ptr, (char*) &(lcoded_vat_is_off_text8[language_code]), 8 );
                }
                else {
                        //  Display the error code and message
                        disp_sys_err_code_and_msg( this_vat );

                        //  Are we in -OFF- mode?  After msg done, switch over to -OFF- display
                        if ( ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF) 
                                && ((*this_vat).err_report_step >= ERS_USER_ACKD)
                                && ((*msg_mgr_ptr).displayed_cnt >= 1) )
                        {
                                //  Switch over to the "-OFF-" display
                                (*this_vat).disp_tmr = (3*16);    // 3 seconds
                                reset_msg_disp( (*this_vat).disp8_ptr );
                        }
                }

                //  If full vat and Off, keep "-OFF-" in the left side all the time
                //  (Except leave the "--> -->" there until error acknowledged)
                if ( ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF)
                        && !(sys1.fryer_type & ft_SPLIT_VAT)
                        && ((*this_vat).err_report_step >= ERS_USER_ACKD) )
                {
                        memcpy( &main_disp.digit[0], 
                               (char*) &(lcoded_vat_is_off_text8[language_code]), 8 );
                }

        }  /*  end of "if (need disp_update)"...  */



        //  K e y   H a n d l e r

        //  A c k n o w l e d g e   b u t t o n ?
        //  For new "unacknowledged" error, Checkmark or X button acknowledges the error display.
        //  (But most people will press the On/Off button, which will also acknowledge it)
        if ( ((new_key == (*this_vat).yes_btn) || (new_key == (*this_vat).no_btn))
                && ((*this_vat).err_report_step == ERS_NEW_ERROR) )
        {
                ack_sys_err_code( this_vat );
        }

        //  Else pass other keys back to main user-io block below

}


/*-----------------------------------------------------------------------------
*  d o _ e r r _ m o d e _ u s e r _ i o
*
*  This routine provides system error reporting mode, for both Split Vat and
*  Full Vat operation.  If Split Vat mode, the appropriate display is used.
*  For Full Vat mode, the right side displays are used, and arrows are shown
*  in the left side display, to direct the user's attention to the right.
*-----------------------------------------------------------------------------*/
void do_err_mode_user_io( vat_data_type *this_vat )

{
        /*  I n i t ?  */
        if ( (*this_vat).err_report_step == 0 )
        {
                /* Reset the message display system */
                reset_msg_disp( (*this_vat).disp8_ptr );

                /*  Start out on the first reporting step  */
                (*this_vat).err_report_step = ERS_NEW_ERROR;
                (*this_vat).err_report_substep = 0;
                (*this_vat).disp_tmr = 0;

                /*  Init the sequencer for our siren sound -- for now, we repeat siren every 15 seconds.
                *  Reset repeat timer to 0 so code above will immediately reset and restart the siren.   */
                song_repeat_tmr_16hz = 0;

                /*  Cancel any menu or Tmp/Info display that might be in progress!!!  */
                tmp_info_disp_code = 0;
        }

        //  Are we here for an Error Code or for a related Prompt? (ie press X to proceed)
        if ( (*this_vat).sys_err_code == P202_RECOVERY_FAULT_REMINDER )
                do_recovery_fault_reminder_io( this_vat );
        else do_err_code_io( this_vat );
}


// **************************************************************************************
// **************************************************************************************
//                     R E G U L A R   M O D E   R O U T I N E S
// **************************************************************************************
// **************************************************************************************

//---------------------------------------------------------------------------------------
//  p r o m p t _ u s e r _ t o _ o p e n _ m a n u a l _ d r a i n
//
//---------------------------------------------------------------------------------------

void prompt_user_to_open_manual_drain( vat_data_type *this_vat )
{
        //  If the high-limit input is currently tripped, we can't read the
        //  drain switch input -- which is in series after the high limit.
        if ( (*this_vat).input_status & fm_HIGH_LIMIT_IS_OPEN )
        {
                //  In this case, we will prompt "OPEN DRAIN" "YES?".  When the user
                //  presses the YES button we will assume he has actually opened the
                //  drain as instructed.  We will manually update the real drain status
                //  variable to indicate "drain is open".  This should then let the
                //  state machine proceed to the next step.
                if ( need_disp_update )
                {
                        disp_msg( open_manual_drain_yes_msg, (*this_vat).disp8_ptr, 8 );
                        if ( blink_tmr & BLINK_2HZ )
                                BIT_SET( misc_leds, (*this_vat).yes_btn_led );
                }

                //  User should press YES once he has opened the drain as instructed.
                if ( new_key == (*this_vat).yes_btn )
                {
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE, 99, log_YES );
                        //  Set the low-level input monitoring bit to indicate that the
                        //  drain is open.  When high-limit input is open this low-level
                        //  bit remains frozen at its last known value.
                        manually_assert_drain_is_open( this_vat );
                        //  From this point on we will now believe the drain to be open,
                        //  until some subsequent "close" response changes it back.
                        new_key = 0;
                }
        }
        //  Else high limit input is okay: do normal "open drain" prompt
        else {
                //  Normal "OPEN DRAIN" message
                if ( need_disp_update )
                        disp_msg( open_manual_drain_msg, (*this_vat).disp8_ptr, 8 );
        }

}


//---------------------------------------------------------------------------------------
//  p r o m p t _ u s e r _ t o _ c l o s e _ m a n u a l _ d r a i n
//
//---------------------------------------------------------------------------------------

void prompt_user_to_close_manual_drain( vat_data_type *this_vat )
{
        //  If the high-limit input is currently tripped, we can't read the
        //  drain switch input -- which is in series after the high limit.
        if ( (*this_vat).input_status & fm_HIGH_LIMIT_IS_OPEN )
        {
                //  In this case, we will prompt "OPEN DRAIN" "YES?".  When the user
                //  presses the YES button we will assume he has actually opened the
                //  drain as instructed.  We will manually update the real drain status
                //  variable to indicate "drain is open".  This should then let the
                //  state machine proceed to the next step.
                if ( need_disp_update )
                {
                        disp_msg( close_manual_drain_yes_msg, (*this_vat).disp8_ptr, 8 );
                        if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
                }

                //  User should press YES once he has closed the drain as instructed.
                if ( new_key == (*this_vat).yes_btn )
                {
                        alog_add_to_activity_log( this_vat, log_USER_RESPONSE, 99, log_YES );

                        // Set the low-level input monitoring bit to indicate that the
                        //  drain is open.  When high-limit input is open this low-level
                        //  bit remains frozen at its last known value.
                        manually_assert_drain_is_closed( this_vat );

                        //  From this point on we will now believe the drain to be open,
                        //  until some subsequent "close" response changes it back.
                        new_key = 0;
                }
        }
        //  Else high limit input is okay: do normal "open drain" prompt
        else
        {
                //  Normal "CLOSE DRAIN" message
                if ( need_disp_update ) disp_msg( close_manual_drain_msg, (*this_vat).disp8_ptr, 8 );
        }
}



//  this_vat.disp_code -- what are we displaying in Melt Mode?
#define  MDC_NORMAL          1    //  Normal "Melt" display
#define  MDC_WILL_SELECT     2    //  User has pressed a product button
#define  MDC_PROD_EMPTY      3    //  User has pressed an empty product button
#define  MDC_EXIT_YES_NO     4    //  Substep for user to confirm manual exit from melt


//  If both sides are in Melt Mode, we need to synchronize the display sequences.
//  Note: Main Loop below zeroes out these variables.  These variables will be non-zero
//  only if the left side is presently in melt mode and copies values into these vars.
static uint8_t melt_synch_left_disp_code;       //  Uses the "MDC_xxx" display codes above
static uint8_t melt_synch_left_disp_subcode;    //  



//---------------------------------------------------------------------------------------
//  d o _ s p l i t _ v a t _ m e l t _ e x i t _ c o n f i r m _ u s e r _ i o
//
//  If the user had pressed and held a product button to request a manual exit from
//  Melt Mode, this routine is called to have him confirm his intentions.
//---------------------------------------------------------------------------------------

static void do_split_vat_melt_exit_confirm_user_io( vat_data_type *this_vat )
{
        //  Init this display?
        if ( (*this_vat).disp_subcode == 0 )
        {
                reset_msg_disp( (*this_vat).disp8_ptr );
                (*this_vat).disp_subcode = 1;
        }

        //  Update Displays
        if ( need_disp_update )
        {
                //  "Exit Melt?"  "YES NO"    
                //  Query beeps encoded directly in the message
                disp_msg( melt_confirm_exit_yes_no_msg, (*this_vat).disp8_ptr, 8 );

                //  Want user to confirm with the [1] (Yes) or the [2] (No) button
                blink_yes_no_btn_leds( this_vat );

                //  The "disp_tmr" is used to give the user a 60 second opportunity
                //  to confirm that YES he DOES want to force exit from melt mode.
                //  If the timer has expired, give up and return to normal melt stuff.
                if ( (*this_vat).disp_tmr == 0 )
                {
                        start_song( cancel_song );
                        (*this_vat).disp_code = MDC_NORMAL;
                        (*this_vat).disp_subcode = 0;
                }
        }

        //  If we are doing the "EXIT MELT?  YES/NO" thing, only "YES" and "NO" are valid...
        if ( new_key == 0 )
        {  
                //  no key pressed
        }
        else if ( new_key == (*this_vat).yes_btn )     //  Timer #1 = YES
        {
                //  Exit Yes/No:  YES response -- manual exit from melt mode
                (*this_vat).user_req_fryer_mode = fm_COOK_MODE;
                start_song( medium_beep_song );
                new_key = 0;
        }
        else if ( new_key == (*this_vat).no_btn )     //  Timer #2 = NO
        {
                //  Exit Yes/No:  NO response -- cancel the exit attempt
                start_song( cancel_song );
                (*this_vat).disp_code = MDC_NORMAL;
                (*this_vat).disp_subcode = 0;
                new_key = 0;
        }
}


/*-----------------------------------------------------------------------------
*  d o _ s p l i t _ v a t _ m e l t _ m o d e _ u s e r _ i o
*
*  This routine provides the user interface routines for Melt mode.
*-----------------------------------------------------------------------------*/

static void do_split_vat_melt_mode_user_io( vat_data_type *this_vat )

{
        /*  Initialize?  */
        if ( (*this_vat).user_io_step == 0 )
        {
                reset_msg_disp( (*this_vat).disp8_ptr );
                (*this_vat).disp_code = MDC_NORMAL;
                (*this_vat).disp_subcode = 0;
                //(*this_vat).p_h_function_code = 0;
                (*this_vat).user_io_step = 1;
        }

        //  U s e r - I o   S t e p s :
        //  "disp_code" indicates what display we are performing.
        //  "disp_subcode" indicates where we are in the sequence within that display item.
        //
        //  disp_codes:
        //   MDC_NORMAL:           normal "Melt... Exit at... Melt... Hold Timer..." display
        //   MDC_EXIT_YES_NO:      user has activated the "Exit Melt / 1=Yes 2=No" display

        //  S y n c h r o n i z e 
        //  Synchronize the Left and Right Sides if both are in Melt Mode doing same item.
        //  Left side: If this is Left side, record what we are displaying.
        if ( this_vat == &left_vat )
        {
                melt_synch_left_disp_code = left_vat.disp_code;
                melt_synch_left_disp_subcode = left_vat.disp_subcode;
        }
        //  Right side: if doing *same* display as left side, then synch display subcodes.
        else 
{
                if ( right_vat.disp_code == melt_synch_left_disp_code )
                        right_vat.disp_subcode = melt_synch_left_disp_subcode;
        }

        //  --------------- P r e s s   a n d   H o l d   t o . . . ------------------
        //  User can press-and-hold product button to activate "Exit Melt? Yes/No",
        if ( (*this_vat).p_h_function_code > 0 ) 
        {
                //  If press-and-hold xxxkey is no longer being held, cancel the p_h_function_code
                if ( key_is_pressed( (*this_vat).p_h_function_key ) == FALSE )  
                {
                        (*this_vat).p_h_function_code = 0;
                }
                //  Else if the press-and-hold timer has counted down to 0... 
                else if ( (*this_vat).p_h_function_tmr_16hz == 0 ) 
                {
                        //  Activate the "Exit? Yes/No" step 
                        (*this_vat).disp_code = MDC_EXIT_YES_NO;
                        (*this_vat).disp_subcode = 0;
                        start_song( short_beep_song );
                        //  Cancel any special display modes that might be active...
                        tmp_info_disp_code = 0;
                        //  Use the disp_tmr to give user a certain amount of time to respond, else we'll cancel.
                        (*this_vat).disp_tmr = 30*16;

                        //  Now reset the p_h_function stuff... we're done with it
                        (*this_vat).p_h_function_code = 0;
                }
        }


        // -------------------- D i s p l a y   U p d a t e --------------------------
        if ( (*this_vat).disp_code == MDC_EXIT_YES_NO ) 
        {
                //  "Exit Yes/No"  is active
                do_split_vat_melt_exit_confirm_user_io( this_vat );
        }

        else 
{
                //  Validation: if disp_code not "EXIT YES NO", it must be "NORMAL"
                if ( (*this_vat).disp_code != MDC_NORMAL )
                {
                        (*this_vat).disp_code = MDC_NORMAL;
                        (*this_vat).disp_subcode = 0;
                }

                if ( need_disp_update )
                {
                        // ------- N o r m a l   M e l t   D i s p l a y   S e q u e n c e -------
                        //  1."MELT... 123°F"   2."EXIT AT 230"   
                        if ( (*this_vat).disp_subcode == 0 )
                        {
                                //  Initialize
                                reset_msg_disp( (*this_vat).disp8_ptr );
                                (*this_vat).disp_subcode = 1;
                        }

                        //  "Melt   123°F"  (actual tmp)
                        if ( (*this_vat).disp_subcode == 1 )
                        {
                                //  Put the current oil temperature into msg digits
                                put_ptr = &msg_sub_digit[0];
                                put_tmp_value( (*this_vat).oil_tmp_f );

                                //  Display the "Melt... 123°F..." message 
                                disp_msg( melt_mode_msg, (*this_vat).disp8_ptr, 8 );

                                //  See if this message is done...
                                if ( msg_is_done() ) (*this_vat).disp_subcode++;
                        }

                        //  Scrolling "Exit at XXX°F" message 
                        else {
                                //  Message expects exit tmp value in sub[0]..[4] digits.
                                put_ptr = &msg_sub_digit[0];
                                if ( sys2.melt_cycle_option == MCO_LIQUID )
                                        put_tmp_value( melt_liquid_exit_tmp_f );
                                else put_tmp_value( melt_solid_exit_tmp_f );
                                disp_msg( melt_exit_at_xxx_msg, (*this_vat).disp8_ptr, 8 );

                                //  See if this message is done...
                                if ( msg_is_done() ) (*this_vat).disp_subcode = 1;
                        }

                }


                /*  K e y   H a n d l e r   */
                if ( new_key == 0 )
                {  /*  no key pressed  */  }

                else if ( ((this_vat == &left_vat) && ((new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY)))
                        || ((this_vat == &right_vat) && ((new_key == RIGHT_TMR1_KEY) || (new_key == RIGHT_TMR2_KEY))) )
                {               
                        (*this_vat).p_h_function_key = new_key;
                        (*this_vat).p_h_function_code = P_H_EXIT_MELT;
                        (*this_vat).p_h_function_tmr_16hz = P_H_EXIT_MELT_16THS;

                        new_key = 0;
                }

                //  Else pass new_key back to main "do_normal_user_io"  routine. 
        }



}  /*  end of "do_melt_mode_user_io" routine  */


/*-----------------------------------------------------------------------------
*  d o _ f u l l _ v a t _ m e l t _ m o d e _ u s e r _ i o
*
*  This routine provides the user interface routines for Melt mode.
*-----------------------------------------------------------------------------*/

static void do_full_vat_melt_mode_user_io( void )

{
        /*  Initialize?  */
        if ( right_vat.user_io_step == 0 )
        {
                reset_msg_disp( &main_disp.digit[0] );
                right_vat.disp_code = MDC_NORMAL;
                right_vat.disp_subcode = 0;
                right_vat.p_h_function_code = 0;
                right_vat.user_io_step = 1;
        }

        //  U s e r - I o   S t e p s :
        //  "disp_code" indicates what display we are performing.
        //  "disp_subcode" indicates where we are in the sequence within that display item.
        //
        //  disp_codes:
        //   MDC_NORMAL:           normal "Melt... Exit at... Melt... Hold Timer..." display
        //   MDC_EXIT_YES_NO:      user has activated the "Exit Melt / 1=Yes 2=No" display


        //  --------------- P r e s s   a n d   H o l d   t o . . . ------------------
        //  User can press-and-hold product button to activate "Exit Melt? Yes/No",
        //  or press-and-hold Timer button to activate "Clean-Out? Yes/No".
        if ( right_vat.p_h_function_code > 0 ) 
        {
                //  If press-and-hold xxxkey is no longer being held, cancel the p_h_function_code
                if ( key_is_pressed( right_vat.p_h_function_key ) == FALSE )  
                {
                        right_vat.p_h_function_code = 0;
                }
                //  Else if the press-and-hold timer has counted down to 0... 
                else if ( right_vat.p_h_function_tmr_16hz == 0 ) 
                {
                        //  Activate the "Exit? Yes/No" step 
                        right_vat.disp_code = MDC_EXIT_YES_NO;
                        right_vat.disp_subcode = 0;
                        start_song( short_beep_song );
                        //  Cancel any special display modes that might be active...
                        tmp_info_disp_code = 0;
                        //  Use the disp_tmr to give user a certain amount of time to respond, else we'll cancel.
                        right_vat.disp_tmr = 30*16;

                        //  Now reset the p_h_function stuff... we're done with it
                        right_vat.p_h_function_code = 0;
                }
        }


        // -------------------- D i s p l a y   U p d a t e --------------------------
        if ( right_vat.disp_code == MDC_EXIT_YES_NO ) 
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }
                //  "Exit Yes/No"  is active
                do_split_vat_melt_exit_confirm_user_io( &right_vat );
        }

        else {
                //  Validation: if disp_code not "EXIT YES NO", it must be "NORMAL"
                if ( right_vat.disp_code != MDC_NORMAL )
                {
                        right_vat.disp_code = MDC_NORMAL;
                        right_vat.disp_subcode = 0;
                }

                if ( need_disp_update )
                {
                        // ------- N o r m a l   M e l t   D i s p l a y   S e q u e n c e -------
                        //  1."MELT... 123°F"   2."EXIT AT 230"   
                        if ( right_vat.disp_subcode == 0 )
                        {
                                //  Initialize
                                reset_msg_disp( &main_disp.digit[0] );
                                reset_msg_disp( &main_disp.digit[8] );
                                right_vat.disp_subcode = 1;
                        }

                        //  "Melt   123°F"  (actual tmp)
                        if ( right_vat.disp_subcode == 1 )
                        {
                                //  Put the current oil temperature into msg digits
                                put_ptr = &msg_sub_digit[0];
                                put_tmp_value( right_vat.oil_tmp_f );

                                //  Display the "Melt... 123°F..." message 
                                disp_msg( melt_mode_msg, &main_disp.digit[0], 8 );
                                disp_msg( melt_mode_msg, &main_disp.digit[8], 8 );

                                //  See if this message is done...
                                if ( msg_is_done() ) right_vat.disp_subcode++;
                        }

                        //  Scrolling "Exit at XXX°F" message 
                        else {
                                //  Message expects exit tmp value in sub[0]..[4] digits.
                                put_ptr = &msg_sub_digit[0];
                                if ( sys2.melt_cycle_option == MCO_LIQUID )
                                        put_tmp_value( melt_liquid_exit_tmp_f );
                                else put_tmp_value( melt_solid_exit_tmp_f );

                                disp_msg( melt_exit_at_xxx_msg, &main_disp.digit[0], 8 );
                                disp_msg( melt_exit_at_xxx_msg, &main_disp.digit[8], 8 );

                                //  See if this message is done...
                                if ( msg_is_done() ) right_vat.disp_subcode = 1;
                        }
                }


                /*  K e y   H a n d l e r   */
                if ( new_key == 0 )
                {  /*  no key pressed  */  }

                else if ( (new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY)
                        || (new_key == RIGHT_TMR1_KEY) || (new_key == RIGHT_TMR2_KEY) )
                {               
                        right_vat.p_h_function_key = new_key;
                        right_vat.p_h_function_code = P_H_EXIT_MELT;
                        right_vat.p_h_function_tmr_16hz = P_H_EXIT_MELT_16THS;

                        new_key = 0;
                }

                //  Else pass new_key back to main "do_normal_user_io"  routine. 

        }



}  /*  end of "do_melt_mode_user_io" routine  */


//---------------------------------------------------------------------------------------
//  d o _ i n d i v _ c o o k _ t m r _ u s e r _ i o 
// 
//  This routine provides the user interface routines for a single basket while operating
//  in McDonald's Split Vat 4-basket cook mode.
//---------------------------------------------------------------------------------------

#define COLON_BLINK_HZ  BLINK_2HZ
#define HOLD_TO_CANCEL_COOK_16THS   (16)
#define HOLD_TO_DEDICATE_16THS      (3*16)
#define HOLD_TO_UNDEDICATE_16THS    (3*16)

//  Can press & hold to kill running quality timer
#define HOLD_TO_KILL_QUAL_TMR_16THS (24)     // 1.5 sec

#define IDLE_SELECT_OPPORTUNITY_16THS (6*16) /* IDLE ADDED:  1/28/2013 JLD            */

static void do_indiv_cook_tmr_user_io( vat_data_type *this_vat, cook_group_type *this_side, uint8_t tmr_num )
{                                            //  tmr_num 0 = Timer 1; tmr_num 1 = Timer 2.
        static vat_data_type    *vat_ptr;
        static cook_tmr_type    *cook_tmr_ptr;
        static prod_type        *prod_ptr;
        uint8_t temp_byte;

        //  Get pointers to the timer & product
        vat_ptr = (*this_side).vat_ptr;
        cook_tmr_ptr = &( (*this_side).cook_tmr[tmr_num] );
        prod_ptr = &prod[(*cook_tmr_ptr).prod_num];

        //  NOTE: Product Button presses are monitored outside this routine, 
        //  and generally cause a "product pending" flag and timer to be activated.

        //  MOST Timer Button operations are monitored as "push-and-hold" actions.
        //  Only "Stop a cook cycle while done or in 1st 30 seconds" is handled at initial key press (below).
        //  All other situations result in the "tmr_btn_pushed flag" being set TRUE, and the button
        //  then being monitored as a push-and-hold or push-and-release here.

        //  If Timer pushed and released quickly, a "push-and-release" function is performed.
        //  If Timer pushed and held for some specified duration, a "push-and-hold" function is performed.
        if ( (*cook_tmr_ptr).tmr_btn_activated )
        {    
                //  Currently monitoring a "push and hold" operation...
                if ( key_is_pressed( (*cook_tmr_ptr).tmr_btn ) )
                {    
                        //  TIMER BUTTON STILL BEING HELD.  Hit activation time yet?
                        if ( (*cook_tmr_ptr).cook_state == CS_COOKING )
                        {    
                                //  ---------- C O O K I N G ----------
                                //  Push-and-hold to cancel: only allowed in 1st 30 seconds of cook cycle
                                //  Push-and-hold to change products: only allowed in 1st 60 seconds
                                if ( (*cook_tmr_ptr).push_and_hold_clk_16hz >= HOLD_TO_CANCEL_COOK_16THS )
                                {
                                        //  Change Products While Cooking:
                                        if ( (cm_prod_select_pending)
                                                && ((*cook_tmr_ptr).cooking_clk_16hz_real_time <= 60*16) )
                                        {   //  User can change products in first minute of cook cycle
                                                if ( (*this_side).tmr_mode == TM_MULTI )
                                                {
                                                        //  Multi-Product mode: change products
                                                        cm_change_prod_while_cooking( this_side, tmr_num, 
                                                                                     cm_prod_select_pending_prod_btn_num, 
                                                                                     cm_prod_select_pending_prod_num );
                                                        //  Cancel the "prod_select_pending" flag
                                                        cm_prod_select_pending = FALSE;
                                                        start_song( medium_beep_song );
                                                }
                                                else 
                                        {
                                                        //  Dedicated mode: Just ignore -- cant change products
                                                        do_bad_key_sound();
                                                        cm_prod_select_pending = FALSE;
                                                }
                                        }
                                        //  Cancel Cook Cycle
                                        else if ( (*cook_tmr_ptr).cooking_clk_16hz_real_time <= (30*16) )
                                        {   //  Push-and-hold to CANCEL the current cook cycle.
                                                cm_stop_cook_cycle( this_side, tmr_num );
                                                start_song( cancel_song );
                                        }
                                        else do_bad_key_sound();  //  Do "bad key sound" to show cancel not available

                                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                                }
                        }
                        else { 
                                //  ---------- N O T   C O O K I N G ----------
                                //  NOT COOKING... Trying to cancel "START NOW" prompt?
                                if ( (cm_prod_select_pending) && (need_start_now_prompt)
                                        && ((*cook_tmr_ptr).push_and_hold_clk_16hz >= HOLD_TO_CANCEL_COOK_16THS) )
                                {
                                        //  Simply cancel the "START NOW" (product pending > 5 seconds) 
                                        start_song( cancel_song );  
                                        cm_prod_select_pending = FALSE;
                                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                                }
                                //  NOT COOKING... Trying to DEDICATE this side?
                                else if ( (cm_prod_select_pending) 
                                        && ((*cook_tmr_ptr).push_and_hold_clk_16hz >= HOLD_TO_DEDICATE_16THS) )
                                {
                                        //  Select Prod and Hold Tmr button for 3 seconds:
                                        //  Change to DEDICATED mode w/ new product (might have been dedicated already)
                                        //  Note: New dedicated product might establish a new regulating temperature.
                                        //  If "other" side on full vat is dedicated, but to an incompatible product, then
                                        //  the "set dedicated" rtn changes the other side's dedicated product as well.
                                        if ( ((*vat_ptr).cooking_cnt > 0)
                                                && setpts_dont_match( (*vat_ptr).cook_tmp_setpt_f,
                                                                     prod[cm_prod_select_pending_prod_num].oil_tmp_setpt_f ) )
                                        {
                                                //  Can't change to a new temperature if currently cooking products
                                                //  at the old temperature -- reject...
                                                start_song( cancel_song );  
                                        }
                                        else 
                                {
                                                cm_set_dedicated_mode( this_side, cm_prod_select_pending_prod_btn_num );
                                                cm_new_dedication_tmr_16hz = NEW_DEDICATION_DISP_16THS;
                                                (*cook_tmr_ptr).prod_num = cm_prod_select_pending_prod_num;
                                                start_song( good_event_song );
                                        }
                                        //  Cancel the "prod_select_pending" flag
                                        cm_prod_select_pending = FALSE;
                                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                                }
                                //  NOT COOKING... Trying to cancel Quality Timer?
                                //  If Quality Timer is running, can do simple push & hold to cancel it
                                else if ( (cm_prod_select_pending == FALSE) 
                                        && ((*cook_tmr_ptr).quality_tmr_state != QT_NOT_IN_USE)
                                        && ((*cook_tmr_ptr).push_and_hold_clk_16hz >= HOLD_TO_KILL_QUAL_TMR_16THS) )
                                {
                                        //  If Quality Timer is running: push-and-hold to cancel it
                                        (*cook_tmr_ptr).quality_tmr_state = QT_NOT_IN_USE;
                                        (*cook_tmr_ptr).quality_tmr_substate = 0;
                                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                                        start_song( cancel_song );
                                }
                                //  NOT COOKING... Else trying to UN-DEDICATE this side?
                                else if ( (cm_prod_select_pending == FALSE) 
                                        && ((*this_side).tmr_mode == TM_DEDICATED)
                                        && ((*cook_tmr_ptr).push_and_hold_clk_16hz >= HOLD_TO_UNDEDICATE_16THS) )
                                {
                                        //  Was Dedicated, Hold Tmr button for 5 seconds w/out Prod Select:
                                        //  Cancel Dedicated mode and go back to MULTI COOK mode 
                                        //  (Keeps the same temperature that was used for Dedicated mode) 
                                        cm_set_multi_mode( this_side );
                                        cm_new_dedication_tmr_16hz = NEW_DEDICATION_DISP_16THS;
                                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                                        start_song( good_event_song );
                                        // Cancel the "prod_select_pending" flag
                                        cm_prod_select_pending = FALSE;
                                }
                        }
                }
                else 
        {    
                        //  TIMER BUTTON HAS BEEN RELEASED  (Perform the "push-and-release" function)
                        if ( (*cook_tmr_ptr).cook_state == CS_NOT_COOKING )
                        {
                                //  NOT COOKING...
                                //  Don't allow cook start if < 1 sec since previous cook cycle stopped (avoid accidental start).
                                //  (cooking_clk_16hz_real_time reset to 0 at end of prev cook)
                                if ( (*cook_tmr_ptr).cooking_clk_16hz_real_time < 16 )
                                {
                                        do_bad_key_sound();
                                }
                                //  Don't allow cook start if "LOW TEMP"...  unless we *just* dropped into Low Temp.
                                //  Could be we weren't at Low Temp when basket dropped, but then temp dropped and
                                //  we switched into Low Temp status before the user pressed the start button.
                                /* Removed per Eric Raderer, Max Chen and Sam Bailey - 5/4/2018.
                                   Cook will start regardless of temperature.*/

#ifndef KFC_MOV
                                else if ( ((*this_vat).low_tmp_condition) 
                                         && ((*this_vat).secs_since_ok_to_cook > LOW_TMP_COOK_OK_SECS) )
                                {
                                        //  If we are currently in LOW TEMP, don't let the user start a cook cycle.
                                        //  (Unless we were "ok to cook" less than 10 seconds ago -- then don't block it.)
                                        do_bad_key_sound();
                                }
#endif

                                else if ( ((*this_side).tmr_mode == TM_MULTI) 
                                         && (cm_prod_select_pending) 
                                         && setpts_match((*this_vat).cook_tmp_setpt_f,
                                prod[cm_prod_select_pending_prod_num].oil_tmp_setpt_f) )
                                {
                                        //  If this cycle was started while "Filter Now?" displayed,
                                        //  decline the filter (just like pushing NO button first...)
                                        if ( (*this_vat).filter_prompt_code == fpc_ASK_FILTER_NOW )
                                                decline_filter( this_vat );

                                        //  Multi-cook mode, with compatible product pending: start cook cycle
                                        cm_start_cook_cycle( this_side, tmr_num, cm_prod_select_pending_prod_btn_num,
                                                            cm_prod_select_pending_prod_num );
                                        start_song( medium_beep_song );
                                        //  Re-synch the blink timer...
                                        set_blink_tmr( 0 );
#if COOK_QUANTITY_ENABLED
                                        // ----- Cook Quantity ----- //
                                        // Initialize the cook quantity input state machine if the product requires it.
                                        sv_init_cook_quantity_state( tmr_num, &prod[cm_prod_select_pending_prod_num] );
#endif
                                        //  Cancel the "prod_select_pending" flag
                                        cm_prod_select_pending = FALSE;
                                }
                                else if ( ((*this_side).tmr_mode == TM_DEDICATED)
                                         && (cm_prod_select_pending == FALSE) )
                                {
                                        //  Find out what product is assigned to the dedicated prod button
                                        temp_byte = sys3.prod_btn_assign[ (*this_side).dedicated_prod_btn_num ];

                                        if ( temp_byte <= MAX_PROD_INDEX )
                                        {                         
                                                //  Dedicated mode, with no product pending: start dedicated cook cycle
                                                cm_start_cook_cycle( this_side, tmr_num, 
                                                                    (*this_side).dedicated_prod_btn_num, temp_byte );
                                                start_song( medium_beep_song );
#if COOK_QUANTITY_ENABLED
                                                // ----- Cook Quantity ----- //
                                                // Initialize the cook quantity input state machine if the product requires it.
                                                sv_init_cook_quantity_state( tmr_num, &prod[cm_prod_select_pending_prod_num] );
#endif
                                        }
                                        else do_bad_key_sound();
                                }
                                else do_bad_key_sound();
                        }
                        //  ELSE IF COOKING...
                        //  One-touch cancel of cook cycle while beeping "DONE", or during first
                        //  30 seconds of cook cycle, is performed below in key handler.
                        else 
                {
                                if ( cm_prod_select_pending ) do_bad_key_sound();
                        }

                        (*cook_tmr_ptr).tmr_btn_activated = FALSE;
                }          
        }



        // ============== G e n e r a l   D i s p l a y   U p d a t i n g ============== 
        if ( need_disp_update )
        {
                //  NOTE: ALL digits, leds, and dec pts/colons are turned off at the top of the Main Loop.

                //  Product Leds are handled outside this routine               

                // --------------  T i m e r   B t n   L E D ' s   &   B e e p s  -------------
                //  Timer button led ON when cooking, BLINK when EOC, QT EOC, or ALARM.
                if ( (*cook_tmr_ptr).cook_state == CS_COOKING )  
                {
                        //  - - - - -  C O O K I N G  - - - - - 
                        //  Blink LED at 4 Hz during cook EOC or during Alarm
                        if ( ((*cook_tmr_ptr).cook_substate >= CS_COOKING_COOK_EOC)
                                || (*cook_tmr_ptr).alarm_active )
                        {
                                if ( blink_tmr & BLINK_4HZ )
                                        BIT_SET( misc_leds, (*cook_tmr_ptr).tmr_btn_led );
                        }
                        //  Else LED on steady while cooking
                        else BIT_SET( misc_leds, (*cook_tmr_ptr).tmr_btn_led );

                        //  Beep at 4 Hz during cook EOC.  Beep 1/2 Hz during Alarm.
                        if ( (((*cook_tmr_ptr).cook_substate >= CS_COOKING_COOK_EOC) && (blink_tmr & BLINK_4HZ))
                                || (((*cook_tmr_ptr).alarm_active) && (blink_tmr & BLINK_1SEC)) )
                        {
                                disp_io_req_spkr_tone = USER_DEF_TONE;
                                disp_io_req_spkr_vol = spkr_vol;   //  Use run-time selected volume
                        }
                }
                else {
                        //  - - - - -  N O T   C O O K I N G  - - - - - 
                        //  If Quality Timer End-of-cycle...
                        if ( ((*cook_tmr_ptr).quality_tmr_state == QT_EOC) && (blink_tmr & BLINK_4HZ) ) 
                        {
                                //  Blink LED at 4 Hz during Quality Timer EOC
                                BIT_SET( misc_leds, (*cook_tmr_ptr).tmr_btn_led );
                                //  Sound beep-beep...pause...beep-beep...pause... pattern
                                if ( blink_tmr & BLINK_1HZ ) 
                                {
                                        disp_io_req_spkr_tone = USER_DEF_TONE;
                                        disp_io_req_spkr_vol = spkr_vol;   //  Use run-time selected volume
                                }
                        }
                        //  Else normally no beep or blink while not cooking
                }


                // ------------------  M a i n  ( A l p h a )   D i s p l a y  ---------------

                // -----    T e m p   I n f o   D i s p l a y ?     -----
                // ----- (or Product Select?  Filter Reminder? etc) -----
                if ( (*vat_ptr).main_disp_already_done )
                {
                        //  Higher level routine has already taken over the main displays.
                        //  Could be Tmp Info display, filter reminder, product select, etc.
                }

                // ------  E l s e   N o r m a l   D i s p l a y  ------ 
                else 
        {
                        //  Note: product LED's and beeping already taken care of (above)...
                        if ( (*cook_tmr_ptr).cook_state == CS_COOKING )  
                        {
                                //  COOKING: EOC -- Do End-of-cycle display... 
                                if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_COOK_EOC )  
                                {
                                        if ( blink_tmr & BLINK_4HZ )  
                                        {
                                                memcpy( (*cook_tmr_ptr).tmr_disp_ptr, 
                                                       (char*) &(lcoded_cook_eoc_text4[language_code]), 4 );
                                        }
                                        //  Increment the alarm/eoc signal count (incr's at 8hz display upd rate)
                                        if ( (*cook_tmr_ptr).alarm_eoc_signal_cnt < 0xFF )
                                                (*cook_tmr_ptr).alarm_eoc_signal_cnt++;
                                }
                                //  COOKING: JUST STARTED -- Show product name...  
                                //  (but not if in "select" mode, because we already had name showing...)
                                else if ( ((*cook_tmr_ptr).cook_substate == CS_COOKING_JUST_STARTED)
                                        && ((*cook_tmr_ptr).cooking_tmr.elapsed_secs < 1) )
                                {
                                        if ( blink_tmr & BLINK_4HZ )
                                                memcpy( (*cook_tmr_ptr).tmr_disp_ptr+1, (*prod_ptr).abbrev, 3 );
                                }
                                //  COOKING: ALARM ACTIVATED -- do special alarm display
                                else if ( (*cook_tmr_ptr).alarm_active ) 
                                {
                                        //  Blink "DUTY"
                                        if ( blink_tmr & BLINK_1HZ )  
                                        {
                                                memcpy( (*cook_tmr_ptr).tmr_disp_ptr, 
                                                       (char*) &(lcoded_alarm_text4[language_code]), 4 );
                                        }
                                        //  NOTE: Alarms do NOT auto-cancel for McDonalds
                                        if ( (*cook_tmr_ptr).alarm_eoc_signal_cnt < 0xFF )
                                                (*cook_tmr_ptr).alarm_eoc_signal_cnt++;
                                }

                                //  COOKING: Show product name periodically... Name for 1 sec, Time for 1 sec
                                //  EXCEPT... if right side is currently blinking "*DONE*" (or Quality EOC), we'll stop
                                //  the alternating display on this side for a moment to help emphasize the "*DONE*" side.
                                else if ( (blink_tmr & BLINK_1SEC)
                                        && (cm_any_alarm_or_eoc_right_now == FALSE) )
                                {
                                        memcpy( (*cook_tmr_ptr).tmr_disp_ptr+1, (*prod_ptr).abbrev, 3 );
                                }

                                //  COOKING: NOTHING SPECIAL -- just show normal time remaining... 
                                else 
                        {
                                        disp_time_xx_xx( (*cook_tmr_ptr).cooking_tmr.secs, 
                                                        (*cook_tmr_ptr).tmr_disp_ptr );
                                        // if ( blink_tmr & BLINK_2HZ ) 
                                        BIT_SET( main_disp.dec_pts, (*cook_tmr_ptr).tmr_colon_leds );
                                }     
                        }

                        else 
                {
                                //  NOT COOKING: QUALITY EOC -- do the quality timer eoc display                        
                                if ( (*cook_tmr_ptr).quality_tmr_state == QT_EOC ) 
                                {
                                        //  End of Quality Timer:  Blinking display, alternating "QUALITY" / "FRIES", etc. 
                                        if ( blink_tmr & BLINK_2HZ )  
                                        {
                                                // >> FIX THIS: 4-char abbreviations?
                                                if ( blink_tmr & BLINK_1SEC )
                                                {
                                                        memcpy( (*cook_tmr_ptr).tmr_disp_ptr, 
                                                               (char*) &(lcoded_qt_eoc_text4[language_code]), 4 );
                                                }
                                                else memcpy( (*cook_tmr_ptr).tmr_disp_ptr+1, 
                                                            prod[(*cook_tmr_ptr).quality_tmr_prod_num].abbrev, 3 );
                                        }
                                }
                                //  Product Select pending -- handled by higher level routine
                                else if ( cm_prod_select_pending )
                                {
                                        //  (don't display anything here or we'll overwrite...)
                                }

                                //  NOT COOKING: FIRST SECOND HERE?
                                else if ( (*cook_tmr_ptr).cooking_tmr.elapsed_secs == 0 )
                                {
                                        //  We restart the cooking timer on arrival to "not cooking" mode.
                                        //  If we just now left cook mode and returned to "not cooking" mode,
                                        //  leave the display blank briefly (just for a second...)
                                }

                                //  NOT COOKING: QUALITY TIMER COUNTDOWN
                                else if ( (*cook_tmr_ptr).quality_tmr_state == QT_TIMING )   
                                {
                                        //  Alternate full name with quality time remaining...
                                        if ( (blink_tmr & BLINK_1SEC) 
                                                && (cm_any_alarm_or_eoc_right_now == FALSE) )
                                        {
                                                memcpy( (*cook_tmr_ptr).tmr_disp_ptr+1, 
                                                       prod[(*cook_tmr_ptr).quality_tmr_prod_num].abbrev, 3 );
                                        }
                                        else 
                                {
                                                //  Quality timer minutes: We round UP to next minute: "4:01" --> "5")
                                                qt_minutes = ((*cook_tmr_ptr).quality_tmr_secs + 59) / 60;

                                                //  4 Digits: Display "Q120", " Q15", or " Q4 "
                                                put_ptr = (*cook_tmr_ptr).tmr_disp_ptr;
                                                if ( qt_minutes > 99 )
                                                {
                                                        *put_ptr++ = 'Q';
                                                        put_3dig( qt_minutes, ZBLANK_NO );
                                                }
                                                else 
                                        {
                                                        put_text( " Q" );
                                                        if ( qt_minutes <= 9 ) put_1dig( qt_minutes );
                                                        else put_2dig( qt_minutes, ZBLANK_NO );
                                                }
                                        }
                                }

                                //  NOT COOKING: LOW TEMP -- Not allowed to start a cook cycle
                                // else if ( (*this_vat).low_tmp_condition )
                                //      {
                                //      put_ptr = (*cook_tmr_ptr).tmr_disp_ptr;
                                //      put_text( " XXX" );
                                //      }

                                //  NOT COOKING: NOTHING SPECIAL -- Just show name or show dashes
                                else if ( (*this_side).tmr_mode == TM_DEDICATED )
                                {    
                                        //  DEDICATED mode: Timer has one product selected, with name displayed
                                        //  memcpy( (*cook_tmr_ptr).tmr_disp_ptr+1, (*prod_ptr).abbrev, 3 );

                                        // >>> Leave Blank?  Other timer this side must be cooking right now
                                        //  but this timer isn't.
                                }
                                else 
                        {
                                        //  MULTI mode: Show dashes -- user must select product before cooking
                                        put_ptr = (*cook_tmr_ptr).tmr_disp_ptr;

                                        put_text( " ---" );  // rlh
                                        //put_text( "DROP" );  // rlh
                                }
                        }
                }


        }  //  end of "if (need_disp_update)"... 



        //  ==========================  K e y   H a n d l e r  =============================

        //  New key press, if any, has been captured into "new_key".  If this is a key that
        //  belongs to "this side" of the control, we will handle it, then set new_key = 0
        //  to show that it has been consumed.  Otherwise, key does not belong to us, so
        //  key code value remains in new_key so other side or main block can respond to it.

        //  Now see what new key (if any) was pressed
        if ( new_key == 0 )
        {
                //  No key was pressed...
        }


        //  ============================  T I M E R   B U T T O N  =========================
        else if ( new_key == (*cook_tmr_ptr).tmr_btn )
        {
                //  Cancel any Tmp/Info display that might be active
                tmp_info_disp_code = 0;

                //  MOST Timer Button operations are monitored as "push-and-hold" actions.
                //  Only "Stop a cook cycle while done" is handled here, at initial key press.
                //  All other situations result in the "tmr_btn_pushed flag" being set TRUE,
                //  and the button then being monitored as a push-and-hold or
                //  push-and-release above.

                //  =====================  C o o k i n g  =======================
                if ( (*cook_tmr_ptr).cook_state == CS_COOKING )  
                {
                        //  If Alarm active:
                        if ( (*cook_tmr_ptr).alarm_active )
                        {
                                /* ************************************************************************
                                        // Removed per McDonalds.
                                        // Queue an Alarm Acknowledge event.
                                        // (alarm_mon_index = index of *next* alarm, so "index-1" = index of current alarm)
                                        if (((*cook_tmr_ptr).alarm_active) == 1) 
                                                _queue_event(VE_DUTY1_ACK, cook_tmr_ptr);
                                        else _queue_event(VE_DUTY2_ACK, cook_tmr_ptr);
                                        ************************************************************************ */

                                //  Manual cancel of cooking alarms
                                (*cook_tmr_ptr).alarm_active = 0;
                        }  
                        //  "One-touch cancel" is allowed only at normal "*DONE*" indication
                        else if ( (*cook_tmr_ptr).cook_substate == CS_COOKING_COOK_EOC ) 
                        {
                                //  User wants to stop the cook cycle? 
                                cm_stop_cook_cycle( this_side, tmr_num );

                                // Removed per McDonalds.
                                // Queue a Cook Cycle Complete Acknowledge event
                                //  _queue_event(VE_CK_CMPL_ACK, cook_tmr_ptr);

                        }
                        //  Else activate a "tmr btn push and hold" for code above to handle
                        else 
                {
                                (*cook_tmr_ptr).tmr_btn_activated = TRUE;
                                (*cook_tmr_ptr).push_and_hold_clk_16hz = 0;
                        }
                        new_key = 0;
                }

                //  ==================  N O T   C o o k i n g  ======================= 
                else 
        {
                        // ----------------  Q u a l i t y   T m r   E O C ?  ----------------
                        if ( (*cook_tmr_ptr).quality_tmr_state == QT_EOC ) 
                        {
                                (*cook_tmr_ptr).quality_tmr_state = QT_NOT_IN_USE;
                                (*cook_tmr_ptr).quality_tmr_substate = 0;

                                // Removed per McDonalds.
                                // Queue Quality Timer Complete Acknowledge
                                // _queue_event(VE_QUALITY_ACK, cook_tmr_ptr);

                        }
                        //  Else activate a "tmr btn push and hold" for code above to handle
                        else 
                {
                                (*cook_tmr_ptr).tmr_btn_activated = TRUE;
                                (*cook_tmr_ptr).push_and_hold_clk_16hz = 0;
                        }
                        new_key = 0;
                }                                             

                //  Note: on exit here, new_key may or may not be cleared, depending on
                //  whether or not this routine actually used the TIMER button.
        }

        //  ==================================  O T H E R   B U T T O N  ==================================
        else 
{
                //  Else leave key_code in new_key and let somebody else handle it.
        }
}


//---------------------------------------------------------------------------------------
//  d o _ s p l i t _ v a t _ c o o k _ m o d e _ u s e r _ i o 
// 
//  This routine provides the user interface routines for McDonald's Split Vat operation.
//---------------------------------------------------------------------------------------

#define FILTER_BTN_HOLD_16THS (32)

static void do_split_vat_cook_mode_user_io( vat_data_type *this_vat, cook_group_type *this_side )
{
        uint8_t temp_byte;

        //     vat_data_type *other_vat; >>> Set but not used.  cjv.

        //  Initialize?
        if ((*this_vat).user_io_step == 0)
        {
                reset_msg_disp( (*this_vat).disp8_ptr );
                //  Reset the "auto-idle" clock
                (*this_vat).cook_idle_secs = 0;
                //  Reset the "press and hold to cancel cook cycle" stuff
                (*this_vat).p_h_function_code = 0;
                (*this_vat).filter_btn_activated = FALSE;
                (*this_side).cook_tmr[0].tmr_btn_activated = FALSE;
                (*this_side).cook_tmr[1].tmr_btn_activated = FALSE;
                //  Reset the "special display" code
                (*this_vat).disp_code = 0;     
                (*this_vat).user_io_step = 1;
#if COOK_QUANTITY_ENABLED
                sv_qty_substate = QTY_STATE_INIT;
                sv_qty_input_side = NO_POPUP_DISPLAY_SIDE;
#endif
        }

        //     if ( this_vat == &left_vat )		>>> Set but not used.  cjv.
        //          other_vat = &right_vat;
        //     else other_vat = &left_vat;

        //  F i l t e r   N o w ?
        //  The "Filter Now? Yes/No" prompt is activated automatically by the oil mgmt code.
        //  Control starts asking AIF for permission to activate the prompt when the vat's
        //  filter allowance has been exhausted and vat is not cooking, etc.  Oil Mgmt then
        //  keeps requesting permission, but doesn't activate prompt until "Ok to Ask" rcvd.


        //  m a i n   d i s p l a y
        //  Some special displays take over the main display or just the left or right half
        //  of it, but we still want to call the regular I/O routines to update LED's, 
        //  generate beeps, and handle key presses.  Need to let the lower level routines
        //  know that alphanumeric displays have been taken over by higher level.
        (*this_vat).main_disp_already_done = FALSE;


        //  A l a r m ?
        //  *Any* alarm or eoc will cancel other special display codes, etc.
        if ( cm_any_alarm_or_eoc_right_now )
        {
                //  Cancel special displays: "empty prod", "tmp mismatch", "filter suggested", etc.
                (*this_vat).disp_code = 0;
                //  Hold off as long as alarms or eoc's need the display...
                (*this_vat).disp_reminder_tmr_1hz = REMINDER_DELAY_SECS;          
        }

        //  I d l e   S e l e c t   P e n d i n g ?
        //  If this vat not cooking, offer the option to go to Idle mode
        if ( (cm_idle_select_pending) && ((*this_vat).cooking_cnt == 0) )
        {
                if ( need_disp_update )
                {
                        //  Ask user "IDLE?" / "YES NO"
                        disp_msg( activate_idle_yes_no_msg, (*this_vat).disp8_ptr, 8 );
                        //  Want user to confirm with the [1] (Yes) or the [2] (Cancel) button
                        blink_yes_no_btn_leds( this_vat );
                }
                //  Show that we've taken over the displays (override timer displays, etc.)
                (*this_vat).main_disp_already_done = TRUE;

                //  K e y   H a n d l e r
                if ( new_key == (*this_vat).yes_btn )
                {
                        (*this_vat).user_req_fryer_mode = fm_IDLE_MODE;
                        cm_idle_select_pending = FALSE;
                        new_key = 0;
                }
                else if ( new_key == (*this_vat).no_btn )
                {
                        cm_idle_select_pending = FALSE;
                        new_key = 0;
                }
        }	  

        // =======================  S p e c i a l   D i s p l a y s  =======================
        if ( need_disp_update )
        {
                // -----  T e m p   I n f o   D i s p l a y ?  (or other display override?) -----
                if ( (*this_vat).main_disp_already_done )
                {
                        //  Higher level routine (Tmp Info?) has already taken over the main displays
                        //  Keep filter reminder held off during Info display -- "FILTER SUGGESTED" won't kick in 
                        //  until X seconds after the Info display exited (otherwise, displayed right after Info done).
                        (*this_vat).disp_reminder_tmr_1hz = REMINDER_DELAY_SECS;          
                }

                //  Note: If "urgent" flag, we probably have alarm or end-of-cycle.  In this case,
                //  we'll skip the special displays here and allow the regular timer dislays
                //  to execute as normal, so they can display alarm or end-of-cycle stuff.
                else if ( (*this_vat).fryer_mode_urgent_flag == FALSE ) 
                {
                        // ------  P r o d u c t   S e l e c t   P e n d i n g  ------
                        if ( cm_prod_select_pending )
                        {
                                //  If prod select pending, light the LED. 
                                //  Won't hurt if left & right vats both do this.
                                BIT_SET( number_btn_leds, prod_leds_tbl[cm_prod_select_pending_prod_btn_num] );

                                //  "START NOW" prompt if user does a product select but
                                //  doesn't follow up with a "start cook" button.
                                if ( need_start_now_prompt )
                                {
                                        disp_msg( prod_select_start_now_msg, (*this_vat).disp8_ptr, 8 );

                                        if ( (*msg_mgr_ptr).signal_code == 1 )
                                        {
                                                if ( SongIsPlaying == FALSE ) start_song( start_now_song );
                                                (*msg_mgr_ptr).signal_code = 0; 
                                        }
                                }
                                //  Else show the pending product name
                                else if ( ((*this_side).tmr_mode == TM_MULTI)
                                        && setpts_match((*this_vat).cook_tmp_setpt_f,
                                                        prod[cm_prod_select_pending_prod_num].oil_tmp_setpt_f) )
                                {
                                        memcpy( (*this_vat).disp8_ptr,
                                               &prod[cm_prod_select_pending_prod_num].name, 8 );
                                        center_justify_text( (*this_vat).disp8_ptr, 8 );
                                }               
                                //  Else "<<<<>>>>" to indicate this side dedicated or wrong temp
                                else 
                                {
                                        put_ptr = (*this_vat).disp8_ptr;
                                        put_text( "<<<<>>>>" );
                                }
                                (*this_vat).main_disp_already_done = TRUE;
                        }

                        //  R e c o v e r y   T e s t   i n   P r o g r e s s ?
                        else if ( ((*this_vat).recovery_test_state == rts_TIMING)
                                && (cm_new_dedication_tmr_16hz == 0) )
                        {
                                if ( this_vat == &left_vat )
                                        show_recovery_time( 'L' );
                                else show_recovery_time( 'R' );
                                (*this_vat).main_disp_already_done = TRUE;
                        }
                        // -----  L o w   T e m p ?  -----
                        else if ( ((*this_vat).low_tmp_condition) 
                                && ((*this_side).any_alarm_or_eoc_right_now == FALSE)
                                && (cm_new_dedication_tmr_16hz == 0) )
                        {
#ifdef KFC_MOV
                                // 5/4/2018:  Show actual pot temperature here instead of previous
                                // "LOW" "TEMP" msg. per Eric Raderer, Sam Bailey, and Max Chen.
                                put_ptr = (*this_vat).disp8_ptr + 2;
                                if ( this_vat == &left_vat )
                                        put_tmp_reading( left_vat.oil_tmp_f, left_vat.oil_tmp_status );
                                else put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
#else
                                put_ptr = (*this_vat).disp8_ptr;
                                if ( blink_tmr & BLINK_1SEC )
                                        put_text( lcoded_low_temp_1_text8[language_code] );
                                else put_text( lcoded_low_temp_2_text8[language_code] );
#endif
                                (*this_vat).main_disp_already_done = TRUE;
                        }
                        // ------  D e d i c a t e d   M o d e   T h i s   S i d e ?  ------
                        else if ( ((*this_side).tmr_mode == TM_DEDICATED)
                                && ((*this_side).cooking_cnt == 0)
                                && ((*this_side).quality_tmr_cnt == 0) )
                        {
                                temp_byte = sys3.prod_btn_assign[ (*this_side).dedicated_prod_btn_num ];
                                memcpy( (*this_vat).disp8_ptr, &prod[temp_byte].name, 8 );
                                center_justify_text( (*this_vat).disp8_ptr, 8 );
                                (*this_vat).main_disp_already_done = TRUE;
                        }

#ifdef GVE
                        // -----  N o t h i n g   t o   D i s p l a y  -----
                        else
                        {
                                // GVE requested that the display shows ready when at temperature.
                                memcpy((*this_vat).disp8_ptr, (char*) &ready_msg_text[language_code], 8);
                        }
#endif /* ifdef GVE */
                }

        }

        //  K e y  H a n d l e r

        //  N o r m a l   I / O   f o r   e a c h   t i m e r   t h i s   s i d e
        //  These routines know to leave the main displays blank if we have a special tmp info
        //  or prod select display, etc. (ie this_vat.main_disp_already_done == TRUE)
#if COOK_QUANTITY_ENABLED
        // ========================= C o o k   Q u a n t i t y =========================
        // Check if the left vat is showing the qty. input popup and do the qty. input I/O instead of the
        //   regular timer I/O.  If so, check if the current product requires entry from the user.  If so, call the
        //   sv_enter_cook_quantity() function to get that input until either the user inputs the quantity or the
        //   cook timer expires.
        if (  (this_vat == &left_vat)
                && ( (sv_qty_input_side == LEFT_SIDE_ONLY) || (sv_qty_input_side == LEFT_THEN_RIGHT_SIDE)   ) )
        {
                sv_enter_cook_quantity(this_side);
        }
        // Check if the right vat is showing the qty. input popup and do the qty. input I/O instead of the
        //   regular timer I/O.  If so, check if the current product requires entry from the user.  If so, call the
        //   sv_enter_cook_quantity() function to get that input until either the user inputs the quantity or the
        //   cook timer expires.
        else if ( (this_vat == &right_vat)
                && ( (sv_qty_input_side == RIGHT_SIDE_ONLY) || (sv_qty_input_side == RIGHT_THEN_LEFT_SIDE) ) )
        {
                sv_enter_cook_quantity(this_side);
        }
        else   // Otherwise, do both Timers on this side if there's not a pop-up waiting to be displayed...
#endif

        //  Do both Timers on this side...
        {
                do_indiv_cook_tmr_user_io( this_vat, this_side, 0 );
                do_indiv_cook_tmr_user_io( this_vat, this_side, 1 );
        }

        //  Button #0: could be manual Idle button.
        if ( (sys2.misc_options & misc_IDLE_MODE_ENABLED) && (sys2.misc_options & misc_IDLE_BTN_ENABLED) )
        {
                BIT_SET( number_btn_leds, N10_BTN_LED);
        }
}


//---------------------------------------------------------------------------------------
//  d o _ f u l l _ v a t _ c o o k _ m o d e _ u s e r _ i o 
// 
//  This routine provides the user interface routines for McDonald's FULL Vat operation.
//---------------------------------------------------------------------------------------

static void do_full_vat_cook_mode_user_io( void )
{
        uint8_t temp_byte;

        //  Initialize?
        if ( right_vat.user_io_step == 0)
        {
                reset_msg_disp( right_vat.disp8_ptr );
                //  Reset the "auto-idle" clock
                right_vat.cook_idle_secs = 0;
                //  Reset the "press and hold to cancel cook cycle" stuff
                right_vat.p_h_function_code = 0;
                right_vat.filter_btn_activated = FALSE;
                left_side.cook_tmr[0].tmr_btn_activated = FALSE;
                left_side.cook_tmr[1].tmr_btn_activated = FALSE;
                right_side.cook_tmr[0].tmr_btn_activated = FALSE;
                right_side.cook_tmr[1].tmr_btn_activated = FALSE;
                //  Reset the "special display" code
                right_vat.disp_code = 0;     
                right_vat.user_io_step = 1;
        }

        //  F i l t e r   N o w ?
        //  The "Filter Now? Yes/No" prompt is activated automatically by the oil mgmt code.
        //  Control starts asking AIF for permission to activate the prompt when the vat's
        //  filter allowance has been exhausted and vat is not cooking, etc.  Oil Mgmt then
        //  keeps requesting permission, but doesn't activate prompt until "Ok to Ask" rcvd.


        //  m a i n   d i s p l a y
        //  Some special displays take over the main display or just the left or right half
        //  of it, but we still want to call the regular I/O routines to update LED's, 
        //  generate beeps, and handle key presses.  Need to let the lower level routines
        //  know that alphanumeric displays have been taken over by higher level.
        right_vat.main_disp_already_done = FALSE;


        //  A l a r m ?
        //  *Any* alarm or eoc will cancel other special display codes, etc.
        if ( cm_any_alarm_or_eoc_right_now )
        {
                //  Cancel special displays: "empty prod", "tmp mismatch", "filter suggested", etc.
                right_vat.disp_code = 0;
                //  Hold off as long as alarms or eoc's need the display...
                right_vat.disp_reminder_tmr_1hz = REMINDER_DELAY_SECS;          
        }


        //  I d l e   S e l e c t   P e n d i n g ?
        //  If this vat not cooking, offer the option to go to Idle mode    
        if ( (cm_idle_select_pending) && (right_vat.cooking_cnt == 0))
        {
                if ( need_disp_update )
                {
                        //  Ask user "IDLE?" / "YES NO"
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                        disp_msg( activate_idle_yes_no_msg, &main_disp.digit[8], 8 );      
                        //  Want user to confirm with the [1] (Yes) or the [2] (Cancel) button
                        blink_yes_no_btn_leds( &right_vat );                        
                }
                //  Show that we've taken over the displays (override timer displays, etc.)
                right_vat.main_disp_already_done = TRUE;

                //  K e y   H a n d l e r
                if ( new_key == right_vat.yes_btn )
                {
                        right_vat.user_req_fryer_mode = fm_IDLE_MODE;
                        cm_idle_select_pending = FALSE;
                        new_key = 0;
                }
                else if ( new_key == right_vat.no_btn )
                {
                        cm_idle_select_pending = FALSE;
                        new_key = 0;
                }
        }  

        // =======================  S p e c i a l   D i s p l a y s  =======================
        if ( need_disp_update )
        {
                // -----  T e m p   I n f o   D i s p l a y ?  (or other display override?) -----
                if ( right_vat.main_disp_already_done )
                {
                        //  Higher level routine (Tmp Info?) has already taken over the main displays
                        //  Keep filter reminder held off during Info display -- "FILTER SUGGESTED" won't kick in 
                        //  until X seconds after the Info display exited (otherwise, displayed right after Info done).
                        right_vat.disp_reminder_tmr_1hz = REMINDER_DELAY_SECS;          
                }

                //  Note: If "urgent" flag, we probably have alarm or end-of-cycle.  In this case,
                //  we'll skip the special displays here and allow the regular timer dislays
                //  to execute as normal, so they can display alarm or end-of-cycle stuff.
                else if ( right_vat.fryer_mode_urgent_flag == FALSE )
                {
                        // ------  P r o d u c t   S e l e c t   P e n d i n g  ------
                        if ( cm_prod_select_pending )
                        {
                                //  If prod select pending, blink the LED. 
                                BIT_SET( number_btn_leds, prod_leds_tbl[cm_prod_select_pending_prod_btn_num] );

                                //  Do Left Side timer group
                                if ( need_start_now_prompt )
                                {
                                        disp_msg( prod_select_start_now_msg, &main_disp.digit[0], 8 );

                                        if ( (*msg_mgr_ptr).signal_code == 1 )
                                        {
                                                if ( SongIsPlaying == FALSE ) start_song( start_now_song );
                                                (*msg_mgr_ptr).signal_code = 0; 
                                        }
                                }
                                else if ( (left_side.tmr_mode == TM_MULTI)
                                        && setpts_match(right_vat.cook_tmp_setpt_f,
                                                        prod[cm_prod_select_pending_prod_num].oil_tmp_setpt_f) )
                                {
                                        memcpy( &main_disp.digit[0], 
                                               &prod[cm_prod_select_pending_prod_num].name, 8 );
                                        center_justify_text( &main_disp.digit[0], 8 );
                                }
                                else
                                {
                                        put_ptr = &main_disp.digit[0];
                                        put_text( "<<<<>>>>" );
                                }
                                //  Do Right Side timer group
                                if ( need_start_now_prompt )
                                {
                                        disp_msg( prod_select_start_now_msg, &main_disp.digit[8], 8 );

                                        if ( (*msg_mgr_ptr).signal_code == 1 )
                                        {
                                                if ( SongIsPlaying == FALSE ) start_song( start_now_song );
                                                (*msg_mgr_ptr).signal_code = 0; 
                                        }
                                }
                                else if ( (right_side.tmr_mode == TM_MULTI)
                                        && setpts_match(right_vat.cook_tmp_setpt_f,
                                                        prod[cm_prod_select_pending_prod_num].oil_tmp_setpt_f) )
                                {
                                        // >>> WOULD BE NICE TO CENTER THIS
                                        memcpy( &main_disp.digit[8], 
                                               &prod[cm_prod_select_pending_prod_num].name, 8 );
                                        center_justify_text( &main_disp.digit[8], 8 );
                                }               
                                else 
                                {
                                        put_ptr = &main_disp.digit[8];
                                        put_text( "<<<<>>>>" );
                                }
                                right_vat.main_disp_already_done = TRUE;
                        }

                        //  R e c o v e r y   T e s t   i n   P r o g r e s s ?
                        else if ( (right_vat.recovery_test_state == rts_TIMING)
                                && (cm_new_dedication_tmr_16hz == 0) )
                        {
                                show_recovery_time( 'L' );
                                show_recovery_time( 'R' );
                                right_vat.main_disp_already_done = TRUE;
                        }
#ifdef GVE
                        // -----  N o t h i n g   t o   D i s p l a y  -----
                        else
                        {
                                // GVE requested that the display shows ready when at temperature.
                                memcpy((*this_vat).disp8_ptr, (char*) &ready_msg_text[language_code], 8);
                        }
#endif /* ifdef GVE */
                }

        }


        //  K e y  H a n d l e r

        //  N o r m a l   I / O   f o r   e a c h   t i m e r   t h i s   s i d e
        //  These routines know to leave the main displays blank if we have a special tmp info
        //  or prod select display, etc. (ie this_vat.main_disp_already_done == TRUE)

        // ------  D e d i c a t e d   T i m e r   M o d e ?  ------
        //  If nothing cooking on a dedicated side, we display the dedicated product name
        //  (Non-cooking dedicated timers know to not display anything below in indiv rtn...)
        // rlh
        //if ( need_disp_update && (right_vat.main_disp_already_done == FALSE) )
        if ( need_disp_update && (right_vat.main_disp_already_done == FALSE) )
        {
                if ( (left_side.tmr_mode == TM_DEDICATED) 
                        && (left_side.cooking_cnt == 0) && (left_side.quality_tmr_cnt == 0) )
                {
                        temp_byte = sys3.prod_btn_assign[ left_side.dedicated_prod_btn_num ];
                        memcpy( &main_disp.digit[0], &prod[temp_byte].name, 8 );
                        center_justify_text( &main_disp.digit[0], 8 );
                }
                if ( (right_side.tmr_mode == TM_DEDICATED) 
                        && (right_side.cooking_cnt == 0) && (right_side.quality_tmr_cnt == 0) )
                {
                        temp_byte = sys3.prod_btn_assign[ right_side.dedicated_prod_btn_num ];
                        memcpy( &main_disp.digit[8], &prod[temp_byte].name, 8 );
                        center_justify_text( &main_disp.digit[8], 8 );
                }
        }

#if COOK_QUANTITY_ENABLED
        // ========================= C o o k   Q u a n t i t y =========================
        //   Check if any timer is requesting quantity input on a full vat.  If so, hijack the I/O to get that
        //   information from the user, while doing the regular I/O for the other side.
        //   Otherwise, do normal I/O handling for both sides.
        if ( (sv_qty_input_side == LEFT_SIDE_ONLY) || (sv_qty_input_side == LEFT_THEN_RIGHT_SIDE) )
        {
                // Do the cook quantity I/O first.
                sv_enter_cook_quantity(&left_side);

                // Then do the normal I/O routines for the other side.
                do_indiv_cook_tmr_user_io( &right_vat, &right_side, 0 );
                do_indiv_cook_tmr_user_io( &right_vat, &right_side, 1 );
        }
        else if ( (sv_qty_input_side == RIGHT_SIDE_ONLY) || (sv_qty_input_side == RIGHT_THEN_LEFT_SIDE) )
        {
                // Do the cook quantity I/O first.
                sv_enter_cook_quantity(&right_side);

                // Then do the normal I/O routines for the other side.
                do_indiv_cook_tmr_user_io( &right_vat, &left_side, 0 );
                do_indiv_cook_tmr_user_io( &right_vat, &left_side, 1 );
        }
        else   // Otherwise, do both Timers on this side if there's not a pop-up waiting to be displayed...
#endif
        {
                //  Full Vat mode: Do both Timers on BOTH sides...
                do_indiv_cook_tmr_user_io( &right_vat, &left_side, 0 );
                do_indiv_cook_tmr_user_io( &right_vat, &left_side, 1 );
                do_indiv_cook_tmr_user_io( &right_vat, &right_side, 0 );
                do_indiv_cook_tmr_user_io( &right_vat, &right_side, 1 );
        }

        // ----- T e m p e r a t u r e   T o o   L o w ? -----
        if ( (right_vat.low_tmp_condition) && (cm_new_dedication_tmr_16hz == 0)
                && (need_disp_update) && (right_vat.main_disp_already_done == FALSE) )
        {
                if ( left_side.any_alarm_or_eoc_right_now == FALSE )
                {
                        BIT_CLEAR( main_disp.dec_pts, DIG1_COLON+DIG5_COLON );

#ifdef KFC_MOV
                        // 5/4/2018:  Show actual pot temperature here instead of previous
                        // "LOW" "TEMP" msg. per Eric Raderer, Sam Bailey, and Max Chen.
                        memset( &main_disp.digit[0], ' ', 8 );		// blank entire left display first
                        put_ptr = &main_disp.digit[2];
                        put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
#else
                        put_ptr = &main_disp.digit[0];
                        if ( blink_tmr & BLINK_1SEC )
                                put_text( lcoded_low_temp_1_text8[language_code] );
                        else put_text( lcoded_low_temp_2_text8[language_code] );
#endif
                }
                if ( right_side.any_alarm_or_eoc_right_now == FALSE )
                {
                        BIT_CLEAR( main_disp.dec_pts, DIG9_COLON+DIG13_COLON );

#ifdef KFC_MOV
                        // 5/4/2018:  Show actual pot temperature here instead of previous
                        // "LOW" "TEMP" msg. per Eric Raderer, Sam Bailey, and Max Chen.
                        memset( &main_disp.digit[8], ' ', 8 );		// blank entire right display first
                        put_ptr = &main_disp.digit[10];
                        put_tmp_reading( right_vat.oil_tmp_f, right_vat.oil_tmp_status );
#else
                        put_ptr = &main_disp.digit[8];
                        if ( blink_tmr & BLINK_1SEC )
                                put_text( lcoded_low_temp_1_text8[language_code] );
                        else put_text( lcoded_low_temp_2_text8[language_code] );
#endif
                }
        }

        //  Button #0: could be manual Idle button.
        if ( (sys2.misc_options & misc_IDLE_MODE_ENABLED) && (sys2.misc_options & misc_IDLE_BTN_ENABLED) )
        {
                BIT_SET( number_btn_leds, N10_BTN_LED);
        }
}


/*-----------------------------------------------------------------------------
*  d o _ s p l i t _ v a t _ i d l e _ m o d e _ u s e r _ i o
*
*-----------------------------------------------------------------------------*/

static void do_split_vat_idle_mode_user_io( vat_data_type *this_vat )
{
        //  Initialize?
        if ((*this_vat).user_io_step == 0)
        {                                                                                          
                reset_msg_disp( (*this_vat).disp8_ptr );
                //  Reset the "press and hold to cancel cook cycle" stuff
                (*this_vat).p_h_function_code = 0;
                (*this_vat).filter_btn_activated = FALSE;
                //  Reset the "special display" code
                (*this_vat).disp_code = 0;     
                (*this_vat).user_io_step = 1;
        }

        //  G e n e r a l   D i s p l a y   U p d a t i n g 
        if ( need_disp_update )
        {
                //  S h o w   " I D L E . . . "
                disp_msg( idle_mode_msg, (*this_vat).disp8_ptr, 8 );
                //  Light the Tmr2 button plus light the "X" led
                BIT_SET( misc_leds, (*this_vat).no_btn_led );
        }


        //  K e y   H a n d l e r
        //  In IDLE mode, press "X" to return to Cook mode
        if ( new_key == (*this_vat).no_btn )
        {
                (*this_vat).user_req_fryer_mode = fm_COOK_MODE;
                new_key = 0;
        }     
}


/*-----------------------------------------------------------------------------
*  d o _ f u l l _ v a t _ i d l e _ m o d e _ u s e r _ i o
*
*-----------------------------------------------------------------------------*/

static void do_full_vat_idle_mode_user_io( void )
{
        //  Initialize?
        if ( right_vat.user_io_step == 0)
        {
                reset_msg_disp( right_vat.disp8_ptr );
                //  Reset the "press and hold to cancel cook cycle" stuff
                right_vat.p_h_function_code = 0;
                right_vat.filter_btn_activated = FALSE;
                //  Reset the "special display" code
                right_vat.disp_code = 0;     
                right_vat.user_io_step = 1;
        }


        //  G e n e r a l   D i s p l a y   U p d a t i n g 
        if ( need_disp_update )
        {
                //  S h o w   " I D L E . . . "
                disp_msg( idle_mode_msg, &main_disp.digit[0], 8 );
                disp_msg( idle_mode_msg, &main_disp.digit[8], 8 );

                BIT_SET( misc_leds, LEFT_TMR2_BTN_LED + LEFT_X_LED	+ RIGHT_TMR2_BTN_LED + RIGHT_X_LED );
        }


        //  K e y   H a n d l e r
        //  In IDLE mode, press "X" to return to Cook mode     
        if ( (new_key == LEFT_TMR2_KEY) || (new_key == RIGHT_TMR2_KEY) )
        {
                right_vat.user_req_fryer_mode = fm_COOK_MODE;
                new_key = 0;
        }  
} 


//  XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
//  XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX


/*-----------------------------------------------------------------------------
*  d o _ s p l i t _ v a t _ p w r _ u p _ i n t r o _ d i s p
*
*  Do fake little power up display just on this side 
*-----------------------------------------------------------------------------*/

static void do_split_vat_pwr_up_intro_disp( vat_data_type *this_vat )
{
        //  NOTE: for "fake" pwr up, the 5-beep startup tones are activated in the
        //  determine_pwr_on_off() routine, because we skip this fake pwr up display
        //  if the user is in any programming mode when 2nd side turned on.

        //  Initialize? 
        if ( (*this_vat).fake_pwr_up_intro_code == 1 )
        {
                (*this_vat).disp_tmr = 16;
                (*this_vat).fake_pwr_up_intro_code = 2;
        }

        //  intro_codes:
        //  1: init
        //  2: 88888888
        //  3: McDONALD, then 12345X
        //  4: SPL ELEC   (FUL ELEC)
        //  5: (brief blank period)
        //  6: Optional: AIF BAD reminder


        //  G e n e r a l   D i s p l a y   U p d a t i n g 
        if ( need_disp_update )
        {
                //  S h o w   8 8 8 8 8 8 8 8 ' s
                if ( (*this_vat).fake_pwr_up_intro_code == 2 )
                {
                        put_ptr = (*this_vat).disp8_ptr;
                        put_text( "88888888" );
                        BIT_SET( misc_leds, (*this_vat).yes_btn_led + (*this_vat).no_btn_led );
                        BIT_SET( misc_leds, (*this_vat).tmr1_btn_led + (*this_vat).tmr2_btn_led );

                        if ( prog_advanced_features_active )
                        {
                                if ( this_vat == &left_vat )
                                        BIT_SET( main_disp.dec_pts, DIG1_COLON + DIG5_COLON );
                                else BIT_SET( main_disp.dec_pts, DIG9_COLON + DIG13_COLON );
                        }

                        //  All done?
                        if ( (*this_vat).disp_tmr == 0 )
                        {
                                (*this_vat).fake_pwr_up_intro_code = 3;
                                (*this_vat).disp_tmr = 48;
                                reset_msg_disp(this_vat->disp8_ptr);
                        }
                }

                else if ( (*this_vat).fake_pwr_up_intro_code == 3 )
                {
                        if ( (*this_vat).disp_tmr > 24 )
                        {
                                if (show_henny_penny_for_intro)
                                {
                                        // Stay in this phase for as long as it takes to display the message.
                                        disp_msg(henny_penny_faster_intro_msg, this_vat->disp8_ptr, 8);
                                        // This forces timer > 24 until message done, then sets tmr = 24 to advance.
                                        if (msg_is_done() == FALSE)
                                        {
                                                this_vat->disp_tmr = 48;		// Stay in this "tmr > 24" first phase.
                                        }
                                        else
                                        {
                                                this_vat->disp_tmr = 24;		// Else msg done -- move on to second phase.
                                        }
                                }
                                else
                                {
                                        put_ptr = (*this_vat).disp8_ptr;
                                        put_text( software_id_text8 );	// Else display the software ID text for fixed time.
                                }
                        }
                        else 
                {
                                //  Display the software release level & part number revision:  "1.00 -A-"
                                //  (McDonalds should always be the same part number: 73658)
                                put_ptr = (*this_vat).disp8_ptr;
                                put_text( software_release_text8 );

                                //  If "Selector Valve" fryer, display "SE" (SElector valve) in last two characters
                        }

                        //  All done?
                        if ( (*this_vat).disp_tmr == 0 )
                        {
                                (*this_vat).fake_pwr_up_intro_code = 4;
                                (*this_vat).disp_tmr = 32;
                        }
                }

                else if ( (*this_vat).fake_pwr_up_intro_code == 4 )
                {
                        //  Display fryer type: Split Vat, Gas or Electric
                        put_ptr = (*this_vat).disp8_ptr;
                        if ( (*this_vat).disp_tmr > 16 )
                        { 
                                if ( language_code == LCODE_ENGLISH )
                                        put_text( "SPLITVAT" );
                                else put_text( lcoded_split_text8[language_code] );
                        }
                        else 
                {
                                if ( sys1.fryer_type & ft_GAS )
                                        put_text( lcoded_gas_text3[language_code] );
                                else put_text( lcoded_elec_text7[language_code] );
                        }

                        if ( (*this_vat).disp_tmr == 0 )
                        {
                                //  If we have an acknowledged AIF failure, give a reminder each pwr up
                                if ( (mvcCommFailed) && (err_comm_failed_yna == YN_ACKD) )
                                {
                                        (*this_vat).fake_pwr_up_intro_code = 6;
                                        reset_msg_disp( (*this_vat).disp8_ptr );
                                        start_song( medium_beep_song );
                                }
                                else
                                {
                                        (*this_vat).fake_pwr_up_intro_code = 5;
                                        (*this_vat).disp_tmr = 8;
                                }
                        }
                }    

                //  B r i e f   b l a n k   p e r i o d .
                else if ( (*this_vat).fake_pwr_up_intro_code == 5 )
                {
                        //  Second item is just a brief "blanks" display for 1/2 second...

                        //  All done?
                        if ( (*this_vat).disp_tmr == 0 ) (*this_vat).fake_pwr_up_intro_code = 0;
                }

                //  Optional:  S h o w   " A I F   C O M M   F A I L E D " (if it is...)
                else if ( (*this_vat).fake_pwr_up_intro_code == 6 )
                {
                        disp_msg( comm_failed_error_msg, (*this_vat).disp8_ptr, 8 );

                        //  All done?  (Repeating message -- can't just test for "msg_done()"
                        if ( (*msg_mgr_ptr).displayed_cnt >= 1 )
                        {
                                memset( (*this_vat).disp8_ptr, ' ', 8 );
                                (*this_vat).fake_pwr_up_intro_code = 0;
                        }
                }

                //  Invalid?
                else {
                        (*this_vat).fake_pwr_up_intro_code = 0;
                }
        }


        /*  K e y   H a n d l e r   */

        //  Don't bother handling any keys here...


}  /*  end of "do_filter_mode_user_io" routine  */


/*-----------------------------------------------------------------------------
*  d o _ f u l l _ v a t _ p w r _ u p _ i n t r o _ d i s p
*
*  Do fake little power up display just on this side
*-----------------------------------------------------------------------------*/

static void do_full_vat_pwr_up_intro_disp( void )
{
        //  Initialize? 
        if ( right_vat.fake_pwr_up_intro_code == 1 )
        {
                right_vat.disp_tmr = 16;
                right_vat.fake_pwr_up_intro_code = 2;
        }

        //  intro_codes:
        //  1: init
        //  2: 88888888 88888888
        //  3: McDONALD   12345X
        //  4: SPLITVAT     ELEC
        //  5: (brief blank period)
        //  6: Optional: AIF BAD reminder

        //  G e n e r a l   D i s p l a y   U p d a t i n g 
        if ( need_disp_update )
        {
                //  S h o w   8 8 8 8 8 8 8 8 ' s
                if ( right_vat.fake_pwr_up_intro_code == 2 )
                {
                        //  We won't light up ALL the leds -- just the same ones we do on a split vat.
                        put_ptr = &main_disp.digit[0];
                        put_text( "8888888888888888" );
                        BIT_SET( misc_leds, LEFT_TMR1_BTN_LED+LEFT_TMR2_BTN_LED + LEFT_CHECKMARK_LED+LEFT_X_LED
                                + RIGHT_TMR1_BTN_LED+RIGHT_TMR2_BTN_LED + RIGHT_CHECKMARK_LED+RIGHT_X_LED );

                        if ( prog_advanced_features_active )
                        {
                                BIT_SET( main_disp.dec_pts, DIG1_COLON + DIG5_COLON + DIG9_COLON + DIG13_COLON );
                        }

                        //  All done?
                        if ( right_vat.disp_tmr == 0 )
                        {
                                right_vat.fake_pwr_up_intro_code = 3;
                                right_vat.disp_tmr = 2*16;
                                reset_msg_disp(&main_disp.digit[0]);
                        }
                }

                else if ( right_vat.fake_pwr_up_intro_code == 3 )
                {
                        if (show_henny_penny_for_intro)
                        {
                                disp_msg(henny_penny_slower_intro_msg, &main_disp.digit[0], 8);
                                // This continually forces timer > 1 until message done, then sets tmr = 0 to advance.
                                if (msg_is_done() == FALSE)
                                {
                                        right_vat.disp_tmr = 32;		// Stay in this "tmr > 0" first phase.
                                }
                                else
                                {
                                        right_vat.disp_tmr = 0;			// Else msg done -- move on to next phase.
                                }
                        }
                        else
                        {
                                put_ptr = &main_disp.digit[0];
                                put_text( software_id_text8 );	// Else display the software ID text for fixed time.
                        }

                        //  Display the software release level & part number revision:  "1.00"
                        put_ptr = &main_disp.digit[8];
                        put_text( software_release_text8 );

                        //  All done?
                        if ( right_vat.disp_tmr == 0 )
                        {
                                right_vat.fake_pwr_up_intro_code = 4;
                                right_vat.disp_tmr = 2*16;
                        }
                }

                else if ( right_vat.fake_pwr_up_intro_code == 4 )
                {
                        //  Display fryer type: Split or Full Vat, Gas or Electric
                        put_ptr = &main_disp.digit[0];
                        if ( language_code == LCODE_ENGLISH )
                                put_text( "FULL VAT" );
                        else put_text( lcoded_full_text6[language_code] );

                        put_ptr = &main_disp.digit[8];
                        if ( sys1.fryer_type & ft_GAS )
                                put_text( lcoded_gas_text3[language_code] );
                        else put_text( lcoded_elec_text7[language_code] );
                        right_justify_text( &main_disp.digit[8], 8 );

                        if ( right_vat.disp_tmr == 0 )
                        {
                                //  If we have an acknowledged AIF failure, give a reminder each pwr up
                                if ( (mvcCommFailed) && (err_comm_failed_yna == YN_ACKD) )
                                {
                                        right_vat.fake_pwr_up_intro_code = 6;
                                        reset_msg_disp( &main_disp.digit[0] );
                                        reset_msg_disp( &main_disp.digit[8] );
                                        start_song( medium_beep_song );
                                }
                                else 
                        {     
                                        right_vat.fake_pwr_up_intro_code = 5;
                                        right_vat.disp_tmr = 8;
                                }
                        }
                }    

                //  B r i e f   b l a n k   p e r i o d .
                else if ( right_vat.fake_pwr_up_intro_code == 5 )
                {
                        //  Second item is just a brief "blanks" display for 1/2 second...

                        //  All done?
                        if ( right_vat.disp_tmr == 0 ) right_vat.fake_pwr_up_intro_code = 0;
                }

                //  Optional:  S h o w   " A I F   C O M M   F A I L E D " (if it is...)
                else if ( right_vat.fake_pwr_up_intro_code == 6 )
                {
                        disp_msg( comm_failed_error_msg, &main_disp.digit[0], 8 );
                        disp_msg( comm_failed_error_msg, &main_disp.digit[8], 8 );

                        //  All done?  (Repeating message -- can't just test for "msg_done()"
                        if ( (*msg_mgr_ptr).displayed_cnt >= 1 )
                        {
                                memset( &main_disp.digit[0], ' ', 16 );
                                right_vat.fake_pwr_up_intro_code = 0;
                        }
                }

                //  Invalid?
                else 
        {
                        right_vat.fake_pwr_up_intro_code = 0;
                }

        }


        /*  K e y   H a n d l e r   */

        //  Don't bother handling any keys here...


} 


// **************************************************************************************
// **************************************************************************************
//                          P O W E R   O F F   R O U T I N E S
// **************************************************************************************
// **************************************************************************************


//---------------------------------------------------------------------------------------
//  d o _ s p l i t _ v a t _ p w r _ o f f _ m o d e _ u s e r _ i o
//
//  This routine performs all "fryer in pwr off mode" user io -- handles displays and
//  pushbuttons, etc.
//
//---------------------------------------------------------------------------------------

#define ODC_SUGGEST_FILTER 1       // Only special display for OFF mode

static void do_split_vat_pwr_off_mode_user_io( vat_data_type *this_vat )
{
        /*  Need to update our "off" display?  */
        if ( need_disp_update )
        {
                (*this_vat).disp_code = 0;


                //  H a n d l e   D i s p l a y s
                memcpy( (*this_vat).disp8_ptr, (char*) &(lcoded_vat_is_off_text8[language_code]), 8 );

                //  If we got turned off while a cook cycle is still running, blink the
                //  -OFF- display (unless tmp has dropped below our "resume" temperature).
                //  This could happen if power outage during cook.  We always start out
                //  in -OFF- mode after hard power on... User must manually turn on again.
                if ( ((*this_vat).fryer_mode == fm_COOK_MODE) && ((*this_vat).cooking_right_now)
                        && ((*this_vat).oil_tmp_f >= WARM_RESTART_TMP_F) )
                {
                        if ( (blink_tmr & BLINK_2HZ) == 0)
                                memset( (*this_vat).disp8_ptr, ' ', 8 );
                        if ( (blink_tmr & 0x1F) == 0x1F )
                        {
                                disp_io_req_spkr_tone = USER_DEF_TONE;
                                disp_io_req_spkr_vol = spkr_vol;   //  Use run-time selected volume
                        }
                }
        }

        //  Else we WILL allow activation of info & program modes while pwr switch is off...
        //  Leave key codes in "new_key" and let split vat user io main block handle it.

}


//---------------------------------------------------------------------------------------
//  d o _ f u l l _ v a t _ p w r _ o f f _ m o d e _ u s e r _ i o
//
//  This routine performs all "fryer in pwr off mode" user io -- handles displays and
//  pushbuttons, etc.
//
//---------------------------------------------------------------------------------------

static void do_full_vat_pwr_off_mode_user_io( void )
{
        /*  Need to update our "off" display?  */
        if ( need_disp_update )
        {
                right_vat.disp_code = 0;

                //  H a n d l e   D i s p l a y s
                memcpy( &main_disp.digit[0], (char*) &(lcoded_vat_is_off_text8[language_code]), 8 );
                memcpy( &main_disp.digit[8], (char*) &(lcoded_vat_is_off_text8[language_code]), 8 );

                //  If we got turned off while a cook cycle is still running, blink the
                //  -OFF- display (unless tmp has dropped below our "resume" temperature).
                //  This could happen if power outage during cook.  We always start out
                //  in -OFF- mode after hard power on... User must manually turn on again.
                if ( (right_vat.fryer_mode == fm_COOK_MODE) && (right_vat.cooking_right_now)
                        && (right_vat.oil_tmp_f >= WARM_RESTART_TMP_F) )
                {
                        if ( (blink_tmr & BLINK_2HZ) == 0)
                                memset( &main_disp.digit[0], ' ', 16 );
                        if ( (blink_tmr & 0x1F) == 0x1F )
                        {
                                disp_io_req_spkr_tone = USER_DEF_TONE;
                                disp_io_req_spkr_vol = spkr_vol;   //  Use run-time selected volume
                        }
                }
        }


        //  Else we WILL allow activation of info & program modes while pwr switch is off...
        //  Leave key codes in "new_key" and let split value user io main block handle it.

}


//---------------------------------------------------------------------------------------
//  do_confirm_user_wants_polish
//
//  This routine waits for user to press Yes or NO to activate User Polish mode.
//  Input:  pointer to left_vat or right_vat.
//---------------------------------------------------------------------------------------

#define	USER_POLISH_CONFIRM_TIME	4*16	// 4 Seconds

void do_confirm_user_wants_polish(vat_data_type* this_vat)
{
        if (up_substate == 0)
        {
                // Set timer -- display self cancels if user doesn't respond in a few seconds.
                user_polish_confirm_timer = USER_POLISH_CONFIRM_TIME;
                reset_msg_disp(this_vat->disp8_ptr);
                start_song(good_event_song);
                up_substate++;
        }

        // Still offering the Polish option to the user?
        if (user_polish_confirm_timer > 0)
        {
                // UPDATE DISPLAYS
                if ( need_disp_update )
                {
                        disp_msg( menu_item_usr_polish_msg, this_vat->disp8_ptr, 8 );
                        blink_yes_no_btn_leds( this_vat );

                        // On full vat, direct attention to the right side.
                        if ( ((sys1.fryer_type & ft_SPLIT_VAT) == 0) && (this_vat == &right_vat) )
                        {
                                put_ptr = &main_disp.digit[0];
                                put_text( " --> -->" );
                        }
                }

                // HANDLE KEYS
                if (new_key == this_vat->yes_btn)
                {
                        start_song(medium_beep_song);
                        om_set_oil_mgmt_mode(this_vat, USER_POLISH);		// Activate polish for this vat.

                        leftPromptUserPolish = FALSE;		// Only one should be set at a time -- just clear both.
                        rightPromptUserPolish = FALSE;	// Easier than testing which one to clear.
                        new_key = 0;
                }
                else if ( new_key == this_vat->no_btn )
                {
                        leftPromptUserPolish = FALSE;		// Only one should be set at a time -- just clear both.
                        rightPromptUserPolish = FALSE;	// Easier than testing which one to clear.
                        new_key = 0;
                }

        }
        // Else the prompt self-cancels after a few seconds if the user doesn't respond.
        else
        {
                leftPromptUserPolish = FALSE;			// Only one should be set at a time -- just clear both.
                rightPromptUserPolish = FALSE;		// Easier than testing which one to clear.
        }
}


// **************************************************************************************
// **************************************************************************************
//                        U S E R - I O   M A I N   B L O C K
// **************************************************************************************
// **************************************************************************************


//---------------------------------------------------------------------------------------
//  d o _ s p l i t _ v a t _ o n e _ s i d e _ u s e r _ i o
//
//  This routine takes care of updating the indicated side of the split vat fryer when
//  operating in "split vat" user-io mode.  That is, normal operation has each side of
//  the fryer operating independently.  One side could be -OFF- while the other side
//  is cooking.  One side could be in Melt mode, while the other side has a probe error.
//---------------------------------------------------------------------------------------
static void do_split_vat_one_side_user_io( vat_data_type *this_vat, cook_group_type *this_side )

{
        //  When we arrive here, the most recent key press, if any, is waiting in "new_key".
        //  The key in new_key might not even belong to this side -- could be for other side,
        //  or could be PROG or INFO, etc.  If we *do* find the key belongs to this side,
        //  we consume the key, and set new_key to 0.  Otherwise, we leave the key code in
        //  new_key, so that whoever it does belong to will see it.

        //  Did we just change modes (Melt, Cook, etc.) since last time?  
        //  If so, grab the new mode and reset display stuff (for fresh Melt, Cook display).
        if ( (*this_vat).user_io_prev_fryer_mode != (*this_vat).fryer_mode )
        {
                (*this_vat).user_io_prev_fryer_mode = (*this_vat).fryer_mode;
                (*this_vat).user_io_step = 0;
        }


        //  D i s p l a y   M o d e ?
        //  Highest Priority: Product select can override "Filter Now?" display...
        //  (If this vat is on and in cook mode and not low temp, etc.)
        if ( (cm_prod_select_pending) && ((*this_vat).filter_prompt_code == fpc_ASK_FILTER_NOW)
                && ((*this_vat).fryer_on_off_mode == fm_FRYER_ON)
                && ((*this_vat).fryer_mode == fm_COOK_MODE) && !((*this_vat).low_tmp_condition) )
        {
                //  The only reason for doing all this is that the McD spec says that
                //  the "Filter Now? YES/NO" prompt can be declined by starting a cook cycle.
                do_split_vat_cook_mode_user_io( this_vat, this_side );
        }

        //  We do a "fake" all 8's display on soft power up.
        //  Only a hard power up does the full thing: show software versions, etc.
        else if ( (*this_vat).fake_pwr_up_intro_code > 0 )
        {
                do_split_vat_pwr_up_intro_disp( this_vat );
        }

        // Look for filter prompt code:
        else if ((*this_vat).filter_prompt_code > 0)
        {
                do_filter_prompt_user_io(this_vat);
        }

        else if ((*this_vat).oil_mgmt_mode != FILTER_IDLE)
        {
                //  Filter Mode:
                //  Only new, unacknowledged errors will be displayed
                if ( ((*this_vat).sys_err_code > 0) && ((*this_vat).err_report_step <= ERS_NEW_ERROR) )
                {
                        do_err_mode_user_io( this_vat );
                }
                //  Else we do the normal Filter / Oil Mgmt display
                else
                {
                        do_oil_mgmt_user_io( this_vat );
                }
        }

        else if ((*this_vat).filter_menu_code > 0)
        {
                do_filter_menu_user_io( this_vat );
        }


        //  If currently Off, do the normal "--OFF--" display
        else if ( (*this_vat).fryer_on_off_mode == fm_FRYER_OFF )
        {
                //  If -OFF-, and we haven't even done Setup mode yet, just show -OFF-
                //  (Else new control installed on Full vat could show left-side errors, etc)
                if ( sys2.misc_options & misc_NEED_TO_DO_SETUP )
                        do_split_vat_pwr_off_mode_user_io( this_vat );
                        //  Else if we have an error, display it (alternates with -OFF- after ack'd)
                else if ( ((*this_vat).sys_err_code >= 1) && ((*this_vat).sys_err_code <= 99) )
                        do_err_mode_user_io( this_vat ); 
                        //  Else just do normal -OFF- display
                else
                {
                        do_split_vat_pwr_off_mode_user_io( this_vat );
#if COOK_QUANTITY_ENABLED
                        sv_enter_cook_quantity(NULL);   // Call this function to release the "Enter cook qty" prompt if it were active when we powered off.
#endif
                }
        }

        //  Else must be ON: Error code to display?
        else if ( ((*this_vat).sys_err_code > 0) && ((*this_vat).fryer_mode_urgent_flag == FALSE) )
        {
                do_err_mode_user_io( this_vat );
        }

        //  Else vat is ON and are we holding until user answers "Is Pot Filled?"
        //  (This flag gets set anytime the drain has been opened...)
        else if ( ((*this_vat).is_pot_filled_code > 0)
                && ((*this_vat).fryer_mode_urgent_flag == FALSE) )
        {
                do_confirm_pot_filled_io( this_vat );
        }
        //  Else display according to currently active fryer mode
        else switch ( (*this_vat).fryer_mode )
        {
                case fm_MELT_MODE:
                        do_split_vat_melt_mode_user_io( this_vat );
                        break;

                case fm_COOK_MODE:
                        //  Split Vat Mode: Left vat gets left_side timers, right vat gets right_side
                        do_split_vat_cook_mode_user_io( this_vat, this_side );
                        break;

                case fm_IDLE_MODE:
                        do_split_vat_idle_mode_user_io( this_vat );
                        break;

                default:
                        //  I N V A L I D ?   do_fryer_mode_ctrl will fix problem...
                        //  Could be "FM_INIT" or "FM_GO_MELT_OR_COOK".  Both of these states will
                        //  immediately transition to one of the above states, but we ought to put
                        //  something on the displays...
                        put_ptr = (*this_vat).disp8_ptr;
                        if ( (*this_vat).fryer_mode == 0 )
                                put_text( "STARTUP" );
                        else put_text( "INV. FM" );
        }
}


//---------------------------------------------------------------------------------------
//  d o _ f u l l _ v a t _ f u l l _ s c r e e n _ u s e r _ i o
//
//---------------------------------------------------------------------------------------
static void do_full_vat_full_screen_user_io( void )

{
        //  When we arrive here, the most recent key press, if any, is waiting in "new_key".
        //  The key in new_key might not even belong to this side -- could be for other side,
        //  or could be PROG or INFO, etc.  If we *do* find the key belongs to this side,
        //  we consume the key, and set new_key to 0.  Otherwise, we leave the key code in
        //  new_key, so that whoever it does belong to will see it.

        //  Did we just change modes (Melt, Cook, etc.) since last time?  
        //  If so, grab the new mode and reset display stuff (for fresh Melt, Cook display).
        if ( right_vat.user_io_prev_fryer_mode != right_vat.fryer_mode )
        {
                right_vat.user_io_prev_fryer_mode = right_vat.fryer_mode;
                right_vat.user_io_step = 0;
        }


        //  D i s p l a y   M o d e ?

        //  Highest Priority: Product select can override "Filter Now?" display...
        //  (If this vat is on and in cook mode and not low temp, etc.)
        if ( (cm_prod_select_pending) && (right_vat.filter_prompt_code == fpc_ASK_FILTER_NOW)
                && (right_vat.fryer_on_off_mode == fm_FRYER_ON)
                && (right_vat.fryer_mode == fm_COOK_MODE) && !(right_vat.low_tmp_condition) )
        {
                //  The only reason for doing all this is that the McD spec says that
                //  the "Filter Now? YES/NO" prompt can be declined by starting a cook cycle.
                do_full_vat_cook_mode_user_io();
        }

        //  We do a "fake" all 8's display on soft power up.
        //  Only a hard power up does the full thing: show software versions, etc.
        else if ( right_vat.fake_pwr_up_intro_code > 0 )
        {
                do_full_vat_pwr_up_intro_disp();
        }

        // Look for filter prompt code:
        else if ( right_vat.filter_prompt_code > 0)
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }

                do_filter_prompt_user_io( &right_vat );
        }

        //  We'll allow filtering stuff even if fryer is off
        //  Filter Menu?  or Filtering operation in progress?
        else if (right_vat.oil_mgmt_mode != FILTER_IDLE)
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }

                //  Filter Mode: 
                //  Only new, unacknowledged errors will be displayed
                if ( (right_vat.sys_err_code > 0) && (right_vat.err_report_step <= ERS_NEW_ERROR) )
                {
                        do_err_mode_user_io( &right_vat );
                }
                else
                {
                        do_oil_mgmt_user_io( &right_vat );
                }
        }

        else if (right_vat.filter_menu_code > 0)
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }

                do_filter_menu_user_io( &right_vat );
        }

        //  If currently Off, do the normal "--OFF--" display
        else if ( right_vat.fryer_on_off_mode == fm_FRYER_OFF )
        {
                //  If -OFF-, and we haven't even done Setup mode yet, just show -OFF-
                //  (Else new control installed on Full vat could show left-side errors, etc)
                if ( sys2.misc_options & misc_NEED_TO_DO_SETUP )
                        do_full_vat_pwr_off_mode_user_io();
                        //  Else if we have an error, display it (alternates with -OFF- after ack'd)
                else if ( (right_vat.sys_err_code >= 1) && (right_vat.sys_err_code <= 99) )
                {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }
                do_err_mode_user_io( &right_vat ); 
        }
                //  Else just do normal -OFF- display
                else do_full_vat_pwr_off_mode_user_io();
        }

        //  Else must be ON: Error code to display?
        else if ( (right_vat.sys_err_code > 0) && (right_vat.fryer_mode_urgent_flag == FALSE) )
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }

                do_err_mode_user_io( &right_vat );
        }

        //  Else vat is ON and are we holding until user answers "Is Pot Filled?"
        //  (This flag gets set anytime the drain has been opened...)
        else if ( (right_vat.is_pot_filled_code > 0)
                && (right_vat.fryer_mode_urgent_flag == FALSE) )
        {
                //  Put arrows in left side display to draw attention to right side display
                if ( need_disp_update )
                {
                        put_ptr = &main_disp.digit[0];
                        put_text( " --> -->" );
                }

                do_confirm_pot_filled_io( &right_vat );
        }

        //  Else display according to currently active fryer mode
        else switch ( right_vat.fryer_mode )
        {
                case fm_MELT_MODE:
                        do_full_vat_melt_mode_user_io();
                        break;

                case fm_COOK_MODE:
                        //  Split Vat Mode: Left vat gets left_side timers, right vat gets right_side
                        do_full_vat_cook_mode_user_io();
                        break;

                case fm_IDLE_MODE:
                        do_full_vat_idle_mode_user_io();
                        break;

                default:
                        //  I N V A L I D ?   do_fryer_mode_ctrl will fix problem...
                        //  Could be "FM_INIT" or "FM_GO_MELT_OR_COOK".  Both of these states will
                        //  immediately transition to one of the above states, but we ought to put
                        //  something on the displays...
                        put_ptr = &main_disp.digit[4];
                        if ( right_vat.fryer_mode == 0 )
                                put_text( "STARTUP" );
                        else put_text( "INV. FM" );
        }
}


/*-----------------------------------------------------------------------------
*  d o _ n o r m a l _ u s e r _ i o
*
*  This routine provides the user interface (keys and displays, etc) for 
*  normal operating mode (not programming mode, error mode, etc).
*  This includes all phases of cooking, product selection, etc.
*-----------------------------------------------------------------------------*/

#define PROD_SELECT_OPPORTUNITY_TMR_16THS (5*16)

void do_normal_user_io( void )

{
        //  A n y   n e w   k e y s ?
        //  Main Loop captures all new key presses, into the "new_key" variable.  
        //  We then call the left-side user-io routine, and then the right-side 
        //  user-io routine.  Any routine that uses or "consumes" the key press
        //  sets new_key to 0.  Otherwise, the key code remains in new_key.  
        //  If neither left side nor right side uses the key, we handle it below.
        //  It could be a product button, or the UP or DOWN buttons, for example.


        //  L e f t   S i d e ,   R i g h t   S i d e   U s e r   I o
        //  Some displays (like Melt Mode) try to synchronize left side and right side
        melt_synch_left_disp_code = 0;


        //  " S t a r t   N o w " ?
        //  If user presses a Product Select button, but then doesn't press a
        //  corresponding Timer button within 5 seconds, the display changes
        //  to flash "START NOW" and beeps, reminding user to start the cook cycle.
        //  I d l e / P r o d   S e l e c t   E x p i r a t i o n ?
        //  Idle select and Prod select functions expire automatically if not acted on
        //  within a certain window of opportunity, or if both vats turned off, etc.
        if ( cm_idle_select_pending || cm_prod_select_pending )  // IDLE ADDED:  1/28/2013 JLD
        {
                //  If both vats turned off now, cancel pending product mode.
                //  (If full vat, left side is always held in OFF mode)
                if ( bothVatsAreOff )
                {
                        cm_idle_select_pending = FALSE;
                        cm_prod_select_pending = FALSE;
                        need_start_now_prompt = FALSE;
                }   
                // Done with idle/product pending display?
                else if (cm_select_pending_tmr_16hz == 0)
                {
                        if ( cm_prod_select_pending
                                && (left_side.cook_tmr[0].tmr_btn_activated == FALSE)
                                && (left_side.cook_tmr[1].tmr_btn_activated == FALSE)
                                && (right_side.cook_tmr[0].tmr_btn_activated == FALSE)
                                && (right_side.cook_tmr[1].tmr_btn_activated == FALSE) )
                        {     
                                if ( need_start_now_prompt == FALSE ) reset_all_msg_disp();
                                need_start_now_prompt = TRUE;
                        }
                        else if ( cm_idle_select_pending )
                        {
                                cm_idle_select_pending = FALSE;
                        }	
                }
        }

        else 
{
                need_start_now_prompt = FALSE;
        }


        //  A c t i v a t e   F i l t e r   M e n u :   L e f t   V a t
        //  Push and hold to activate filter confirmation step.  If user confirms activation,
        //  then fm_fryer_mode will be changed to "Filtering" mode.
        if ( (sys1.fryer_type & ft_SPLIT_VAT) && (left_vat.filter_btn_activated) )
        {
                if ( key_is_pressed(LEFT_FILTER_KEY) )
                {
                        if ( left_vat.filter_btn_push_and_hold_clk_16hz >= FILTER_BTN_HOLD_16THS )
                        {
                                //  CONFIRM THAT NOTHING IS COOKING!
                                if ( left_vat.cooking_right_now )
                                {
                                        do_bad_key_sound();
                                }
                                else 
                        {
                                        //  Activate filter menu -- state machine will transition ASAP
                                        activate_filter_menu( &left_vat );
                                        start_song( medium_beep_song );
                                        tmp_info_disp_code = 0;
                                        leftPromptUserPolish = FALSE;
                                        rightPromptUserPolish = FALSE;
                                }
                                left_vat.filter_btn_activated = FALSE;
                        }
                }
                else {
                        left_vat.filter_btn_activated = FALSE;
                }
        }

        //  A c t i v a t e   F i l t e r   M e n u :  R i g h t   V a t 
        //  (if Full Vat mode, can press and hold either F button to activate Filter Menu)
        if ( right_vat.filter_btn_activated )
        {    
                //  Can use either side "F" button when operating in Full Vat mode
                if ( key_is_pressed(RIGHT_FILTER_KEY) 
                        || (!(sys1.fryer_type & ft_SPLIT_VAT) && key_is_pressed(LEFT_FILTER_KEY)) )
                {
                        if ( right_vat.filter_btn_push_and_hold_clk_16hz >= FILTER_BTN_HOLD_16THS )
                        {
                                //  CONFIRM THAT NOTHING IS COOKING!
                                if ( (right_vat).cooking_right_now )
                                {
                                        do_bad_key_sound();
                                }
                                else 
                        {
                                        activate_filter_menu( &right_vat );
                                        start_song( medium_beep_song );
                                        tmp_info_disp_code = 0;
                                        leftPromptUserPolish = FALSE;
                                        rightPromptUserPolish = FALSE;
                                }
                                right_vat.filter_btn_activated = FALSE;
                        }
                }
                else 
        {
                        right_vat.filter_btn_activated = FALSE;
                }
        }

        //  T m p / I n f o   D i s p l a y   M o d e ?
        //  Tmp Info mode displays (press INFO button) take over the entire display.
        if ( (tmp_info_disp_code > 0) 
                && (left_vat.fryer_mode_urgent_flag == FALSE)
                && (right_vat.fryer_mode_urgent_flag == FALSE) )
        {
                //  User has pressed the Tmp/Info display button -- special display (entire display)
                do_tmp_info_disp_user_io();
        }

        //  C o n f i r m   U s e r   P o l i s h   a c t i v a t i o n ?
        else if ((leftPromptUserPolish == TRUE) || (rightPromptUserPolish == TRUE))
        {
                if ( sys1.fryer_type & ft_SPLIT_VAT )
                {
                        if (leftPromptUserPolish == TRUE)
                        {
                                do_confirm_user_wants_polish(&left_vat);
                                do_split_vat_one_side_user_io( &right_vat, &right_side );
                        }

                        if(rightPromptUserPolish == TRUE)
                        {
                                do_confirm_user_wants_polish(&right_vat);
                                do_split_vat_one_side_user_io( &left_vat, &left_side );
                        }
                }
                else
                {
                        // full vat
                        do_confirm_user_wants_polish(&right_vat);
                }

        }
        //  E l s e   R e g u l a r   S p l i t   V a t   o r   F u l l   V a t   d i s p l a y
        //  Now process the user I/O for each side
        else if ( sys1.fryer_type & ft_SPLIT_VAT )
        {
                //  Split Vat: user io routines only use half of display each
                do_split_vat_one_side_user_io( &left_vat, &left_side );
                do_split_vat_one_side_user_io( &right_vat, &right_side );
        }
        else 
{    
                // Full Vat: user io routines take over entire display
                do_full_vat_full_screen_user_io();
        }

        //  I d l e   M o d e   S e l e c t ?  (If EITHER side is On and in Cook Mode)
        //  Press and release IDLE button (if enabled).  Any vat that is in Cook mode
        //  but is not currently cooking will show "IDLE? YES/NO".  User presses the
        //  YES button to select idle mode for that vat.
        if ( (new_key == NUMBER_10_KEY) && (sys2.misc_options & misc_IDLE_BTN_ENABLED)
                && (sys2.misc_options & misc_IDLE_MODE_ENABLED) )
        {
                //  Manual IDLE button pressed --

                //  If "Idle Pending" is already active, toggle it back off
                if ( cm_idle_select_pending )
                {
                        cm_idle_select_pending = FALSE;
                }
                //  Else is either side eligible to activate Idle?
                //  (in Cook Mode & not currently cooking, and not filter lockout...)
                else if ( ((left_vat.fryer_on_off_mode == fm_FRYER_ON)   // (Full Vat? left vat always OFF)   // Remove filter_lockout per CJV   2/13/2013 JLD
                        && (left_vat.fryer_mode == fm_COOK_MODE) && (left_vat.cooking_cnt == 0))
                        || ((right_vat.fryer_on_off_mode == fm_FRYER_ON) 
                        && (right_vat.fryer_mode == fm_COOK_MODE) && (right_vat.cooking_cnt == 0))) 
                {
                        cm_idle_select_pending = TRUE;
                        cm_select_pending_tmr_16hz = IDLE_SELECT_OPPORTUNITY_16THS;
                        //  Reset message displays
                        reset_all_msg_disp();
                }
                else do_bad_key_sound();

                //  Cancel any Prod Select, Tmp/Info display that might be active
                cm_prod_select_pending = FALSE;
                tmp_info_disp_code = 0;

                new_key = 0;
        }

        //  P r o d u c t   S e l e c t ?  (If EITHER side is On and in Cook Mode)
        //  NOTE: We allow activation of "prod select pending" here even if new prod is
        //  the wrong temperature, etc., because this might be start of "dedicate to a
        //  new product" sequence (press & release prod, then press & hold a timer button)
        if ( ((new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY)) 
                && ( ((left_vat.fryer_on_off_mode == fm_FRYER_ON) && (left_vat.fryer_mode == fm_COOK_MODE))
                || ((right_vat.fryer_on_off_mode == fm_FRYER_ON) && (right_vat.fryer_mode == fm_COOK_MODE)) ) )
        {
                uint8_t prod_num;
                prod_type *prod_ptr;

                //  Check what product (0..39) has been assigned to this product button
                prod_num = sys3.prod_btn_assign[ new_key - 1 ];

                //  0xFF (or any invalid prod number) will be rejected as an unused/unassigned key
                if ( prod_num > MAX_PROD_INDEX )
                {
                        do_bad_key_sound();
                }
                else if ( (cm_prod_select_pending)
                        && (cm_prod_select_pending_prod_btn_num == new_key - 1) )
                {
                        //  Prod Pending already, and user pressed same product button again:
                        //  Cancel the Prod Pending operation
                        cm_prod_select_pending = FALSE;
                }
                else {
                        prod_ptr = &prod[ prod_num ];
                        if ( (*prod_ptr).cook_secs > 0 )
                        {
                                cm_prod_select_pending = TRUE;
                                cm_prod_select_pending_prod_btn_num = new_key - 1; // Conv key #1..10 to index 0..9
                                cm_prod_select_pending_prod_num = prod_num;
                                cm_select_pending_tmr_16hz = PROD_SELECT_OPPORTUNITY_TMR_16THS;
                                need_start_now_prompt = FALSE;
                        }
                        else do_bad_key_sound(); //  Cook time = 0:00 -- not selectable
                }

                //  Cancel any Tmp/Info display that might be active
                cm_idle_select_pending = FALSE;    // IDLE ADDED:  1/29/2013 JLD
                tmp_info_disp_code = 0;

                new_key = 0;
        }

        if( sys2.misc_options & misc_ALARM_AUTO_CANCEL)
        {
                if ((left_side.cook_tmr[0].alarm_active)
                        && ( left_side.cook_tmr[0].alarm_active_secs >= sys2.alarm_max_active_secs))
                {
                        left_side.cook_tmr[0].alarm_active = 0;  // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
                }

                if ((left_side.cook_tmr[1].alarm_active)
                        && ( left_side.cook_tmr[1].alarm_active_secs >= sys2.alarm_max_active_secs))
                {
                        left_side.cook_tmr[1].alarm_active = 0;  // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
                }

                if ((right_side.cook_tmr[0].alarm_active)
                        && ( right_side.cook_tmr[0].alarm_active_secs >= sys2.alarm_max_active_secs))
                {
                        right_side.cook_tmr[0].alarm_active = 0;  // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
                }

                if ((right_side.cook_tmr[1].alarm_active)
                        && ( right_side.cook_tmr[1].alarm_active_secs >= sys2.alarm_max_active_secs))
                {
                        right_side.cook_tmr[1].alarm_active = 0;  // tmr_num 0 = Timer 1; tmr_num 1 = Timer 2
                }
        }

        //  ------------------  U n h a n d l e d   K e y ?  --------------------
        //  Now see if we just got a key that the left/right side routines didn't know 
        //  what to do with.  Might be a key to activate diagnostic mode. 
        if ( new_key == 0 )
        {
                //  No unhandled key there...
        }
        else if ( new_key == TMP_KEY )
        {
                //  Could be TMP+INFO to activate Level 1 or Level 2 menu...
                if ( key_is_pressed(INFO_KEY) )
                {
                        activate_p_h_for_level_x();
                        get_key();   // discard extra keys...
                        get_key();
                }
                //  Tmp key used to display temperature information, etc.  If tmp btn display
                //  is not already active, then this call will activate the first step.  
                //  If already active, this call will advance to the next tmp display item.
                else activate_next_tmp_btn_disp_step();
                new_key = 0;
        }

        else if ( new_key == INFO_KEY )
        {
                //  Could be TMP+INFO to activate Level 1 or Level 2 menu...
                if ( key_is_pressed(TMP_KEY) )
                {
                        activate_p_h_for_level_x();
                        get_key();   // discard extra keys...
                        get_key();
                }
                //  Else if just INFO: push and hold INFO to activate Info Mode
                else 
        {
                        activate_p_h_for_info_mode();
                        // Also, Info button activates the Info Button Display 
                        activate_next_info_btn_disp_step();
                        //  Cancel other overriding display menus.
                        cm_idle_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD
                        cm_prod_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD 
                }
                new_key = 0;
        }

        //  Is user asking for manual filter on this side?
        else if ( new_key == LEFT_FILTER_KEY )
        {
                //  Press *both* Filter Buttons (i.e. left arrow + right arrow) to activate Info Mode
                if ( key_is_pressed(RIGHT_FILTER_KEY) )
                {
                        //  The Left and Right arrows are the Filter buttons -- cancel Filter activation
                        left_vat.filter_btn_activated = FALSE;
                        right_vat.filter_btn_activated = FALSE;
                        tmp_info_disp_code = 0;
                        leftPromptUserPolish = FALSE;
                        rightPromptUserPolish = FALSE;

                        //  Activate *OLD* Info Mode immediately -- no "press and hold"...
                        prog_mode_active = TWO_BTN_INFO_MODE;
                        prog_step = 0;
                        get_key();
                        get_key();
                }
                //  Else push and release for Filter Info, push and hold to activate Filter Menu
                else 
                {
                        if(sys2.misc_options & misc_USER_POLISH_ENABLED)
                        {
                                // If "User Polish" feature enabled, first press of [F] offers Polish option,
                                // else 2nd and later button presses step through the Filter Info displays.
                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                {
                                        // If already doing Info stuff, keep stepping through Info items.
                                        if (tmp_info_disp_code != 0)			// This is 3rd or later press of F button.
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else if User Polish prompt already displayed, kill it and start Filter Info steps.
                                        else if (leftPromptUserPolish)		// This is 2nd press of F button.
                                        {
                                                leftPromptUserPolish = FALSE;
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else must be first press of [F] button: activate the User Polish prompt if allowed.
                                        else if ( (left_vat.cooking_right_now == FALSE)
                                                && (left_vat.filter_menu_code  == fmc_INACTIVE)
                                                && (right_vat.filter_menu_code == fmc_INACTIVE)
                                                && (left_vat.oil_mgmt_mode  == FILTER_IDLE)
                                                && (right_vat.oil_mgmt_mode == FILTER_IDLE)
                                                && (mvcFilterUserVatId == 0) )
                                        {
                                                leftPromptUserPolish = TRUE;		// Activate the "User Polish Yes/No" prompt.
                                                up_substate = 0;
                                                rightPromptUserPolish = FALSE;	// Cancel other vat in case it was active.
                                        }
                                        // Else if we can't activate User Polish, treat this as a regular Filter Info button.
                                        // (Except can't do Filter Info stuff if other vat has Filter Menu activated.)
                                        else if (right_vat.filter_menu_code == fmc_INACTIVE)
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                }
                                else	// Full Vat...
                        {
                                        // Else left filter button on a full Vat fryer -- acts just like right filter button.
                                        // If already doing Info stuff, keep stepping through Info items.
                                        if (tmp_info_disp_code != 0)			// This is 3rd or later press of F button.
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else if User Polish prompt already displayed, kill it and start Filter Info steps.
                                        else if (rightPromptUserPolish)		// This is 2nd press of F button.
                                        {
                                                rightPromptUserPolish = FALSE;
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else must be first press of [F] button: activate the User Polish prompt if allowed.
                                        else if ( (right_vat.cooking_right_now == FALSE)
                                                && (right_vat.filter_menu_code == fmc_INACTIVE)
                                                && (right_vat.oil_mgmt_mode == FILTER_IDLE)
                                                && (mvcFilterUserVatId == 0) )
                                        {
                                                rightPromptUserPolish = TRUE;		// Activate the "User Polish Yes/No" prompt.
                                                up_substate = 0;
                                                leftPromptUserPolish = FALSE;		// (This should always be False on full vat.)
                                        }
                                        // Else if we can't activate User Polish, treat this as a regular Filter Info button.
                                        // (Except can't do Filter Info stuff if right side has Filter Menu activated.)
                                        else if (right_vat.filter_menu_code == fmc_INACTIVE)
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                }
                        }
                        else
                        {
                                // If "User Polish" feature is disabled, [F] button simply steps through Filter Info.
                                activate_next_filter_btn_disp_step();
                                leftPromptUserPolish = FALSE;
                                rightPromptUserPolish = FALSE;
                        }

                        // Pressing [F] button could be start of press-and-hold to activate filter menu.
                        if ( sys1.fryer_type & ft_SPLIT_VAT )
                        {
                                if (left_vat.filter_menu_code == fmc_INACTIVE)
                                {
                                        left_vat.filter_btn_activated = TRUE;
                                        left_vat.filter_btn_push_and_hold_clk_16hz = 0;
                                }
                        }
                        else
                        {
                                // For FULL VAT: Left filter button activates the Right Vat (full vat) menu.
                                if ( right_vat.filter_menu_code == fmc_INACTIVE )
                                {
                                        right_vat.filter_btn_activated = TRUE;
                                        right_vat.filter_btn_push_and_hold_clk_16hz = 0;
                                }
                        }
                }

                //  >>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>
                //  SPECIAL ACTIVATION TO VIEW MAIN-LOOPS-PER-SECOND
                //  Press & hold TEMP, then press & release LEFT_FILTER
                if ( key_is_pressed(TMP_KEY) )
                {
                        tmp_info_disp_code = 98;
                        tmp_info_latched_on = TRUE;
                }
                //  >>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>>

                //  Cancel other overriding display menus.
                cm_idle_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD
                cm_prod_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD
                new_key = 0;
        }

        //  Is user asking for manual filter on this side?
        else if ( new_key == RIGHT_FILTER_KEY )
        {
                //  Press *both* Filter Buttons (i.e. left arrow + right arrow) to activate Info Mode
                if ( key_is_pressed(LEFT_FILTER_KEY) )
                {
                        //  The Left and Right arrows are the Filter buttons -- cancel Filter activation
                        left_vat.filter_btn_activated = FALSE;
                        right_vat.filter_btn_activated = FALSE;
                        tmp_info_disp_code = 0;
                        leftPromptUserPolish = FALSE;
                        rightPromptUserPolish = FALSE;

                        //  Activate *OLD* Info Mode immediately -- no "press and hold"...
                        prog_mode_active = TWO_BTN_INFO_MODE;
                        prog_step = 0;
                        get_key();
                        get_key();
                }
                //  Else push and release for Filter Info, push and hold to activate Filter Menu
                else 
        {
                        if(sys2.misc_options & misc_USER_POLISH_ENABLED)
                        {
                                // If "User Polish" feature enabled, first press of [F] offers Polish option,
                                // else 2nd and later button presses step through the Filter Info displays.
                                if ( sys1.fryer_type & ft_SPLIT_VAT )
                                {
                                        // If already doing Info stuff, keep stepping through Info items.
                                        if (tmp_info_disp_code != 0)			// This is 3rd or later press of F button.
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else if User Polish prompt already displayed, kill it and start Filter Info steps.
                                        else if (rightPromptUserPolish)		// This is 2nd press of F button.
                                        {
                                                rightPromptUserPolish = FALSE;
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else must be first press of [F] button: activate the User Polish prompt if allowed.
                                        else if ( (right_vat.cooking_right_now == FALSE)
                                                && (left_vat.filter_menu_code  == fmc_INACTIVE)
                                                && (right_vat.filter_menu_code == fmc_INACTIVE)
                                                && (left_vat.oil_mgmt_mode  == FILTER_IDLE)
                                                && (right_vat.oil_mgmt_mode == FILTER_IDLE)
                                                && (mvcFilterUserVatId == 0) )
                                        {
                                                rightPromptUserPolish = TRUE;		// Activate the "User Polish Yes/No" prompt.
                                                up_substate = 0;
                                                leftPromptUserPolish = FALSE;	// Cancel other vat in case it was active.
                                        }
                                        // Else if we can't activate User Polish, treat this as a regular Filter Info button.
                                        // (Except can't do Filter Info stuff if other vat has Filter Menu activated.)
                                        else if (left_vat.filter_menu_code == fmc_INACTIVE)
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                }
                                else	// Full Vat...
                        {
                                        // If already doing Info stuff, keep stepping through Info items.
                                        if (tmp_info_disp_code != 0)			// This is 3rd or later press of F button.
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else if User Polish prompt already displayed, kill it and start Filter Info steps.
                                        else if (rightPromptUserPolish)		// This is 2nd press of F button.
                                        {
                                                rightPromptUserPolish = FALSE;
                                                activate_next_filter_btn_disp_step();
                                        }
                                        // Else must be first press of [F] button: activate the User Polish prompt if allowed.
                                        else if ( (right_vat.cooking_right_now == FALSE)
                                                && (right_vat.filter_menu_code == fmc_INACTIVE)
                                                && (right_vat.oil_mgmt_mode == FILTER_IDLE)
                                                && (mvcFilterUserVatId == 0) )
                                        {
                                                rightPromptUserPolish = TRUE;		// Activate the "User Polish Yes/No" prompt.
                                                up_substate = 0;
                                                leftPromptUserPolish = FALSE;		// (This should always be False on full vat.)
                                        }
                                        // Else if we can't activate User Polish, treat this as a regular Filter Info button.
                                        // (Except can't do Filter Info stuff if vat already has Filter Menu activated.)
                                        else if (right_vat.filter_menu_code == fmc_INACTIVE)
                                        {
                                                activate_next_filter_btn_disp_step();
                                        }
                                }
                        }
                        else
                        {
                                // If "User Polish" feature is disabled, [F] button simply steps through Filter Info.
                                activate_next_filter_btn_disp_step();
                                leftPromptUserPolish = FALSE;
                                rightPromptUserPolish = FALSE;
                        }

                        // Pressing [F] button could be start of press-and-hold to activate filter menu.
                        if ( right_vat.filter_menu_code == fmc_INACTIVE )
                        {
                                right_vat.filter_btn_activated = TRUE;
                                right_vat.filter_btn_push_and_hold_clk_16hz = 0;
                        }
                }

                //  Cancel other stuff
                cm_idle_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD
                cm_prod_select_pending = FALSE;    // IDLE ADDED: 1/29/2013 JLD
                new_key = 0;
        }

        else 
{
                do_bad_key_sound();
                new_key = 0;
        }


        //  H e a t   L E D s
        if ( need_disp_update )
                upd_outps_leds();

}   //  end of do_split_vat_user_io


#if COOK_QUANTITY_ENABLED
/*-----------------------------------------------------------------------------------------------------------
 *  s v _ e n t e r _ c o o k _ q u a n t i t y
 *
 *  This routine is called from
 *
 *  NOTE: cook_group_type pointer is set to NULL when no quantity is actually gathered.
 *----------------------------------------------------------------------------------------------------------- */
void sv_enter_cook_quantity( cook_group_type *this_side )
{
        uint8_t timer_side = 0;  // Holds which side of the display the user started the timer.

        // Timers #0 and 1 are on the left; #2 and 3 on the right.  If both sides were started, continue showing the
        //   side that was started first.  (However, we allow the other side's timer to start.  We just don't ask the
        //   user for input until after the first side's input has been completed.)
        if ( (sv_qty_input_side == LEFT_SIDE_ONLY) || (sv_qty_input_side == LEFT_THEN_RIGHT_SIDE) )
        {
                timer_side = LEFT_SIDE;

                // Check if the vat has been turned off before the qty. was input.  If so, stop requesting the input
                //   and allow the other side to be entered, if necessary.
                // Because full vat fryers use the right vat, also check if it is off.  sys1.fryer_type & ft_SPLIT_VAT is
                //   0 for Full Vat and 1 for Split Vat.
                if ( ( ( (sys1.fryer_type & ft_SPLIT_VAT) == ft_SPLIT_VAT) && (left_vat.fryer_on_off_mode == fm_FRYER_OFF) )
                        || ( ( (sys1.fryer_type & ft_SPLIT_VAT) != ft_SPLIT_VAT) && (right_vat.fryer_on_off_mode == fm_FRYER_OFF) ) )
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
                // Check if timer0 has timed out before the qty. was input.  If so, stop requesting the input on the left
                //   side and allow the other side to be entered, if necessary.
                // (One downside to this is that if timer1 has expired but was not the one requesting the qty. input, the
                //   input will be lost.  However, this  would only happen if the system is setup for 4-timer (4-basket)
                //   mode and the timer NOT requesting input timed out before the one requesting input.  YRI has not asked
                //   for this feature, so it is not implemented here.  If it needs to be, then we'll have to keep track of
                //   which timer is requesting input and deal with I/O priority for this case.)
                else if ( (this_side->cook_tmr[0].cook_state == CS_COOKING) && (this_side->cook_tmr[0].cook_substate == CS_COOKING_COOK_EOC) )
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
                // Check if timer1 has timed out before the qty. was input.  If so, stop requesting the input on the left
                //   side and allow the other side to be entered, if necessary.  (See above for a possible downside to
                //   this method.)
                else if ( (this_side->cook_tmr[1].cook_state == CS_COOKING) && (this_side->cook_tmr[1].cook_substate == CS_COOKING_COOK_EOC) )
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
        }
        else if ( (sv_qty_input_side == RIGHT_SIDE_ONLY) || (sv_qty_input_side == RIGHT_THEN_LEFT_SIDE) )
        {
                timer_side = RIGHT_SIDE;

                // Check if the vat has been turned off before the qty. was input.  If so, stop requesting the input
                //   and allow the other side to be entered, if necessary.
                if (right_vat.fryer_on_off_mode == fm_FRYER_OFF)
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
                // Check if timer2 has timed out before the qty. was input.  If so, stop requesting the input on the left
                //   side and allow the other side to be entered, if necessary.  (See above for a possible downside to
                //   this method.)
                else if ( (this_side->cook_tmr[2].cook_state == CS_COOKING) && (this_side->cook_tmr[2].cook_substate == CS_COOKING_COOK_EOC) )
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
                // Check if timer3 has timed out before the qty. was input.  If so, stop requesting the input on the left
                //   side and allow the other side to be entered, if necessary.  (See above for a possible downside to
                //   this method.)
                else if ( (this_side->cook_tmr[3].cook_state == CS_COOKING) && (this_side->cook_tmr[3].cook_substate == CS_COOKING_COOK_EOC) )
                {
                        sv_qty_substate = QTY_STATE_FINISHED;
                }
        }
        else
        {
                sv_qty_substate = QTY_STATE_FINISHED;
        }

        // First time in this routine, when a new cook cycle is started, so initialize some variables.
        if (sv_qty_substate == QTY_STATE_INIT)
        {
                cook_quantity = COOK_QUANTITY_MIN;

                // Set up all of the globals needed for the do_numeric_data_entry() routine below.
                de_data_entry_step = de_INIT;
                de_orig_data_value = cook_quantity;
                de_low_limit = COOK_QUANTITY_MIN;
                de_high_limit = COOK_QUANTITY_MAX;
                de_default_value = COOK_QUANTITY_MIN;
                de_disp_width = COOK_QUANTITY_WIDTH;
                de_repeat_inc_dec = 1;

                // Initialize the cook qty. state machine.
                sv_qty_substate++;
                sv_cook_quantity_tmr_16hz = COOK_QTY_REMINDER_ALARM_16Hz_DEFAULT;
        }

        // While actively requesting input, this part will execute until the user accepts his input, the vat is
        //   turned off, or the timer expires.
        if (sv_qty_substate == QTY_STATE_REQUESTING_INPUT)
        {
                if (need_disp_update)
                {
                        // Show the "Enter Cook Qty" message on either the left display or right display, as necessary.
                        if ( timer_side == LEFT_SIDE )
                        {
                                disp_msg(enter_quantity_msg, &main_disp.digit[0], NUM_MAIN_DIGITS / 2);
                                BIT_SET( misc_leds, LEFT_TMR1_BTN_LED+LEFT_CHECKMARK_LED );
                                BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED+RIGHT_X_LED+LEFT_X_LED );
                        }
                        else if ( timer_side == RIGHT_SIDE )
                        {
                                disp_msg(enter_quantity_msg, &main_disp.digit[8], NUM_MAIN_DIGITS / 2);
                                BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_CHECKMARK_LED );
                                BIT_CLEAR( misc_leds, LEFT_TMR1_BTN_LED+LEFT_CHECKMARK_LED+RIGHT_X_LED+LEFT_X_LED );
                        }

                }


                // Check if there have been any key presses.  If so, restart the 3-second reminder alert timer.
                if (new_key != 0)
                {
                        sv_cook_quantity_tmr_16hz = COOK_QTY_REMINDER_ALARM_16Hz_DEFAULT;  /* restart the timer at each keypress */

                        /*
         // If we have a valid cook quantity, check for the left checkmark (if editing the left side) or the
         //  right checkmark (if editing the right side) to accept the value from the user.
         if ( ( (new_key == LEFT_CHECKMARK_KEY)  && (timer_side == LEFT_SIDE) )
               || ( (new_key == RIGHT_CHECKMARK_KEY) && (timer_side == RIGHT_SIDE) ) )
         {  // If a valid entry, consume keypress and move to next state when the user accepts his entry (by pressing the checkmark key).
            sv_qty_substate++;
            new_key = 0;
            start_song( data_entry_accept_song );
         }
*/
                }
                else if ( !sv_cook_quantity_tmr_16hz )  /*  start low tone warning if no entry for 3 seconds   */
                {
                        if ( SongIsPlaying == FALSE )
                        {
                                start_song( cook_quantity_alert_song );
                        }
                }

                // Set the location of the numeric data being input to the correct character on the correct display.  This
                //   is also needed for the do_numeric_data_entry() routine.
                if ( timer_side == LEFT_SIDE )
                {
                        de_disp_ptr = &main_disp.digit[8-COOK_QUANTITY_WIDTH];
                }
                else
                {
                        de_disp_ptr = &main_disp.digit[16-COOK_QUANTITY_WIDTH];
                }
                /********************************************
         Now call the "numeric entry" routine.  Several globals are required to be setup before running this
            routine, which are set in the QTY_STATE_INIT block above.
      ********************************************/
                do_numeric_data_entry(de_SIMPLE_NUMERIC);

                //  N e w   V a l u e  from the do_numeric_data_entry() routine?
                if ( de_got_new_value && NULL != this_side )
                {
                        //  Copy the data entry value into the cook quantity varaible to prepare it to be sent out.
                        cook_quantity = de_data_entry_value;

                        /* TT code: capture recovery test result */
                        qtt_input.flag = 1;
                        qtt_input.value = cook_quantity;
                        qtt_input.which_side = timer_side;
                        qtt_input.tmr_num = sv_cook_qty_timer_started_index;

                        //  Reset the data entry flag -- we got the new value...
                        de_got_new_value = FALSE;
                }

                if (de_data_entry_step == de_EXIT)
                {
                        sv_qty_substate++;

                        // Consume the key here because do_numeric_data_entry() above restores the key pressed when accepting
                        // the final input.  As such, when the entry disappeared from the screen, it would look like either
                        // the "i" or "P" buttons were pressed and we'd get information shown on the display, instead of
                        // going back to the cook timers.  This fixes that by consuming the key upon successful entry.
                        new_key = 0;
                }
        }

#if HAS_SCK_COMMS
        //GJS  Consider moving all of this outside of this routine to make it easier to deal with special cases, like
        //  EOC, no input, etc.  Instead, have this routine return the cook_quantity when a valid value is entered, 0
        //  when nothing has been entered, and 0xFF after a valid value has already been returned.  (The special values,
        //  0, 0xFF, need to be carefully selected to not interfere with correct user-input and to still give enough
        //  data to be useful to the caller.
        // Once data has been accepted, send the result out the SCK protocol.
        if (sv_qty_substate == QTY_STATE_SEND_RESULT)
        {
                // In this state, send out user-entered data for cook quantity on the SCK comms.
                PutDeviceEvent(OID_EV_COOK_QTY_ENTERED, generateCookQuantityData(sv_cook_qty_timer_started_index, cook_quantity));

                sv_qty_substate++;
        }
#endif   //HAS_SCK_COMMS.

        // Complete the state machine by moving to the other side, if necessary.  If not, clean up and exit.
        if (sv_qty_substate == QTY_STATE_FINISHED)
        {
                // Check if the other side had a timer that started while this one was requesting input.
                if ( sv_qty_input_side == LEFT_THEN_RIGHT_SIDE )
                {   // If the right side was requested secondly, then set the state to handle the right side only and
                        //   then reinit the quantity input substates.
                        sv_qty_input_side = RIGHT_SIDE_ONLY;
                        sv_qty_substate = QTY_STATE_INIT;
                }
                else if ( sv_qty_input_side == RIGHT_THEN_LEFT_SIDE )
                {   // If the left side was requested secondly, then set the state to handle the left side only and
                        //   then reinit the quantity input substates.
                        sv_qty_input_side = LEFT_SIDE_ONLY;
                        sv_qty_substate = QTY_STATE_INIT;
                }
                else
                { // Otherwise, no other side was requesting qty. input, so finish up.
                        sv_qty_input_side = NO_POPUP_DISPLAY_SIDE;
                }
        }
}


void sv_init_cook_quantity_state( uint8_t tmr_num, prod_type * prod_ptr )
{
        // Check if the product requires a cook quantity to be input by the user.
        if ( ( prod_ptr->product_flags & PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED ) != FALSE )
        {
                // Check if another input is pending.  If not, go ahead and setup the state to handle a qty. input.
                //   Otherwise, skip and don't change anything.
                if ( sv_qty_input_side == NO_POPUP_DISPLAY_SIDE )
                {
                        // Reset the enter cook quantity state.
                        sv_qty_substate = QTY_STATE_INIT;
                }

                // Determine which side the timer was started from and set a flag if there isn't another side already
                //   requesting quantity input.
                if ( cm_cook_side == LEFT_SIDE )
                {
                        if ( sv_qty_input_side == NO_POPUP_DISPLAY_SIDE )
                        {
                                sv_qty_input_side = LEFT_SIDE_ONLY;
                        }
                        else if ( sv_qty_input_side == RIGHT_SIDE_ONLY )
                        {
                                sv_qty_input_side = RIGHT_THEN_LEFT_SIDE;
                        }
                }
                else   // Right side needs its flag set.
        {
                        if ( sv_qty_input_side == NO_POPUP_DISPLAY_SIDE )
                        {
                                sv_qty_input_side = RIGHT_SIDE_ONLY;
                        }
                        else if ( sv_qty_input_side == LEFT_SIDE_ONLY )
                        {
                                sv_qty_input_side = LEFT_THEN_RIGHT_SIDE;
                        }
                }

                sv_cook_qty_timer_started_index = tmr_num;
        }
        // If not, skip the cook qty. input step if no other side is asking for it by forcing it to be finished.
        else if ( sv_qty_input_side == NO_POPUP_DISPLAY_SIDE )
        {
                sv_qty_substate = QTY_STATE_FINISHED;
        }
}

#endif   //COOK_QUANTITY_ENABLED.

//  end of file
