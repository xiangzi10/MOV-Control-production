/* *********************************************************************** */
/*                                                                         */
/*                          F r y r M o d e . C                            */
/*                                                                         */
/*  This file supplies the Fryer Mode state routines and definitions,      */
/* *********************************************************************** */

#define  FILE_FryrMode_C



#include "MyDefs.h"

#include "FryrMode.h"

#include "SysParms.h"    /*  System configuration settings  */

#include "Products.h"    /*  Product database definitions  */

#include "Errors.h"      /*  Product database definitions  */


#include "Analog.h"      /*  Current temperatures -- monitor "ready" status  */

#include "om_OilMgmt.h"

#include "OutpCtrl.h"    /*  Heat output control  */

#include "om_OilMgmt.h"

#include "HeatCtrl.h"    /*  Heat output control  */

#include "SpkrCtrl.h"    /*  Some modes generate sound on transitions  */

#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */

#include "Stats.h"       /*  RAM fade counts, etc.  */

#include "CookMode.h"    /*  Cook mode routines (timing cook cycles, etc.)  */

#include "Filter.h"      /*  Filter status and tracking variables...  */


/*  E X T E R N A L   V A R I A B L E S  */


/*  E X T E R N A L   R O U T I N E S   */




/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

extern const song_type  exit_melt_song[];
extern const song_type  standby_idle_entry_song[];	// IDLE ADDED: 1/14/2013 JLD
extern const song_type  standby_idle_exit_song[];    // IDLE ADDED: 1/14/2013 JLD     

extern const song_type  medium_beep_song[];
extern const song_type  long_beep_song[];
// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */






/*   V A R I A B L E   D E C L A R A T I O N S    */

//  F r y e r   S t a t u s :  

//  Split Vat fryer has two vats: left and right.
//  Full Vat fryer uses only the right_vat inputs, outputs, and data structure.
vat_data_type left_vat __attribute__((section(".battBup_noinit")));
vat_data_type right_vat __attribute__((section(".battBup_noinit")));

//  We have four cook timers altogether, grouped in pair.  Whether or not the
//  fryer is a split vat, the left two timers are grouped together, and the
//  right two timers are grouped together.  For the most part, this logical
//  grouping only affects operation while in "dedicated" mode, where both timers
//  in a group are assigned the same pre-selected product.
cook_group_type left_side __attribute__((section(".battBup_noinit")));
cook_group_type right_side __attribute__((section(".battBup_noinit")));




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = dataseg( FryrMode_NVRam )
/*  Note: only some of these variables really need to be in NonVolatile RAM...  */


// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */





/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( FryrMode_Code )

// #pragma function=banked



/*---------------------------------------------------------------------------------------
*  p u _ i n i t 2 _ f r y e r _ m o d e _ c t r l (called after interrupts are enabled)
*
*  This routine performs power-up initialization of the fryer mode status and control
*  system (both vats, both sets of timers, etc.)
*--------------------------------------------------------------------------------------*/
void pu_init2_fryer_mode_ctrl( void )

     {
     //  This "init" routine is called right at power-up, before interrupts are enabled
     //  and before the Main Loop is running. 

     //  Reset the fryer mode clock -- always reset at pwr up even if resuming same mode
     left_vat.fryer_mode_clk_16hz = 0;
     right_vat.fryer_mode_clk_16hz = 0;

     //  R e s u m e   t h r o u g h   P w r   L o s s ?
     //  If fryer_mode is invalid, reset to "init".  
     if ( left_vat.fryer_mode > fm_MAX_FRYER_MODE )  
          {
          left_vat.fryer_mode = fm_INIT_GO_MELT;
          //  Tally another cook ram fade
          rt_cook_ram_fade_cnt = 1;
          }

     if ( right_vat.fryer_mode > fm_MAX_FRYER_MODE )  
          {
          right_vat.fryer_mode = fm_INIT_GO_MELT;
          //  Tally another cook ram fade
          rt_cook_ram_fade_cnt = 1;
          }

     //show filter buttons not activated....
     left_vat.filter_btn_activated = FALSE;
     right_vat.filter_btn_activated = FALSE;
     

     //  Make sure the urgent flag is reset at the start
     left_vat.fryer_mode_urgent_flag = FALSE;
     right_vat.fryer_mode_urgent_flag = FALSE;
     left_vat.fake_pwr_up_intro_code = 0;
     right_vat.fake_pwr_up_intro_code = 0;
     
     //  Initialize all the cook mode stuff... Validation of cook products, etc.
     //  This will NOT necessarily reset timers, etc, -- just validate what's there.
     pu_init2_validate_cook_state_ctrl( );
     
     //  Note: We will NORMALLY resume whatever mode we had at power-down -- unless
     //  invalid -- until we prepare to exit "pwr-up intro" mode.  By that time, we
     //  should have a good, reliable temperature reading, and can decide if we need
     //  to go to force melt mode, etc.
     
     }


//---------------------------------------------------------------------------------------
//  r e s u m e _ o r _ r e s e t _ f r y e r _ m o d e
//
//  As part of the normal power-up sequence, this routine decides whether or not to
//  resume the current fryer mode (ie resume cooking after a power loss?) or to reset
//  back to melt mode, etc.  This routine is called after the normal pwr_up_delay
//  expires, which is typically 4 seconds after power up.  By this time, we should have
//  a stable, useable temperature probe input (typically available 2 sec after pwr up).
//---------------------------------------------------------------------------------------

void resume_or_reset_fryer_mode( vat_data_type *this_vat )

     {
     //  This routine called about 4 seconds after a "real" power up (hard pwr up, or soft).
     //  Temp probe reading should be valid and stable by 2 seconds after power up.

     //  Also, this routine called on Soft power up, and called after filtering,
     //  to determine whether we need to start out in Melt, or can resume Cook.

     //  C l e a n - o u t   M o d e ?
     if ( ((*this_vat).fryer_mode == fm_CLEAN_OUT_MODE) && ((*this_vat).oil_mgmt_mode == CLEAN_OUT) )
          {
          //  Stay in clean-out
          }

     //  " W a r m "   p o w e r   u p : 
     //  If we were in COOK or IDLE mode, this might be a restart after filtering...
     //  We want to avoid dropping back to MELT mode after filtering.
     else if ( ((*this_vat).oil_tmp_f >= WARM_RESTART_TMP_F) && ((*this_vat).oil_tmp_status == AINP_NORMAL) )
          {
          //  If we were previously in COOK mode and power up "warm", resume previous mode
          if ( ((*this_vat).fryer_mode == fm_COOK_MODE) || ((*this_vat).fryer_mode == fm_IDLE_MODE) )
               {
               //  resume same fryer_mode (Cook or Idle) -- don't even reset "submode"
               }
          //  Else previously in Melt?  Even on Warm restart, force back to Melt.
          else {
               //  Force a fresh start -- go to MELT 
               (*this_vat).fryer_mode = fm_INIT_GO_MELT;
               (*this_vat).fryer_submode = 0;
               }

          //  NOTE: We don't clear the cold start heatup flag here!  If we were doing a
          //  cold start, then lost pwr and came back, we are still doing a cold-start.
          //  Once set, cold-start stays set until we hit setpt-5.
          }
     
     //  E l s e   " C o l d "   p o w e r   u p :
     //  If less than 185, *always* force back to Melt mode (whether Cook, Idle, Filter, etc.)
     else {
          //  Force a fresh start -- init will activate Melt mode.
          (*this_vat).fryer_mode = fm_INIT_GO_MELT;
          (*this_vat).fryer_submode = 0;
          //  Note that we are doing a cold-start here.
          (*this_vat).cold_start_heatup = TRUE;
          }
     }



/*-----------------------------------------------------------------------------
*  d o _ m e l t _ m o d e _ c t r l
*
*-----------------------------------------------------------------------------*/
#define  MELT_EXIT_SATISFIED_16THS  64

static void do_melt_mode_ctrl( vat_data_type *this_vat )
     {
     
     /*  I n i t ?   */
     /*  See if we just arrived at this state  */
     if ( this_vat->fryer_submode == 0 )
          {
          /*  Clear out the transition request flag  */
          this_vat->user_req_fryer_mode = 0;
          /*  Reset the clock we use to monitor exit criteria  */
          this_vat->fryer_mode_clk_16hz = 0;
          /*  Move on past the init step  */
          this_vat->fryer_submode++;
          }

     /*  S t a t e   T r a n s i t i o n ?   */
     /*  Now check to see if we need to transition to another state.    */

     //  If we see CLEAN-OUT filter-state activated, then time to go to Clean-Out mode
     if ( (*this_vat).oil_mgmt_mode == CLEAN_OUT )
          {
          //  Force a fresh start -- go to MELT 
          (*this_vat).fryer_mode = fm_CLEAN_OUT_MODE;
          (*this_vat).fryer_submode = 0;
          }
     else if ( this_vat->user_req_fryer_mode == fm_COOK_MODE )
          {
          /*  User requested transition:  Melt --> Cook  */
          this_vat->fryer_mode = fm_COOK_MODE;
          this_vat->fryer_submode = 0;
          (*this_vat).cold_start_heatup = TRUE;
          }
     else this_vat->user_req_fryer_mode = 0;    /*  Else any other request is invalid...  */
          
     /*  A u t o   T r a n s i t i o n   o u t   o f   M e l t ?   */
     /*  If ANY of our criteria fail, reset the upcount clock to 0.           */
     /*  The clock will be allowed to count up only if all criteria are met.  */
     if ( (this_vat->oil_tmp_status != AINP_NORMAL) || ((*this_vat).sys_err_code != 0) )
          {
          /*  We have a problem! Melt auto-exit criteria NOT satisfied!
           *  Keep the "satisfied for X seconds" clock forced to 0.  */
          this_vat->fryer_mode_clk_16hz = 0;
          }
     else if ( ((sys2.melt_cycle_option == MCO_LIQUID) && (this_vat->oil_tmp_f < melt_liquid_exit_tmp_f))
               || ((sys2.melt_cycle_option != MCO_LIQUID) && (this_vat->oil_tmp_f < melt_solid_exit_tmp_f)) )
          {
          /*  Melt auto-exit criteria NOT satisfied!     */
          /*  Reset the "satisfied for X seconds" clock. */
          this_vat->fryer_mode_clk_16hz = 0;
          }

     //  Has our auto-exit condition been satisfied for the required period?
     //  (Don't auto-exit Melt to Cook if the vat is presently turned off)
     if ( (this_vat->fryer_mode_clk_16hz >= MELT_EXIT_SATISFIED_16THS)
                && ((*this_vat).fryer_on_off_mode == fm_FRYER_ON) )
          {
          //  Time to auto-exit to cook mode! 
          this_vat->fryer_mode = fm_COOK_MODE;
          this_vat->fryer_submode = 0;
          (*this_vat).cold_start_heatup = TRUE;
          //  Sound the "Exit Melt" song...
          start_song( exit_melt_song );
          }
     

     /*  C o n t r o l   O u t p u t s  */     
     /*  If we are staying here, take care of outputs: melt mode heating.  */
     /*  (If we have just decided to transition to another mode, don't     */
     /*   bother with outputs here -- next mode will take care of them.)   */
     if ( this_vat->fryer_mode == fm_MELT_MODE )
          {
          /*  Staying here in "Melt" mode -- do normal melt mode heating  */
          if ( (*this_vat).fryer_on_off_mode == fm_FRYER_OFF )
               (*this_vat).req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;

          else if ( sys2.melt_cycle_option == MCO_LIQUID )
               (*this_vat).req_oil_tmp_setpt_f = melt_liquid_exit_tmp_f;

          else (*this_vat).req_oil_tmp_setpt_f = melt_solid_exit_tmp_f;
          (*this_vat).req_pc_factor = sys2.hc_not_cooking_pc_factor;
          }

     }


/*-----------------------------------------------------------------------------
*  d o _ c o o k _ m o d e _ c t r l
*
*-----------------------------------------------------------------------------*/

static void do_cook_mode_ctrl( vat_data_type *this_vat )
     {
     //  I n i t ?
     //  See if we just arrived at this state
     if ( this_vat->fryer_submode == 0 )
          {
          //  Clear out the transition request flag
          this_vat->user_req_fryer_mode = 0;
          //  Make sure we start with nothing cooking, but keep hold timers if possible
          //  (This will preserve hold timers through a Filter Lockout or Idle mode, etc.)
          if ( (this_vat == &left_vat) || !(sys1.fryer_type & ft_SPLIT_VAT) )
               reset_cook_state_ctrl( &left_side, KEEP_Q_TMRS );
          if ( this_vat == &right_vat )
               reset_cook_state_ctrl( &right_side, KEEP_Q_TMRS );
          
          //  Reset the auto-idle clock!
          (*this_vat).cook_idle_secs = 0;

          //  Reset the "seconds since ok to cook" clock.
          //  (This has to do with letting user start a cook cycle during a LOW TEMP condition
          //   if we just recently transitioned into the Low Temp condition...)
          (*this_vat).secs_since_ok_to_cook = 0xFF;

          //  Move on past the init step
          this_vat->fryer_submode++;
          }


     //  C o o k i n g   R o u t i n e s 
     //  If Split Vat mode, each vat gets one group of cook timers.
     //  If Full Vat mode, right vat get BOTH groups of cook timers.
     if ( sys1.fryer_type & ft_SPLIT_VAT )
          {
          if ( this_vat == &left_vat )
               do_split_vat_cook_state_ctrl( &left_side );
          else do_split_vat_cook_state_ctrl( &right_side );
          }
     else {
          //  For full vat fryer, Right vat gets both left and right timers.
          do_full_vat_cook_state_ctrl();
          }

     //  A u t o   I d l e   C l o c k
     //  If we are currently cooking, or currently "not ready", keep the auto-idle clock RESET.
     //  Clock is allowed to count up only when the fryer is effectively "ready but idle" -- not in use.
     //  (Also, hold clk at 0:00 while vat is OFF -- no AutoIdle transition while off, etc.)
     //  Note: other activities in user-io routines can ALSO reset the auto-idle clock back to 00:00.
     if ( ((*this_vat).cooking_right_now == TRUE) || ((*this_vat).ready_status_code != RSC_READY) 
                          || ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF) )
          (*this_vat).cook_idle_secs = 0;    //  Used for AutoIdle and for Filter Clock features

     //  S t a t e   T r a n s i t i o n ?  Check to see if we need to transition to another state.
     //  If we see CLEAN-OUT filter-state activated, then time to go to Clean-Out mode
     if ( (*this_vat).oil_mgmt_mode == CLEAN_OUT )
          {
          //  Force a fresh start -- go to MELT 
          (*this_vat).fryer_mode = fm_CLEAN_OUT_MODE;
          (*this_vat).fryer_submode = 0;
          }

	  //  Else request to go to Idle Mode?  Or Auto-Idle activation?
     else if ( (sys2.misc_options & misc_IDLE_MODE_ENABLED) && ((*this_vat).cooking_cnt == 0) )
     {
          if ( ((*this_vat).user_req_fryer_mode == fm_IDLE_MODE)
              || ((sys3.auto_idle_minutes > 0)
                       && ((*this_vat).cook_idle_secs >= 60*sys3.auto_idle_minutes)) )
          {
               //  User requested transition:  Cook --> Idle
               this_vat->fryer_mode = fm_IDLE_MODE;
               this_vat->fryer_submode = 0;
          }
     }
	  
     this_vat->user_req_fryer_mode = 0;    //  else any manual request is invalid...

     }


/*-----------------------------------------------------------------------------
*  d o _ i d l e _ m o d e _ c t r l
*
*-----------------------------------------------------------------------------*/

static void do_idle_mode_ctrl( vat_data_type *this_vat )
{
     //  I n i t ?
     //  See if we just arrived at this state
     if ( this_vat->fryer_submode == 0 )
     {
          //  Clear out the transition request flag 
          this_vat->user_req_fryer_mode = 0;
          //  Reset the clock we use to monitor exit criteria
          this_vat->fryer_mode_clk_16hz = 0;
          //  Play the "Idle Entry" song
          start_song( standby_idle_entry_song );
          //  Move on past the init step
          this_vat->fryer_submode++;
     }

     //  If we see CLEAN-OUT filter-state activated, then time to go to Clean-Out mode
     if ( (*this_vat).oil_mgmt_mode == CLEAN_OUT )
     {
          (*this_vat).fryer_mode = fm_CLEAN_OUT_MODE;
          (*this_vat).fryer_submode = 0;
     }
     //  Else request to return to Cook Mode?
     else if ( (this_vat->user_req_fryer_mode == fm_COOK_MODE) 
               || !(sys2.misc_options & misc_IDLE_MODE_ENABLED) )
     {
          //  User requested transition:  Melt --> Cook
          this_vat->fryer_mode = fm_COOK_MODE;
          this_vat->fryer_submode = 0;
          //  Play the "Idle Exit" song
          start_song( standby_idle_exit_song );
     }
     else this_vat->user_req_fryer_mode = 0;    //  Else any other request is invalid...

     //  C o n t r o l   O u t p u t s
     //  If we are staying here, take care of outputs...
     if ( this_vat->fryer_mode == fm_IDLE_MODE )
     {
          //  Staying here in "Idle" mode -- do normal idle mode heating
          if ( (*this_vat).fryer_on_off_mode == fm_FRYER_OFF )
          {
               (*this_vat).req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
          }
          else 
          {
             (*this_vat).req_oil_tmp_setpt_f = sys3.idle_tmp_setpt_f;
          }

          (*this_vat).req_pc_factor = 0;     //  Thermostatic heating
          (*this_vat).hc_load_anticip_heat_required = 0;

          //  Keep the cook-idle clock held at 0, so when we do
          //  return to cook mode we don't immediately go back to Idle
          (*this_vat).cook_idle_secs = 0;
     }
}


/*-----------------------------------------------------------------------------
*  d o _ c l e a n _ o u t _ m o d e _ c t r l
*
*-----------------------------------------------------------------------------*/

static void do_clean_out_mode_ctrl( vat_data_type *this_vat )
     {
     
     //  I n i t ?
     //  See if we just arrived at this state
     if ( this_vat->fryer_submode == 0 )
          {
          //  Clear out the transition request flag 
          this_vat->user_req_fryer_mode = 0;
          //  Reset the clock we use to monitor exit criteria
          this_vat->fryer_mode_clk_16hz = 0;
          //  Move on past the init step
          this_vat->fryer_submode++;
          }

     //  If we leave CLEAN-OUT filter-state, then time to leave this fryer mode
     if ( (*this_vat).oil_mgmt_mode != CLEAN_OUT )
          {
          //  Force a fresh start -- go to MELT 
          (*this_vat).fryer_mode = fm_INIT_GO_MELT;
          (*this_vat).fryer_submode = 0;
          }

     else {
          //  C o n t r o l   O u t p u t s
          //  If we are actually in the CLEANING or CLEANING_ASK_QUIT_YES_NO states,
          //  we'll ask for the heat to be on.  All other states keep heat off.
          if ( ((*this_vat).omm_state == bo_CLEANING) 
                    || ((*this_vat).omm_state == bo_CLEANING_ASK_QUIT_YES_NO) )
               (*this_vat).req_oil_tmp_setpt_f = sys2.deep_clean_setpt_tmp_f;
          else (*this_vat).req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
          }
     }





/*-----------------------------------------------------------------------------
*  d o _ f r y e r _ m o d e _ c t r l
*
*  This routine performs all "fryer mode" control operations, including
*  managing the fryer_mode state machine and performing all state transitions.
*
*  This routine should be called every time through the main loop, whether
*  the fryer vat is currently On or Off, but the actual state machine functions
*  are performed only when the fryer is On.
*
*-----------------------------------------------------------------------------*/

void do_fryer_mode_ctrl( vat_data_type *this_vat )
     {
     /*  " u r g e n t "   f l a g :    */
     /*  Reset the "urgent condition" flag to FALSE each time here.   */
     /*  If the currently active cook state has something urgent to   */
     /*  report -- like an alarm or eoc -- then the active cook state */
     /*  routine will set the "urgent" flag true, and the main loop   */
     /*  user-io arbitrator will override program/tech/config modes.  */
     (*this_vat).fryer_mode_urgent_flag = FALSE;

     //  Have pwr up display override prog modes, etc.
     if ( ((*this_vat).fake_pwr_up_intro_code > 0) 
                    && ((*this_vat).fryer_on_off_mode == fm_FRYER_ON)
                    && ((*this_vat).oil_mgmt_mode == FILTER_IDLE) )
          {
          (*this_vat).fryer_mode_urgent_flag = TRUE;
          }

     //  The FRYER_MODE Control is implemented as a State Machine. 
     //
     //  The "submode" indicates where we are within the current state.   
     //  "submode = 0" ==> just got to this state -- need to initialize.
     //
     //  The switch statement here will execute the code for the current control state.  If we exit the
     //  bottom of the switch and find "submode = 0", then we know we *just now* transitioned to a new state,
     //  so we will immediately go back to the top of the switch and execute the code for the new state (which
     //  will initialize and then set submode = 1).
     //
     //  Each of the cases below will set/clr the outputs ONLY if we are staying in the current state.  If a 
     //  transition to a different state is triggered, the current state won't mess with the outputs, but will
     //  defer that responsibility to the new state's case, which is called up immediately by returning to the
     //  top of the switch with fryer_mode set to the new value. 
     //
     //  We repeat the switch if submode = 0 at the bottom as follows:
     //     do switch
     //         {
     //         ...
     //         }
     //       while (submode == 0); 
     //
     //  This causes us to execute the switch at least once each time we call this routine, and to repeat it
     //  if submode = 0 at the bottom of the switch -- ie if we just did a state transition. 


     //  F r y e r   M o d e   S t a t e   M a c h i n e

     //  N O T E :  The Main Loop does not begin calling this routine until after a pwr-up delay has expired.
     //  By the time this routine is called we can expect tmp probe readings to be available, etc.


     do switch ( this_vat->fryer_mode )
          {
          //  -----  I N I T :  -----
          case fm_INIT_GO_MELT:
               this_vat->user_req_fryer_mode = 0;

               this_vat->fryer_mode = fm_MELT_MODE;
               this_vat->fryer_submode = 0;
               break;

          //  -----  M E L T   M O D E  -----
          //  Melting solid shortening, or gentle cold-start heatup
          case fm_MELT_MODE:
               do_melt_mode_ctrl( this_vat );
               break;

          //  -----  C O O K   M O D E  ----- 
          //  Might not be actually cooking at this instant, 
          //  but this is the mode we need to be in to cook. 
          case fm_COOK_MODE:
               do_cook_mode_ctrl( this_vat );
               break;

          //  -----  I D L E   M O D E  ----- 
          //  Might not be actually cooking at this instant, 
          //  but this is the mode we need to be in to cook. 
          case fm_IDLE_MODE:
               do_idle_mode_ctrl( this_vat );
               break;					

          // -----   C L E A N   O U T   M O D E  ----- 
          case fm_CLEAN_OUT_MODE:
               do_clean_out_mode_ctrl( this_vat );
               break;

          // -----  I N V A L I D ? ? ?  -----
          default:
               this_vat->fryer_mode = fm_INIT_GO_MELT;
               this_vat->fryer_submode = 0;

          }  /* end of switch */

         
       while ( this_vat->fryer_submode == 0 );
           
          /* NOTE: "do switch {... } while (substate == 0)" will cause us  */
          /*        to immediately go back and repeat the switch if we     */
          /*        just transitioned to a new state and set substate = 0. */
                             
     }



/*---------------------------------------------------------------------------------------
*  f m _ k e e p _ l e f t _ v a t _ d i s a b l e d
*
*  When operating in Full Vat mode, we keep use the resources of the right vat.
*  This routine assures that the left-side vat cannot have a phantom EOC or ALARM,
*  etc., that might affect display operation on the right side.  (We generally avoid
*  blinking or alternating displays on one side if the "other" side presently has
*  an Alarm or EOC.)
*--------------------------------------------------------------------------------------*/

void fm_keep_left_vat_disabled( void )
     {
     left_vat.fake_pwr_up_intro_code = FALSE;

     //  Specifically keep left vat in OFF mode
     left_vat.fryer_on_off_mode = fm_FRYER_OFF;
     left_vat.fryer_mode = fm_INIT_GO_MELT;

     //  These are critical in letting right side filter:
     left_vat.oil_mgmt_mode = FILTER_IDLE;
     left_vat.oil_mgmt_mode_copy = FILTER_IDLE;
     left_vat.oil_mgmt_mode_complement = ~FILTER_IDLE;
     left_vat.filter_menu_code = fmc_INACTIVE;

     left_vat.filtering_needed = FALSE; 

     left_vat.fryer_mode_urgent_flag = FALSE;

     left_vat.cooking_right_now = FALSE;

     left_vat.outp_ctrl_data = 0;
     left_vat.req_heat_system_enable = FALSE;
     left_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
     left_vat.recovering_after_filter = FALSE;

     left_vat.sys_err_code = 0;
     left_vat.is_pot_filled_code = ipf_NEED_CONFIRMATION;
     }








/*  end of file  */


