/* *********************************************************************** */
/*                                                                         */
/*                          O i l M g m t . C                              */
/*                                                                         */
/*  This file provides the routines and variables used to control the      */
/*  oil management system.  (Filtration AND FILL)                          */
/* *********************************************************************** */

#define  FILE_OilMgmt_C

#include "MyDefs.h"
#include "mvcMovCom.h"
#include "LegacyMain.h"
#include "SysParms.h"
#include "Misc.h"
#include "Analog.h"      /*  Current temperatures  */
#include "Display_public.h"
#include "Display.h"     /*  Routine below takes care of the heat led  */
#include "Stats.h"       /*  Stats values, hours log, etc  */
#include "Defxxxxx.h"    /*  Max operating temperatures -- could be unit specific  */
#include "Errors.h"      /*  Error status flags  */
#include "DigInp.h"      /*  Digital inputs -- interlock monitors, etc.  */
#include "Prog.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"
#include "ProgMenu.h"
#include "sv_SplitVatUserIo.h"
#include "FryrMode.h"
#include "Msgs.h"
#include "mvcMovCom.h"

#include "put.h"
#include "KeyInp.h"
#include "Filter.h"
#include "ActivityLog.h"
#include "tk_TimeKeeper.h"
#include "pw_Passwords.h"
#include "DataEntr.h"
#include "om_OilMgmt.h"

//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 

//  ----------------- M e s s a g e s -----------------------

extern const char om_filter_stopped_msg[];
extern const char om_ask_continue_xxxxxxxx_msg[];
extern const char om_ask_quit_xxxxxxxx_msg[];

extern const char ask_drain_pan_ready_msg[];
extern const char qf_skim_reminder_msg[];
extern const char qf_confirm_yes_no_msg[];
extern const char mf_confirm_yes_no_msg[];

extern const char is_pot_filled_yes_no_with_beeps_msg[];
extern const char is_pot_filled_yes_no_without_beeps_msg[];
extern const char keep_off_until_filled_msg[];

extern const char filter_in_use_msg[];

extern const char checking_for_permission_msg[];
extern const char draining_msg[];
extern const char warming_return_line_msg[];
extern const char scrub_vat_msg[];
extern const char ask_scrub_complete_msg[];
extern const char ask_wash_vat_msg[];
extern const char washing_msg[];
extern const char open_return_valve_msg[];
extern const char close_return_valve_msg[];
extern const char close_purge_valve_msg[];
extern const char open_purge_valve_msg[];
extern const char turn_on_filter_pump_msg[];
extern const char rinse_fill_msg[];
extern const char open_return_valve_to_wash_msg[];
extern const char rinsing_msg[];
extern const char ask_rinse_again_msg[];
extern const char open_return_valve_to_polish_msg[];
extern const char stop_polish_msg[];
extern const char ask_fill_vat_msg[];
extern const char filling_msg[];
extern const char finished_filling_msg[];

extern const char polish_done_msg[];

extern const char dispose_yes_no_msg[];
// extern const char drain_pan_missing_msg[];
extern const char insert_shuttle_msg[];
extern const char ask_shuttle_in_place_msg[];
extern const char ask_vat_empty_msg[];
extern const char ask_clean_complete_msg[];
// extern const char dispose_bulk_fill_msg[];
extern const char dispose_manual_fill_msg[];

extern const char please_wait_msg[];

extern const char drain_pan_missing_quit_msg[];
extern const char drain_to_pan_yes_no_msg[];

extern const char is_there_oil_in_pan_yes_no_msg[];
extern const char you_must_empty_pan_msg[];

//  Filter Menu:
extern const char filter_menu_title_msg[];
extern const char menu_item_quick_filter_msg[];
extern const char menu_item_maintenance_filter_msg[];
extern const char menu_item_dispose_msg[];
extern const char menu_item_drain_to_pan_msg[];
extern const char menu_item_fill_from_pan_msg[];
extern const char menu_item_quit_msg[];
extern const char menu_exiting_msg[];
extern const char ask_filter_now_yes_no_msg[];

extern const char fill_from_pan_yes_no_msg[];
//extern const char fill_from_bulk_yes_no_msg[];
extern const char filling_stop_msg[];

// Clean out mode messages:
extern const char clean_out_oil_removed_yes_no_msg[];
extern const char clean_out_must_drain_oil_first_msg[];
extern const char clean_out_ask_solution_added_msg[];
extern const char clean_out_ask_start_clean_msg[];
extern const char clean_out_cleaning_msg[];
extern const char clean_out_ask_quit_msg[];
extern const char clean_out_cleaning_done_msg[];
extern const char clean_out_remove_solution_msg[];
extern const char clean_out_rinse_msg[];
extern const char clean_out_ask_rinse_complete_msg[];
extern const char ask_vat_dry_msg[];

extern const char comm_failed_error_msg[];



//  -------------------- S o n g s --------------------------
extern const song_type  good_entry_song[];
// extern const song_type  bad_entry_song[];
extern const song_type  cancel_song[];

extern const song_type  query_song[];

// extern const song_type  lower_elements_reminder_song[];
// extern const song_type  mfg_fryer_test_song[] ;

extern const song_type  two_beep_song[];
extern const song_type  short_beep_song[];
extern const song_type  medium_beep_song[];
extern const song_type  long_beep_song[];

// extern const song_type  filter_mode_song[];
// extern const song_type  filter_err_song[];


extern const song_type close_purge_valve_song[];
extern const song_type open_purge_valve_song[];


//  --------------------- T e x t ---------------------------
extern const char lcoded_polish_done_text4[MAX_LCODE+1][5];
extern const char lcoded_user_polish_text8[MAX_LCODE+1][9];
extern const char lcoded_filter_text8[MAX_LCODE+1][9];
extern const char lcoded_dispose_text8[MAX_LCODE+1][9];
extern const char lcoded_clean_out_text8[MAX_LCODE+1][9];
extern const char lcoded_fill_text8[MAX_LCODE+1][9];
extern const char lcoded_drain_text8[MAX_LCODE+1][9];
// extern const char lcoded_clogged_text8[MAX_LCODE+1][9];
extern const char lcoded_caution_text8[MAX_LCODE+1][9];





// FILTER PARAMETERS

// QF = Quick Filter
#define QF_MIN_DRAIN_TIME_16THS	(10*16)		// Drain this long, then ask "Confirm Vat Empty".
#define QF_MIN_FILL_TIME_16THS	(30*16)		// Pump this long, then offer "YES" button to user to advance.

// MF = Maintenance Filter
#define MF_MIN_DRAIN_TIME_16THS	(10*16)		// Drain this long, then ask "Confirm Vat Empty".
#define MF_MIN_FILL_TIME_16THS	(30*16)		// Pump this long, then offer "YES" button to user to advance.

// FFP = Fill From Pan
#define FFP_MIN_FILL_TIME_16THS	(5*16)		// Pump this long, then offer "YES" button to user to advance.


//---------------------------------------------------------------------------------------
//  o m _ s e t _ o i l _ m g m t _ m o d e 
//
//  This routine sets the oil_mgmt_mode to the indicated value, as well as properly
//  setting the redundant copies (oil_mgmt_mode_copy and oil_mgmt_mode_complement).
//  This assures that at power up, the redundant values will be properly set, and the
//  oil mgmt operation will therefore be preserved and resumed.
//
//  In addition, this routine *always* resets omm_state to 0 for the new oil_mgmt_mode.
//---------------------------------------------------------------------------------------

void om_set_oil_mgmt_mode( vat_data_type *this_vat, uint8_t new_oil_mgmt_mode )
{
  (*this_vat).oil_mgmt_mode = new_oil_mgmt_mode;
  (*this_vat).oil_mgmt_mode_copy = new_oil_mgmt_mode;
  (*this_vat).oil_mgmt_mode_complement = ~new_oil_mgmt_mode;

  //  Always reset to initial omm_state
  (*this_vat).omm_state = 0;
}

//---------------------------------------------------------------------------------------
//  s e t _ o i l _ m g m t _ m o d e
//
//  This is the same routine as above, except this one is *private* to this module,
//  so it can be called directly, instead of through a banked call.  Use this routine
//  for calls from within this module.  Much more efficient, and much smaller code.
//---------------------------------------------------------------------------------------

static void set_oil_mgmt_mode( vat_data_type *this_vat, uint8_t new_oil_mgmt_mode )
{
  (*this_vat).oil_mgmt_mode = new_oil_mgmt_mode;
  (*this_vat).oil_mgmt_mode_copy = new_oil_mgmt_mode;
  (*this_vat).oil_mgmt_mode_complement = ~new_oil_mgmt_mode;

  //  Always reset to initial omm_state
  (*this_vat).omm_state = 0;
}


//---------------------------------------------------------------------------------------
//  o i l _ m g m t _ i n f o _ g o o d          (TRUE / FALSE)
//
//  This routine examines the indicated vat.oil_mgmt_mode variables, as well as the
//  associated "redundant copies" of filter state, and returns TRUE if it looks like
//  all three variables agree.  Otherwise, it returns FALSE.
//---------------------------------------------------------------------------------------

static uint8_t oil_mgmt_info_good( vat_data_type *this_vat )
{
	uint8_t temp_byte;

  //  CAREFUL: don't test "if (xbyte == ~xbyte_complement)" because uint8_t vars
  //  will get promoted to integer for the comparison, which will fail.
  //  If xbyte = 1 and xbyte_complement = 0xFE, we will end up with a comparison
  //  "if ( 0x0001 == ~(0x00FE) )"  ==>  "if (0x0001 == 0xFF01)"  ==>  FALSE.

  //  So, we'll complement the complement and save into a uint8_t variable for comparison.
  temp_byte = ~(*this_vat).oil_mgmt_mode_complement;

  if ( ((*this_vat).oil_mgmt_mode <= MAX_OIL_MGMT_MODE) &&
       ((*this_vat).oil_mgmt_mode == (*this_vat).oil_mgmt_mode_copy) &&
       ((*this_vat).oil_mgmt_mode == temp_byte) )
       return ( TRUE );
  else return ( FALSE );
}     


/*-----------------------------------------------------------------------------
*  o m _ r e s e t _ a l l _ o i l _ m g m t _ s t a t e s
*
*  Resets the oil_mgmt_modes, omm_states, Filter Menu Code, etc.  
*  Its appropriate to call this routine from "Init" rtns (Tech, Mfg, SpProg)
*-----------------------------------------------------------------------------*/

void om_reset_all_oil_mgmt_states( void )
{
  //  Reset the filter state for each vat
  set_oil_mgmt_mode( &left_vat, PWR_UP_INIT );
  set_oil_mgmt_mode( &right_vat, PWR_UP_INIT );

  //  Make sure neither side is in "stopped" mode
  left_vat.oil_mgmt_stop_code = 0;
  right_vat.oil_mgmt_stop_code = 0;

  left_vat.oil_mgmt_stop_code_cause = 0;
  right_vat.oil_mgmt_stop_code_cause = 0;

/*GJS
  left_vat.aif_blocked_code = 0;
  right_vat.aif_blocked_code = 0;
//  om_aif_blocked_by_time_period = FALSE;
*/

  //  Reset Filter Menu Codes back to 0
  left_vat.filter_menu_code = 0;
  left_vat.filter_prompt_code = 0;
  left_vat.filter_prompt_subcode = 0;
  right_vat.filter_menu_code = 0;
  right_vat.filter_prompt_code = 0;
  right_vat.filter_prompt_subcode = 0;
        
  //  NOT recovering after a filter
  left_vat.recovering_after_filter = FALSE;
  right_vat.recovering_after_filter = FALSE;

  //  Nothing drained to pan yet
  left_vat.drained_to_pan_but_not_yet_returned = FALSE;
  right_vat.drained_to_pan_but_not_yet_returned = FALSE;
     
#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
  // Reset "purge valve closed" flags.
  left_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
  right_vat.filter_open_purge_valve_msg_status = PURGE_MSG_CLEARED;
#endif
}


/*-----------------------------------------------------------------------------
*  p u _ i n i t 0 _ o i l _ m g m t _ s y s 
*
*  This routine takes care of initializing the oil management system 
*-----------------------------------------------------------------------------*/

void pu_init0_oil_mgmt_sys( void )
{
  //  If both sets of filter state variables seemed to be valid, we'll retain those
  //  values and resume filtering if appropriate. But if resuming in the middle
  //  of a filter, make sure we set the "filter interrupt" flag.
  if ( oil_mgmt_info_good(&left_vat) && oil_mgmt_info_good(&right_vat) )
  {
    //  Check out the Left side
    if ( (left_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
         (left_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
    {
      //  Filter Operation in progress: 
      //  Need to resume the existing filter state, but set "interrupted" flag.
      //  Stop the filter, ask user "Continue" or "Quit"...
      left_vat.oil_mgmt_stop_code = sc_STOPPED;
      left_vat.oil_mgmt_stop_code_cause = scc_PWR_LOSS;
      alog_add_to_activity_log( &left_vat, log_MISC_EVENT, log_FILTER_STOPPED, 0 );
    }
    else 
    {
      //  Else don't resume "Add Oil", etc.
      set_oil_mgmt_mode( &left_vat, PWR_UP_INIT );
      left_vat.oil_mgmt_stop_code = 0;
      left_vat.oil_mgmt_stop_code_cause = 0;
    }

    //  Check out the Right side
    if ( (right_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
         (right_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
    {
      //  Filter Operation in progress: 
      //  Need to resume the existing filter state, but set "interrupted" flag.
      //  Stop the filter, ask user "Continue" or "Quit"...
      right_vat.oil_mgmt_stop_code = sc_STOPPED;
      right_vat.oil_mgmt_stop_code_cause = scc_PWR_LOSS;
      alog_add_to_activity_log( &right_vat, log_MISC_EVENT, log_FILTER_STOPPED, 0 );
    }
    else 
    {
      //  Else don't resume "Add Oil", etc.
      set_oil_mgmt_mode( &right_vat, PWR_UP_INIT );
      right_vat.oil_mgmt_stop_code = 0;
      right_vat.oil_mgmt_stop_code_cause = 0;
    }
  }
  //  Else if either side appears to be trashed out or invalid, reset the filter
  //  states, menus, etc., and set the "is pot filled?" flag for both sides.
  else 
  {
    om_reset_all_oil_mgmt_states();

    //  Make sure each vat asks "Is Pot Filled?" before proceeding
    left_vat.is_pot_filled_code = ipf_NEED_CONFIRMATION;
    right_vat.is_pot_filled_code = ipf_NEED_CONFIRMATION;
  }
     
  //  Reset Filter Menu Codes and Prompt Codes back to 0 at each power up
  left_vat.filter_menu_code = 0;
  left_vat.filter_prompt_code = 0;
  left_vat.filter_prompt_subcode = 0;
  right_vat.filter_menu_code = 0;
  right_vat.filter_prompt_code = 0;
  right_vat.filter_prompt_subcode = 0;
}


//---------------------------------------------------------------------------------------
//  e x i t _ f i l t e r i n g _ m o d e 
//
//  This routine exits filtering mode and returns to normal Melt or Cook mode.
//
//---------------------------------------------------------------------------------------
static void exit_filtering_mode( vat_data_type *this_vat )
{
  //  After we leave Filtering mode, *this* state machine should be
  //  monitoring the oil level and adding oil as needed...
  (*this_vat).filter_menu_code = 0;
  (*this_vat).filter_prompt_code = 0;

  if ( (*this_vat).oil_mgmt_mode != FILTER_IDLE )
  {
    set_oil_mgmt_mode( this_vat, FILTER_IDLE );
  }

  //  Most filter modes, except Topoff and Cycle Valves, have a live display.
  //  Kill the "filter display" as we exit.  Otherwise we might get a short
  //  glimpse of "OM-IDLE" because we are in idle mode and the display flag
  //  is on, though we normally don't have a display for Idle mode.
  // (*this_vat).filter_disp_active = FALSE;

  //  If we have the "need pot filled confirm" flag set (because drain was open)
  //  make sure we re-init the code so we start on a FRESH "Is Pot Filled?" prompt.
  //  Otherwise, if already said "Is Pot Filled?"  "NO", then when we return to
  //  normal operation we'd be stuck on the "Keep Off Until Filled" message.
  if ( (*this_vat).is_pot_filled_code > 0 )
  {
    (*this_vat).is_pot_filled_code = ipf_NEED_CONFIRMATION;
  }

  //  Leave "Filtering" mode and go back to Melt or Cook
  if ( (*this_vat).oil_tmp_f > WARM_RESTART_TMP_F )
    (*this_vat).user_req_fryer_mode = fm_COOK_MODE;
  else (*this_vat).user_req_fryer_mode = fm_MELT_MODE;
}


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ f i l t e r _ m e n u
//
//---------------------------------------------------------------------------------------
void activate_filter_menu( vat_data_type *this_vat )
{
  vat_data_type *other_side;

  if ( this_vat == &left_vat )
       other_side = &right_vat;
  else other_side = &left_vat;

  reset_msg_disp( (*this_vat).disp8_ptr );

  tmp_info_disp_code = 0;
  (*this_vat).filter_prompt_code = 0;

  //  If Split Vat and other side already has Filter Menu activated,
  //  or is already filtering, then we won't allow Filter Menu on this side.
  if ( (sys1.fryer_type & ft_SPLIT_VAT) &&
       ( ((*other_side).filter_menu_code > 0) ||
         (((*other_side).oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
         ((*other_side).oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) ) )
  {
    //  Display a message that indicates "filter is in use"
    (*this_vat).filter_prompt_code = fpc_FILTER_IN_USE;
    (*this_vat).filter_prompt_subcode = 0;
    alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_IN_USE, 0 );
  }
  //  Else activate the Filter Menu!
  else 
  {
    (*this_vat).filter_menu_code = fmc_MENU_TITLE;
    (*this_vat).filter_menu_subcode = 0;
    alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_MENU, 0 );
  }
}


//---------------------------------------------------------------------------------------
//  d o _ f i l t e r _ m e n u _ u s e r _ i o
//
//  This routine provides the user interface with the filter options menu 
//---------------------------------------------------------------------------------------

void do_filter_menu_user_io( vat_data_type *this_vat )
{

  //  FILTER MENU TITLE: Menu title displayed at activation
  if ( (*this_vat).filter_menu_code == fmc_MENU_TITLE )
  {
    tmp_info_disp_code = 0;

    //  Displays
    if ( need_disp_update )
    {
      disp_msg( filter_menu_title_msg, (*this_vat).disp8_ptr, 8 );
      if ( msg_is_done() )
      {
        (*this_vat).filter_menu_code = fmc_FIRST_MENU_ITEM;
        (*this_vat).filter_menu_subcode = 0;
        do_menu_activate_sound();
      }
    }
    //  Key Handler -- if user presses Filter button while title displayed,
    //  kill the title and advance to second item...
    if ( (new_key == (*this_vat).filter_btn) || (new_key == DOWN_ARROW_KEY))
    {
      (*this_vat).filter_menu_code = fmc_FIRST_MENU_ITEM+1;
      (*this_vat).filter_menu_subcode = 0;
      new_key = 0;
    }
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  //  FILTER MENU ITEMS: These are the choices on the Filter Menu
  else if ( ((*this_vat).filter_menu_code >= fmc_FIRST_MENU_ITEM) && 
      ((*this_vat).filter_menu_code <= fmc_LAST_MENU_ITEM) )
  {
    //  Displays
    if ( need_disp_update )
    {
      const char *menu_item_msg_ptr = 0;
      
      switch ( (*this_vat).filter_menu_code )
      {
      case fmc_ASK_QUICK_FILTER:
        menu_item_msg_ptr = &menu_item_quick_filter_msg[0];
        break;
      case fmc_ASK_MAINTENANCE_FILTER:
        menu_item_msg_ptr = &menu_item_maintenance_filter_msg[0];
        break;
      case fmc_ASK_DISPOSE:
        menu_item_msg_ptr = &menu_item_dispose_msg[0];
        break;
      case fmc_ASK_DRAIN_TO_PAN:
        menu_item_msg_ptr = &menu_item_drain_to_pan_msg[0];
        break;
      case fmc_ASK_FILL_FROM_PAN:
        menu_item_msg_ptr = &menu_item_fill_from_pan_msg[0];
        break;
      case fmc_ASK_QUIT:
        menu_item_msg_ptr = &menu_item_quit_msg[0];
        break;

      default:
        put_ptr = (*this_vat).disp8_ptr;
        put_text( "INV.MENU" );
      }

      *((*this_vat).disp8_ptr) = '1' + ((*this_vat).filter_menu_code - fmc_ASK_QUICK_FILTER); 

      if ( this_vat == &left_vat )
      	BIT_SET( main_disp.dec_pts, DIG0_DEC_PT );
      else BIT_SET( main_disp.dec_pts, DIG8_DEC_PT );
      if (menu_item_msg_ptr != 0)
      {
      	disp_msg( menu_item_msg_ptr, (*this_vat).disp8_ptr+1, 7 );
      }

      //  Light the navigation leds.  Begin blink if no keys pressed for X seconds.
      if ( (key_inputs_idle_secs < 10) || (blink_tmr & BLINK_1HZ) )
      	BIT_SET( misc_leds, (*this_vat).yes_btn_led+(*this_vat).no_btn_led
      				+ DOWN_ARROW_LED+UP_ARROW_LED );
    }
    //  Key Handlers:
    //  Check for "YES" 
    if ( new_key == (*this_vat).yes_btn )
    {
      switch ( (*this_vat).filter_menu_code )
      {
      case fmc_ASK_QUICK_FILTER:
        set_oil_mgmt_mode( this_vat, QUICK_FILTER );
        (*this_vat).af_activated_from_filter_now_prompt = FALSE;
        break;

      case fmc_ASK_MAINTENANCE_FILTER:
        set_oil_mgmt_mode( this_vat, MAINTENANCE_FILTER );
        break;

      case fmc_ASK_DISPOSE:
        set_oil_mgmt_mode( this_vat, DISPOSE );
        break;

      case fmc_ASK_DRAIN_TO_PAN:
        set_oil_mgmt_mode( this_vat, DRAIN_POT_TO_PAN );
        break;

      case fmc_ASK_FILL_FROM_PAN:
        set_oil_mgmt_mode( this_vat, FILL_POT_FROM_PAN );
        break;                                         

      case fmc_ASK_QUIT:
        (*this_vat).filter_menu_code = fmc_EXITING_MENU;
        reset_msg_disp( (*this_vat).disp8_ptr );
        break;

      default:
        do_bad_key_sound();      // ???
      }
      //  Reset to subcode 0 for the new step, or for return here
      //  if we are activating one of the filter operations.
      (*this_vat).filter_menu_subcode = 0;
      
      if ( (*this_vat).filter_menu_code == fmc_EXITING_MENU )
      {
        //  User chose "QUIT" -- exit the menu
        start_song( medium_beep_song );
      }
      else 
      {
        //  We're going off to do something now...
        // (*this_vat).oil_mgmt_clk_16hz = 0;  >>> Init state handles.
        (*this_vat).p_h_function_code = 0;
        do_menu_choice_sound();
      }
      new_key = 0;
    }
    //  DOWN (or Filter button) button to step to next item
    else if ( (new_key == DOWN_ARROW_KEY) || (new_key == (*this_vat).filter_btn) )
    {
      //  Advance to the next step
      (*this_vat).filter_menu_code++;

      //  If past last step, circle around to the beginning again
      if ( (*this_vat).filter_menu_code > fmc_LAST_MENU_ITEM )
      (*this_vat).filter_menu_code = fmc_FIRST_MENU_ITEM;
      (*this_vat).filter_menu_subcode = 0;

      new_key = 0;
    }
    //  UP button to return to previous item
    else if ( new_key == UP_ARROW_KEY )
    {
      //  Back up to previous step
      (*this_vat).filter_menu_code--;

      //  If decr below first menu item, circle around to end
      if ( (*this_vat).filter_menu_code < fmc_FIRST_MENU_ITEM )
      (*this_vat).filter_menu_code = fmc_LAST_MENU_ITEM;
      (*this_vat).filter_menu_subcode = 0;

      new_key = 0;
    }
    //  Check for "X" button to exit this menu
    else if ( new_key == (*this_vat).no_btn )
    {
      (*this_vat).filter_menu_code = fmc_EXITING_MENU;
      (*this_vat).filter_menu_subcode = 0;
      reset_msg_disp( (*this_vat).disp8_ptr );
      start_song( medium_beep_song );

      new_key = 0;
    }
  }

  // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  else if ( (*this_vat).filter_menu_code == fmc_EXITING_MENU )
  {
    //  Init?
    if ( (*this_vat).filter_menu_subcode == 0 )
    {
      alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_MENU_EXIT, 0 );
      (*this_vat).filter_menu_subcode = 1;
    }

    //  Displays -- Just a brief message as we exit filter menu
    if ( need_disp_update )
    {
      disp_msg( menu_exiting_msg, (*this_vat).disp8_ptr, 8 );
      if ( msg_is_done() )
      {
        (*this_vat).filter_menu_code = 0;
        (*this_vat).p_h_function_code = 0;
        //  >>> NOTE: This re-evaluates Melt/Cook, etc.
        //  Might not be necessary in some cases?  Could improve.
        exit_filtering_mode( this_vat );
      }
    }
  }

  else
  {    //  Invalid?  Reset the menu
    (*this_vat).filter_menu_code = fmc_MENU_TITLE;
    (*this_vat).filter_menu_subcode = 0;
  }


  //  J u s t   C a n c e l e d   T h e   F i l t e r   M e n u ?
  //  If we were doing the Filter Menu display and we just canceled it,
  //  kill the "filter display active" flag right now.  Otherwise, at the
  //  next display pass -- if we don't call the filter state machine first --
  //  we might end up calling the display routine for Idle or Topoff, for
  //  example, which really don't have anything to display UNLESS we have
  //  a prompt or filter menu, etc.  (could get brief "OM-IDLE" display, etc.)
  // if ( (*this_vat).filter_menu_code == 0 )
  //      (*this_vat).filter_disp_active = FALSE;

}


//---------------------------------------------------------------------------------------
//  d o _ p r e p a r e _ t o _ d r a i n _ u s e r _ i o 
//
//  This routine implements the common steps performed in several different filter
//  functions in preparing to start draining the vat.  First, the control waits to
//  acquire permission to use the filter system.  Next, if the fryer has a rotary valve
//  and the valve is not ready, it requests a "retry" on the valve and waits for a
//  ready indication.  Finally, if the control thinks there might be oil in the vat,
//  it asks the user "IS THERE OIL IN PAN?".
//
//  When everything is okay to proceed, the control advances to omm_state+1.
//  Otherwise, it exits the filter operation by setting the omm_state back to Idle.
//---------------------------------------------------------------------------------------

static void do_prepare_to_drain_user_io( vat_data_type *this_vat )
{
  //  "ptd" = Prepare To Drain
  #define ptd_SHOW_COM_ERROR            1
  #define ptd_WAIT_FOR_PERMISSION       2
  #define ptd_IS_THERE_OIL_IN_PAN_MSG   3   // >>> not used yet, cjv. needs comm. support.
  #define ptd_YOU_MUST_EMPTY_PAN_MSG    4   // >>> not used yet, cjv. needs comm. support.

  //  This routine implements the common steps requires by several different
  //  filter functions before opening the drain and beginning the filter operation.
  //
  //  1. This control must get permission to use the filter system before moving on.
  //
  //  2. If we think there is oil in the pan, ask the user "Is there oil in pan?"
  //      If user responds NO: go to state+1 (ready to drain)
  //      If user responds YES: go to step 4
  //
  //  3. Tell user "you must empty pan first", then exit filter operation
  //

  //  Init?  (just arrived in this state?)
  if ( (*this_vat).omm_substate == 0 )
  {
    (*this_vat).oil_mgmt_clk_16hz = 0;
    // If comm. error show error msg for 15 seconds before moving on.
    if (mvcCommFailed) (*this_vat).omm_substate = ptd_SHOW_COM_ERROR;
    // No error, look for permission to use filter system.
    else (*this_vat).omm_substate = ptd_WAIT_FOR_PERMISSION;
  }

  switch ( (*this_vat).omm_substate )
  {
  case ptd_SHOW_COM_ERROR:
    // Show comm. error message for 15 seconds.  Move on if time up or
    // error goes away.
    if (((*this_vat).oil_mgmt_clk_16hz > 15*16 ) || (mvcCommFailed == FALSE))
    {
      (*this_vat).oil_mgmt_clk_16hz = 0;
      (*this_vat).omm_substate++;
    }
    else if ( need_disp_update )
    {
      disp_msg( comm_failed_error_msg, (*this_vat).disp8_ptr, 8 );
    }
    break;

  case ptd_WAIT_FOR_PERMISSION:

    // If this vat is given permission to use filter system, move on.
    if ((*this_vat).hasFilterSysCtrl)
    {
      // >>> Once oil in pan flag is communicated to each control, could
      // >>> check here if need to ask "OIL IN PAN???".  See LOV code.

      // Move on to next step.
      start_song( good_entry_song );
      (*this_vat).omm_state++;
      (*this_vat).omm_substate = 0;
    }

    //  Else after waiting on permission to use filter system for 30 seconds, give up
    else if ( (*this_vat).oil_mgmt_clk_16hz > 30*16 )
    {
      alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_IN_USE, 0 );
      //  Filter Menu code still holds the step we activated from.
      //  Return to the filter menu, or exit back to normal operation.
      start_song( cancel_song );
      set_oil_mgmt_mode( this_vat, FILTER_IDLE );
    }

    // Still here.
    else
    {
      if ( need_disp_update )
      {
        //  Show "CHECKING" for the first 15 seconds...
        if ( (*this_vat).oil_mgmt_clk_16hz <= 15*16 )
        disp_msg( checking_for_permission_msg, (*this_vat).disp8_ptr, 8 );

        //  Else generic "FILTER IN USE" message
        else disp_msg( filter_in_use_msg, (*this_vat).disp8_ptr, 8 );
      }
    }

    //  "No" Key? -- Abandon filter operation
    if ( new_key == (*this_vat).no_btn )
    {
      //  Filter Menu code still holds the step we activated from.
      // Return to the filter menu (if we activated from Filter Menu).
      set_oil_mgmt_mode( this_vat, FILTER_IDLE );
      new_key = 0;  // consume key
    }

    break;

    // >>> not used yet, cjv. needs comm. support.

  case ptd_IS_THERE_OIL_IN_PAN_MSG:

    //  CAUTION: IS THERE OIL IN THE PAN?
    if ( need_disp_update )
    {
      if ( (*this_vat).oil_mgmt_clk_16hz < (4*16) )
      {
        put_ptr = (*this_vat).disp8_ptr;
        if ( blink_tmr & BLINK_2HZ )
        put_text( lcoded_caution_text8[language_code] );
      }
      else
      {
        //  Query beeps encoded directly in the song
        disp_msg( is_there_oil_in_pan_yes_no_msg, (*this_vat).disp8_ptr, 8 );
        blink_yes_no_btn_leds( this_vat );
      }
    }

    //  IS THERE OIL IN THE PAN?  YES ==> we can't filter until user empties pan!
    if ( new_key == (*this_vat).yes_btn )
    {
      (*this_vat).omm_substate = ptd_YOU_MUST_EMPTY_PAN_MSG;

      start_song( long_beep_song );

      alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
      log_IS_THERE_OIL_IN_PAN, log_YES );

      new_key = 0;  // consume key
    }
    //  IS THERE OIL IN THE PAN?  NO ==> proceed with filter
    else if ( new_key == (*this_vat).no_btn )
    {
      //  Ready to start draining: go to State+1 (next STATE)
      (*this_vat).omm_state += 1;
      (*this_vat).omm_substate = 0;

      start_song( good_entry_song );

      // >>> No AIF; but, might be able to use on split vat.
      // aif_i_emptied_the_pan = 2;    //  Send info out in next 2 msgs to AIF

      alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
      log_IS_THERE_OIL_IN_PAN, log_NO );

      new_key = 0;  // consume key
    }
    break;

    // >>> not used yet, cjv. needs comm. support.

  case ptd_YOU_MUST_EMPTY_PAN_MSG:
    //  Displays
    if ( need_disp_update )
    {
      //  Tell user he must empty the pan first, then we'll exit
      disp_msg( you_must_empty_pan_msg, (*this_vat).disp8_ptr, 8 );

      if ( msg_is_done() )
      {
        //  Filter Menu code still holds the step we activated from.
        //  Return to the filter menu (if we activated from Filter Menu).
        start_song( cancel_song );
        set_oil_mgmt_mode( this_vat, FILTER_IDLE );
      }
    }
    break;

  }
}


//---------------------------------------------------------------------------------------
//  d o _ p r e p a r e _ t o _ f i l l _ s t a t e
//
//  This routine implements the common steps performed in several different filter
//  functions in preparing to start filling the vat.  First, the control waits to
//  acquire permission to use the filter system.  There is no consideration of whether
//  or not there is oil in the pan.
//
//  When everything is okay to proceed, the control advances to omm_state+1.
//  Otherwise, it exits the filter operation by setting the omm_state back to Idle.
//---------------------------------------------------------------------------------------

static void do_prepare_to_fill_user_io( vat_data_type *this_vat )
{
  //  "ptf" = Prepare To Fill
  #define ptf_SHOW_COM_ERROR            1
  #define ptf_WAIT_FOR_PERMISSION       2

  //  This routine implements the common steps requires by several different
  //  filter functions before opening the drain and beginning the filter operation.
  //
  //  1. Get permission to use filter system.
  //      If permission granted go to state+1 (ready to fill)
  //      Else exit after 30 sec timeout

  // prompt user to close drain??? or leave to user code io.
  // close_drain_valve_x( this_vat );
  
  //  Init?  (just arrived in this state?)
  if ( (*this_vat).omm_substate == 0 )
  {
    (*this_vat).oil_mgmt_clk_16hz = 0;
    // If comm. error, show error msg for 15 seconds before moving on.
    if (mvcCommFailed) (*this_vat).omm_substate = ptf_SHOW_COM_ERROR;
    // No error, look for permission to use filter system.
    else (*this_vat).omm_substate = ptf_WAIT_FOR_PERMISSION;
  }

  switch ( (*this_vat).omm_substate )
  {
  case ptf_SHOW_COM_ERROR:
    // Show comm. error message for 15 seconds.  Move on if time up or
    // error goes away.
    if (((*this_vat).oil_mgmt_clk_16hz > 15*16 ) || (mvcCommFailed == FALSE))
    {
      (*this_vat).oil_mgmt_clk_16hz = 0;
      (*this_vat).omm_substate++;
    }
    else if ( need_disp_update )
    {
      disp_msg( comm_failed_error_msg, (*this_vat).disp8_ptr, 8 );
    }
    break;

  case ptf_WAIT_FOR_PERMISSION:
    //  Do we have permission from the AIF board to proceed?
    // If this vat is given permission to use filter system, move on.
    if ((*this_vat).hasFilterSysCtrl)
    {
      //  YES: We have AIF permission move on to next state (filling).
      start_song( good_entry_song );
      (*this_vat).omm_state++;
      (*this_vat).omm_substate = 0;
    }

    //  Else after waiting on permission to use filter system for 30 seconds, give up
    else if ( (*this_vat).oil_mgmt_clk_16hz > 30*16 )
    {
       alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_IN_USE, 0 );
      //  Filter Menu code still holds the step we activated from.
      //  Return to the filter menu, or exit back to normal operation.
      start_song( cancel_song );
      set_oil_mgmt_mode( this_vat, FILTER_IDLE );
    }

    // Still here.
    else
    {
      if ( need_disp_update )
      {
        //  Show "CHECKING" for the first 15 seconds...
        if ( (*this_vat).oil_mgmt_clk_16hz <= 15*16 )
        disp_msg( checking_for_permission_msg, (*this_vat).disp8_ptr, 8 );

        //  Else generic "FILTER IN USE" message
        else disp_msg( filter_in_use_msg, (*this_vat).disp8_ptr, 8 );
      }
    }

    //  "No" Key? -- Abandon filter operation
    if ( new_key == (*this_vat).no_btn )
    {
      //  Filter Menu code still holds the step we activated from.
      // Return to the filter menu (if we activated from Filter Menu).
      set_oil_mgmt_mode( this_vat, FILTER_IDLE );
      new_key = 0;  // consume key
    }
    break;
  }
}



//---------------------------------------------------------------------------------------
//  d o _ o i l _ m g m t _ u s e r _ i o
//
//  This routine provides the user interface routines when fm_fryer_mode = FM_FILTERING.
//  At this point, this control has permission to filter, and is in the process of doing
//  so, guiding the user through the various filtering steps.
//
//  NOTE:  The fl_monitor_filtering_status_1Hz routine monitors to see if the filter menu
//  is activated or the user is doing one of the oil mgmt modes (AUTO FILTER, DISPOSE, etc.).
//  If so then the x_vat.WantFilterSysCtrl is set true.  The particular vat wanting the
//  filter system must wait for his turn to use the filter system.  If already on one of the
//  active oil mgmt modes then that control is the filter user and must therefore keep hold
//  of the filter system by continually requesting it.
//---------------------------------------------------------------------------------------

void do_oil_mgmt_user_io( vat_data_type *this_vat )
{
  //  ----------------------  F i l t e r   S t o p p e d ?  ------------------------
  if ( (*this_vat).oil_mgmt_stop_code > 0 )
  {
    //  - - - - - - - - -  Initial "STOPPED" Display  - - - - - - - - -
    if ( (*this_vat).oil_mgmt_stop_code == sc_STOPPED )
    {
      //  Display Update
      if ( need_disp_update )
      {
        disp_io_req_spkr_tone = CANCEL_TONE;
        disp_msg( om_filter_stopped_msg, (*this_vat).disp8_ptr, 8 );
        if ( msg_is_done() )
        {
          (*this_vat).oil_mgmt_stop_code = sc_ASK_CONTINUE;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_ASK_CONTINUE, 0 );
        }
      }

      //  Key Handler: Simply discard keys that are pressed during this short "STOPPED" display
      new_key = 0;
    }

    //  - - - - - - - - -  "CONTINUE FILTER?" and "QUIT FILTER?" Displays  - - - - - - - - -
    else
    {
      //  Display Update
      if ( need_disp_update )
      {
        //  CONTINUE FILTER? YES NO, then QUIT FILTER? YES NO
        //  Copy ID text of the current operation in to the msg substitution digits
        switch ( (*this_vat).oil_mgmt_mode )
        {
        case USER_POLISH:
      	  memcpy( &msg_sub_digit[0], &lcoded_user_polish_text8[language_code][0], 8 );
      	  break;

        case QUICK_FILTER:
        case MAINTENANCE_FILTER:
          memcpy( &msg_sub_digit[0], &lcoded_filter_text8[language_code][0], 8 );
          break;

        case DISPOSE:
          memcpy( &msg_sub_digit[0], &lcoded_dispose_text8[language_code][0], 8 );
          break;

        case DRAIN_POT_TO_PAN:
          memcpy( &msg_sub_digit[0], &lcoded_drain_text8[language_code][0], 8 );
          break;

        case FILL_POT_FROM_PAN:
          memcpy( &msg_sub_digit[0], &lcoded_fill_text8[language_code][0], 8 );
          break;

        case CLEAN_OUT:
          memcpy( &msg_sub_digit[0], &lcoded_clean_out_text8[language_code][0], 8 );
          break;

        default:
          memcpy( &msg_sub_digit[0], &lcoded_filter_text8[language_code][0], 8 );
        }

        //  Display the "CONTINUE XXXXXXXX" or the "QUIT XXXXXXXX" message
        //  (Query beeps are encoded directly in the messages)
        if ( (*this_vat).oil_mgmt_stop_code == sc_ASK_QUIT )
      	  disp_msg( om_ask_quit_xxxxxxxx_msg, (*this_vat).disp8_ptr, 8 );
        else disp_msg( om_ask_continue_xxxxxxxx_msg, (*this_vat).disp8_ptr, 8 );

        blink_yes_no_btn_leds( this_vat );
      }

      //  Key Handler
      if ( new_key == (*this_vat).yes_btn )
      {
        if ( (*this_vat).oil_mgmt_stop_code == sc_ASK_QUIT )
        {
          //  QUIT? Yes: quit out of this filter operation
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_QUIT, log_YES );
          //  Make sure vat asks "Is Pot Filled?" before resume heating
          (*this_vat).is_pot_filled_code = ipf_NEED_CONFIRMATION;
          //  Filter state to IDLE, Filter Menu off, etc
          exit_filtering_mode( this_vat );
          //  Cancel the "Filter Stopped" flag
          (*this_vat).oil_mgmt_stop_code = 0;
          (*this_vat).oil_mgmt_stop_code_cause = 0;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_QUIT, 0 );
        }
        else
        {
          //  CONTINUE? Yes: resume the filter operation
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONTINUE, log_YES );
          //  >>>  SHOULD WE RESTART THE oil_mgmt_mode_CLOCK AT 0?
          (*this_vat).oil_mgmt_stop_code = 0;
          (*this_vat).oil_mgmt_stop_code_cause = 0;
          //  Reset to the start of the current state (washing, filling, etc.)
          (*this_vat).omm_substate = 0;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_RESUMED, 0 );
          //  Make sure "drain open at pwr up / can't close drain" feature
          //  doesn't keep us from being able to close the drain now
          //  if ( (*this_vat).cant_close_drain_code == ccd_DRN_OPEN_AT_PWR_UP )
          //       (*this_vat).cant_close_drain_code = 0;
        }

        new_key = 0;  // consume key
      }
      else if ( new_key == (*this_vat).no_btn )
      {
        if ( (*this_vat).oil_mgmt_stop_code == sc_ASK_QUIT )
        {
          //  QUIT? No: Go back to asking "Continue?"
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_QUIT, log_NO );
          (*this_vat).oil_mgmt_stop_code = sc_ASK_CONTINUE;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_ASK_CONTINUE, 0 );
        }
        else
        {
          //  CONTINUE? No: Ask user if he wants to Quit
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONTINUE, log_NO );
          (*this_vat).oil_mgmt_stop_code = sc_ASK_QUIT;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_ASK_QUIT, 0 );
        }

        new_key = 0;  // consume key
      }
    }
  }
  //  --------------  E l s e   r e g u l a r   o p e r a t i o n  -----------------
  else
  {
    switch ( (*this_vat).oil_mgmt_mode )
    {
    case PWR_UP_INIT:
      //  I n i t ?
      if ( (*this_vat).omm_state == 0 )
      {
        (*this_vat).oil_mgmt_clk_16hz = 0;
        //  We don't really have any state machine here...
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 1; // 1 signifies no substate here.
      }

      //  D i s p l a y ?   K e e p   H e a t   O f f ?

      // ----------------------------------------------------------------------------------------
      // >>> cjv, Might want to check these flags in a power up routine.
      // >>> battery backed ram values could hold values of a control with
      // >>> a filter in progress.
      if ((*this_vat).wantFilterSysCtrl != TRUE) (*this_vat).wantFilterSysCtrl = FALSE;
      if ((*this_vat).hasFilterSysCtrl != TRUE) (*this_vat).hasFilterSysCtrl = FALSE;
      // ----------------------------------------------------------------------------------------

      set_oil_mgmt_mode( this_vat, FILTER_IDLE );

      break;

    // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case FILTER_IDLE:

      //  I n i t ?  (just arrived here?)
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to Filter Idle mode
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, FILTER_IDLE, 0 );

        //  We don't really have any state machine here...
        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 1; // 1 signifies no substate here.
      }


      // >>> Might have more from state machine to add here.


      //  The only time we take over the displays during "Idle" is when
      //  we have Filter Menu or "Filter Now" display active, or when we
      //  have a special prompt like "Check JIB", etc.

      //  F i l t e r   P r o m p t ?
      if ( (*this_vat).filter_prompt_code > 0 )
      {
        do_filter_prompt_user_io( this_vat );
      }

      //  F i l t e r   M e n u ?
      else if ( (*this_vat).filter_menu_code > 0 )
      {
        do_filter_menu_user_io( this_vat );
      }

      //  (Else shouldn't have a filter display for Idle...)
      else if ( need_disp_update )
      {
        //  (this message should never appear...)
        put_ptr = (*this_vat).disp8_ptr;
        put_text( "OM-IDLE?" );
      }
      break;

    // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case USER_POLISH:
   	 // NOTE: The underlying code in Filter.c will try to acquire control of the filter system
   	 // any time any oil mgmt mode is active.  However, this USER_POLISH function does not wait on
   	 // seeing that proper access has been obtained.  By this point the user is probably already
   	 // opening the drain valve and the return valve and running the filter pump.

   	 // Initialize -- did we just start USR_POLISH?
   	 if ( this_vat->omm_state == 0 )
   	 {
   		 //  Log entry to USER POLISH mode  >>>Should we log cook cycles here?  Or just zero it out?
   		 alog_add_to_activity_log( this_vat, log_OIL_MGMT, USER_POLISH,
   				 	 	 	 	 	 	 	 	 this_vat->cooks_ended_since_filtered );

   		 this_vat->omm_state = up_POLISHING_1;
   		 this_vat->omm_substate = 0;
   	 }

   	// The User Polish state simply runs a Polish timer that counts down to 0:00.
   	// The user can press the "X" button to exit the Polish cycle early.

		switch ( this_vat->omm_state )
   	{
   	 case up_POLISHING_1:
   		 //  Init?  (just arrived in this state?)
   		 if ( this_vat->omm_substate == 0 )
   		 {
   			 alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_POLISH, 0 );
   			 this_vat->oil_mgmt_clk_16hz = 0;
   			 this_vat->omm_substate = 1;
   		 }

   		 if ( need_disp_update )
   		 {
   			 int16_t secondsRemaining;

   			 // Simply display the time remaining "3:21", with "X" button lighted to cancel out.
   			 secondsRemaining = sys3.polish_secs - (this_vat->oil_mgmt_clk_16hz / 16);
   			 if ( secondsRemaining < 0 )
   			 {
   				 secondsRemaining = 0;
   			 }

   			 disp_time_xx_xx( secondsRemaining, (*this_vat).disp8_ptr );
   			 main_disp.dec_pts |= (this_vat->disp8_ptr == &main_disp.digit[0]) ? DIG1_COLON : DIG9_COLON;
   			 misc_leds |= this_vat->no_btn_led;
   		 }

   		 // "NO" button lets user cancel rest of the polish timer.
   		 if ( new_key == (*this_vat).no_btn )
   		 {
   			 start_song( medium_beep_song );
   			 this_vat->omm_state = up_POLISH_DONE;
   			 this_vat->omm_substate = 0;
   			 new_key = 0;  // consume key
   		 }

   		 // Timed polish done?
   		 if  ( (this_vat->oil_mgmt_clk_16hz / 16) >= sys3.polish_secs )
   		 {
   			 //  Advance to the next sequential step (polish done)
   			 this_vat->omm_state = up_POLISH_DONE;
   			 this_vat->omm_substate = 0;
   			 start_song( long_beep_song );
   		 }
   		 break;

   	 case up_POLISH_DONE:
 			//  Init?  (just arrived in this state?)
 			if ( this_vat->omm_substate == 0 )
 			{
 				this_vat->oil_mgmt_clk_16hz = 0;
 				this_vat->omm_substate = 1;
 			}

 			if ( need_disp_update )
 			{
 				// Repeats "POLISH" / "DONE" / "    " until user presses button.
 				disp_msg( polish_done_msg, this_vat->disp8_ptr, 8 );

 				if ( blink_tmr & BLINK_2HZ )
 				{
 					BIT_SET( misc_leds, this_vat->yes_btn_led );
 				}

 				// Sound a reminder beep every time the message repeats.
 				if (msg_mgr_ptr->displayed_cnt >= 1)
 				{
 					start_song(two_beep_song);
 					msg_mgr_ptr->displayed_cnt = 0;
 				}
 			}

 			//  "Yes" Key? -- advance to next step
 			if ( new_key == this_vat->yes_btn )
 			{
 				this_vat->omm_state = up_EXIT_USR_POLISH;
 				this_vat->omm_substate = 0;
 				new_key = 0;  // consume key
 			}
 			break;

   	 case up_EXIT_USR_POLISH:
 			//  Init?  (just arrived in this state?)
 			if ( this_vat->omm_substate == 0 )
 			{
 				this_vat->oil_mgmt_clk_16hz = 0;
 				this_vat->omm_substate = 1;
 			}

 			// No display -- this state simply exits immediately.
 			this_vat->cold_start_heatup = TRUE;
 			start_song( medium_beep_song );
 			exit_filtering_mode( this_vat );

 			// Turn off this vat when done.
 			this_vat->virtual_on_off_switch = 0;
         break;

   	 default:
   		 // Invalid?  Restart at the beginning.
   		 this_vat->omm_state = 0;
   	 }
   	 break;

	 // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
    case QUICK_FILTER:
      //  Substates:
      //  0. Init (just arrived here)
      //  1. Check Drain Pan
      //  2. "Skim" reminder message
      //  3. Confirm Yes No (wait for user to confirm)
      //  4. Prepare to Drain:
      //    4a. Waiting for permission (MOV Comm) to use filter system (exit if time-out)
      //    4b. "Caution: is there oil in pan?" (Yes/No)      >>> not implemented yet.
      //    4c. "You must empty pan first"... then exit       >>> not implemented yet.
      //  5. Open Drain prompt for user
      //  6. Draining
      //  7. Confirm if "Vat Emty"
      //  8. Confirm close purge valve
      //  9. Confirm open return valve (turns on filter pump)
      //  10. Washing
      //  11. Close drain valve
      //  12. Filling
      //  13. "Is pot filled?", Yes/No  (Up to 6x can say no before exits and turns off vat.)
      //  14. Confirm close return valve (turns off filter pump)
      //  15. Open Purge Valve


      // Init...
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to Auto Filter mode
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, QUICK_FILTER,
      		  	  	  	  	  	  	  	  (*this_vat).cooks_ended_since_filtered );
        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
        (*this_vat).numberOfFillAttempts = 0;
      }

      switch ( (*this_vat).omm_state )
      {
      case qf_CHECK_DRAIN_PAN_READY:
        //  Displays
        if ( need_disp_update )
        {
          //  Query beeps encoded directly in these messages
          // disp_msg( drain_pan_missing_quit_msg, (*this_vat).disp8_ptr, 8 );
          disp_msg( ask_drain_pan_ready_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        if ( new_key == (*this_vat).yes_btn )
        {
      	 this_vat->omm_state =
      			 	 (sys2.melt_cycle_option == MCO_SOLID) ? qf_CLOSE_PURGE_VALVE : qf_SKIM_REMINDER_MSG;
          this_vat->omm_substate = 0;
          new_key = 0;  // consume key
        }
        //  "No" Key? -- Quit back to regular operation (pan might be in back of store)
        else if ( new_key == (*this_vat).no_btn )
        {
          //  If "Filter Now?" & user says no, extend filter counts.
          //  (But don't extend if user activated by Filter Menu)
          if ( (*this_vat).af_activated_from_filter_now_prompt )
         	 decline_filter( this_vat );
          //  Exit back to filter menu (same step we came from)
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

      case qf_CLOSE_PURGE_VALVE:

        if (this_vat->omm_substate == 0)
        {
      	  this_vat->omm_substate++;
        }

        if ( need_disp_update )
        {
      	  disp_msg( close_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
      	  if ( blink_tmr & BLINK_2HZ )
      		  BIT_SET( misc_leds, (*this_vat).yes_btn_led );

      	  if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
      	  {
      		  start_song( close_purge_valve_song );
      		  (*msg_mgr_ptr).displayed_cnt = 0;
      	  }
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
      	  alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_CLOSED_PURGE_VALVE, 0 );

      	  (*this_vat).omm_state = qf_SKIM_REMINDER_MSG;
      	  (*this_vat).omm_substate = 0;
      	  new_key = 0;  // consume key
        }
        break;


      case qf_SKIM_REMINDER_MSG:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        if ( need_disp_update )
        {
      	  // Optional: user might be allowed to skip through the "Skim" prompt.
      	  if (sys2.misc_options & misc_OK_TO_SKIP_SKIM)
      	  {
      		  BIT_SET( misc_leds, (*this_vat).yes_btn_led );
      	  }

      	  disp_msg( qf_skim_reminder_msg, (*this_vat).disp8_ptr, 8 );

          //  Message may be different lengths in different languages.
          //  McDonalds wants "SKIM" for 10 seconds.  If we just
          //  finished message & < 9.5 sec, repeat again; else advance.
          if ( (*msg_mgr_ptr).displayed_cnt >= 1 )
          {
            if ( (*this_vat).oil_mgmt_clk_16hz >= (9*16+8) )  // 9.5 sec
            {
              // (*this_vat).omm_state = af_CONFIRM_YES_NO;
              (*this_vat).omm_state++;
              (*this_vat).omm_substate = 0;
            }
            else (*msg_mgr_ptr).displayed_cnt = 0;
          }
        }

        if ( (new_key == (*this_vat).yes_btn) && (sys2.misc_options & misc_OK_TO_SKIP_SKIM) )
        {
          (*this_vat).omm_state++;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;

      case qf_CONFIRM_YES_NO:
        //  "CONFIRM YES NO" message
        if ( need_disp_update )
        {
          //  Query beeps encoded directly in the song
          disp_msg( qf_confirm_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        if ( new_key == (*this_vat).yes_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONFIRM, log_YES );
          (*this_vat).omm_state = qf_PREPARE_TO_DRAIN;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONFIRM, log_NO );

          //  If "Filter Now?" & user says no, extend filter counts.
          //  (But don't extend if user activated by Filter Menu)
          if ( (*this_vat).af_activated_from_filter_now_prompt )
          decline_filter( this_vat );

          // Filter Menu code still holds the step we activated from.
          //  Return to the filter menu
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

        // Drain pan has already been taken care of by af_CHECK_DRAIN_PAN_READY above.
        //  "Prepare to Drain":
        //    a. Waiting for permission to control filter system (exit if time-out)
        //    b. "Caution: is there oil in pan?" (Yes/No) >>> not used yet. cjv
        //    c. "You must empty pan first"... then exit  >>> not used yet. cjv
        //  When ready, advance to next state...

      case qf_PREPARE_TO_DRAIN:
        do_prepare_to_drain_user_io( this_vat );
        break;

      case qf_DRAINING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve?  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );

          //  Hold clock at 0 so we do the entire draining step when drain is opened
          //  (But if drain already open 10 seconds, no need to go back...)
          if ( (*this_vat).oil_mgmt_clk_16hz < QF_MIN_DRAIN_TIME_16THS )
          {
         	 (*this_vat).oil_mgmt_clk_16hz = 0;
          }
        }
        //  Normal "Draining" display
        else
        {
          if ( need_disp_update ) disp_msg( draining_msg, (*this_vat).disp8_ptr, 8 );
        }

        // If drain time expired, move on.
        if ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys2.oil_drain_secs )
        {
          (*this_vat).omm_state = qf_ASK_VAT_EMPTY;
          (*this_vat).omm_substate = 0;
        }

        break;


      case qf_ASK_VAT_EMPTY:

        if ( (*this_vat).omm_substate == 0 )
        {
          start_song( query_song );
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_VAT_EMPTY_PROMPT, 0 );
          (*this_vat).omm_substate++;
        }

        //  Displays
        if ( need_disp_update )
        {
          //  Query beeps are NOT encoded directly in this message because
          //  other places where we use this message we DON'T want beeps.
          disp_msg( ask_vat_empty_msg, (*this_vat).disp8_ptr, 8 );
          if ( (*msg_mgr_ptr).displayed_cnt >= 1 )
          {
            start_song( query_song );
            (*msg_mgr_ptr).displayed_cnt = 0;
          }
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_VAT_EMPTY_PROMPT, log_YES );
          (*this_vat).omm_state = qf_OPEN_RETURN_VALVE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case qf_OPEN_RETURN_VALVE:

        if ( need_disp_update )
        {
          disp_msg( open_return_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
         	 BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = qf_WASHING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case qf_WASHING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).drained_to_pan_but_not_yet_returned = TRUE;
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_WASH, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve:  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );

          //  Hold clock at 0 so we repeat the entire wash when drain is opened.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Washing display
        else
        {
          if ( need_disp_update ) disp_msg( washing_msg, (*this_vat).disp8_ptr, 8 );
        }

        // Time out after ~60 seconds.
        if ( (this_vat->oil_mgmt_clk_16hz >> 4) >= sys2.oil_wash_secs)
        {
          // Count this as a filter operation.
          count_another_filter_operation( this_vat );

          (*this_vat).omm_state = qf_FILLING;
          (*this_vat).omm_substate = 0;
        }

        break;


      case qf_FILLING:

        //  Init?  (just arrived in either state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_FILL, 0 );
          (*this_vat).numberOfFillAttempts++;
          (*this_vat).oil_mgmt_clk_16hz = 0;		// Times how long drain has been closed.
          (*this_vat).omm_substate++;
        }

        if ( ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_close_manual_drain( this_vat );		// <-- (checks "need_disp_update")

          //  Hold clock at 0 so we repeat the entire fill when drain is closed.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        else if ( need_disp_update )
        {
          disp_msg( filling_msg, (*this_vat).disp8_ptr, 8 );

          // Once we think vat *could* be filled, illuminate the YES button.
          if ( (this_vat->oil_mgmt_clk_16hz > QF_MIN_FILL_TIME_16THS)	// <-- first time only
         	 || ((this_vat->numberOfFillAttempts >= 2) && (this_vat->oil_mgmt_clk_16hz >= 5*16)) )
          {
           	 BIT_SET( misc_leds, (*this_vat).yes_btn_led );
          }
        }

        //  "Yes" Key (after min fill time) advances to "Is Pot Filled?".
        if ( new_key == (*this_vat).yes_btn )
        {
           if ( (this_vat->oil_mgmt_clk_16hz > QF_MIN_FILL_TIME_16THS)	// <-- first time only
          	 || ((this_vat->numberOfFillAttempts >= 2) && (this_vat->oil_mgmt_clk_16hz >= 5*16)) )
           {
         	  (*this_vat).omm_state = qf_IS_POT_FILLED;
         	  (*this_vat).omm_substate = 0;
           }
           else
           {
         	  do_bad_key_sound();			// Invalid if pressed before min fill time elapses.
           }
          new_key = 0;  // consume key
        }
        // Else time out after ~60 seconds.  Filling -> Is Pot Filled?  (in case user walked away)
        else if ( (this_vat->oil_mgmt_clk_16hz >> 4) >= sys2.oil_fill_secs)
        {
          (*this_vat).omm_state = qf_IS_POT_FILLED;
          (*this_vat).omm_substate = 0;
        }
        break;


      case qf_IS_POT_FILLED:

        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_POT_FILLED, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve:  "close the drain"
        if ( ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_close_manual_drain( this_vat );

          //  Hold clock at 0 so we repeat the entire fill when drain is closed.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Filling display
        else if ( need_disp_update )
        {
          //  Query beeps encoded directly in this message
          disp_msg( is_pot_filled_yes_no_with_beeps_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );

          if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
          {
            start_song( query_song );
            (*msg_mgr_ptr).displayed_cnt = 0;
          }
        }

        // Watch for press of yes button on filling done step.
        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_YES );
          //  Cancel the "Is Pot Filled" flag (User just told us is IS filled)
          (*this_vat).is_pot_filled_code = 0;

          //  User said "YES" to "Is Pot Filled?" prompt -- hope he was right
          (*this_vat).possible_high_limit_cause_code = 'Y'; // 'Y'es
          (*this_vat).possible_high_limit_cause_secs = 0;

          (*this_vat).omm_state = qf_CLOSE_RETURN_VALVE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        //  "No" Key? -- Go back to filling up to 5 more times.  If 5th time is still "No", assume
        //  vat is not filling and turn off control.
        else if ( new_key == (*this_vat).no_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_NO );

          if (this_vat->numberOfFillAttempts < 6) 	// This will only allow 6 fills.  Then bail out.
          {
            this_vat->omm_state = qf_FILLING;
            this_vat->omm_substate = 0;
          }
          else
          {
            // If not full after 6 tries, give up and turn fryer off after close return valve.
            this_vat->virtual_on_off_switch = 0;
            this_vat->omm_state = qf_CLOSE_RETURN_VALVE;
            this_vat->omm_substate = 0;
          }

          new_key = 0;  // consume key
        }
        break;


      case qf_CLOSE_RETURN_VALVE:
         if ( (*this_vat).omm_substate == 0 )		// Nothing to initialize.
         {
           (*this_vat).omm_substate++;
         }

        if ( need_disp_update )
        {
          disp_msg( close_return_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
         	 BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
      	 if (sys2.melt_cycle_option == MCO_SOLID)
      	 {
      		 this_vat->omm_state = qf_OPEN_PURGE_VALVE;
      		 this_vat->omm_substate = 0;
      	 }
      	 else
      	 {
             start_song( good_entry_song );
             exit_filtering_mode( this_vat );
      	 }
          new_key = 0;  // consume key
        }
        break;


      case qf_OPEN_PURGE_VALVE:
         if ( (*this_vat).omm_substate == 0 )		// Nothing to initialize.
         {
           (*this_vat).omm_substate++;
         }

        if ( need_disp_update )
        {
          disp_msg( open_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
            BIT_SET( misc_leds, (*this_vat).yes_btn_led );

          if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
          {
            start_song( open_purge_valve_song );
            (*msg_mgr_ptr).displayed_cnt = 0;
          }
        }

        //  "Yes" Key to continue -- all done filtering.
        if ( new_key == (*this_vat).yes_btn )
        {
          start_song( good_entry_song );
          exit_filtering_mode( this_vat );
          new_key = 0;  // consume key
        }
        break;


      default:
        put_ptr = (*this_vat).disp8_ptr;
        put_text( "QF-" );
        put_3dig( (*this_vat).omm_state, ZBLANK_NO );

        break;
      }

      break;

      // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case MAINTENANCE_FILTER:
      //  Substates:
      //  0. Init (just arrived here)
      //  1. Check Drain Pan
      //  2. Confirm Yes No (wait for user to confirm)
      //  3. Prepare to Drain:
      //    3a. Waiting for permission to use filter system (exit if time-out)
      //    3b. "Caution: is there oil in pan?" (Yes/No)      >>> not implimented yet.
      //    3c. "You must empty pan first"... then exit       >>> not implimented yet.
      //  4. Draining
      //  6. Tell user to scrub vat
      //  7. Confirm scrub vat complete
      //  8. Tell user to open return valve to begin washing
      //  9. Washing
      // 10. Tell user to close the drain
      // 11. Filling
      // 12. Ask if pot is filled.  If no, go back to filling.  If yes, continue
      // 13. Tell user to close return valve (turns off filter pump)
      // 14. Tell user to open drain
      // 15. Rinse Vat
      // 16. Ask user "Rinse Again?".
      //    16a. If yes, prompt to confirm opening return valve (which turns on filter pump)
      //          and go back to step 9.
      //    16b. If no, continue
      // 17. Tell user confirm opening return valve to polish
      // 18. Polishing (timed, 5 minutes)
      // 19. Polish Done (2 second "0:00 STOP" display)
      // 20. Tell user to close drain
      // 21. Filling
      // 22. Ask user if pot is filled.  If no, go back to filling.  If yes, continue
      // 23. Tell user to confirm closing return valve
      // 24. Turn off control.  (Control will always confirm "Is Pot Filled?" upon next power-up)


      // Init...
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to the Maintenance Filter
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, MAINTENANCE_FILTER, (*this_vat).cooks_ended_since_filtered );
        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).numberOfFillAttempts = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
      }

      switch ( (*this_vat).omm_state )
      {
      case mf_CHECK_DRAIN_PAN_READY:
        //  Displays
        if ( need_disp_update )
        {
          // Query beeps encoded directly in these messages
          disp_msg( ask_drain_pan_ready_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  "No" Key? -- Quit back to regular operation (pan might be in back of store)
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state++;
          (*this_vat).omm_substate = 0;
          // (*this_vat).oil_mgmt_clk_16hz = 0;
          new_key = 0;  // consume key
        }
        //  "No" Key? -- Quit back to regular operation
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Exit back to filter menu (same step we came from)
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

      case mf_CONFIRM_YES_NO:
        //  Displays
        if ( need_disp_update )
        {
          //  Query beeps encoded directly in the song
          disp_msg( mf_confirm_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        if ( new_key == (*this_vat).yes_btn )
        {
          start_song( good_entry_song );
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONFIRM, log_YES );
      	 this_vat->omm_state =
      			 	 (sys2.melt_cycle_option == MCO_SOLID) ? mf_CLOSE_PURGE_VALVE : mf_PREPARE_TO_DRAIN;
          this_vat->omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_ASK_CONFIRM, log_NO );
          //  Exit back to filter menu (same step we came from)
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

        // Drain pan has already been taken care of by mf_CHECK_DRAIN_PAN_READY above.
        //  "Prepare to Drain":
        //    a. Waiting for permission to control filter system (exit if time-out)
        //    b. "Caution: is there oil in pan?" (Yes/No) >>> not used yet. cjv
        //    c. "You must empty pan first"... then exit  >>> not used yet. cjv
        //  When ready, advance to next state...

      case mf_CLOSE_PURGE_VALVE:

        if (this_vat->omm_substate == 0)
        {
          this_vat->omm_substate++;		// Nothing to initialize here.
        }

        if ( need_disp_update )
        {
      	  disp_msg( close_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
      	  if ( blink_tmr & BLINK_2HZ )
      		  BIT_SET( misc_leds, (*this_vat).yes_btn_led);

      	  if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
      	  {
      		  start_song( close_purge_valve_song );
      		  (*msg_mgr_ptr).displayed_cnt = 0;
      	  }
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
      	  alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_CLOSED_PURGE_VALVE, 0 );

      	  (*this_vat).omm_state = mf_PREPARE_TO_DRAIN;
      	  (*this_vat).omm_substate = 0;
      	  new_key = 0;  // consume key
        }
        break;


      case mf_PREPARE_TO_DRAIN:
        do_prepare_to_drain_user_io( this_vat );
        break;

      case mf_DRAINING:
        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_DRAIN, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  If drain pan missing during this step, the state machine
        //  transitions to the "wait drain pan return" step.  >>> no drain pan switch yet.

        //  Manual Drain Valve:  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );

          //  Hold clock at 0 so we do the entire draining step when drain is opened
          //  (But if drain already open 10 seconds, no need to go back...)
          if ( (*this_vat).oil_mgmt_clk_16hz < (10*16) ) (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Draining display
        else
        {
          if (need_disp_update) disp_msg( draining_msg, (*this_vat).disp8_ptr, 8 );
        }

        // If draining time expired, move on.
        if ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys2.oil_drain_secs )
        {
          (*this_vat).drained_to_pan_but_not_yet_returned = TRUE;
          (*this_vat).omm_state = mf_ASK_SCRUB_COMPLETE;
          (*this_vat).omm_substate = 0;
        }

        break;


      case mf_ASK_SCRUB_COMPLETE:
        if (this_vat->omm_substate == 0)
        {
          this_vat->oil_mgmt_clk_16hz = 0;
          this_vat->omm_substate++;
        }

        if ( need_disp_update )
        {
          if (this_vat->omm_substate == 1)
          {
            if (this_vat->oil_mgmt_clk_16hz <= (10*16))
            {
              disp_msg( scrub_vat_msg, (*this_vat).disp8_ptr, 8 );
            }
            else
            {
              this_vat->omm_substate++;
            }
          }
          else
          {
            disp_msg( ask_scrub_complete_msg, (*this_vat).disp8_ptr, 8 );
            if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
          }
        }

        if (this_vat->omm_substate >= 2)
        {
          //  "Yes" Key? -- advance to next step
          if ( new_key == (*this_vat).yes_btn )
          {
            (*this_vat).omm_state = mf_OPEN_RETURN_VALVE;
            (*this_vat).omm_substate = 0;
            start_song( query_song );
            new_key = 0;  // consume key
          }
        }
        break;


      case mf_OPEN_RETURN_VALVE:

        if ( need_disp_update )
        {
          disp_msg( open_return_valve_to_wash_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = mf_WASHING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case mf_WASHING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_WASH, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve:  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );

          //  Hold clock at 0 so we repeat the entire wash when drain is opened.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Washing display
        else
        {
          if ( need_disp_update ) disp_msg( washing_msg, (*this_vat).disp8_ptr, 8 );
        }

        // Time out after 60 seconds.
        if ( (*this_vat).oil_mgmt_clk_16hz >= sys2.oil_wash_secs )
        {
          // Count this as a filter operation.
          count_another_filter_operation( this_vat );

          (*this_vat).omm_state = mf_RINSING;
          (*this_vat).omm_substate = 0;
          reset_msg_disp( (*this_vat).disp8_ptr );
        }
        break;

        // Fill and then drain vat = 1 rinse.
      case mf_RINSING:
        //        case mf_RINSING_AGAIN:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == mf_rns_INIT )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_RINSE, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  substate 1 = filling
        //  substate 2 = is pot full? (still filling)
        //  substate 3 = draining

        //  Manual Drain Valve: should be closed for filling step
        if ( ( ((*this_vat).omm_substate >= mf_rns_FILLING) && ((*this_vat).omm_substate <= mf_rns_CLOSE_RETURN_VALVE) ) &&
            ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_close_manual_drain( this_vat );
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Manual Drain Valve: should be open for draining step
        else if ( ((*this_vat).omm_substate == mf_rns_DRAINING) &&
            !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else pan present, valve is as it should be: show "rinsing" msg
        else
        {
          if ( need_disp_update )
          {
            if ((*this_vat).omm_substate == mf_rns_FILLING)
            {
              disp_msg( filling_msg, (*this_vat).disp8_ptr, 8 );
            }
            else if ((*this_vat).omm_substate == mf_rns_IS_POT_FULL)
            {
              disp_msg( is_pot_filled_yes_no_without_beeps_msg, (*this_vat).disp8_ptr, 8 );

              blink_yes_no_btn_leds( this_vat );

              if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
              {
                start_song( query_song );
                (*msg_mgr_ptr).displayed_cnt = 0;
              }
            }
            else if (this_vat->omm_substate == mf_rns_CLOSE_RETURN_VALVE)
            {
              disp_msg( close_return_valve_msg, this_vat->disp8_ptr, 8);
              if ( blink_tmr & BLINK_2HZ )
              BIT_SET( misc_leds, (*this_vat).yes_btn_led );
            }
            else
            {
              disp_msg( rinsing_msg, (*this_vat).disp8_ptr, 8 );
            }
          }
        }

        // Rinse process:  1) Fill up for at least 10 seconds  2) continue filling until user says finished  and then 3) drain vat.
        // Watch for end of fill:
        if ((*this_vat).omm_substate == mf_rns_FILLING)
        {
          // Time "filling" message for 10 seconds.
          if ((*this_vat).oil_mgmt_clk_16hz > (10*16))
          {
            this_vat->omm_substate++;
          }
        }
        else if ((*this_vat).omm_substate == mf_rns_IS_POT_FULL)
        {
          //  "Yes" Key? -- advance to next step
          if ( new_key == (*this_vat).yes_btn )
          {
            // Move on to draining (2nd) part of rinse.
            (*this_vat).omm_substate++;
            // Reset timer for drain step.
            (*this_vat).oil_mgmt_clk_16hz=0;
            new_key = 0;  // consume key
          }
          else if ( new_key == (*this_vat).no_btn )
          {
            // Go back to 10 second filling.
            (*this_vat).omm_substate--;
            // Reset timer.
            (*this_vat).oil_mgmt_clk_16hz=0;
            new_key = 0;  // consume key
          }
        }
        // Check to confirm that return valve is closed.
        else if ((*this_vat).omm_substate == mf_rns_CLOSE_RETURN_VALVE)
        {
          //  "Yes" Key? -- advance to next step
          if ( new_key == (*this_vat).yes_btn )
          {
            // Move on to draining (2nd) part of rinse.
            (*this_vat).omm_substate++;
            // Reset timer for drain step.
            (*this_vat).oil_mgmt_clk_16hz=0;
            new_key = 0;  // consume key
          }
        }
        // Watch for end of drain cycle:
        else if ((*this_vat).oil_mgmt_clk_16hz >= (30*16))
        {
          // See if asking to rinse again or done rinsing.
          (*this_vat).omm_state = mf_ASK_RINSE_AGAIN;
          (*this_vat).omm_substate = mf_rns_INIT;
        }
        break;


        // Filter pump should be off by this step.

      case mf_ASK_RINSE_AGAIN:

        if ( need_disp_update )
        {
          disp_msg( ask_rinse_again_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  "Yes" Key? -- advance to next step (rinse again)
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = mf_RINSING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          (*this_vat).omm_state = mf_ASK_POLISH;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case mf_ASK_POLISH:
        //  "Open return valve to polish"  "CONFIRM"
        if ( need_disp_update )
        {
          disp_msg( open_return_valve_to_polish_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }
        //  "Yes" button -- advance to next step
        if ( new_key == (*this_vat).yes_btn )
        {
          // Must turn on filter pump for polishing to occur.
          (*this_vat).omm_state = mf_POLISHING;
          (*this_vat).omm_substate = 0;
          start_song( medium_beep_song );
          new_key = 0;  // consume key
        }
        break;


      case mf_POLISHING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_POLISH, 0 );
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve:  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Polishing display
        else
        {
          if ( need_disp_update )
          {
            //  Alternate: "Stop Polish" / "5:00"
            disp_msg( stop_polish_msg, (*this_vat).disp8_ptr, 8 );

            //  Message has a "blank part" where we should show time
            if ( (*msg_mgr_ptr).signal_code == 1 )
            {
              //  Calculate seconds remaining.  Note that a 5 minute polish
              //  cycle actually runs for 5:02 or so -- extra 2 seconds to
              //  sound beep and show the "0:00" display to mark end of polish.
              int16_t temp_int = (int)sys3.polish_secs - ((*this_vat).oil_mgmt_clk_16hz >> 4);
              if ( temp_int < 0 ) temp_int = 0;
              //  "3:21"
              disp_time_xx_xx( temp_int, (*this_vat).disp8_ptr );
              if ( (*this_vat).disp8_ptr == &main_disp.digit[0] )
              BIT_SET( main_disp.dec_pts, DIG1_COLON );
              else BIT_SET( main_disp.dec_pts, DIG9_COLON );
              BIT_SET( misc_leds, (*this_vat).yes_btn_led );
            }
            else
            {    //  Blink the "Stop" led during the "Stop Polish" msg
              if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
            }
          }

          //  Checkmark = "Stop"  ==>  advance to next step
          if ( new_key == (*this_vat).yes_btn )
          {
            start_song( medium_beep_song );
            (*this_vat).omm_state = mf_POLISH_DONE;
            (*this_vat).omm_substate = 0;
            new_key = 0;  // consume key
          }
          else if  ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys3.polish_secs )
          {
            //  Advance to the next sequential step (polish done)
            (*this_vat).omm_state = mf_POLISH_DONE;
            (*this_vat).omm_substate = 0;
            start_song( long_beep_song );
          }
        }
        break;

      case mf_POLISH_DONE:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        if ( need_disp_update )
        {
          //   0:00 STOP
          disp_time_xx_xx( 0, (*this_vat).disp8_ptr );
          if ( (*this_vat).disp8_ptr == &main_disp.digit[0] )
          BIT_SET( main_disp.dec_pts, DIG1_COLON );
          else BIT_SET( main_disp.dec_pts, DIG9_COLON );

          put_ptr = (*this_vat).disp8_ptr+4;
          put_text( lcoded_polish_done_text4[language_code] );
        }

        //  Spend an "extra 2 seconds" here to show 0:00 display
        if  ( (*this_vat).oil_mgmt_clk_16hz > (2*16) )
        {
          //  Advance to the next sequential step (ask fill vat)
          (*this_vat).omm_state = mf_FILLING;
          (*this_vat).omm_substate = 0;
        }
        break;


      case mf_FILLING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_BEGIN_FILL, 0 );
          (*this_vat).numberOfFillAttempts++;
          (*this_vat).oil_mgmt_clk_16hz = 0;		// Times how long drain has been closed.
          (*this_vat).omm_substate++;
        }

        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
           prompt_user_to_close_manual_drain( this_vat );		// <-- (checks "need_disp_update")

          //  Hold clock at 0 so we repeat the entire fill when drain is closed.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        else if ( need_disp_update )
        {
          disp_msg( filling_msg, (*this_vat).disp8_ptr, 8 );

          // Once we think vat *could* be filled, illuminate the YES button.
          if ( (this_vat->oil_mgmt_clk_16hz > MF_MIN_FILL_TIME_16THS)	// <-- first time only
         	 || ((this_vat->numberOfFillAttempts >= 2) && (this_vat->oil_mgmt_clk_16hz >= 5*16)) )
          {
           	 BIT_SET( misc_leds, (*this_vat).yes_btn_led );
          }
        }

        //  "Yes" Key (after min fill time) advances to "Is Pot Filled?".
        if ( new_key == (*this_vat).yes_btn )
        {
           if ( (this_vat->oil_mgmt_clk_16hz > MF_MIN_FILL_TIME_16THS)	// <-- first time only
          	 || ((this_vat->numberOfFillAttempts >= 2) && (this_vat->oil_mgmt_clk_16hz >= 5*16)) )
           {
         	  (*this_vat).omm_state = mf_IS_POT_FILLED;
         	  (*this_vat).omm_substate = 0;
           }
           else
           {
         	  do_bad_key_sound();			// Invalid if pressed before min fill time elapses.
           }
          new_key = 0;  // consume key
        }
        // Else time out after ~60 seconds.  Filling -> Is Pot Filled?  (in case user walked away)
        else if ( (this_vat->oil_mgmt_clk_16hz >> 4) >= sys2.oil_fill_secs)
        {
          (*this_vat).omm_state = mf_IS_POT_FILLED;
          (*this_vat).omm_substate = 0;
        }
        break;

      case mf_IS_POT_FILLED:
         if ( (*this_vat).omm_substate == 0 )
         {
           alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_POT_FILLED, 0 );
           (*this_vat).oil_mgmt_clk_16hz = 0;
           (*this_vat).omm_substate++;
         }

        //  Manual Drain Valve:  "close the drain"
        if ( ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_close_manual_drain( this_vat );		// <-- (checks need_disp_update)

          //  Hold clock at 0 so we repeat the entire fill when drain is closed.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        //  Else normal Filling display (Is pot filled?)
        else if ( need_disp_update )
        {
          disp_msg( is_pot_filled_yes_no_without_beeps_msg, (*this_vat).disp8_ptr, 8 );

          blink_yes_no_btn_leds( this_vat );

          if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
          {
            start_song( query_song );
            (*msg_mgr_ptr).displayed_cnt = 0;
          }
        }

        //  "Yes" Key? -- advance to next step
        if ( new_key == (*this_vat).yes_btn )
        {
           alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_YES );
           //  Cancel the "Is Pot Filled" flag (User just told us is IS filled)
           (*this_vat).is_pot_filled_code = 0;

          (*this_vat).omm_state = mf_CLOSE_RETURN_VALVE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_NO );

          if (this_vat->numberOfFillAttempts < 6) 	// This will allow only 6 fills.  Then bail out.
          {
            this_vat->omm_state = mf_FILLING;
            this_vat->omm_substate = 0;
          }
          else
          {
            // If not full after 6 tries, give up and turn fryer off after close return valve.
            this_vat->virtual_on_off_switch = 0;
            this_vat->omm_state = mf_CLOSE_RETURN_VALVE;
            this_vat->omm_substate = 0;
          }
          new_key = 0;  // consume key
        }
        break;


      case mf_CLOSE_RETURN_VALVE:
         if ( (*this_vat).omm_substate == 0 )		// Nothing to initialize.
         {
           (*this_vat).omm_substate++;
         }

        if ( need_disp_update )
        {
          disp_msg( close_return_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
            BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
       	 if (sys2.melt_cycle_option == MCO_SOLID)
       	 {
       		 this_vat->omm_state = mf_OPEN_PURGE_VALVE;
       		 this_vat->omm_substate = 0;
       	 }
       	 else
       	 {
             // Turn off this vat when done.
             (*this_vat).virtual_on_off_switch = 0;	// <-- Not sure why we turn vat off?

              start_song( good_entry_song );
              exit_filtering_mode( this_vat );
       	 }
          new_key = 0;  // consume key
        }
        break;


      case mf_OPEN_PURGE_VALVE:
         if ( (*this_vat).omm_substate == 0 )		// Nothing to initialize.
         {
           (*this_vat).omm_substate++;
         }

        if ( need_disp_update )
        {
          disp_msg( open_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
            BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
           alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_OPENED_PURGE_VALVE, 0 );

           // Turn off this vat when done.
           (*this_vat).virtual_on_off_switch = 0;	// <-- Not sure why we turn vat off?

           start_song( good_entry_song );
           exit_filtering_mode( this_vat );

           new_key = 0;  // consume key
        }
        break;

      default:
        break;
      }

      break;

      // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    //  Substates:
    //  0. Init (just arrived here)
    //  1. Confirm Yes No (wait for user to confirm)
    //  2. Ask if disposal unit is in place
    //  3. Prepare to Drain:
    //    3a. Waiting for permission to use filter system (exit if time-out)
    //    3b. "Caution: is there oil in pan?" (Yes/No)      >>> not implimented yet.
    //    3c. "You must empty pan first"... then exit       >>> not implimented yet.
    //  4. Draining
    //  5. Ask user "Vat Empty?" -- wait on YES
    //  6. Ask user "Clean Complete?" -- wait on YES
    //  7. Tell user to close drain
    //  8. "Fill pot manually" prompt
    //  9. Is pot filled?
    //    9a. If no, "Keep Off" message displayed and then continues
    //    9b. If yes, continues
    // 10. Exit and turn off

    case DISPOSE:

      //  I n i t ?  (just arrived here?)
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to the Dispose feature
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, DISPOSE, 0 );

        //  Drain to Pan: Make sure vat is -OFF- in case it isn't already
        (*this_vat).virtual_on_off_switch = 0;

        // Keeps track of whether user drained oil (or it was alreay in oil pan).
        // Used to decide if drain is left open on dispose step.
        // If oil was already in oil pan, don't open drain on dispose.
        // If just drained oil, leave drain open during dispose.
        // UserDrainedOil = FALSE;

        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
      }

      switch ( (*this_vat).omm_state )
      {
      case dsp_CONFIRM_YES_NO:
        //  Displays
        if ( need_disp_update )
        {
          disp_msg( dispose_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  "No" Key? -- Quit back to regular operation without waiting for time-out
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = dsp_ASK_SHUTTLE_IN_PLACE;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Exit back to filter menu
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

      case dsp_ASK_SHUTTLE_IN_PLACE:
        //  Displays "IS DISPOSAL UNIT IN PLACE?" YES/NO
        if ( need_disp_update )
        {
          //  Query beeps encoded directly in this message
          disp_msg( ask_shuttle_in_place_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          //  User has indicated that we DO have shuttle in place
          start_song( good_entry_song );
          (*this_vat).omm_state = dsp_DISPOSING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          start_song( medium_beep_song );
          (*this_vat).omm_state = dsp_PROMPT_INSERT_SHUTTLE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;

        // Remind user to insert shuttle and then go up a level in case user
        // needs to exit dispose at this point (i.e. left shuttle by dumpster).
      case dsp_PROMPT_INSERT_SHUTTLE:
        //  Displays "INSERT DISPOSAL UNIT" (LOV spec says for 10 minutes)
        if ( need_disp_update )
        {
          disp_msg( insert_shuttle_msg, (*this_vat).disp8_ptr, 8 );
          if ( (*msg_mgr_ptr).displayed_cnt == 1 )
          {
            (*this_vat).omm_state = dsp_CONFIRM_YES_NO;
            (*this_vat).omm_substate = 0;
          }
        }
        //  no keys handled here...
        break;

      case dsp_DISPOSING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          //  If we actually start draining the vat, toggle to -OFF- mode
          (*this_vat).virtual_on_off_switch = 0;
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve:  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );
          //  Hold clock at 0 so we do the entire draining step when drain is opened
          //  (But if drain already open 10 seconds, no need to go back...)
          if ( (*this_vat).oil_mgmt_clk_16hz < 10*16 ) (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        // else if draining time expired.
        else if ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys2.oil_drain_secs )
        {
          (*this_vat).omm_state = dsp_ASK_VAT_EMPTY;
          (*this_vat).omm_substate = 0;
        }
        //  Normal "Draining" display
        else
        {
          if ( need_disp_update ) disp_msg( draining_msg, (*this_vat).disp8_ptr, 8 );
          //  >>> NOTE: Displaying "draining" msg instead of "disposing".
          //  "Disposing" makes it sound like fryer is pumping it away,
          //  but its not -- its just draining it into the pan or shuttle.
        }
        break;

      case dsp_ASK_VAT_EMPTY:
        if ( need_disp_update )
        {
          disp_msg( ask_vat_empty_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }
        //  "Yes" Key? -- advance to next step
        if ( new_key == (*this_vat).yes_btn )
        {
          //  Count this "Dispose" event in the stats counts
          if ( this_vat == &left_vat )
         	 rt_left_vat_disposed_event_yn = YN_YES;
          else rt_right_vat_disposed_event_yn = YN_YES;
          (*this_vat).drained_to_pan_but_not_yet_returned = FALSE;

          (*this_vat).omm_state = dsp_ASK_CLEAN_COMPLETE;
          (*this_vat).omm_substate = 0;
          start_song( query_song );
          new_key = 0;  // consume key
        }
        break;

        // >>> LOV has a purge old oil step here.
        // >>> Should user turn on pump to blow out return line with "dirty" oil?
        // >>> Maybe remind them to not have rag in return line.
        
      case dsp_ASK_CLEAN_COMPLETE:
        if ( need_disp_update )
        {
          disp_msg( ask_clean_complete_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }
        //  "Yes" Key? -- advance to next step
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = dsp_MANUAL_ADD_OIL;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case dsp_MANUAL_ADD_OIL:
        //  Manual Drain Valve:  "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Prompt the user "Manual Fill Vat"
        else
        {
          if ( need_disp_update )
          {
            disp_msg( dispose_manual_fill_msg, (*this_vat).disp8_ptr, 8 );
            if ( (*msg_mgr_ptr).displayed_cnt >= 3 )
            {
              //  now ask user: "IS POT FILLED?"
              (*this_vat).omm_state = dsp_ASK_VAT_FULL;
              (*this_vat).omm_substate = 0;
              start_song( query_song );
              alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_POT_FILLED, 0 );
            }
          }
        }
        break;


      case dsp_ASK_VAT_FULL:
        //  Manual Drain Valve:  "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Ask the user "IS POT FILLED?"
        else
        {
          //  Displays
          if ( need_disp_update )
          {
            //  Don't do query beeps if manual fill from jugs --
            //  else would be beeping a long time while user fills vat
            disp_msg( is_pot_filled_yes_no_without_beeps_msg, (*this_vat).disp8_ptr, 8 );

            blink_yes_no_btn_leds( this_vat );

            if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
            {
              start_song( query_song );
              (*msg_mgr_ptr).displayed_cnt = 0;
            }
          }
          //  "Yes" Key? -- All done -- back to regular operation
          if ( new_key == (*this_vat).yes_btn )
          {
            //  NOTE: We always return to the -OFF- state here, because the
            //  state machine forces the soft pwr switch to OFF when we discard.

            //  Cancel the "Is Pot Filled" flag (User just told us is IS filled)
            (*this_vat).is_pot_filled_code = 0;

            //  User said "YES" to "Is Pot Filled?" prompt -- hope he was right
            (*this_vat).possible_high_limit_cause_code = 'Y'; // 'Y'es
            (*this_vat).possible_high_limit_cause_secs = 0;

            start_song ( short_beep_song );
            alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
            log_IS_POT_FILLED, log_YES );
            exit_filtering_mode( this_vat );
            new_key = 0;  // consume key
          }
          //  "No" Key? -- Back to Fill from Bulk or Manual Fill
          else if ( new_key == (*this_vat).no_btn )
          {
            //  Now the "NO" response says "KEEP OFF UNTIL FILLED",
            //   then it exits from the dispose function.
            (*this_vat).omm_state = dsp_KEEP_OFF_UNTIL_FILLED;
            (*this_vat).omm_substate = 0;

            start_song ( long_beep_song );
            alog_add_to_activity_log( this_vat, log_USER_RESPONSE,
            log_IS_POT_FILLED, log_NO );

            new_key = 0;  // consume key
          }
        }
        break;


      case dsp_KEEP_OFF_UNTIL_FILLED:
        //  Manual Drain Valve:  "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Tell the user "KEEP OFF UNTIL FILLED", then exit
        else
        {
          //  Displays
          if ( need_disp_update )
          {
            disp_msg( keep_off_until_filled_msg, (*this_vat).disp8_ptr, 8 );

            if ( msg_is_done() )
            {
              //  NOTE: We always return to the -OFF- state here, because the
              //  state machine forces the soft pwr switch to OFF when we discard.
              exit_filtering_mode( this_vat );
              new_key = 0;  // consume key
            }
          }
        }
        break;

      }
      break;


      // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case CLEAN_OUT:

      //  I n i t ?  (just arrived here?)
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to the Clean-out mode
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, CLEAN_OUT, 0 );

        //  At this point, turn this vat off...
        (*this_vat).virtual_on_off_switch = 0;

        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
      }

      // >>> Add in code for gas ???

      //  D i s p l a y ?
      // (*this_vat).filter_disp_active = TRUE;

      switch ( (*this_vat).omm_state )
      {
        // - - - - - -  R e m o v e   O l d   O i l  - - - - - -
      case bo_ASK_OIL_REMOVED_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Displays
        if ( need_disp_update )
        {
          disp_msg( clean_out_oil_removed_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        if ( new_key == (*this_vat).yes_btn )
        {
          //  If user drained oil to pan, he must be disposing it.
          //  (Previously did a Drain to Pan?  Or abandoned a filter?)
          if ( (*this_vat).drained_to_pan_but_not_yet_returned == TRUE )
          {
            //  Count this "Dispose" event in the stats counts
            if ( this_vat == &left_vat )
            	rt_left_vat_disposed_event_yn = YN_YES;
            else rt_right_vat_disposed_event_yn = YN_YES;
            (*this_vat).drained_to_pan_but_not_yet_returned = FALSE;
          }

          //  Oil already gone -- go right to add water
          (*this_vat).omm_state = bo_ASK_SOLUTION_ADDED_YES_NO;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Need to dispose of oil first
          (*this_vat).omm_state = bo_CONFIRM_DISPOSE_YES_NO;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;  // consume key
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_CONFIRM_DISPOSE_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Displays
        if ( need_disp_update )
        {
          disp_msg( dispose_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  "Yes" Key? -- advance
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = bo_PREPARE_TO_DRAIN;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        //  "No" Key? -- Quit back to regular operation without waiting for time-out
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Exit out (returns to normal operation)
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_PREPARE_TO_DRAIN:
        //  "Prepare to Drain":
        //    a. Waiting for permission to control filter system (exit if time-out)
        //    b. "Caution: is there oil in pan?" (Yes/No) >>> not used yet. cjv
        //    c. "You must empty pan first"... then exit  >>> not used yet. cjv
        //  When ready, advance to next state...
        do_prepare_to_drain_user_io( this_vat );
        break;

      case bo_ASK_SHUTTLE_IN_PLACE:
        //  Displays "IS DISPOSAL UNIT IN PLACE?" YES/NO
        if ( need_disp_update )
        {
          //  Query beeps encoded directly in this message
          disp_msg( ask_shuttle_in_place_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          //  User has indicated that we DO have shuttle in place
          start_song( good_entry_song );
          (*this_vat).omm_state = bo_DISPOSING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          start_song( medium_beep_song );
          (*this_vat).omm_state = bo_PROMPT_INSERT_SHUTTLE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;

      case bo_PROMPT_INSERT_SHUTTLE:
        //  Displays "INSERT DISPOSAL UNIT" (spec says for 10 minutes)
        if ( need_disp_update )
        {
          disp_msg( insert_shuttle_msg, (*this_vat).disp8_ptr, 8 );
          if ( (*msg_mgr_ptr).displayed_cnt == 3 )
          {
            (*this_vat).omm_state = bo_ASK_SHUTTLE_IN_PLACE;
            (*this_vat).omm_substate = 0;
          }
        }
        //  no keys handled here...
        break;

      case bo_DISPOSING:
        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        // //  Ask user to "open the drain"
        if (!((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );
          //  Hold clock at 0 so we do the entire draining step when drain is opened
          //  (But if drain already open 10 seconds, no need to go back...)
          if ( (*this_vat).oil_mgmt_clk_16hz < 10*16 ) (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        // If drain time expired, move on.
        else if ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys2.oil_drain_secs )
        {
          (*this_vat).omm_state = bo_ASK_VAT_EMPTY;
          (*this_vat).omm_substate = 0;
        }
        //  Else normal "Draining" message
        else
        {
          if ( need_disp_update ) disp_msg( draining_msg, (*this_vat).disp8_ptr, 8 );
          //  >>> NOTE: Displaying "draining" msg instead of "disposing".
          //  "Disposing" makes it sound like fryer is pumping it away,
          //  but its not -- its just draining it into the pan or shuttle.
        }
        break;

      case bo_ASK_VAT_EMPTY:
        if ( need_disp_update )
        {
          disp_msg( ask_vat_empty_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )  BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }
        //  "Yes" Key? -- advance to next step
        if ( new_key == (*this_vat).yes_btn )
        {
          //  Count this as a Dispose operation.
          if ( this_vat == &left_vat ) rt_left_vat_disposed_event_yn = YN_YES;
          else rt_right_vat_disposed_event_yn = YN_YES;
          (*this_vat).drained_to_pan_but_not_yet_returned = FALSE;

          (*this_vat).omm_state = bo_ASK_SOLUTION_ADDED_YES_NO;
          (*this_vat).omm_substate = 0;
          start_song( query_song );
          new_key = 0;  // consume key
        }
        break;


        // - - - - - -  B o i l   O u t  - - - - - -
      case bo_ASK_SOLUTION_ADDED_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Ask user to "close the drain".
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Else ask "Solution Added?"
        else
        {
          if ( need_disp_update )
          {
            disp_msg( clean_out_ask_solution_added_msg, (*this_vat).disp8_ptr, 8 );
            if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
          }

          if ( new_key == (*this_vat).yes_btn )
          {
            start_song( good_entry_song );
            //  Move on to the next substate
            (*this_vat).omm_state = bo_ASK_START_CLEAN_YES_NO;
            (*this_vat).omm_substate = 0;
            new_key = 0;  // consume key
          }
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_ASK_START_CLEAN_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Ask user to "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Else ask "Start Clean?"
        else
        {
          if ( need_disp_update )
          {
            disp_msg( clean_out_ask_start_clean_msg, (*this_vat).disp8_ptr, 8 );
            if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
          }
          if ( new_key == (*this_vat).yes_btn )
          {
            (*this_vat).omm_state = bo_CLEANING;
            (*this_vat).omm_substate = 0;

            //  User should have done a Daily Filter just before doing this
            //  clean-out mode (boil out), but just in case he didn't we should
            //  make sure filter counts are reset after the boil-out.
            reset_filter_use( this_vat );

            //  NOTE:
            //  We reset the oil_mgmt_clk here on transition INTO Cleaning state.
            //  The CLEANING and CLEANING_ASK_QUIT states will NOT reset the clk.
            //  If user presses Quit during CLEANING, we go to CLEANING_ASK_QUIT.
            //  If user then says "No", we want to go back into CLEANING state
            //  with the clock still counting up continuously from the start
            //  of the CLEAN state.  oil_mgmt_clk times our 1 hr clean-out.
            (*this_vat).oil_mgmt_clk_16hz = 0;

            start_song( medium_beep_song );
            new_key = 0;  // consume key
          }
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_CLEANING:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          //  NOTE: We DO NOT reset the oil_mgmt_clk_16hz here!
          //  It was reset by transition from StartClean into Cleaning.
          //  Can then transition between "Cleaning" and "AskQuit"
          //  multiple times, but keep same running clk for elapsed time.
          (*this_vat).omm_substate = 1;
        }

        //  Ask user to "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        //  Else show the clean-out cycle in progress
        else
        {
          if ( need_disp_update )
          {
            //  >>> SHOULD WE ALLOW AN EARLY EXIT HERE???
            BIT_SET( misc_leds, (*this_vat).no_btn_led );

            disp_msg( clean_out_cleaning_msg, (*this_vat).disp8_ptr, 8 );

            //  Message has a "blank part" where we should show time
            if ( (*msg_mgr_ptr).signal_code == 1 )
            {
              uint16_t temp_word = (CLEAN_OUT_16THS - (*this_vat).oil_mgmt_clk_16hz) >> 4;
              disp_time_xx_xx( temp_word, (*this_vat).disp8_ptr );
              if ( this_vat == &left_vat )
              BIT_SET( main_disp.dec_pts, DIG1_COLON );
              else BIT_SET( main_disp.dec_pts, DIG9_COLON );
            }
          }

          //  >>> SHOULD WE ALLOW AN EARLY EXIT HERE???
          if ( new_key == (*this_vat).no_btn )
          {
            //  Move on to the next substate
            start_song( medium_beep_song );
            (*this_vat).omm_state = bo_CLEANING_ASK_QUIT_YES_NO;
            (*this_vat).omm_substate = 0;
            //  CLEANING_ASK_QUIT will NOT reset the oil_mgmt_mode_clk -- it
            //  keeps the oil_mgmt_clk running as is.  If user says "NO"
            //  to QUIT YES/NO, we want to return to clean & continue time left
            new_key = 0;  // consume key
          }
        }

        //  IN THE CLEANING STATE:  Turn the vat back ON, and allow heat.
        //  Heat control routine will control properly for clean out
        (*this_vat).virtual_on_off_switch = 1;
        (*this_vat).is_pot_filled_code = 0;

        //  After 1 hour clean-out, go to next state...
        if ( (*this_vat).oil_mgmt_clk_16hz > CLEAN_OUT_16THS )
        {
          (*this_vat).omm_state = bo_CLEAN_DONE;
          (*this_vat).omm_substate = 0;
        }
        break;

      case bo_CLEANING_ASK_QUIT_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          //  NOTE: We DO NOT reset the oil_mgmt_clk_16hz here!
          //  It was reset by transition from StartClean into Cleaning in user IO area.
          //  Can then transition between "Cleaning" and "AskQuit"
          //  multiple times, but keep same running clk for elapsed time.
          (*this_vat).omm_substate = 1;
        }

        //  Displays
        if ( need_disp_update )
        {
          disp_msg( clean_out_ask_quit_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        if ( new_key == (*this_vat).yes_btn )
        {
          //  Oil already gone -- go right to add water
          (*this_vat).omm_state = bo_PROMPT_REMOVE_SOLUTION;
          (*this_vat).omm_substate = 0;
          start_song( medium_beep_song );
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
          //  "NO" -- ie don't quit: go back to cleaning
          (*this_vat).omm_state = bo_CLEANING;
          (*this_vat).omm_substate = 0;
          //  CLEANING will NOT reset oil_mgmt_mode_clk -- continues countdown as is
          new_key = 0;  // consume key
        }

        //  IN THE CLEANING STATE:  Turn the vat back ON, and allow heat.
        //  Heat control routine will control properly for clean out
        (*this_vat).virtual_on_off_switch = 1;
        (*this_vat).is_pot_filled_code = 0;

        //  After 1 hour clean-out, go to next state...
        if ( (*this_vat).oil_mgmt_clk_16hz > CLEAN_OUT_16THS )
        {
          (*this_vat).omm_state = bo_CLEAN_DONE;
          (*this_vat).omm_substate = 0;
        }
        break;


      case bo_CLEAN_DONE:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        if ( need_disp_update )
        {
          if ( blink_tmr & BLINK_2HZ )
          {
            disp_msg( clean_out_cleaning_done_msg, (*this_vat).disp8_ptr, 8 );
            BIT_SET( misc_leds, (*this_vat).yes_btn_led );
            disp_io_req_spkr_tone = USER_DEF_TONE;
          }
          else reset_msg_disp( (*this_vat).disp8_ptr );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          //  Move on to the next substate
          (*this_vat).omm_state = bo_PROMPT_REMOVE_SOLUTION;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }

        //  Back to the vat -OFF- state (Not heating at this point)
        (*this_vat).virtual_on_off_switch = 0;
        break;


      case bo_PROMPT_REMOVE_SOLUTION:
      case bo_ASK_VAT_EMPTY_FOR_RINSE:
      case bo_ASK_SCRUB_COMPLETE:
      case bo_ASK_DRAIN_PAN_READY:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate = 1;
        }

        if ( need_disp_update )
        {
          if ( (*this_vat).omm_state == bo_PROMPT_REMOVE_SOLUTION )
          disp_msg( clean_out_remove_solution_msg, (*this_vat).disp8_ptr, 8 );
          else if ( (*this_vat).omm_state == bo_ASK_VAT_EMPTY_FOR_RINSE )
          disp_msg( ask_vat_empty_msg, (*this_vat).disp8_ptr, 8 );
          else if ( (*this_vat).omm_state == bo_ASK_SCRUB_COMPLETE )
          disp_msg( ask_scrub_complete_msg, (*this_vat).disp8_ptr, 8 );
          else disp_msg( ask_drain_pan_ready_msg, (*this_vat).disp8_ptr, 8 );

          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          start_song( good_entry_song );

          if ((*this_vat).omm_state == bo_ASK_SCRUB_COMPLETE)
          {
            // Check for comm. failure, if so, then show comm. error message for 15 seconds.
            if (mvcCommFailed) (*this_vat).omm_state = bo_SHOW_COM_ERROR;
            // No comm. error go to permission step.
            else (*this_vat).omm_state = bo_WAIT_FOR_PERMISSION;
          }
          else (*this_vat).omm_state++;

          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_SHOW_COM_ERROR:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        // Show comm. error message for 15 seconds, move on when time up or
        // error goes away.
        if (( (*this_vat).oil_mgmt_clk_16hz > 15*16 ) || (mvcCommFailed == FALSE))
        {
          (*this_vat).omm_state = bo_WAIT_FOR_PERMISSION;
          (*this_vat).omm_substate = 0;
        }
        else if ( need_disp_update )
        {
          disp_msg( comm_failed_error_msg, (*this_vat).disp8_ptr, 8 );
        }
        break;

      case bo_WAIT_FOR_PERMISSION:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        if ( need_disp_update )
        {
          //  Show "CHECKING" for the first 15 seconds...
          if ( (*this_vat).oil_mgmt_clk_16hz <= 15*16 )
          disp_msg( checking_for_permission_msg, (*this_vat).disp8_ptr, 8 );
          //  Else generic "FILTER IN USE" message.
          else disp_msg( filter_in_use_msg, (*this_vat).disp8_ptr, 8 );
        }

        // If this vat is given permission to use filter system, move on.
        if ((*this_vat).hasFilterSysCtrl)
        {
          // >>> Once oil in pan flag is communicated to each control, could
          // >>> check here if need to ask "OIL IN PAN???".  See LOV code.

          // Move on to next step.
          start_song( good_entry_song );
          (*this_vat).omm_state = bo_RINSE;
          (*this_vat).omm_substate = 0;
        }

        //  Else after waiting on permission for 30 seconds, give up
        else if ( (*this_vat).oil_mgmt_clk_16hz > 30*16 )
        {
     	    alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_IN_USE, 0 );
          //  Filter Menu code still holds the step we activated from.
          //  Return to the filter menu, or exit back to normal operation.
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
        }
        break;

      case bo_RINSE:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Manual Drain Valve?  If drain is closed, wait or return here until opened
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          //  "open the drain"
          prompt_user_to_open_manual_drain( this_vat );

          //  Hold clock at 0 so we do the draining step when drain is opened
          //  (But if drain already open 10 seconds, no need to go back...)
          if ( (*this_vat).oil_mgmt_clk_16hz < 10*16 )
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        else
        {
          //  Display "Rinse" message for 30 seconds ...

          if ( need_disp_update )
          disp_msg( clean_out_rinse_msg, (*this_vat).disp8_ptr, 8 );

          if ( (*this_vat).oil_mgmt_clk_16hz >= 30*16 )
          {
            (*this_vat).omm_state = bo_ASK_RINSE_COMPLETE;
            (*this_vat).omm_substate = 0;
          }
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;


      case bo_ASK_RINSE_COMPLETE:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Displays
        if ( need_disp_update )
        {
          // Display "Rinse Complete? YES NO"
          disp_msg( clean_out_ask_rinse_complete_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          //  Move on to the next substate
          (*this_vat).omm_state = bo_ASK_VAT_DRY_YES_NO;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;  // consume key
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_ASK_VAT_DRY_YES_NO:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Displays
        if ( need_disp_update )
        {
          disp_msg( ask_vat_dry_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        if ( new_key == (*this_vat).yes_btn )
        {
          //  Move on to the next substate
          (*this_vat).omm_state = bo_EXIT_CLEAN_OUT;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;  // consume key
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      case bo_EXIT_CLEAN_OUT:

        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        //  Ask user to "close the drain"
        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        else
        {
          //  All done -- user has confirmed vat is dry and drain is closed.
          (*this_vat).cold_start_heatup = TRUE;
          exit_filtering_mode( this_vat );
        }

        //  Keep in vat -OFF- state.
        (*this_vat).virtual_on_off_switch = 0;
        break;

      }
      break;



      // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case DRAIN_POT_TO_PAN:

      //  I n i t ?  (just arrived here?)
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to the "Drain Pot to Pan" feature
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, DRAIN_POT_TO_PAN, 0 );

        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
      }

      switch ( (*this_vat).omm_state )
      {
      case dtp_ASK_DRAIN_YES_NO:
        //  Displays
        if ( need_disp_update )
        {
          disp_msg( drain_to_pan_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  Key handler
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state++;
          (*this_vat).omm_substate = 0;
          start_song( good_entry_song );
          new_key = 0;
        }
        else if ( new_key == (*this_vat).no_btn )     // "Quit" back to menu
        {
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;
        }
        break;

      case dtp_CHECK_DRAIN_PAN_READY:
        //  Displays
        if ( need_disp_update )
        {
          // Query beeps encoded directly in these messages
          disp_msg( ask_drain_pan_ready_msg, (*this_vat).disp8_ptr, 8 );
          blink_yes_no_btn_leds( this_vat );
        }
        //  "No" Key? -- Quit back to regular operation (pan might be in back of store)
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state++;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        //  "No" Key? -- Quit back to regular operation
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Exit back to filter menu (same step we came from)
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

        // Need separate step for "open the drain" because if user closes drain while
        // in draining step, code will go back to dtp_ASK_DRAIN_YES_NO.  So, draining
        // step can't check for both open and closed.
      case dtp_ASK_OPEN_DRAIN:
        //  Manual Drain Valve?  "open the drain"
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_open_manual_drain( this_vat );
        }
        else // Drain is open, move on.
        {
          (*this_vat).omm_state++;
          (*this_vat).omm_substate = 0;
        }

        break;

      case dtp_DRAINING:
        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          //  If we actually start draining the vat, toggle to -OFF- mode
          (*this_vat).virtual_on_off_switch = 0;
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).omm_substate++;
        }

        if ( need_disp_update )
        {
          disp_msg( draining_msg, (*this_vat).disp8_ptr, 8 );
        }

        // If user closes drain before draining step times out,
        // return to first step in this menu.
        if ( !((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          (*this_vat).omm_state = dtp_ASK_DRAIN_YES_NO;
          (*this_vat).omm_substate = 0;
        }
        // Move on if drain time expires.
        else if ( ((*this_vat).oil_mgmt_clk_16hz >> 4) >= sys2.oil_drain_secs )
        {
          (*this_vat).omm_state = dtp_ASK_VAT_EMPTY_YES_NO;
          (*this_vat).omm_substate = 0;
        }

        break;

      case dtp_ASK_VAT_EMPTY_YES_NO:
        //  Displays
        if ( need_disp_update )
        {
          disp_msg( ask_vat_empty_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }
        //  "Yes" Key? -- vat has drained, close the valve and exit
        if ( new_key == (*this_vat).yes_btn )
        {
          (*this_vat).omm_state = dtp_CLOSE_DRAIN;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case dtp_CLOSE_DRAIN:
        if ( ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
        {
          prompt_user_to_close_manual_drain( this_vat );
        }
        // Otherwise dtp is done.
        else
        {
          // Exit.
          start_song( medium_beep_song );
          exit_filtering_mode( this_vat );

          // Presume that vat is empty on exit from drain to pan.
          // Draining step turns it off; but, user could have turned back on by mistake.
          (*this_vat).virtual_on_off_switch = 0;
        }
        break;
      }
      break;


      // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    case FILL_POT_FROM_PAN:
      //  Substates:
      //  0. Init (just arrived here)
      //  1. Waiting for permission to use filter system (exit if time-out)
      //  2. Ask Fill or Quit (waiting for user key press)
      //  3. Close purge valve
      //  4. Ask open return valve (turns on filter pump)
      //  5. Ask to confirm opening return valve
      //  6. Prompt to close drain
      //  7. Display filling for 10 seconds.
      //  8. Ask is pot filled.  If no, return to "Filling".  If yes, continue
      //  9. Prompt to close return valve (turns off fillter pump)


      //  I n i t ?  (just arrived here?)
      if ( (*this_vat).omm_state == 0 )
      {
        //  Log entry to the "Fill Pot from Pan" feature
        alog_add_to_activity_log( this_vat, log_OIL_MGMT, FILL_POT_FROM_PAN, 0 );

        (*this_vat).oil_mgmt_clk_16hz = 0;
        (*this_vat).numberOfFillAttempts = 0;
        (*this_vat).omm_state++;
        (*this_vat).omm_substate = 0;
      }

      switch ( (*this_vat).omm_state )
      {
        // Get permission to use filter system.
      case fill_PREPARE_TO_FILL:
        do_prepare_to_fill_user_io( this_vat );
        break;

      case fill_ASK_FILL_POT_YES_OR_NO:
         if (this_vat->omm_substate == 0)
         {
       	  this_vat->omm_substate++;			// Nothing to initialize here.
         }

        //  NOTE: If Manual Drain Valve -- we DO NOT insist on the drain
        //  being closed in order to pump.  If drain switch broken,
        //  that would keep user from pumping oil back up.
        if ( need_disp_update )
        {
          disp_msg( fill_from_pan_yes_no_msg, (*this_vat).disp8_ptr, 8 );
          BIT_SET( misc_leds, (*this_vat).yes_btn_led + (*this_vat).no_btn_led );
        }
        //  Yes Key....press to begin pumping oil
        if ( new_key == (*this_vat).yes_btn )
        {
          start_song( medium_beep_song );
			 this_vat->omm_state =
				 	 (sys2.melt_cycle_option == MCO_SOLID) ? fill_CLOSE_PURGE_VALVE : fill_OPEN_RETURN_VALVE;
			 this_vat->omm_substate = 0;
          reset_msg_disp( (*this_vat).disp8_ptr );
          new_key = 0;  // consume key
        }
        //  No Key? -- Quit back to Filter Menu
        else if ( new_key == (*this_vat).no_btn )
        {
          //  Exit back to filter menu (same step we came from)
          start_song( cancel_song );
          set_oil_mgmt_mode( this_vat, FILTER_IDLE );
          new_key = 0;  // consume key
        }
        break;

      case fill_CLOSE_PURGE_VALVE:
        if (this_vat->omm_substate == 0)
        {
      	  this_vat->omm_substate++;			// Nothing to initialize here.
        }

        if ( need_disp_update )
        {
      	  disp_msg( close_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
      	  if ( blink_tmr & BLINK_2HZ )
      		  BIT_SET( misc_leds, (*this_vat).yes_btn_led);

      	  if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
      	  {
      		  start_song( close_purge_valve_song );
      		  (*msg_mgr_ptr).displayed_cnt = 0;
      	  }
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
      	  alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_CLOSED_PURGE_VALVE, 0 );

      	  (*this_vat).omm_state = fill_OPEN_RETURN_VALVE;
      	  (*this_vat).omm_substate = 0;
      	  new_key = 0;  // consume key
        }
        break;


      case fill_OPEN_RETURN_VALVE:
         if (this_vat->omm_substate == 0)
         {
       	  this_vat->omm_substate++;			// Nothing to initialize here.
         }

        if ( need_disp_update )
        {
          disp_msg( open_return_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
          BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  Yes Key....press to begin pumping oil
        if ( new_key == (*this_vat).yes_btn )
        {
          start_song( medium_beep_song );
          (*this_vat).omm_state = fill_FILLING;
          (*this_vat).omm_substate = 0;
          reset_msg_disp( (*this_vat).disp8_ptr );
          new_key = 0;  // consume key
        }
        break;


      case fill_FILLING:
        //  Init?  (just arrived in this state?)
        if ( (*this_vat).omm_substate == 0 )
        {
          (*this_vat).oil_mgmt_clk_16hz = 0;
          (*this_vat).numberOfFillAttempts++;
          (*this_vat).omm_substate++;
        }

        if ( (*this_vat).input_status & fm_DRAIN_SW_IS_OPEN )
        {
          prompt_user_to_close_manual_drain( this_vat );

          //  Hold clock at 0 so we repeat the entire fill when drain is closed.
          (*this_vat).oil_mgmt_clk_16hz = 0;
        }
        else if ( need_disp_update )
        {
      	  disp_msg( filling_msg, (*this_vat).disp8_ptr, 8 );

      	  // Once we think vat *could* be filled, start blinking the YES button.
           if ( this_vat->oil_mgmt_clk_16hz >= (5*16) )
           {
           	 BIT_SET( misc_leds, (*this_vat).yes_btn_led );
           }
        }

        //  "Yes" Key (after min fill time) advances to "Is Pot Filled?".
        if ( new_key == (*this_vat).yes_btn )
        {
           if ( this_vat->oil_mgmt_clk_16hz >= FFP_MIN_FILL_TIME_16THS )	// 5 seconds or so
           {
         	  (*this_vat).omm_state = fill_IS_POT_FILLED;
         	  (*this_vat).omm_substate = 0;
           }
           else
           {
         	  do_bad_key_sound();			// Invalid if pressed before min fill time elapses.
           }
          new_key = 0;  // consume key
        }
        // Else time out after ~60 seconds.  Filling -> Is Pot Filled?  (in case user walked away)
        else if ( (this_vat->oil_mgmt_clk_16hz >> 4) >= sys2.oil_fill_secs)
        {
          (*this_vat).omm_state = fill_IS_POT_FILLED;
          (*this_vat).omm_substate = 0;
        }
        break;

      case fill_IS_POT_FILLED:
         if ( (*this_vat).omm_substate == 0 )
         {
           alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_IS_POT_FILLED, 0 );
           (*this_vat).oil_mgmt_clk_16hz = 0;
           (*this_vat).omm_substate++;
         }

        if ( need_disp_update )
        {
          disp_msg( is_pot_filled_yes_no_without_beeps_msg, (*this_vat).disp8_ptr, 8 );

          blink_yes_no_btn_leds( this_vat );

          if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
          {
            start_song( query_song );
            (*msg_mgr_ptr).displayed_cnt = 0;
          }
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
           alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_YES );
           //  Cancel the "Is Pot Filled" flag (User just told us is IS filled)
           (*this_vat).is_pot_filled_code = 0;

           //  User said "YES" to "Is Pot Filled?" prompt -- hope he was right
           (*this_vat).possible_high_limit_cause_code = 'Y'; // 'Y'es
           (*this_vat).possible_high_limit_cause_secs = 0;

          (*this_vat).omm_state = fill_CLOSE_RETURN_VALVE;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        else if ( new_key == (*this_vat).no_btn )
        {
           alog_add_to_activity_log( this_vat, log_USER_RESPONSE, log_IS_POT_FILLED, log_NO );

          // Go back to filling.
          (*this_vat).omm_state = fill_FILLING;
          (*this_vat).omm_substate = 0;
          new_key = 0;  // consume key
        }
        break;


      case fill_CLOSE_RETURN_VALVE:
         if (this_vat->omm_substate == 0)
         {
       	  this_vat->omm_substate++;			// Nothing to initialize here.
         }

        if ( need_disp_update )
        {
          disp_msg( close_return_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ ) BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  Yes Key to confirm return valve closed/pump turned off.
        if ( new_key == (*this_vat).yes_btn )
        {
        	 if (sys2.melt_cycle_option == MCO_SOLID)
        	 {
        		 this_vat->omm_state = fill_OPEN_PURGE_VALVE;
        		 this_vat->omm_substate = 0;
        	 }
        	 else
        	 {
             start_song( medium_beep_song );
             exit_filtering_mode( this_vat );
        	 }

        	 new_key = 0;  // consume key
        }
        break;


      case fill_OPEN_PURGE_VALVE:
         if (this_vat->omm_substate == 0)
         {
       	  this_vat->omm_substate++;			// Nothing to initialize here.
         }

        if ( need_disp_update )
        {
          disp_msg( open_purge_valve_msg, (*this_vat).disp8_ptr, 8 );
          if ( blink_tmr & BLINK_2HZ )
            BIT_SET( misc_leds, (*this_vat).yes_btn_led );
        }

        //  "Yes" Key to continue
        if ( new_key == (*this_vat).yes_btn )
        {
          // Exit.
          start_song( medium_beep_song );
          exit_filtering_mode( this_vat );
          new_key = 0;  // consume key
        }
        break;


      default:
        break;
      }

      break;

    // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

    default:
      set_oil_mgmt_mode( this_vat, FILTER_IDLE );
      (*this_vat).is_pot_filled_code = ipf_NEED_CONFIRMATION;
      break;
    } //end switch
  }
}


#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.

void check_purge_valve_already_closed(vat_data_type * vat, uint8_t next_state)
{
  // No other control has requested the user close the purge valve.
  if (vat->filter_open_purge_valve_msg_status == PURGE_MSG_CLEARED)
  {
    vat->filter_open_purge_valve_msg_status = PURGE_MSG_REQUESTED;
    fl_open_purge_valve_delay_time_1hz = OPEN_PURGE_VALVE_DELAY_1HZ_DEFAULT;

    vat->omm_substate++;
  }
  else // A control has already had the user close the purge valve, so we don't need to again.
  {
    // If the MovCom status is that another control has already requested the purge valve be closed,
    //  change the state to: this control has requested it most recently.
    if (vat->filter_open_purge_valve_msg_status == PURGE_MSG_OWNED_BY_ANOTHER_CTRL)
    {
      vat->filter_open_purge_valve_msg_status = PURGE_MSG_REQUESTED;
    }

    vat->omm_state = next_state;
    vat->omm_substate = 0;
  }
}
#endif


/*  end of file  */
