/* *****************************************************************************
*
*       O i l M g m t . H
*
*
*       This file contains the type definitions for the OilMgmt.C file
*
*
***************************************************************************** */

#ifndef OM_OILMGMT_H
#define OM_OILMGMT_H

//  V a r i a b l e s 
//  Most variables are vat-dependent an are declared in the vat data structures.


//  "Auto Filter: states (incl "Get Mgr" states)
enum eQUICK_FILTER_STATES
{
  qf_CHECK_DRAIN_PAN_READY = 1,
  qf_CLOSE_PURGE_VALVE,
  qf_SKIM_REMINDER_MSG,
  qf_CONFIRM_YES_NO,
  qf_PREPARE_TO_DRAIN,        //  Get MOVCom permission, see if oil in pan, etc.
  qf_DRAINING,
  qf_ASK_VAT_EMPTY,
  qf_OPEN_RETURN_VALVE,
  qf_WASHING,
  qf_FILLING,
  qf_IS_POT_FILLED,
  qf_CLOSE_RETURN_VALVE,
  qf_OPEN_PURGE_VALVE
//  qf_INITIAL_IS_POT_FILLED    // 13
};

//  "Maintenance Filter" substates
enum eMAINTENANCE_FILTER_STATES
{
	mf_CHECK_DRAIN_PAN_READY = 1,
	mf_CONFIRM_YES_NO,           // 2
	mf_CLOSE_PURGE_VALVE,
	mf_PREPARE_TO_DRAIN,         //  Get MOVCom permission, see if oil in pan, etc.
	mf_DRAINING,
	mf_ASK_VAT_EMPTY,
	mf_ASK_SCRUB_COMPLETE,
	mf_OPEN_RETURN_VALVE,
	mf_WASHING,
	mf_RINSING,
	mf_ASK_RINSE_AGAIN,
	mf_ASK_POLISH,
	mf_POLISHING,
	mf_POLISH_DONE,
	mf_FILLING,
	mf_IS_POT_FILLED,
	mf_CLOSE_RETURN_VALVE,
	mf_OPEN_PURGE_VALVE
};

enum eRINSE_SUBSTATES
{
  mf_rns_INIT = 0,
  mf_rns_FILLING,
  mf_rns_IS_POT_FULL,
  mf_rns_CLOSE_RETURN_VALVE,
  mf_rns_DRAINING,
  NUM_RINSE_SUBSTATES
};

//  "Fill Pot from Pan" substates
enum eFILL_FROM_PAN_SUBSTATES
{
  fill_PREPARE_TO_FILL = 1,      // Need permission to use filter system.
  fill_ASK_FILL_POT_YES_OR_NO,  // 2
  fill_CLOSE_PURGE_VALVE,
  fill_OPEN_RETURN_VALVE,
  fill_FILLING,
  fill_IS_POT_FILLED,
  fill_CLOSE_RETURN_VALVE,
  fill_OPEN_PURGE_VALVE
};


// User Polish (Polish Timer)
#define up_POLISHING_1       			 1
#define up_POLISH_DONE       			 2
#define up_EXIT_USR_POLISH   			 3


//  "Dispose" substates
#define dsp_CONFIRM_YES_NO            1
#define dsp_ASK_SHUTTLE_IN_PLACE      2
#define dsp_PROMPT_INSERT_SHUTTLE     3
#define dsp_DISPOSING                 4
#define dsp_ASK_VAT_EMPTY             5
#define dsp_ASK_CLEAN_COMPLETE        6
//      #define dsp_BULK_ADD_OIL             x
#define dsp_MANUAL_ADD_OIL            7
#define dsp_ASK_VAT_FULL              8
#define dsp_KEEP_OFF_UNTIL_FILLED     9


//  "Deep Clean" water clean-out substates
#define bo_ASK_OIL_REMOVED_YES_NO     1

#define bo_CONFIRM_DISPOSE_YES_NO     2

#define bo_PREPARE_TO_DRAIN           3    //  Get permission to use filter system,
                                           //  see if we think there is oil in pan, etc.
#define bo_ASK_SHUTTLE_IN_PLACE       4
#define bo_PROMPT_INSERT_SHUTTLE      5
#define bo_DISPOSING                  6
#define bo_ASK_VAT_EMPTY              7

#define bo_ASK_SOLUTION_ADDED_YES_NO  8
#define bo_ASK_START_CLEAN_YES_NO     9
#define bo_CLEANING                  10
#define bo_CLEANING_ASK_QUIT_YES_NO  11
#define bo_CLEAN_DONE                12

#define bo_PROMPT_REMOVE_SOLUTION    13
#define bo_ASK_VAT_EMPTY_FOR_RINSE   14
#define bo_ASK_SCRUB_COMPLETE        15

// If comm. error detected on transition from bo_ASK_SCRUB_COMPLETE to bo_WAIT_FOR_PERMISSION
// then do this step.  Display comm. error message for x seconds then move on to
// bo_WAIT_FOR_PERMISSION.
#define bo_SHOW_COM_ERROR            16

#define bo_WAIT_FOR_PERMISSION       17  // If dispose skipped, request use of filter system.
#define bo_ASK_DRAIN_PAN_READY       18

#define bo_RINSE                     19
#define bo_ASK_RINSE_COMPLETE        20

#define bo_ASK_VAT_DRY_YES_NO        21
#define bo_EXIT_CLEAN_OUT            22


//  "Drain to Pan" substates
#define dtp_ASK_DRAIN_YES_NO          1
#define dtp_CHECK_DRAIN_PAN_READY     2
#define dtp_ASK_OPEN_DRAIN            3
#define dtp_DRAINING                  4
#define dtp_ASK_VAT_EMPTY_YES_NO      5
#define dtp_CLOSE_DRAIN               6


                            
//  R o u t i n e s  -- Function Prototypes

/*-----------------------------------------------------------------------------
*  o m _ r e s e t _ a l l _ o i l _ m g m t _ s t a t e s
*
*  Resets the oil_mgmt_modes, omm_states, Filter Menu Code, etc.  
*  Its appropriate to call this routine from "Init" rtns (Tech, Mfg, SpProg)
*-----------------------------------------------------------------------------*/

void om_reset_all_oil_mgmt_states( void );


//---------------------------------------------------------------------------------------
//  a c t i v a t e _ f i l t e r _ m e n u
//
//---------------------------------------------------------------------------------------
void activate_filter_menu( vat_data_type *this_vat );

void do_filter_menu_user_io( vat_data_type *this_vat );

//---------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ o i l _ m g m t _ s y s
//---------------------------------------------------------------------------------------
void pu_init0_oil_mgmt_sys( void );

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

void om_set_oil_mgmt_mode( vat_data_type *this_vat, uint8_t new_oil_mgmt_mode );


//---------------------------------------------------------------------------------------
//  d o _ o i l _ m g m t _ u s e r _ i o
//
//  This routine provides the user interface routines when vat.filter_disp_active = TRUE.
//  At this point, this control has permission to filter, and is in the process of doing
//  so, guiding the user through the various filtering steps.
//---------------------------------------------------------------------------------------
void do_oil_mgmt_user_io( vat_data_type *this_vat );


//---------------------------------------------------------------------------------------
//  c h e c k _ p u r g e _ v a l v e _ a l r e a d y _ c l o s e d
//
//  This routine checks to see if any vat's filter operation has prompted the user to
//  close the purge valve.  If so, we'll skip to the next step in the filter process.
//  If not, we'll set a flag indicating that this vat is requesting the user to close the
//  purge valve.
//---------------------------------------------------------------------------------------
void check_purge_valve_already_closed(vat_data_type * vat, uint8_t next_state);

#endif // OM_OILMGMT_H

/*  end of file  */
