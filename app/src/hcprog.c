/* *********************************************************************** */
/*                                                                         */
/*                            H C P r o g . C                              */
/*                                                                         */
/*  H e a t   C o n t r o l  P r o g r a m m i n g                         */
/*  This file provides programming of the Proportional Control parameters. */
/* *********************************************************************** */

#define  FILE_HcProg_c

#include "MyDefs.h"

#include "CookMode.h"
#include "DataEntr.h"    /*  Data entry routines...  */
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "Display.h"
#include "FryrMode.h"
#include "HeatCtrl.h"    /*  Need definitions for MIN, MAX limits on PC settings  */
#include "KeyInp.h"
#include "Misc.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */
#include "Products.h"    /*  Product record definitions -- for total init  */
#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "Put.h"
#include "SpkrCtrl.h"
#include "Stats.h"       /*  user init count  */
#include "SysParms.h"    /*  System settings  */


/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

/*   S o n g s    */
extern const song_type  general_exit_song[];
extern const song_type  menu_exit_song[];
extern const song_type  auto_exit_warning_song[];

/*   T e x t   */

/*   M e s s a g e s   */

extern const char hc_prog_mode_intro_msg[];

extern const char hc_not_cooking_pc_factor_msg[];
extern const char hc_not_cooking_rise_adj_msg[];
extern const char hc_at_setpt_pcnt_msg[];
extern const char hc_not_cooking_cycle_time_msg[];
extern const char hc_cooking_cycle_time_msg[];

extern const char hc_energy_save_enabled_msg[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */








/*   V A R I A B L E   D E C L A R A T I O N S    */





/* -------------------  " L o c a l "   V a r i a b l e s  -------------------- */
/* These variables are declared static to hide them from other routines,    */
/* and to let us use simple names without fear of conflict from other routines. */


/*  p r o g _ t r a v e l _ c o d e :
*  When the current step is done, handler assigns a value to "travel_code" to indicate where we need to go next 
*  (fwd, backward, etc.).  The "dispatcher" code can then analyze the travel code and set the new "prog_step"
*  value appropriately.  Note that "stepping forward", for example, doesn't necessarily mean simply increment the
*  prog_step variable from i to i+1:  if doing multiple interval product programming, we might be stepping from the
*  last parameter on the current interval to the first parameter of the next interval, which could mean changing
*  prog_step from 7 back to 4, while incrementing the interval number.
*
*  For example, if the user has programmed the time setting, and then presses the BACK button, the step handler will
*  set prog_substep = THIS_STEP_DONE, and will set travel_code = STEP_BACK.  The dispatcher code at the bottom of the
*  do_prog_user_io routine will then decide what the "previous" step is and set the prog_step appropriately:
*  if we are on a single-interval product, then the step before "time" is probably the "enter product name" step.  
*  However, if we are on the "time" setting of intvl #2 (mult. intvl prod), then the previous step is probably to 
*  circle back around to the LAST step of intvl #1.  */

/* ................  d e f i n e d   i n   p r o g . h  ................
     uint8_t  prog_travel_code;   

     #define  STEP_FWD        1         / *  Advance to the "next" step  * /
     #define  STEP_BACK       2         / *  Backup to the "previous" step * /
   ................................................................... */





/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */

#define HC_PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT






/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( HcProg_Code )

// #pragma function=banked



/*-----------------------------------------------------------------------------
*  d o _ h c _ p r o g _ m o d e _ u s e r _ i o
*
*  This routine provides PC Heat Control Programming (Configuration) mode.
*-----------------------------------------------------------------------------*/

void do_hc_prog_mode_user_io( void )
     {
     uint8_t  temp_byte;

	  /*  I n i t ?  */
     if ( prog_step == 0 ) 
          {
          /*  Move on to the first step (password)  */
          prog_step = 1;
          prog_substep = 0;
          }


     /*  A u t o - E x i t ?
      *  We will automatically exit from Special Program mode if no key activity is observed for N seconds
      *  (typ. 2 minutes).  We'll give a few warning beeps as the timeout limit nears.  If we haven't had
      *  any keys for N seconds, this routine will call for exit by setting prog_step = EXIT_PROG_MODE.   */
     check_prog_auto_exit();

     /*  M a n u a l   E x i t ?
      *  User can manually exit from any of the programming steps by pressing and HOLDING the PROG button.
      *  To save code, the Main Loop will call the "monitor_prog_p_h_function()" routine anytime the
      *  a "prog_p_h_code" function has been activated.  If the user holds PROG long enough, the 
      *  "monitor_prog_p_h_function()" routine will call for exit by setting prog_step = EXIT_PROG_MODE.  */

     /*  if ( prog_p_h_code != 0) monitor_prog_p_h_function();  <<< called in Main to avoid duplicate code  */

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();


     /* ---------- N o r m a l   H C   P r o g   D i s p l a y ---------- */
     /*  First of all, set the "logical step id number" for user display.        */
     /*  For example, the first real parameter step below is on prog_step == 2,  */
     /*  but the user needs to see this as "SP-1", so we'll set prog_id_num = 1. */ 
     /*  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)  */
     prog_id_num = prog_step - 1;       /*  prog step 2  ==>  id num 1, etc.  */

     /*  Now call the user-io handler for the current step...  */
     switch ( prog_step )
          {

          /* ------ I N T R O D U C T I O N ------ */
          case 1:
               do_prog_mode_intro( hc_prog_mode_intro_msg );
               break;

#define HC 1
          case HC+1:
               /*  Default value depends on fryer type...  */
               if ( sys1.fryer_type & ft_GAS )
                    temp_byte = default_gas_hc_not_cooking_pc_factor;
               else temp_byte = default_elec_hc_not_cooking_pc_factor;
                    
               prog_sys_numeric_byte_var( &sys2.hc_not_cooking_pc_factor, 
                                        HC_MIN_PC_FACTOR, HC_MAX_PC_FACTOR, 
                                        temp_byte, hc_not_cooking_pc_factor_msg, 9, 3 );
               break;

          case HC+2:
               /*  Percent duty to use when exactly ON setpoint  */

               /*  Default value depends on fryer type...  */
               if ( sys1.fryer_type & ft_GAS )
                    temp_byte = default_gas_hc_at_setpt_pcnt;
               else temp_byte = default_elec_hc_at_setpt_pcnt;
                    
               prog_sys_pcnt_var( &sys2.hc_at_setpt_pcnt, HC_MIN_AT_SETPT_PCNT, HC_MAX_AT_SETPT_PCNT, 
                                     temp_byte, hc_at_setpt_pcnt_msg );
               break;

          case HC+3:
               /*  Rate-of-rise adjustment factor when NOT cooking -- unloaded regulation  */

               /*  Default value depends on fryer type...  */
               if ( sys1.fryer_type & ft_GAS )
                    temp_byte = default_gas_hc_not_cooking_rise_adj;
               else temp_byte = default_elec_hc_not_cooking_rise_adj;

               prog_sys_numeric_byte_var( &sys2.hc_not_cooking_rise_adj, 
                                             HC_MIN_RATE_OF_RISE_CREDIT, 
                                             HC_MAX_RATE_OF_RISE_CREDIT, 
                                             temp_byte, hc_not_cooking_rise_adj_msg, 9, 3 );
               break;

          case HC+4:
               /*  Default value depends on fryer type...  */
               if ( sys1.fryer_type & ft_GAS )
                    temp_byte = default_gas_hc_not_cooking_pulse_cycle_secs;
               else temp_byte = default_elec_hc_not_cooking_pulse_cycle_secs;

               put_ptr = &main_disp.digit[13];
               put_text( "SEC" );

               prog_sys_numeric_byte_var( &sys2.hc_not_cooking_pulse_cycle_secs, 
                                             HC_MIN_CYCLE_SECS, HC_MAX_CYCLE_SECS, 
                                             temp_byte, hc_not_cooking_cycle_time_msg, 9, 3 );

               break;

          case HC+5:
               /*  Default value depends on fryer type...  */
               if ( sys1.fryer_type & ft_SPLIT_VAT )
                    {
                    if ( sys1.fryer_type & ft_GAS )
                         temp_byte = default_split_gas_hc_cooking_pulse_cycle_secs;
                    else temp_byte = default_split_elec_hc_cooking_pulse_cycle_secs;
                    }
               else {
                    if ( sys1.fryer_type & ft_GAS )
                         temp_byte = default_full_gas_hc_cooking_pulse_cycle_secs;
                    else temp_byte = default_full_elec_hc_cooking_pulse_cycle_secs;
                    }

               put_ptr = &main_disp.digit[13];
               put_text( "SEC" );

               prog_sys_numeric_byte_var( &sys2.hc_cooking_pulse_cycle_secs, 
                                             HC_MIN_CYCLE_SECS, HC_MAX_CYCLE_SECS, 
                                             temp_byte, hc_cooking_cycle_time_msg, 9, 3 );
               break;


          case HC+6:
               prog_sys_misc_option_no_or_yes( misc_ENERGY_SAVE_ENABLED, 
                                               hc_energy_save_enabled_msg );
               break;


          default:
               /*  Else if not "EXIT" code, step is Invalid!  */
               if ( prog_step != EXIT_PROG_MODE )
                    prog_step = 0;     
               break;

          } /* end of switch */

#define FIRST_HC_PROG_STEP (HC+1)       /*  prog_step of first config item  */
#define LAST_HC_PROG_STEP  (HC+6)       /*  prog_step of last config item  */


     // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
     //  This code watches for a signal that the current programming step is done.  
     //  When the current step IS done, this code examines the request in the 
     //  "travel_code" variable, and decides what the next "prog_step" value must be
     //  in order to meet that request.
     if ( prog_substep == THIS_STEP_DONE )
          {
          //  Where do we go from here?
          if ( prog_travel_code == STEP_BACK )
               {
               //  STEP BACK...
               if ( prog_step > FIRST_HC_PROG_STEP )
                    prog_step--;
               else prog_step = LAST_HC_PROG_STEP;
               }
          else if ( prog_travel_code == STEP_FWD )
               {
               //  STEP_FWD...
               if ( prog_step < LAST_HC_PROG_STEP )
                    prog_step++;
               else prog_step = FIRST_HC_PROG_STEP;
               }
          else {
               //  EXIT_THIS_MODE?
               //  Else exit out of this menu/mode
               prog_step = EXIT_PROG_MODE;
               }

          /*  Reset the substep...  */
          prog_substep = 0;

          /*  No "prog_step_letter" subordinate parameters in this prog mode...  */
          prog_step_letter = 0;
          }


     /* --------------  E x i t   P r o g   M o d e ?  ---------------- */
     /*  If prog_step == EXIT_PROG_MODE, its time to deactivate         */
     /*  Special Program mode, due to auto-exit, or via user request.   */
     if ( prog_step == EXIT_PROG_MODE )
          {
          //  Exit from this menu returns to normal operation?
          if ( prog_menu_depth > 0 )
               {
               return_to_previous_prog_mode();
               start_song( menu_exit_song );
               }
          else {    //  Back to normal operation
               prog_mode_active = 0;
               start_song( general_exit_song );
               }
          //  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
          //  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG -- 
          //  then we need to cancel the "p&h to exit" function right now...
          prog_p_h_code = 0;
          }
          
     
     }    /* end of do_pc_prog_mode_user_io */




/*  end of file  */


