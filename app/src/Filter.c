/* ************************************************************************* */
/*                                                                           */
/*                           F i l t e r . C                                 */
/*                                                                           */
/*  This file supplies the Filter (oil filtering) monitoring routines, etc.  */
/* ************************************************************************* */

#include "MyDefs.h"

#include "Analog.h"
#include "CookMode.h"
#include "DataEntr.h"
#include "DefXXXXX.h"
#include "DigInp.h"
#include "Display.h"
#include "Filter.h"
#include "FryrMode.h"
#include "KeyInp.h"
#include "LegacyMain.h"
#include "Misc.h"          // "ones_count" routine...
#include "Msgs.h"
#include "om_OilMgmt.h"
#include "Products.h"
#include "Prog.h"
#include "PwrOnOff.h"
#include "Put.h"
#include "Songs.h"
#include "SpkrCtrl.h"
#include "Stats.h"
#include "Sysparms.h"
#include "tk_TimeKeeper.h"


/*   V A R I A B L E   D E C L A R A T I O N S    */

//  f l _ t i m e _ t o _ m o n i t o r _ f i l t e r _ 1 h z
//  This 1hz flag is set by the timer interrupt routine once per second.
//  It signals the main loop to call the "fl_monitor_filter_status_1hz()" routine.

uint8_t fl_time_to_monitor_filter_1hz;

// uint8_t fl_open_purge_valve_delay_time_1hz;

uint8_t fl_DoNotDisturbPeriod;  //  TRUE ==> no "Filter Now" prompts because we are in blocked period
                                //  ("Do Not Disturb" periods are programmed in AIF CLOCK mode.)

#define SAVE_DELAY_16THS  (3*16)   //  Delay time when updating the sys filter schedule items


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */
/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

//---------------------------------------------------------------------------------------
//  f l _ p u _ i n i t 2 _ f i l t e r _ s y s 
//
//---------------------------------------------------------------------------------------

void fl_pu_init2_filter_sys( void )
{
     //  Validations: 
     //  - can't have more cycles ended than were started...
     if ( left_vat.cooks_ended_since_filtered > left_vat.cooks_started_since_filtered )
          left_vat.cooks_ended_since_filtered = left_vat.cooks_started_since_filtered;

     //  - can't have more cycles when declined than were ended...
     if ( left_vat.cooks_when_declined > left_vat.cooks_ended_since_filtered )
          left_vat.cooks_when_declined = left_vat.cooks_ended_since_filtered;

     //  Same thing for right vat
     if ( right_vat.cooks_ended_since_filtered > right_vat.cooks_started_since_filtered )
          right_vat.cooks_ended_since_filtered = right_vat.cooks_started_since_filtered;
     if ( right_vat.cooks_when_declined > right_vat.cooks_ended_since_filtered )
          right_vat.cooks_when_declined = right_vat.cooks_ended_since_filtered;
}


// --------------------------------------------------------------------------------------
//  r e s e t _ f i l t e r _ u s e (  )
//
//  This routine resets filter-use total variables and updates the filter status
//  variables to values which essentially indicate "filtering has just been performed".
//  
// --------------------------------------------------------------------------------------

void reset_filter_use( vat_data_type *this_vat )
{
	//  We clear the "cooks since filter" each time we see that the user has filtered
	// (which is when we call this routine).
	this_vat->cooks_started_since_filtered = 0;
	this_vat->cooks_ended_since_filtered = 0;
	this_vat->filtering_needed = FALSE;
	this_vat->filter_declined_cnt = 0;
	this_vat->cooks_when_declined = 0;

	//  Reset the Idle timer to start again
	this_vat->filter_clk_idle_secs = 0;
}


// --------------------------------------------------------------------------------------
//  r e s e t _ a l l _ f i l t e r _ v a r s (  )
//
//  Resets all filter related variables, as appropriate for a "total initialize" operation
//  
// --------------------------------------------------------------------------------------

void reset_all_filter_vars( void )
{
  //  Left vat
  reset_filter_use( &left_vat );

  left_vat.last_filter_cdate = 0;
  left_vat.last_filter_ctime = 0;
  left_vat.filter_prompt_code = 0;
  left_vat.filter_prompt_subcode = 0;

  left_vat.fl_filter_drain_open_clk_16hz = 0;

  //  Right vat
  reset_filter_use( &right_vat );
  
  right_vat.last_filter_cdate = 0;
  right_vat.last_filter_ctime = 0;
  right_vat.filter_prompt_code = 0;
  right_vat.filter_prompt_subcode = 0;

  right_vat.fl_filter_drain_open_clk_16hz = 0;

  // Set global fl_DoNotDisturbPeriod to False.  If this feature is enabled it will 
  // quickly be established if the fryer is operating during a time when the filter
  // prompts are not allowed to be activated (during lunch rush for example).
  fl_DoNotDisturbPeriod = FALSE;
}


//---------------------------------------------------------------------------------------
//  f l _ n o t e _ f i l t e r i n g _ c o m p l e t e
//
//---------------------------------------------------------------------------------------
void fl_note_filtering_complete( vat_data_type *this_vat )
{
  //  If filtering operation was in progress, we have now seen some indication
  //  that user has resumed normal activity, so *this* filter operation is complete.
  //  (Next time we see drain open, that's the start of the *next* filter operation.)

  (*this_vat).fl_filtering_in_progress_yn = YN_NO;
  
  (*this_vat).fl_filter_drain_open_clk_16hz = 0;
}


// --------------------------------------------------------------------------------------
//  u p d a t e _ f i l t e r i n g _ n e e d e d _ s t a t u s (  )
//
// --------------------------------------------------------------------------------------

static void update_filtering_needed_status( vat_data_type *this_vat )
{
	//  OFF: If filter tracking is off (filter_cycles = 0), return "not needed"
	if ( sys3.global_filter_cycles == 0 )
	{
		this_vat->filtering_needed = FALSE;
	}

	//  Else needed if we have already reached (or exceeded) our limit
	else if ( this_vat->cooks_ended_since_filtered >= this_vat->filter_prompt_trigger )  
	{
		this_vat->filtering_needed = TRUE;
	}

	//  Else needed if we've been idle for X minutes after cooking, and have at least
	//  one non-exempt cook cycle since last filter -- even if we haven't reached limit!
	else if ( (sys3.global_filter_time > 0)       //  global_filter_time is in minutes
				&& (this_vat->filter_clk_idle_secs >= 60*sys3.global_filter_time)
				&& (this_vat->cooks_ended_since_filtered >= 1) )
	{
		this_vat->filtering_needed = TRUE;
	}

	//  Else filtering is not needed at this time
	else 
	{	
		this_vat->filtering_needed = FALSE;
	}
}

     
/*---------------------------------------------------------------------------------------
 *  c o o k _ s t a r t _ a d d _ t o _ f i l t e r _ u s e (  )
 *
 *  Called at the START of the cook cycle, for ALL cook cycles.  
 *  This routine will check whether this product counts against AIF filter cycles or not.
 *---------------------------------------------------------------------------------------*/

void cook_start_add_to_filter_use( uint8_t aif_disabled, vat_data_type *this_vat )
{
     //  N O T E : Since we have an option to disable filter lockout, the user can continue to cook
     //  indefinitely without filtering.  This means the counts can continue to accrue beyond the
     //  programmed nomber of global filter cycles.  We will limit the accumulated count to 200 cycles,
     //  and will limit the accumulated percentage (used by mixed mode) to 200%.

     //  C o o k s   S i n c e   F i l t e r
     //  Individual product "filter cycles" setting indicates whether or not this product
     //  is exempt from the filter count: if 0, this cycle does not count against filter usage;
     //  else if non-zero, count as one more cook cycle.  This lets us retain "mixed mode" filter
     //  settings if the user switches to global mode, and then back to mixed mode.
     //  NOTE: All non-zero values have the same effect: increment accumulated count by 1.

     if ( (aif_disabled == FALSE)
               && ((*this_vat).cooks_started_since_filtered < 255) )
          (*this_vat).cooks_started_since_filtered++;         //  Limit our count to 255 cycles max...
   

     //  Immediately update the filtering_needed value
     update_filtering_needed_status( this_vat );
}


/*---------------------------------------------------------------------------------------
 *  r e m o v e _ f r o m _ f i l t e r _ u s e (  )
 *
 *  This routine REMOVES the indicated filter use from the accumulators.  We add a
 *  product's filter use to the total used count at the START of a cook cycle.  If the 
 *  user then cancels that cycle early, or switches to another product while cooking,
 *  we need to remove the counts we already added.
 *---------------------------------------------------------------------------------------*/

void remove_from_filter_use( uint8_t aif_disabled, vat_data_type *this_vat )
{
     //  C o o k s   S i n c e   F i l t e r
     //  NOTE: All non-zero values have the same effect: decrement accumulated count by 1.
     if ( (aif_disabled == FALSE)
               && ((*this_vat).cooks_started_since_filtered > 0) )
          (*this_vat).cooks_started_since_filtered--;

     //  Immediately update the filter_status value
     update_filtering_needed_status( this_vat );
}


/*---------------------------------------------------------------------------------------
 *  c o o k _ e n d _ a d d _ t o _ f i l t e r _ u s e (  )
 *
 *  Called at the END of the cook cycle, for ALL cook cycles.  
 *  This routine will check whether this product counts against AIF filter cycles or not.
 *---------------------------------------------------------------------------------------*/

void cook_end_add_to_filter_use( uint8_t aif_disabled, vat_data_type *this_vat )
{
     //  This value is used to trigger AIF "Filter Now?" prompt.
     //  It is not used to determine "filtering_needed" status.
     if ( (aif_disabled == FALSE)
               && ((*this_vat).cooks_ended_since_filtered < 255) )
          (*this_vat).cooks_ended_since_filtered++;         //  Limit our count to 255 cycles max...
   
     //  Validation: can't have STOPPED more cycles than we've STARTED
     if ( (*this_vat).cooks_ended_since_filtered > (*this_vat).cooks_started_since_filtered )
          (*this_vat).cooks_ended_since_filtered = (*this_vat).cooks_started_since_filtered;
}


/*-----------------------------------------------------------------------------------------------------------
 *  c a l c _ a i f _ f i l t e r _ p r o m p t _ t r i g g e r
 *
 *---------------------------------------------------------------------------------------------------------*/

static void calc_aif_filter_prompt_trigger( vat_data_type *this_vat )
{
uint8_t  temp_byte;
uint16_t temp_word;

     //  F i l t e r   P r o m p t   T r i g g e r 
     //  Filter cycles limit starts out at sys3.filter_global_cycles.  
     //  Each time the user declines to filter, we extend the count by 1/2 the 
     //  original count, then extend by 1/4th the original count, 1/8th, etc.
     if ( (*this_vat).filter_declined_cnt == 0 )
          {
          (*this_vat).filter_prompt_trigger = sys3.global_filter_cycles;
          }
     else {
          //  Divide by 2 for each time declined:  orig 12 --> 6 --> 3 --> 1 --> 1 --> 1 etc
          if ( (*this_vat).filter_declined_cnt <= 7 )
               temp_byte = sys3.global_filter_cycles >> (*this_vat).filter_declined_cnt;
          else temp_byte = 1;
          if ( temp_byte == 0 ) temp_byte = 1;

          //  Now add that "extension" to the number of accumulated cycles we had
          //  the last time the user declined to filter (FILTER NOW? YES/NO --> "NO")
          temp_word = (*this_vat).cooks_when_declined + temp_byte;
          if ( temp_word > 255 ) temp_word = 255;

          (*this_vat).filter_prompt_trigger = temp_word;
          }
}


//---------------------------------------------------------------------------------------
//  d e c l i n e _ f i l t e r (  )
//
//---------------------------------------------------------------------------------------

void decline_filter( vat_data_type *this_vat )
{
	//  Filter Message could have been due to exceeding limit, or could have
	//  been due to being idle for X minutes even if we haven't yet exceeded limit.

	//  If we had exceeded the limit, extend the limit now...
	if ( (*this_vat).cooks_ended_since_filtered >= (*this_vat).filter_prompt_trigger )
	{
		//  Increment the "declined" count.  Note how many cycles we have accumulated right now.
		(*this_vat).filter_declined_cnt++;
		(*this_vat).cooks_when_declined = (*this_vat).cooks_ended_since_filtered;

		//  Calculate the "extended" filter allowance
		calc_aif_filter_prompt_trigger( this_vat );

		//  If filter cycles limit hits max (255) and can't go higher, we might 
		//  need to reduce accum_cycles by 1 in order to allow another cook cycle.
		if ( (*this_vat).cooks_ended_since_filtered >= (*this_vat).filter_prompt_trigger )
			(*this_vat).cooks_ended_since_filtered = (*this_vat).filter_prompt_trigger - 1;
	}

	//  Reset the Idle timer to start again from the point where user declined filter
	(*this_vat).filter_clk_idle_secs = 0;
		 
	//  Immediately update the filter_status value
	update_filtering_needed_status( this_vat );

	//  Keep stats count of number of declines
	if ( this_vat == &left_vat )
		 rt_left_vat_filter_declined_event_yn = YN_YES;
	else rt_right_vat_filter_declined_event_yn = YN_YES;
}


// --------------------------------------------------------------------------------------
//  f i l t e r _ c y c l e s _ r e m (  )        (returns value from 0 to 99)
//
//  THIS ROUTINE IS INTENDED FOR USE WITH "GLOBAL" FILTER MODE!
//   
//  This routine calculates the number of cook cycles currently remaining (before filter
//  allowance 100% used).  This is simply the current "max cycles" allowance, minus the
//  number of cycles cooked since last filter.  If filter tracking mode is not "Global",
//  or if the "Global Cycles" setting is 0, this function returns 99 cycles remaining.
// --------------------------------------------------------------------------------------

uint8_t filter_cycles_rem( vat_data_type *this_vat )
{
     //  Note: Since we have an option to disable filter lockout, the filter cycles count
     //  can accumulate well beyond the programmed global filter cycles setting.

     //  If filter tracking is off (global cycles = 0), return a large number
     if ( sys3.global_filter_cycles == 0 )
          return( 99 );

     //  Else if already reached (or exceeded) our limit, then '0' cycle are left
     else if ( (*this_vat).cooks_started_since_filtered >= (*this_vat).filter_prompt_trigger )
          return( 0 );

     //  Else calculate number of cycles left
     else return( (*this_vat).filter_prompt_trigger - (*this_vat).cooks_started_since_filtered );
}


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ f i l t e r _ n o w _ y e s _ n o _ p r o m p t
//
//  This routine activates the "Filter Now? Yes No" prompt.
//---------------------------------------------------------------------------------------
static void activate_filter_now_yes_no_prompt( vat_data_type *this_vat )
{
     tmp_info_disp_code = 0;
     (*this_vat).filter_prompt_code = fpc_ASK_FILTER_NOW;
     (*this_vat).filter_prompt_subcode = 0;
}


//---------------------------------------------------------------------------------------
// count_another_filter_operation
//---------------------------------------------------------------------------------------
     
void count_another_filter_operation( vat_data_type *this_vat )
{
  //  Count this as a filter operation.  We typically call this
  //  when we transition from the Washing state to the Filling state.
  //  (Both AutoFilters and Maintenance Filters are counted the same.)
  reset_filter_use( this_vat ); 
  if ( this_vat == &left_vat )
       rt_left_vat_filtered_event_yn = YN_YES;
  else rt_right_vat_filtered_event_yn = YN_YES;

  (*this_vat).last_filter_cdate = tod_cdate;
  (*this_vat).last_filter_ctime = tod_ctime;
                              
  (*this_vat).recovering_after_filter = TRUE;
  (*this_vat).cold_start_heatup = TRUE;
}

// NOTE:  In some parts of the code reset_filter_use is called before and
// independent of count_another_filter_operation (which might not be called depending on conditions).
// In other parts of the code count_another_filter_operation is only called (and therefore 
// reset_filter_use must be part of this routine).


/* -----------------------------------------------------------------------------------------------------
 * update_wantFilterSysCtrl_and_wantFilterPrompt()
 *
 * Evaluates filtering situation and sets vat.WantFilterSysCtrl and vat.WantFilterPrompt
 * accordingly
 * -------------------------------------------------------------------------------------------------- */
void update_wantFilterSysCtrl_and_wantFilterPrompt(vat_data_type *this_vat)
{
	// Assume we don't need the "Filter Now?" prompt.
	this_vat->wantFilterPrompt = FALSE;

	// Clean Out Mode is a special case as it gives up control during the heated or cold soak portion
	// and allows the filter system to be available to other vats.  If already doing clean-out,
	// check the specific substate to see if we need to claim filter system control or not.
	if (this_vat->oil_mgmt_mode == CLEAN_OUT)
	{
		// Control doesn't need use of filter system while cleaning vat.
		if ((this_vat->omm_state >= bo_CLEANING) && (this_vat->omm_state <= bo_ASK_VAT_EMPTY_FOR_RINSE))
		{
			this_vat->wantFilterSysCtrl = FALSE;
		}
		else
		{
			this_vat->wantFilterSysCtrl = TRUE;
		}
	}
	// Else if user has activated the filter menu or is already filtering, continually ask to use the
	// filter system.  Might not get permission if someone else is already using it but keep asking.
	else if ( (this_vat->filter_menu_code > 0) ||
					((this_vat->oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
							(this_vat->oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) )
	{
		this_vat->wantFilterSysCtrl = TRUE;
	}
	// Otherwise, see if fryer is ready to filter the vat if it needs filtered.
	// If the following conditions are met then the vat is ready to be filtered:
	// filtering is needed, fryer is on in cook mode but not cooking, vat is
	// not in a low temp condition and the do not disturb period is not active.
	else if ( (this_vat->filtering_needed) && (this_vat->fryer_on_off_mode == fm_FRYER_ON) &&
			(this_vat->fryer_mode == fm_COOK_MODE) && (this_vat->cooking_right_now == FALSE) &&
			(this_vat->low_tmp_condition == FALSE) && (fl_DoNotDisturbPeriod == FALSE) )
	{
		this_vat->wantFilterPrompt = TRUE;
		this_vat->wantFilterSysCtrl = TRUE;
	}
	else
	{
		this_vat->wantFilterSysCtrl = FALSE;
	}
}


/* -----------------------------------------------------------------------------------------------------
 * update_filterNow_prompt()
 *
 * Evaluates filtering situation and either activates or deactivates the "Filter Now?" prompt.
 * -------------------------------------------------------------------------------------------------- */
void update_filterNow_prompt(vat_data_type *this_vat)
{
	vat_data_type *other_vat;
	uint8_t otherVatFiltering;

	other_vat = (this_vat == &left_vat) ? &right_vat : &left_vat;

	// Now see if "filter now" prompt can be displayed.
	// If split vat, check other vat to make sure it is not currently being filtered.
	// Might have to have some type of time out on this condition.  What if user opened
	// drain and left it in that condition, continued to cook on the other vat and the
	// filter counts reached the trip point???

	// This vat monitors other vat in a split vat fryer in case other vat is already doing a "filter"
	// operation.  This code is not necessary unless the communications between controls fails.
	// Then this code would keep split vats from running the filter menu and prompts at the same time.
	if ( (sys1.fryer_type & ft_SPLIT_VAT)
			&& ((other_vat->filter_prompt_code != fpc_INACTIVE)
					|| (other_vat->filter_menu_code != fmc_INACTIVE)
					||	(other_vat->oil_mgmt_mode != FILTER_IDLE)) )
	{
		otherVatFiltering = TRUE;
	}
	else
	{
		otherVatFiltering = FALSE;
	}

	// If filter prompt is wanted and we have gained control of the filter system, activate the
	// prompt now.  Note: "wantFilterPrompt" will be held false if vat is turned off.
	if ( (this_vat->filter_prompt_code == fpc_INACTIVE)
			&&	(this_vat->wantFilterPrompt) && (this_vat->hasFilterSysCtrl)
			&&	(this_vat->oil_mgmt_mode == FILTER_IDLE) && (otherVatFiltering == FALSE) )
	{
		activate_filter_now_yes_no_prompt(this_vat);
	}
	// Deactivate filter prompt if fryer no longer ready to filter (off, cooking, etc.)
	else if ( (this_vat->filter_prompt_code == fpc_ASK_FILTER_NOW)
					&&	((this_vat->wantFilterPrompt == FALSE) || (this_vat->hasFilterSysCtrl == FALSE)) )
	{
		this_vat->filter_prompt_code = fpc_INACTIVE;
	}
}


// --------------------------------------------------------------------------------------
//  f l _ m o n i t o r _ f i l t e r i n g _ s t a t u s _ 1 h z
//
//
// --------------------------------------------------------------------------------------
void fl_monitor_filtering_status_1hz( void )
{
  uint8_t i;
  uint8_t j;
  uint16_t start_ctime;
  uint16_t end_ctime;


  //  This routine is always called once per second by the main loop, regardless of
  //  whether we are ON or OFF, or whether we are in Cook mode or not, and regardless
  //  of what mode Filter Tracking is set to.

#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
  // Once a second, count down the remaining time until we need to show the "open purge
  //  valve" prompt.  First check if we have filter control.  If so, don't decrement
  //  counter; instead reset it back to the full delay amount.
  //  If the time has expired, trigger the "open purge valve" message to be displayed.
  if (left_vat.wantFilterSysCtrl || right_vat.wantFilterSysCtrl)
  {
    fl_open_purge_valve_delay_time_1hz = OPEN_PURGE_VALVE_DELAY_1HZ_DEFAULT;
  }
  else if (fl_open_purge_valve_delay_time_1hz > 0)
  {
    fl_open_purge_valve_delay_time_1hz--;
  }
  // Timeout has expired.  If we still want to display the message, set the filter_prompt_code
  //  to do so for the left vat.
  else if (  (left_vat.filter_open_purge_valve_msg_status == PURGE_MSG_MOVCOM_ACKNOWLEDGED)
          && (left_vat.filter_prompt_code == fpc_INACTIVE) )
  {
    left_vat.filter_prompt_code = fpc_ASK_OPEN_PURGE_VALVE;
    left_vat.filter_prompt_subcode = 0;
  }
  // Timeout has expired.  If we still want to display the message, set the prompt_code
  //  to do so for the right vat.
  else if (  (right_vat.filter_open_purge_valve_msg_status == PURGE_MSG_MOVCOM_ACKNOWLEDGED)
          && (right_vat.filter_prompt_code == fpc_INACTIVE) )
  {
    right_vat.filter_prompt_code = fpc_ASK_OPEN_PURGE_VALVE;
    right_vat.filter_prompt_subcode = 0;
  }
#endif

    //  M o n i t o r   D r a i n   S w i t c h   ( F i l t e r   D e t e c t i o n )
    //  If we see drain open for a certain amount of time, we'll clear out the filter
    //  counts, under the presumption that the user is actually draining the oil and
    //  filtering right now.
    //
    //  We WILL demand the power switch to be in the OFF position in order for the
    //  filter usage to be reset.  If the user left the power switch on, drained
    //  the oil, closed the drain switch, and refilled with new oil, then the filter
    //  usage would not get reset.  However, if the user then turned the power switch
    //  to OFF and then back to ON, the usage *would* get reset.

    // LEFT VAT:
    // ------------------------------------
    if (left_vat.fryer_on_off_mode == fm_FRYER_ON)
    {
        // If fryer is on, check if a manual filter is in progress.
        if (left_vat.fl_filtering_in_progress_yn == YN_YES)
        {
            // If the drain is closed and the pot filled acknowledged OR
            // running filter menu driven filter...
            if ((((left_vat.input_status & fm_DRAIN_SW_IS_OPEN) == 0) &&
                 (left_vat.is_pot_filled_code == 0)) ||
                 ((left_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
                  (left_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE )))
            {
                // ... mark manual filter as complete.
                // Sets filtering in progress to no and drain open time = 0.
                fl_note_filtering_complete(&left_vat);
            }
        }
    }
    else // Fryer Off.
    {
        if (left_vat.fl_filter_drain_open_clk_16hz >= MIN_TIME_TO_DRAIN_OIL_16THS)
        {
            //  FAILSAFE: Regardless of the coordination of the "filter in progress" flag,
            //  I want to make sure we clear the filter counts if we are OFF and the drain
            //  open time > min required.  (In case of invalid values in "in prog" flag.)
            reset_filter_use( &left_vat );

            if ( left_vat.fl_filtering_in_progress_yn != YN_YES )
            {
                //  Start of a new filter operation.  Set the "in progress" flag so we
                //  only count this operation one time.  The "in progress" flag gets
                //  reset in FryrMode.C when we resume one of the power on modes for two
                //  minutes, OR if we start any cook cycle.
                left_vat.fl_filtering_in_progress_yn = YN_YES;
                count_another_filter_operation( &left_vat);
            }
        }
    }

    // RIGHT VAT:
    // ------------------------------------
    if (right_vat.fryer_on_off_mode == fm_FRYER_ON)
    {
        // If fryer is on, check if a manual filter is in progress.
        if (right_vat.fl_filtering_in_progress_yn == YN_YES)
        {
            // If the drain is closed and the pot filled acknowledged OR
            // running filter menu driven filter...
            if ((((right_vat.input_status & fm_DRAIN_SW_IS_OPEN) == 0) &&
                 (right_vat.is_pot_filled_code == 0)) ||
                 ((right_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) &&
                  (right_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE )))
            {
                // ... mark manual filter as complete.
                // Sets filtering in progress to no and drain open time = 0.
                fl_note_filtering_complete(&right_vat);
            }
        }
    }
    else // Fryer Off.
    {
        if (right_vat.fl_filter_drain_open_clk_16hz >= MIN_TIME_TO_DRAIN_OIL_16THS)
        {
            //  FAILSAFE: Regardless of the coordination of the "filter in progress" flag,
            //  I want to make sure we clear the filter counts if we are OFF and the drain
            //  open time > min required.  (In case of invalid values in "in prog" flag.)
            reset_filter_use( &right_vat );

            if ( right_vat.fl_filtering_in_progress_yn != YN_YES )
            {
                //  Start of a new filter operation.  Set the "in progress" flag so we
                //  only count this operation one time.  The "in progress" flag gets
                //  reset in FryrMode.C when we resume one of the power on modes for two
                //  minutes, OR if we start any cook cycle.
                right_vat.fl_filtering_in_progress_yn = YN_YES;
                count_another_filter_operation( &right_vat);
            }
        }
    }

  //  F i l t e r   C y c l e s   L i m i t ?
  //  Filter cycles limit starts out at sys3.global_filter_cycles.  Each time the
  //  user declines to filter, we extend the count by 1/2 the original count,
  //  then extend by 1/4th the original count, 1/8th, etc.
  calc_aif_filter_prompt_trigger( &left_vat );
  calc_aif_filter_prompt_trigger( &right_vat );

  // Check schedule to see if in do not disturb period.  
  
  //  A I F   B l o c k e d   P e r i o d s   (programmed in AIF CLOCK mode)
  //  The user can program certain periods throughout the day where Auto AIF prompts are blocked.
  //  Re-evaluate whether or not we are currently in a "blocked" time period.
  if ( tod_day_of_the_week == SATURDAY )
       i = ablk_SAT;  
  else if ( tod_day_of_the_week == SUNDAY )
       i = ablk_SUN;
  else i = ablk_M_F;       //  Else must be weekdays, Mon - Fri

  fl_DoNotDisturbPeriod = FALSE;
     
  //  Check all the time periods for the current day (if the "blocking" feature is enabled)
  if ( sys3.DoNotDisturbEnabled)
  {
    for ( j = 0; j <= ablk_MAX_PERIOD; j++ )
    {
      //  If duration > 0, check this time period.  (Duration = 0 ==> time period not used)
      if ( sys3.DoNotDisturbDuration[i][j] > 0 )
      {
        start_ctime = sys3.DoNotDisturbCTime[i][j];
        end_ctime = start_ctime + 30*sys3.DoNotDisturbDuration[i][j];      //  30 ticks per minute
          
        //  Does time period straddle midnight?
        if ( end_ctime <= 24*60*30 )
        {    //  Normal -- start to end does not straddle midnight
          if ( (tod_ctime >= start_ctime) && (tod_ctime < end_ctime) )
          {
            fl_DoNotDisturbPeriod = TRUE;
            break;
          }
        }
        //  Time period straddles midnight: end of day plus start of next
        //  Convert End-time to early morning hours of next day.
        //  i.e. "25:15"  ==> "1:15"
        else 
        {    
          end_ctime = end_ctime - 24*60*30;
          //  Now test "start-time to midnight" and "midnight to end-time"
          //  Compiler warns about (tod_ctime >= 0) since tod_ctime is a word value.
          if ( ((tod_ctime >= start_ctime) && (tod_ctime < 24*60*30)) || 
               ((tod_ctime >= 0) && (tod_ctime < end_ctime)) )
          {
            fl_DoNotDisturbPeriod = TRUE;
            break;
          }
        }
      }
    }
  }

  // ------------------  U P D A T E   F I L T E R   S T A T U S  -------------------

  //  Update the "filter_status" variable for each side once each second.
  //  Cook counts only change at start/end of cook cycles, but we also
  //  have possibility of "X minutes idle after last cook" to activate filter.

  // LEFT VAT:
  if (sys1.fryer_type & ft_SPLIT_VAT)
  {
	  // Have we exhausted our filter allowance or otherwise need to filter now?
	  update_filtering_needed_status(&left_vat);

	  // Do we need to take control (or continue control) of the filter system?
	  update_wantFilterSysCtrl_and_wantFilterPrompt(&left_vat);

	  // Should we be actively displaying the "Filter Now?" prompt right now?
	  update_filterNow_prompt(&left_vat);
  }
  else
  {
	  // For full vat fryer, keep left vat features disabled.
	  left_vat.wantFilterSysCtrl = FALSE;
	  left_vat.wantFilterPrompt = FALSE;
	  left_vat.filter_prompt_code = fpc_INACTIVE;
  }

  // RIGHT VAT:
  // Have we exhausted our filter allowance or otherwise need to filter now?
  update_filtering_needed_status( &right_vat );

  // Do we need to take control (or continue control) of the filter system?
  update_wantFilterSysCtrl_and_wantFilterPrompt( &right_vat );

  // Should we be actively displaying the "Filter Now?" prompt right now?
  update_filterNow_prompt(&right_vat);

}


//  end of file
