// **************************************************************************************
//
//                                  P r o g M e n u . C
//
// **************************************************************************************

#define  FILE_ProgMenu_C

#include "MyDefs.h"
#include "FryrMode.h"
#include "SysParms.h"    /*  System settings  */
#include "Products.h"    /*  Product record definitions -- for total init  */
#include "Stats.h"       /*  user init count  */
#include "DigInp.h"      // burn-in jumper access
#include "KeyInp.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */
#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "Msgs.h"
#include "Misc.h"
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */
// #include "ActivityLog.h"
#include "pw_Passwords.h"
#include "HPInfoMode.h"
#include "om_OilMgmt.h"       //  just to use "blink_yes_no_btn_leds()" routine
#include "DataEntr.h"
#include "ProgMenu.h"

#include "mbModbusCom_public.h"
#include "mbModbusPacketHandler_public.h"

// >>> Can find no instances of prog_menu_text anywhere in code ???  cjv.

//  p r o g _ m e n u _ t e x t
//  These general-use character arrays can be used by the current programming mode 
//  or programming menu to implement a two-phase menu item: e.g. "TOTAL" / "COOKS".
//  Timing and display is up to actual menu routine.
// char prog_menu_text[2][8];  //  8-characters -- NOT null-terminated

/*  Program modes "press and hold" operations...
 *  We need to press and hold the PROG button for a second or so to activate the programming menu,
 *  and we also need to press and hold the PROG button for a second or so to exit programming modes.
 *
 *  This variable is used to monitor the "press and hold" status of the PROG button for these operations.
 *  When activating program modes, this variable is only associated with the initial part of the press and hold
 *  activity -- before the programming menu is actually displayed.  */
uint8_t  prog_p_h_code;
// Moved to include file.
//#define  P_H_FOR_LEVEL_X      1         //  Push and hold TMP+INFO to activate Level 1 or Level 2 menus
//#define  P_H_FOR_INFO_MODE    2         //  Push and hold INFO to activate to activate Info Mode

// #define  P_H_TO_EXIT     3    /*  Push and hold PROG to exit from a programming mode  */

/*  Timer for PROG key press-and-hold... */
uint8_t  prog_p_h_tmr;       /*  16 Hz countdown timer   */

//  P r o g   M e n u   N e s t i n g
//  As we go deeper into menus, we need to keep a LIFO queue of the programming 
//  modes and menues we came from.  As we exit out of lower menus, we generally
//  want to return to the same step of the previous menu.
//
//  Note that we only save into this menu stack when we are going deeper, into
//  another menu or programming mode.
//  
//  For example, while on the Level 1 or Level 2 programming menu, the menu stack
//  isn't really used.  However, when we select "Prod Prog" from the Level 1
//  menu, then we save the current prog_mode & prog_step into slot[0] of the
//  menu stack, and advance the "depth" to 1.  When we press "X" from the product
//  prog mode to return to the previous level, we first decrement the depth
//  value (back to 0), then restore prog_mode and prog_step from slot[0] of
//  the menu stack.  This returns us to the same step of the Level 1 menu
//  from which we had activate the Prod Prog mode.

ProgMenuStack prog_menu_stack[10];

uint8_t prog_menu_depth;


//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)
  
extern const char level_x_pending_msg[];
extern const char level_x_pwd_msg[];
extern const char level_x_prog_intro_msg[];

extern const char level1_menu_prod_prog_msg[];
extern const char level1_menu_aif_clock_msg[];
extern const char level1_menu_deep_clean_msg[];
extern const char level1_menu_fryer_setup_msg[];

extern const char level2_menu_prod_comp_msg[];
extern const char level2_menu_e_log_msg[];
extern const char level2_menu_passwords_msg[];
extern const char level2_menu_alert_tone_msg[];
extern const char level2_menu_filter_after_msg[];
extern const char level2_menu_filter_time_msg[];

extern const char password_prog_mode_intro_msg[];
extern const char setup_pwd_msg[];
extern const char prog_usage_pwd_msg[];
extern const char password_prog_mode_modify_yes_no_msg[];
extern const char password_prog_mode_new_password_msg[];
extern const char password_prog_mode_confirm_msg[];
 
extern const char alert_tone_prog_mode_intro_msg[];
extern const char prog_spkr_tone_msg[];
extern const char prog_spkr_vol_msg[];

extern const char aif_blocked_enable_disable_msg[];
extern const char aif_blocked_disabled_exit_msg[];

extern const char deep_clean_msg[];
extern const char static_yes_no_msg[];
extern const char deep_clean_left_right_msg[];
extern const char deep_clean_cant_activate_msg[];

extern const char tech_resets_mode_intro_msg[];
extern const char reset_recovery_fault_msg[];
extern const char reset_passwords_msg[];

// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)

extern const song_type  p_h_prog_1st_beep[];
extern const song_type  p_h_prog_level2_song[];
extern const song_type  p_h_prog_level3_song[];

extern const song_type  good_event_song[];
extern const song_type  medium_beep_song[];

extern const song_type  auto_exit_warning_song[];
extern const song_type  general_exit_song[];

extern const song_type  data_entry_accept_song[];
extern const song_type  bad_entry_song[];
extern const song_type  cancel_song[];

// #pragma memory=default

 
//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)

extern const char lcoded_enabled_text8[MAX_LCODE+1][9];
extern const char lcoded_disabled_text8[MAX_LCODE+1][9];
extern const char lcoded_day_of_the_week_text3[MAX_LCODE+1][8][4];
extern const char lcoded_hours_text3[MAX_LCODE+1][4];

// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================
 
 
#define SYS_SAVE_DELAY_16THS (3*16)



//  ProgMenu definitions for prog_step:

#define  PM_LEVEL_1_PENDING   1    //  Show "LEVEL 1" until user releases button, or until Level 2 activated

#define  PM_LEVEL_1_PASSWORD  2    //  User has released PROG button -- time for user to enter Level 1 password

#define  PM_LEVEL_2_PENDING   3    //  User *still* holding PROG button -- "LEVEL 2" has been activated

#define  PM_LEVEL_2_PASSWORD  4    //  User has released PROG button -- time for user to enter Level 2 password

#define  PM_LEVEL_3_PENDING   5    //  User *still* holding PROG button -- "LEVEL 3" has been activated

#define  PM_LEVEL_3_PASSWORD  6    //  User has released PROG button -- time for user to enter Level 3 password



// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++   C o d e S e g   +++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++


// #pragma function=banked


// #pragma codeseg( ProgMenu_Code )


//---------------------------------------------------------------------------------------
//  b l i n k _ y e s _ n o _ b t n _ l e d s ( t h i s _ v a t )
//
//  This routine performs the standard blink pattern on the Yes & No button leds.
//---------------------------------------------------------------------------------------
void blink_yes_no_btn_leds( vat_data_type *this_vat )
     {
     BIT_SET( misc_leds, (*this_vat).yes_btn_led + (*this_vat).no_btn_led );

     if ( blink_tmr & BLINK_4HZ )
          {
          if ( blink_tmr & BLINK_1HZ )
               BIT_CLEAR( misc_leds, (*this_vat).yes_btn_led );
          else BIT_CLEAR( misc_leds, (*this_vat).no_btn_led );
          }
     }



//---------------------------------------------------------------------------------------
//  d o _ e r r _ l o g _ i n f o _ m o d e _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_err_log_info_mode_user_io( void )

     {
     BIT_SET( misc_leds, MENU_EXIT_LED );

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  Do normal Error Log display
     show_err_log_info();
               
     //  "X" key exits back to previous menu
     if ( new_key == RIGHT_X_KEY )
          {
          //  Exit from this menu returns to normal operation
          return_to_previous_prog_mode();
          do_menu_exit_sound();
          new_key = 0;
          }
     } 









//-----------------------------------------------------------------------------
//  r e m e m b e r _ c u r r e n t _ p r o g _ m o d e
//
//  This routine stores the current prog_mode and prog_step into the 
//  prog_menu_stack, then increments the prog_menu_depth index.
//-----------------------------------------------------------------------------

void remember_current_prog_mode( void )
     {
     prog_menu_stack[prog_menu_depth].prog_mode = prog_mode_active;
          
     prog_menu_stack[prog_menu_depth].prog_step = prog_step;

     prog_menu_depth++;

     }


//-----------------------------------------------------------------------------
//  r e t u r n _ t o _ p r e v i o u s _ p r o g _ m o d e
//
//  This routine decrements the prog_menu_depth index, then restores the 
//  previous values of prog_mode and prog_step as retrieved from the 
//  prog_menu_stack.  prog_substep is set to 0.
//-----------------------------------------------------------------------------

void return_to_previous_prog_mode( void )
     {
     if ( prog_menu_depth > 0 )
          {
          prog_menu_depth--;
          
          prog_mode_active = prog_menu_stack[prog_menu_depth].prog_mode;
          
          // >>>  THIS LETS US RETURN TO SAME STEP OF PREVIOUS MENU
          prog_step = prog_menu_stack[prog_menu_depth].prog_step;

          // >>>  THIS MAKES US GO TO TOP OF PREV MENU, AS McD SPEC REQUIRES:
          /// prog_step = 0;

          prog_substep = 0;     
          }

     else {
          //  Else no previous level to return to -- back to normal operation
          prog_mode_active = 0;
          }

     }





//-----------------------------------------------------------------------------
//  a c t i v a t e _ p _ h _ f o r _ l e v e l _ x
//
//  This routine begins the "press-and-hold TMP+INFO to activate Level 1 or
//  Level 2 Menu" activation sequence.
//
//  (See "monitor_prog_p_h_function()" below for further details.)
//-----------------------------------------------------------------------------

#define P_H_FOR_LEVEL_X_16THS  (24)      //  Press and hold TMP+INFO for 1.5 seconds to activate 

void activate_p_h_for_level_x( void )
     
     {
     //  Start the "press-and-hold for Level X menu" sequence.
     prog_p_h_code = P_H_FOR_LEVEL_X;

     //  Init the "press and hold" timer (counts down to 0).
     prog_p_h_tmr = P_H_FOR_LEVEL_X_16THS;

     }


//-----------------------------------------------------------------------------
//  a c t i v a t e _ p _ h _ f o r _ i n f o _ m o d e
//
//  This routine begins the "press-and-hold INFO to activate Info Mode"
//  activation sequence.
//
//  (See "monitor_prog_p_h_function()" below for further details.)
//-----------------------------------------------------------------------------

#define P_H_FOR_INFO_MODE_16THS  (24)      //  Press and hold INFO for 1.5 seconds to activate 

void activate_p_h_for_info_mode( void )
     
     {
     //  Start the "press-and-hold for Info Mode" sequence.
     prog_p_h_code = P_H_FOR_INFO_MODE;

     //  Init the "press and hold" timer (counts down to 0).
     prog_p_h_tmr = P_H_FOR_INFO_MODE_16THS;

     }


//---------------------------------------------------------------------------------------
//  m o n i t o r _ p r o g _ p _ h _ f u n c t i o n     
//                                 (monitor the program mode "press-and-hold" function.)
//
//  This routine handles the "press and hold TMP+INFO buttons to activate programming"
//  function (and other similar functions).  
//
//  To activate the main Programming menu, the user must press and hold the
//  [TMP] & [INFO] buttons for three seconds.  At that point, a beep sounds, and the 
//  Main Programming menu is activated.
//
//  Note that this p&h function handles the "invisible" part of the activation.  While
//  this part of the push-and-hold is in progress, normal displays are still active.
//  Once p&h is held long enough, then a visible menu or prompt activates.  At that
//  point, this p&h function is canceled, and the visible prog menu takes over.
//---------------------------------------------------------------------------------------

void monitor_prog_p_h_function( void )

     {
     if ( prog_p_h_code == P_H_FOR_LEVEL_X )
          {
          //  Hold TMP+INFO to activate Level 1 or Level 2 programming menus
          
          //  See if user is still holding in the program activation buttons
          if ( key_is_pressed( TMP_KEY ) && key_is_pressed( INFO_KEY ) )
               {
               //  Yes!  buttons *ARE* still being held: time to take action yet?
               //  (Countdown timer was loaded with time period when buttons were first pressed.)
               if ( prog_p_h_tmr == 0 )
                    {
                    //  Activate the programming menu!
                    prog_mode_active = LEVEL_X_ACTIVATION;
                    prog_step = 0;
                    //  Kill the regular Tmp/Info Display mode
                    tmp_info_disp_code = 0;
                    //  De-activate the "push and hold" code
                    prog_p_h_code = 0;
                    }
               //  Else still holding buttons, but timer NOT down to 0 yet:
               //    nothing more to do here... still waiting 
               }
     
          else {
               //  Buttons have been *released*!  But user did not hold long enough to do anything!
               prog_p_h_code = 0;       //  Simply de-activate the "push and hold" code 
               }     

          }

     else if ( prog_p_h_code == P_H_FOR_INFO_MODE )
          {
          //  Hold INFO to activate Info MOde
          
          //  See if user is still holding in the program activation button
          if ( key_is_pressed( INFO_KEY ) )
               {
               //  Yes!  buttons *IS* still being held: time to take action yet?
               //  (Countdown timer was loaded with time period when buttons were first pressed.)
               if ( prog_p_h_tmr == 0 )
                    {
                    //  Activate the programming menu!
                    prog_mode_active = INFO_MODE_MENU;
                    prog_step = 0;
                    //  Kill the regular Tmp/Info Display mode
                    tmp_info_disp_code = 0;
                    //  De-activate the "push and hold" code
                    prog_p_h_code = 0;
                    //  Note that return from INFO MODE should go back to normal operation
                    //  (i.e. no "nested menu" to return back to)
                    prog_menu_depth = 0;
                    }
               //  Else still holding buttons, but timer NOT down to 0 yet:
               //    nothing more to do here... still waiting 
               }
     
          else {
               //  Buttons have been *released*!  But user did not hold long enough to do anything!
               prog_p_h_code = 0;       //  Simply de-activate the "push and hold" code 
               }     

          }


     }



/* *******************************************************************************************
//---------------------------------------------------------------------------------------
//  a c t i v a t e _ p r o g _ m e n u _ l e v e l _ 2
//
//  This routine provides a clean method of activating the programming menu on level 2. 
//  Normally, the user must press and hold the TMP+INFO buttons for several seconds in
//  order to activate the second level menu.  This routine lets the caller activate the 
//  second level directly.  This is normally used by the power up intro routine, which can
//  check to see if a certain button or combination of buttons is held at power up, and
//  will activate the second level directly if it is.
//---------------------------------------------------------------------------------------

void activate_prog_menu_level_2( void )
     {
     //  Activate the Programming Menu mode
     prog_mode_active = LEVEL_2_PROG_MENU;

     //  Activate the Programming Menu STARTING at the 2nd level.
     prog_step = PM_LEVEL_2_PENDING;
     prog_substep = 0;
     }
********************************************************************************************* */



//---------------------------------------------------------------------------------------
//  d o _ c l e a n _ o u t _ a c t i v a t i o n _ u s e r _ i o
//
//  This routine has the user first confirm that he wants to initiate a Deep Clean.
//  If YES, and this is full vat, activate it immediately
//  If YES, and this is split vat, ask user to select Left or Right, then activate.
//  If NO, simply exit out of this back to previous menu.
//---------------------------------------------------------------------------------------

void do_clean_out_activation_user_io( void )
     {
     //  I n i t ?
     if ( prog_step == 0 ) 
          {
          reset_all_msg_disp();
          //  Move on past the "init" substep
          prog_step = 1;
          prog_substep = 0;
          }

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  prog_steps: 1 = DEEP CLN /  YES  NO
     //              2 = DEEP CLN / LEFT RGHT
     //              3 = "CAN'T" (reject message)

     // ----------  D E E P   C L N   /   Y E S / N O  ---------- 
     if ( prog_step == 1 )
          {
          if ( prog_substep == 0 )
               {
               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               disp_msg( deep_clean_msg, &main_disp.digit[0], 8 );
               disp_msg( static_yes_no_msg, &main_disp.digit[8], 8 );
               blink_yes_no_btn_leds( &right_vat );
               }

          //  Key Handler
          if ( new_key == 0 )
               {
               //  no new key pressed
               }
          else if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               //  If Split Vat, we need to ask Left or Right
               if ( sys1.fryer_type & ft_SPLIT_VAT )
                    {
                    start_song( good_event_song );
                    prog_step = 2;           //  Select Left/Right
                    prog_substep = 0;
                    }
               //  Else If Full Vat, we're ready to go...
               else {
                    if ( (right_vat.fryer_mode == fm_COOK_MODE) && (right_vat.cooking_right_now)
                              && (right_vat.fryer_on_off_mode == fm_FRYER_ON) )
                         {
                         start_song( cancel_song );
                         prog_step = 3;      //  Reject due to cooking...
                         prog_substep = 0;
                         }
                    else {
                         //  Activate the Boil Out filter mode for right vat (full vat)
                         om_set_oil_mgmt_mode( &right_vat, CLEAN_OUT );
                         start_song( medium_beep_song );
                         //  Kill this programming mode and menu
                         prog_mode_active = 0;
                         }
                    }
               new_key = 0;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }
          else {
               do_bad_key_sound();
               new_key = 0;
               }
          }

     // ----------  C L E A N   O U T      L E F T / R I G H T  ---------- 
     else if ( prog_step == 2 )
          {
          if ( prog_substep == 0 )
               {
               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               disp_msg( deep_clean_msg, &main_disp.digit[0], 8 );
               disp_msg( deep_clean_left_right_msg, &main_disp.digit[8], 8 );
               blink_yes_no_btn_leds( &right_vat );
               //  Keep the Checkmark and "X" leds turned off... (choosing left/right, not yes/no)
               BIT_CLEAR( misc_leds, RIGHT_CHECKMARK_LED+RIGHT_X_LED );
               //  If vat already in Clean-Out mode, don't allow re-activation
               if ( left_vat.fryer_mode == fm_CLEAN_OUT_MODE )
                    {
                    put_ptr = &main_disp.digit[8];
                    put_text( " -- " );
                    BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED );
                    }
               if ( right_vat.fryer_mode == fm_CLEAN_OUT_MODE )
                    {
                    put_ptr = &main_disp.digit[12];
                    put_text( " -- " );
                    BIT_CLEAR( misc_leds, RIGHT_TMR2_BTN_LED );
                    }

               }

          //  Key Handler
          if ( new_key == 0 )
               {
               //  no new key pressed
               }
          else if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               //  Selected LEFT vat
               if ( (left_vat.fryer_mode == fm_COOK_MODE) && (left_vat.cooking_right_now) 
                              && (left_vat.fryer_on_off_mode == fm_FRYER_ON) )
                    {
                    start_song( cancel_song );
                    prog_step = 3;      //  Reject due to cooking...
                    prog_substep = 0;
                    }
               else if ( left_vat.fryer_mode == fm_CLEAN_OUT_MODE )
                    {
                    start_song( cancel_song );
                    prog_step = 3;      //  Reject due to already in cleanout...
                    prog_substep = 0;
                    }
               else {
                    //  Activate the Boil Out filter mode for left vat
                    om_set_oil_mgmt_mode( &left_vat, CLEAN_OUT );
                    start_song( medium_beep_song );
                    //  Kill this programming mode and menu
                    prog_mode_active = 0;
                   }
               new_key = 0;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Selected RIGHT vat
               if ( (right_vat.fryer_mode == fm_COOK_MODE) && (right_vat.cooking_right_now)
                              && (right_vat.fryer_on_off_mode == fm_FRYER_ON) )
                    {
                    start_song( cancel_song );
                    prog_step = 3;      //  Reject due to cooking...
                    prog_substep = 0;
                    }
               else if ( right_vat.fryer_mode == fm_CLEAN_OUT_MODE )
                    {
                    start_song( cancel_song );
                    prog_step = 3;      //  Reject due to already in cleanout...
                    prog_substep = 0;
                    }
               else {
                    //  Activate the Boil Out filter mode for right vat
                    om_set_oil_mgmt_mode( &right_vat, CLEAN_OUT );
                    start_song( medium_beep_song );
                    //  Kill this programming mode and menu
                    prog_mode_active = 0;
                   }
               new_key = 0;
               }
          else {
               do_bad_key_sound();
               new_key = 0;
               }
          }

     // ----------  R E J E C T   D U E   T O   C O O K I N G  ---------- 
     else if ( prog_step == 3 )
          {
          if ( prog_substep == 0 )
               {
               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               disp_msg( deep_clean_msg, &main_disp.digit[0], 8 );
               disp_msg( deep_clean_cant_activate_msg, &main_disp.digit[8], 8 );

               if ( msg_is_done() )
                    {
                    prog_step = 0;   //  Back to Boil Out intro
                    }
               }

          //  Key Handler
          new_key = 0;
          }


     // ----------  I N V A L I D ?  ----------
     else {
          prog_step = 0;
          }
     
     }



//---------------------------------------------------------------------------------------
//  d o _ a i f _ c l k _ p r o g _ u s e r _ i o
//
//  This routine lets the user enable or disable the AIF CLOCK feature, and
//  program the start times and durations of the blocked periods.
//---------------------------------------------------------------------------------------

void do_aif_clk_prog_user_io( void )
     {
     static uint8_t day, period, parm;     // parm: 0 = time, 1 = am/pm, 2 = duration
     
     //  I n i t ?
     if ( prog_step == 0 ) 
          {
          reset_all_msg_disp();
          //  Move on past the "init" substep
          prog_step = 1;
          prog_substep = 0;
          }

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  prog_steps: 1 = AIFCLOCK  ENABLED/DISABLED
     //              2 = program AIF blocked periods
     //              3 = "AIF DISABLED" exit message

     // ----------  A I F   B l o c k e d  E n a b l e / D i s a b l e  ---------- 
     if ( prog_step == 1 )
          {
          if ( prog_substep == 0 )
               {
               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+PROG_SUBMIT_LED );
               disp_msg( aif_blocked_enable_disable_msg, &main_disp.digit[0], 8 );

               put_ptr = &main_disp.digit[8];
               if ( sys3.DoNotDisturbEnabled )
                    put_text( lcoded_enabled_text8[language_code] );
               else put_text( lcoded_disabled_text8[language_code] );
               }

          //  Key Handler
          if ( new_key == 0 )
               {
               //  no new key pressed
               }
          else if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )
               {
               if ( sys3.DoNotDisturbEnabled )
                    sys3.DoNotDisturbEnabled = FALSE;
               else sys3.DoNotDisturbEnabled = TRUE;
               finish_sys3_edit_and_save( 3*16 );
               new_key = 0;
               }
          else if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               if ( sys3.DoNotDisturbEnabled == FALSE )
                    prog_step = 3;      //  Disabled -- exit
               else {
                    prog_step = 2;      //  Enabled -- program the time periods
                    start_song( data_entry_accept_song );
                    //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.
                    
                    day = ablk_M_F;
                    period = 0;
                    parm = 0;
                    }
               prog_substep = 0;
               new_key = 0;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }

          }

     // ----------  P r o g r a m   t h e   P e r i o d s  ---------- 
     else if ( prog_step == 2 )
          {
          static uint16_t minutes_ap;     //  These values used for display routines
          static uint16_t minutes_24;
          static uint8_t am_pm;
          static uint8_t duration;
                                    //  Data entry routines don't accept Left/Right arrows as "Enter".
          static uint8_t original_key; //  Since we need to do that, we'll intercept left/right and
                                    //  convert to up/down before going to data entry...
                                   
          if ( prog_substep == 0 )
               {
               //  Each time we step to a new parameter, we reset substep to 0
               //  and we re-evaluate the time and duration display values.
               minutes_24 = sys3.DoNotDisturbCTime[day][period] / 30;     // ctime = 2 sec tics, 30 ticks/minute
               if ( (sys2.misc_options & misc_24HR_CLOCK) == 0 )
                    {
                    if ( minutes_24 < 12*60 )
                         {
                         am_pm = 'A';
                         if ( minutes_24 < 60 )      // 0:00 - 0:59 ==> 12:00A - 12:59A
                              minutes_ap = minutes_24 + 12*60;
                         else minutes_ap = minutes_24;
                         }
                    else {
                         am_pm = 'P';
                         if ( minutes_24 >= 13*60 )  // 13:00 - 23:59 ==> 1:00P - 11:59P
                              minutes_ap = minutes_24 - 12*60;        
                         else minutes_ap = minutes_24;
                         }
                    }
               else am_pm = ' ';   // 24-hour clock
                    
               duration = sys3.DoNotDisturbDuration[day][period];
               
               //  Set up for text data entry / initialize
               de_data_entry_step = de_INIT;

               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+LEFT_ARROW_LED+RIGHT_ARROW_LED+PROG_EXIT_LED );

               //  legend in left side, start time and duration in right side
               put_ptr = &main_disp.digit[0];
               if ( day == ablk_M_F )   //  Last slot of text array holds a "M-F" abbreviation
                    put_text( lcoded_day_of_the_week_text3[language_code][7] );
               else if ( day == ablk_SAT )
                    put_text( lcoded_day_of_the_week_text3[language_code][6] );
               else if ( day == ablk_SUN )
                    put_text( lcoded_day_of_the_week_text3[language_code][0] );
               else day = ablk_M_F;

               put_2dig( period+1, ZBLANK_YES );

               //  Display the start time, am/pm, and duration.
               //  Whatever step we're on, display the *other* items now.
               //  Displaying the item we're on will be handled below.
               if ( parm != 0 )
                    {
                    if ( sys2.misc_options & misc_24HR_CLOCK ) 
                         disp_time_xx_xx( minutes_24, &main_disp.digit[8] );
                    else disp_time_xx_xx( minutes_ap, &main_disp.digit[8] );
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );
                    }
               
               if ( parm != 1 )
                    {
                    main_disp.digit[12] = am_pm;       // am_pm is already ' ' for 24-hour clock
                    }

               if ( parm != 2 )
                    {
                    // Values 1-12 equal 1 to 12 hours.
                    if ((duration > 0) && (duration <= DUR_IS_HRS_LMT)) 
                      {
                      put_ptr = &main_disp.digit[13];
                      put_2dig( duration, ZBLANK_YES ); 
                      main_disp.digit[15] = lcoded_hours_text3[language_code][0];
                      }
                    // else 0 (off) or 13-99 minutes.
                    else
                      {
                      put_ptr = &main_disp.digit[14];
                      put_2dig( duration, ZBLANK_YES );
                      }                   
                    }
               }



          //  ----------  S T A R T I N G   T I M E  ------------------------------------
          if ( parm == 0 )
               {
               if ( de_data_entry_step == de_INIT )
                    {
                    if ( sys2.misc_options & misc_24HR_CLOCK ) 
                         de_orig_data_value = minutes_24;
                    else de_orig_data_value = minutes_ap;
                    }

               //  K e y   I n t e r c e p t :
               //  We need to have left/right arrows work as "Enter" keys, but data entry
               //  routine doesn't accept left/right arrows.  So we'll convert to checkmark,
               //  but then we'll convert back to original on return from data entry.
               if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY)
                              || (new_key == RIGHT_CHECKMARK_KEY) )
                    {
                    original_key = new_key;
                    new_key = RIGHT_CHECKMARK_KEY;
                    }

               //  D a t a   E n t r y
               de_low_limit = 0;
               de_high_limit = 23*60 + 59;
               de_default_value = 0;
               de_disp_ptr = &main_disp.digit[8];
               de_disp_width = 4;
               do_numeric_data_entry( de_TIME_VALUE );

               //  If we haven't started entering data yet, blink this parm
               //  so the user knows which one we're working on
               if ( de_data_entry_step <= de_UNCHANGED )
                    {
                    if ( blink_tmr & BLINK_2HZ )
                         {
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );
                         }
                    else {
                         main_disp.digit[8]  = ' ';
                         main_disp.digit[9]  = ' ';
                         main_disp.digit[10] = ' ';
                         main_disp.digit[11] = ' ';
                         BIT_CLEAR( main_disp.dec_pts, DIG9_COLON );
                         }
                    }
               else if ( de_data_entry_step != de_REJECTING )
                    {
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );
                    }

               //  Did user user enter the new value?
               if ( de_got_new_value )
                    {

                    if ( sys2.misc_options & misc_24HR_CLOCK ) 
                         {
                         minutes_24 = de_data_entry_value;
                         }
                    else {
                         minutes_ap = de_data_entry_value;
                         //  Calculate a 24-hour-clk version of minutes to update sys record.
                         // (Up to this point, minutes is a 12-hour value if doing am-pm)

                         //  First, if value was entered as a 24-hour time (0:xx, or >= 13:xx),
                         //  we'll use it as entered.  Else if 1:xx to 12:xx, we'll interpret 
                         //  according to the existing AM / PM setting.
                         if ( (minutes_ap <= 59) || (minutes_ap >= 13*60) )
                              {
                              minutes_24 = minutes_ap;
                              }
                         else if ( am_pm == 'A' )
                              {
                              if ( (minutes_ap >= 12*60) && (minutes_ap < 13*60) )
                                   minutes_24 = minutes_ap - 12*60;   //  If 12:xxA, convert to 0:xx
                              else minutes_24 = minutes_ap;           //  Else 1:00A to 11:59A ok as is
                              }
                         else if ( am_pm == 'P' )
                              {
                              if ( minutes_ap < 12*60 )
                                   minutes_24 = minutes_ap + 12*60;   //  If 01:xxP - 11:xxP, convert to 13:xx - 23:xx
                              else minutes_24 = minutes_ap;           //  Else 12:00P to 12:59P ok as is
                              }
                         }
                    
                    // Conver TOD to ctime:  ctime = minutes * 30;   (ctime = 2 second periods)
                    sys3.DoNotDisturbCTime[day][period] = minutes_24 * 30;
                    finish_sys3_edit_and_save( 3*16 );
                    de_got_new_value = FALSE;
                    }

               if ( (de_data_entry_step == de_EXIT) && (de_exit_key == RIGHT_CHECKMARK_KEY) )
                    de_exit_key = original_key;
               }

          //  ----------  A M / P M  ----------------------------------------------------
          else if ( parm == 1 )
               {
               if ( de_data_entry_step == de_INIT )
                    {
                    de_data_entry_step = de_UNCHANGED;
                    }

               if ( need_disp_update )
                    {
                    if ( blink_tmr & BLINK_2HZ )
                         {
                         main_disp.digit[12] = am_pm;       // am_pm is already ' ' for 24-hour clock
                         BIT_SET( number_btn_leds, N10_BTN_LED );
                         }
                    }
               //  AM/PM value: toggle with the '0' button.  Each press toggles A <--> P 
               if ( new_key == NUMBER_10_KEY )
                    {
                    start_song( data_entry_accept_song );
                    //KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.

                    //  Toggle the AM/PM flag
                    if ( am_pm == 'A' )
                         am_pm = 'P';
                    else am_pm = 'A';

                    //  Calculate a 24-hour-clk version of minutes to update sys record.
                    // (Up to this point, minutes is a 12-hour value if doing am-pm)
                    if ( am_pm == 'A' )
                         {
                         if ( (minutes_ap >= 12*60) && (minutes_ap < 13*60) )
                              minutes_24 = minutes_ap - 12*60;   //  If 12:xx AM, convert to 0:xx
                         else minutes_24 = minutes_ap;
                         }
                    else if ( am_pm == 'P' )
                         {
                         if ( minutes_ap < 12*60 )
                              minutes_24 = minutes_ap + 12*60;   //  If 01:xx PM -- 11:xx PM, 
                         else minutes_24 = minutes_ap;           //  convert to 13:xx - 23:xx
                         }
                    
                    // Conver TOD to ctime:  ctime = minutes * 30;   (ctime = 2 second periods)
                    sys3.DoNotDisturbCTime[day][period] = minutes_24 * 30;
                    finish_sys3_edit_and_save( 3*16 );
                    prog_substep = 0;   // <== Force new 12-hr calc of "minutes" at top of routine
                    
                    new_key = 0;
                    } 
               //  Else any navigation key we'll throw into the de_exit_key variable
               else if ( (new_key == RIGHT_CHECKMARK_KEY) || (new_key == RIGHT_X_KEY)
                         || (new_key == DOWN_ARROW_KEY) || (new_key == UP_ARROW_KEY)
                         || (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )
                    {
                    //  Data entry is done for this item
                    de_data_entry_step = de_EXIT;
                    de_exit_key = new_key;
                    }
               }

          //  ----------  D U R A T I O N  ----------------------------------------------
          else if ( parm == 2 )
               {
               if ( de_data_entry_step == de_INIT )
                    {
                    de_orig_data_value = duration;
                    }

               //  K e y   I n t e r c e p t :
               //  We need to have left/right arrows work as "Enter" keys, but data entry
               //  routine doesn't accept left/right arrows.  So we'll convert to checkmark,
               //  but then we'll convert back to original on return from data entry.
               if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY)
                              || (new_key == RIGHT_CHECKMARK_KEY) )
                    {
                    original_key = new_key;
                    new_key = RIGHT_CHECKMARK_KEY;
                    }

               //  D a t a   E n t r y
               de_low_limit = 0;
               de_high_limit = 99;
               de_default_value = 0;
               de_disp_ptr = &main_disp.digit[14];
               de_disp_width = 2;
               do_numeric_data_entry( de_SIMPLE_NUMERIC );

               //  If we haven't started entering data yet, blink this parm
               //  so the user knows which one we're working on
               if ( de_data_entry_step <= de_UNCHANGED )
                    {
                    if ( blink_tmr & BLINK_2HZ )
                         {
                         main_disp.digit[14] = ' ';
                         main_disp.digit[15] = ' ';
                         }
                    }

               //  Did user user enter the new value?
               if ( de_got_new_value )
                    {
                    sys3.DoNotDisturbDuration[day][period] = de_data_entry_value;
                    finish_sys3_edit_and_save( 3*16 );
                    de_got_new_value = FALSE;
                    }

               if ( (de_data_entry_step == de_EXIT) && (de_exit_key == RIGHT_CHECKMARK_KEY) )
                    de_exit_key = original_key;
               }

          else {
               parm = 0;
               prog_substep = 0;
               }


          // ==========  D a t a   E n t r y   E x i t   K e y   H a n d l e r  ===========
          if ( de_data_entry_step == de_EXIT )
               {
               if ( de_exit_key == DOWN_ARROW_KEY )
                    {
                    if ( period < ablk_MAX_PERIOD )
                         period++;
                    else {
                         period = 0;
                         if ( day < 2 )
                              day++;
                         else day = 0;
                         }
                    prog_substep = 0;
                    }
               else if ( de_exit_key == UP_ARROW_KEY )
                    {
                    if ( period > 0 )
                         period--;
                    else {
                         period = ablk_MAX_PERIOD;
                         if ( day > 0  )
                              day--;
                         else day = 2;
                         }
                    prog_substep = 0;
                    }
               else if ( de_exit_key == LEFT_ARROW_KEY )
                    {
                    if ( parm == 0 )         // on start time
                         parm = 2;
                    else if ( parm == 1 )    // on am/pm step
                         parm = 0;
                    else if ( parm == 2 )     //  on duration step
                         {
                         if ( sys2.misc_options & misc_24HR_CLOCK )
                              parm = 0;      //  24-hr:  time <-- duration
                         else parm = 1;      //  am/pm:  A/P  <-- duration
                         }
                    prog_substep = 0;
                    }
               else if ( (de_exit_key == RIGHT_ARROW_KEY)
                              || (de_exit_key == RIGHT_CHECKMARK_KEY) )
                    {
                    if ( parm == 0 )         //  on start time step
                         {
                         if ( sys2.misc_options & misc_24HR_CLOCK )
                              parm = 2;      //  24-hr:  time --> duration
                         else parm = 1;      //  am/pm:  time --> A/P
                         }
                    else if ( parm == 1 )    // on am/pm step
                         parm = 2;
                    else if ( parm == 2 )    // on duration
                         parm = 0;
                    prog_substep = 0;
                    }
               else if ( de_exit_key == RIGHT_X_KEY )
                    {
                    //  Return to the previous menu (if any)
                    return_to_previous_prog_mode();
                    do_menu_exit_sound();
                    }
               else {
                    do_bad_key_sound();
                    }

               de_exit_key = 0;
               }


          }

     // ----------  " D i s a b l e d "   E x i t   M s g  ---------- 
     else if ( prog_step == 3 )
          {
          if ( prog_substep == 0 )
               {
               start_song( cancel_song );
               prog_substep = 1;
               }          

          if ( need_disp_update )
               {
               disp_msg( aif_blocked_disabled_exit_msg, &main_disp.digit[0], 16 );

               if ( msg_is_done() )
                    {
                    //  Return to the previous menu (if any)
                    return_to_previous_prog_mode();
                    do_menu_exit_sound();
                    }
               }

          //  Key Handler
          new_key = 0;
          }


     // ----------  I N V A L I D ?  ----------
     else {
          prog_step = 0;
          }



     //  >>>  D I S P L A Y   O V E R R I D E :   S H O W   2 4 - H R   T I M E 
     //  For testing and debugging, we will show the 24-hour time value if the user
     //  presses and holds the left timer 1 button.
     if ( need_disp_update && key_is_pressed(LEFT_TMR1_KEY) )
          {
          put_ptr = &main_disp.digit[8];
          disp_time_xx_xx( sys3.DoNotDisturbCTime[day][period] / 30, &main_disp.digit[8] );
          BIT_SET( main_disp.dec_pts, DIG9_COLON );
          main_disp.digit[12] = ' ';    // get rid of the 'A' or 'P'
          }
     
     }





//---------------------------------------------------------------------------------------
//  d o _ p a s s w o r d _ p r o g _ m o d e _ u s e r _ i o
//
//  This routine provides the McDonald's password programming step.  The user can step
//  up and down through the McDonald's passwords, can select any for programming and
//  can enter a new value by keying in a 4-digit sequence and pressing checkmark.
//---------------------------------------------------------------------------------------

uint8_t  password4[4];      //  NOTE: This is strictly the 4 digits -- does not include length
uint8_t  password_index;

void do_password_prog_mode_user_io( void )
     {
     //  I n i t ?
     if ( prog_step == 0 ) 
          {
          reset_all_msg_disp();
          //  Move on past the "init" substep
          prog_step = 1;
          prog_substep = 0;
          }

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  prog_steps: 1 = intro message
     //              2 = SET UP
     //              3 = USAGE
     //              4 = LEVEL 1
     //              5 = LEVEL 2
     //              6 = GET MGR

     // ----------  I N T R O   M E S S A G E  ----------
     if ( prog_step == 1 )
          {
          //  Password Prog intro message
          if ( need_disp_update ) 
               {
               //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
               //  We only need to turn on whatever leds/dec pts we actively want on.
               disp_msg( password_prog_mode_intro_msg, &main_disp.digit[0], 16 );
               if ( msg_is_done() )
                    {
                    prog_step = 2;
                    prog_substep = 0;
                    }
               }
          //  Key Handler
          if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               }
          }

     // ----------  P R O G R A M M I N G   P W D S  ---------- 
     #define FIRST_PWD 2
     #define LAST_PWD  6
     else if ( (prog_step >= FIRST_PWD) && (prog_step <= LAST_PWD) )
          {
          if ( prog_substep == 0 )
               {
               prog_substep = 1;
               }          

          //  For all of these steps, the left display shows the Password ID
          if ( need_disp_update )
               {
               switch ( prog_step )
                    {
                    case 2:   
                         disp_msg( setup_pwd_msg, &main_disp.digit[0], 8 );
                         break;
                         
                    case 3:   
                         disp_msg( prog_usage_pwd_msg, &main_disp.digit[0], 8 );
                         break;
                    
                    case 4:   
                         msg_sub_digit[0] = '1';
                         disp_msg( level_x_pwd_msg, &main_disp.digit[0], 8 );
                         break;
                         
                    case 5:   
                         msg_sub_digit[0] = '2';
                         disp_msg( level_x_pwd_msg, &main_disp.digit[0], 8 );
                         break;

                    case 6:   
                         put_ptr = &main_disp.digit[0];
                         put_text( "GET MGR" );   
                         break;
                    }
               }

          //  substep 1: pwd name, Up/Down to browse, Checkmark to select, X to exit Pwd Prog mode
          if ( prog_substep == 1 )
               {
               if ( need_disp_update )
                    {
                    BIT_SET( misc_leds, UP_ARROW_LED + DOWN_ARROW_LED 
                                        + MENU_SELECT_LED + MENU_EXIT_LED );
                    }
               //  Key Handler
               if ( new_key == 0 )
                    {
                    //  no new key pressed
                    }
               else if ( new_key == UP_ARROW_KEY )
                    {    
                    //  Browse the password list
                    if ( prog_step > FIRST_PWD )
                         prog_step--;
                    else prog_step = LAST_PWD;
                    prog_substep = 0;
                    }
               else if ( new_key == DOWN_ARROW_KEY )
                    {    
                    //  Browse the password list
                    if ( prog_step < LAST_PWD )
                         prog_step++;
                    else prog_step = FIRST_PWD;
                    prog_substep = 0;
                    }
               else if ( new_key == RIGHT_CHECKMARK_KEY )
                    {
                    //  Select this password for programming
                    reset_msg_disp( &main_disp.digit[8] );
                    start_song( medium_beep_song );
                    prog_substep++;
                    new_key = 0;
                    }
               else if ( new_key == RIGHT_X_KEY )
                    {
                    //  Return to the previous menu (if any)
                    return_to_previous_prog_mode();
                    do_menu_exit_sound();
                    new_key = 0;
                    }
               else {
                    do_bad_key_sound();
                    new_key = 0;
                    }
               }

          //  substep 2: display the "MODIFY? YES NO" message  Checkmark to continue, X to exit to substep 1
          else if ( prog_substep == 2 )
               {
               if ( need_disp_update )
                    {
                    disp_msg( password_prog_mode_modify_yes_no_msg, &main_disp.digit[8], 8 );
                    blink_yes_no_btn_leds( &right_vat );
                    }
               //  Key Handler
               if ( new_key == 0 )
                    {
                    //  no new key pressed
                    }
               else if ( new_key == RIGHT_CHECKMARK_KEY )
                    {
                    //  Continue with re-programming this password
                    start_song( good_event_song );
                    prog_substep++;
                    new_key = 0;
                    }
               else if ( new_key == RIGHT_X_KEY )
                    {
                    //  Return to the previous menu (if any)
                    start_song( cancel_song );
                    prog_substep = 1;
                    new_key = 0;
                    }
               else {
                    do_bad_key_sound();
                    new_key = 0;
                    }
               }

          //  substep 3: display the "NEW PASSWORD" message,  X to exit to substep 1
          else if ( prog_substep == 3 )
               {
               if ( need_disp_update )
                    {
                    //  Display twice.  (McD spec says display for X seconds)
                    disp_msg( password_prog_mode_new_password_msg, &main_disp.digit[8], 8 );
                    if ( (*msg_mgr_ptr).displayed_cnt >= 2 )
                         {
                         prog_substep++;
                         password_index = 0;
                         }
                    }               
               //  Key Handler
               if ( new_key == 0 )
                    {
                    //  No key pressed...
                    }
               else if ( new_key == RIGHT_X_KEY )
                    {
                    //  Escape from the "prog new password" step
                    start_song( cancel_song );
                    prog_substep = 1;
                    new_key = 0;
                    }
               else {
                    do_bad_key_sound();
                    new_key = 0;
                    }
               }

          //  substep 4: entering a new 4-digit password.  X to exit to substep 1
          else if ( prog_substep == 4 )
               {
               if ( need_disp_update )
                    {
                    //  Display "XXXX", with current position blinking
                    put_ptr = &main_disp.digit[8];
                    put_text( "XXXX" );
                    if ( blink_tmr & BLINK_2HZ )
                         main_disp.digit[8+password_index] = ' ';
                    //  Light up all the number button leds, plus the X button led
                    BIT_SET( misc_leds, MENU_EXIT_LED );
                    BIT_SET( number_btn_leds, ALPHA_KEYPAD_LEDS );
                    }               
               //  NOTE: We have a brief hang time after entering 4th digit,
               //  before moving on to next step.  We'll ignore keys during this time.
               if ( password_index < 4 )
                    {
                    //  Key Handler
                    if ( new_key == 0 )
                         {
                         //  no new key pressed
                         }
                    else if ( new_key == RIGHT_X_KEY )
                         {
                         //  Escape from the "enter new password" step
                         start_song( cancel_song );
                         prog_substep = 1;
                         new_key = 0;
                         }
                    else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
                         {
                         password4[password_index] = key_numeric_value[ new_key ];
                         password_index++;
                         if ( password_index >= 4 )
                              {
                              start_song( good_event_song );
                              prog_tmr = 12;  //  Hang time delay
                              }
                         new_key = 0;
                         }
                    else {
                         do_bad_key_sound();
                         new_key = 0;
                         }
                    }

               //  Brief hang time after last digit... then move on
               if ( (password_index >= 4) && (prog_tmr == 0) )
                    {
                    prog_substep++;
                    }
               }

          //  substep 5: asking user to confirm. Checkmark to confirm, X to exit to substep 1
          else if ( prog_substep == 5 )
               {
               if ( need_disp_update )
                    {
                    blink_yes_no_btn_leds( &right_vat );
                    //  Query beeps encoded directly in this message
                    disp_msg( password_prog_mode_confirm_msg, &main_disp.digit[8], 8 );
                    }               
               //  Key Handler
               if ( new_key == 0 )
                    {
                    //  no new key pressed
                    }
               else if ( new_key == RIGHT_CHECKMARK_KEY )
                    {
                    char *temp_ptr = &sys3.setup_password4[0];	// rlh 07-27-17 Added this init, was uninitialized, just declared!
                    //  Password confirmed -- update the sys setting
                    start_song( data_entry_accept_song );

                    switch ( prog_step )
                         {
                         case 2:   temp_ptr = &sys3.setup_password4[0];     break;
                         case 3:   temp_ptr = &sys3.usage_password4[0];     break;
                         case 4:   temp_ptr = &sys3.level1_password4[0];    break;
                         case 5:   temp_ptr = &sys3.level2_password4[0];    break;
                         case 6:   temp_ptr = &sys3.get_mgr_password4[0];   break;
                         }
                    //  passwords are stored with num of digits in [0], and N digits in [1]..[n]
                    *(temp_ptr+0) = 4;
                    *(temp_ptr+1) = password4[0];
                    *(temp_ptr+2) = password4[1];
                    *(temp_ptr+3) = password4[2];
                    *(temp_ptr+4) = password4[3];
                    finish_sys3_edit_and_save( 3*16 );
                    
                    prog_substep = 1;
                    new_key = 0;
                    }
               else if ( new_key == RIGHT_X_KEY )
                    {
                    //  Escape from the "prog new password" step
                    start_song( cancel_song );
                    prog_substep = 1;
                    new_key = 0;
                    }
               else {
                    do_bad_key_sound();
                    new_key = 0;
                    }
               }
               
          //  else invalid?
          else prog_substep = 0;
          }

     // ----------  I N V A L I D ?  ----------
     else {
          prog_step = 0;
          }
     
     }


//---------------------------------------------------------------------------------------
//  d o _ a l e r t _ t o n e _ p r o g _ m o d e _ u s e r _ i o
//
//  Programming of Tone and Volume.
//---------------------------------------------------------------------------------------
#define SAMPLE_PLAY_16THS  (16)

void do_alert_tone_prog_mode_user_io( void )
     {
     //  I n i t ?
     if ( prog_step == 0 ) 
          {
          reset_all_msg_disp();
          //  Move on past the "init" substep
          prog_step = 1;
          prog_substep = 0;
          }

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  prog_steps: 1 = intro message
     //              2 = VOLUME
     //              3 = TONE


     // ----------  I N T R O   M E S S A G E  ----------
     if ( prog_step == 1 )
          {
          //  Alert Tone Prog intro message
          if ( need_disp_update ) 
               {
               disp_msg( alert_tone_prog_mode_intro_msg, &main_disp.digit[0], 16 );

               if ( msg_is_done() )
                    {
                    prog_step = 2;
                    prog_substep = 0;
                    }
               }
          //  Key Handler
          if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }
          }

     // ----------  V O L U M E  ----------
     else if ( prog_step == 2 )
          {
          //  I n i t ?
          if ( prog_substep == 0 )
               {
               //  Reset the Id msg stuff
               prog_id_msg_step = 0;
               //  Prog tmr used for sample play 
               prog_tmr = 0;
               prog_hold_key = 0;

               //  Set up for data entry / initialize
               de_data_entry_step = de_INIT;
               de_orig_data_value = sys3.user_defined_spkr_vol;

               //  Advance past the "init" step
               prog_substep++;
               }

          //   N u m e r i c   D a t a   E n t r y   P a r a m e t e r s 
          //  Set up the data entry limits and definitions.  For safety & reliability,
          //  do this each call here, rather than doing it just once in "init" step.    
          de_low_limit = 0;            // changed per T. Landwehr, 7/2/07
          de_high_limit = SPKR_MAX_VOL;
          de_default_value = default_spkr_vol;
          de_disp_ptr = &main_disp.digit[10];
          de_disp_width = 2;
          do_numeric_data_entry( de_SIMPLE_NUMERIC );

          //  D i s p l a y s
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED + DOWN_ARROW_LED + PROG_EXIT_LED );
               BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
               disp_msg( prog_spkr_vol_msg, &main_disp.digit[0], 8 );               
               }

          //  N e w   V a l u e ?
          if ( de_got_new_value )
               {
               //  Copy the data entry value into the sys VOLUME setting
               sys_record_vat_config_item_changed = TRUE;
               sys3.user_defined_spkr_vol = de_data_entry_value;
               finish_sys3_edit_and_save( SYS_SAVE_DELAY_16THS );   /*  new checkvalue; ee save; etc  */

               //  Reset the data entry flag -- we got the new value...
               de_got_new_value = FALSE;
               //  Play a sample of the new setting
               //  prog_tmr = SAMPLE_PLAY_16THS;      //  1 second sample play
               }

          //  U n h a n d l e d   K e y s ?
          //  Left TMR1 can be used to sound a test tone
          if ( new_key == LEFT_TMR1_KEY )
               {
               //  Play a sample of the new setting 
               prog_tmr = SAMPLE_PLAY_16THS;      //  1 second sample play
               prog_hold_key = new_key;
               }
          new_key = 0;

          //  P l a y   s a m p l e ?
          //  Are we supposed to be playing a sample of the current vol/tone/effect setting? 
          if ( (prog_tmr > 0) || ((prog_hold_key != 0) && (key_is_pressed(prog_hold_key))) )
               {
               //  Request speaker on at user defined tone & effect.  Always sounds at user-defined volume.
               disp_io_req_spkr_tone = USER_DEF_TONE;
               disp_io_req_spkr_vol = sys3.user_defined_spkr_vol;
               }

          //  E x i t ?
          //  When data entry routine hits "Exit" state, its time to move on...
          if ( de_data_entry_step == de_EXIT )
               {
               if ( de_exit_key == RIGHT_X_KEY )
                    {
                    //  Return to the previous menu (if any)
                    return_to_previous_prog_mode();
                    do_menu_exit_sound();
                    }
               else if ( de_exit_key == UP_ARROW_KEY )
                    {
                    //  Only 2 items in this prog mode: 2 and 3
                    prog_step = 3;
                    prog_substep = 0;
                    }
               else {
                    //  Only 2 items in this prog mode: 2 and 3
                    prog_step = 3;
                    prog_substep = 0;
                    }
               }     

          }

     // ----------  T O N E  ----------
     else if ( prog_step == 3 )
          {
          //  I n i t ?
          if ( prog_substep == 0 )
               {
               //  Reset the Id msg stuff
               prog_id_msg_step = 0;
               //  Prog tmr used for sample play 
               prog_tmr = 0;
               prog_hold_key = 0;

               //  Set up for data entry / initialize
               de_data_entry_step = de_INIT;
               de_orig_data_value = sys3.user_defined_spkr_tone*SPKR_TONE_TABLE_STEP_HZ;

               //  Advance past the "init" step
               prog_substep++;
               }

          //   N u m e r i c   D a t a   E n t r y   P a r a m e t e r s 
          //  Set up the data entry limits and definitions.  For safety & reliability,
          //  do this each call here, rather than doing it just once in "init" step.    
          //  i.e. 1 = 50hz, 2 = 100hz, 3 = 150hz, etc.
          de_low_limit = SPKR_MIN_TONE*SPKR_TONE_TABLE_STEP_HZ;
          de_high_limit = SPKR_MAX_TONE*SPKR_TONE_TABLE_STEP_HZ;
          de_default_value = default_spkr_tone;
          de_disp_ptr = &main_disp.digit[8];
          de_disp_width = 4;
          do_numeric_data_entry( de_SIMPLE_NUMERIC );

          //  D i s p l a y s
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED + DOWN_ARROW_LED + PROG_EXIT_LED );
               BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
               disp_msg( prog_spkr_tone_msg, &main_disp.digit[0], 8 );               

               if ( de_data_entry_step != de_REJECTING )
                    {
                    main_disp.digit[13] = 'H';
                    main_disp.digit[14] = 'Z';
                    }
               }

          //  N e w   V a l u e ?
          if ( de_got_new_value )
               {
               //  Copy the data entry value into the sys TONE setting
               //  Should be an even multiple of 50.  If not, we truncate.
               sys3.user_defined_spkr_tone = de_data_entry_value / SPKR_TONE_TABLE_STEP_HZ;
               //  We will BRIEFLY show the truncated value...
               de_data_entry_value = sys3.user_defined_spkr_tone * SPKR_TONE_TABLE_STEP_HZ;

               finish_sys3_edit_and_save( SYS_SAVE_DELAY_16THS );   /*  new checkvalue; ee save; etc  */

               //  Reset the data entry flag -- we got the new value...
               de_got_new_value = FALSE;

               //  Play a sample of the new setting
               //  prog_tmr = SAMPLE_PLAY_16THS;      //  1 second sample play
               }

          //  U n h a n d l e d   K e y s ?
          //  Left TMR1 can be used to sound a test tone
          if ( new_key == LEFT_TMR1_KEY )
               {
               //  Play a sample of the new setting 
               prog_tmr = SAMPLE_PLAY_16THS;      //  1 second sample play
               prog_hold_key = new_key;
               }
          new_key = 0;

          //  P l a y   s a m p l e ?
          //  Are we supposed to be playing a sample of the current vol/tone/effect setting? 
          if ( (prog_tmr > 0) || ((prog_hold_key != 0) && (key_is_pressed(prog_hold_key))) )
               {
               //  Request speaker on at user defined tone & effect.  Always sounds at user-defined volume.
               disp_io_req_spkr_tone = USER_DEF_TONE;
               disp_io_req_spkr_vol = sys3.user_defined_spkr_vol;
               }

          //  E x i t ?
          //  When data entry routine hits "Exit" state, its time to move on...
          if ( de_data_entry_step == de_EXIT )
               {
               if ( de_exit_key == RIGHT_X_KEY )
                    {
                    //  Return to the previous menu (if any)
                    return_to_previous_prog_mode();
                    do_menu_exit_sound();
                    }
               else if ( de_exit_key == UP_ARROW_KEY )
                    {
                    //  Only 2 items in this prog mode: 2 and 3
                    prog_step = 2;
                    prog_substep = 0;
                    }
               else {
                    //  Only 2 items in this prog mode: 2 and 3
                    prog_step = 2;
                    prog_substep = 0;
                    }
               }     
          }

     // ---------- I N V A L I D ? ----------
     else { 
          prog_step = 0;
          }
     
     }




//---------------------------------------------------------------------------------------
//  d o _ t e c h _ r e s e t s _ m o d e _ u s e r _ i o
//
//  Tech can reset Recovery Fault reminder, can reset passwords to defaults.
//---------------------------------------------------------------------------------------
#define SAMPLE_PLAY_16THS  (16)

void do_tech_resets_mode_user_io( void )
     {
     //  I n i t ?
     if ( prog_step == 0 ) 
          {
          reset_all_msg_disp();
          //  Move on past the "init" substep
          prog_step = 1;
          prog_substep = 0;
          }

     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();

     //  prog_steps: 1 = intro message
     //              2 = reset Recovery Fault
     //              3 = reset Passwords


     // ----------  I N T R O   M E S S A G E  ----------
     if ( prog_step == 1 )
          {
          //  Alert Tone Prog intro message
          if ( need_disp_update ) 
               {
               disp_msg( tech_resets_mode_intro_msg, &main_disp.digit[0], 16 );

               if ( msg_is_done() )
                    {
                    prog_step = 2;
                    prog_substep = 0;
                    }
               }
          //  Key Handler
          if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }
          }

     // ----------  R e s e t   R e c o v e r y   F a u l t s  ----------
     else if ( prog_step == 2 )
          {
          //  I n i t ?
          if ( prog_substep == 0 )
               {
               //  Advance past the "init" step
               prog_substep++;
               }

          //  D i s p l a y s
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED + DOWN_ARROW_LED + PROG_EXIT_LED );
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, PROG_SUBMIT_LED );
               disp_msg( reset_recovery_fault_msg, &main_disp.digit[0], 8 );

               put_ptr = &main_disp.digit[8];
               put_text( "CLR " );
               if ( sys1.fryer_type & ft_SPLIT_VAT )
                    {
                    put_2dig( left_vat.consec_recovery_faults_cnt, ZBLANK_YES);
                    put_2dig( right_vat.consec_recovery_faults_cnt, ZBLANK_YES );
                    if ( right_vat.consec_recovery_faults_cnt > 9 )
                         BIT_SET( main_disp.dec_pts, DIG12_DEC_PT );
                    }
               else {
                    put_4dig( right_vat.consec_recovery_faults_cnt, ZBLANK_YES);
                    }
               }

          //  U n h a n d l e d   K e y s ?
          //  Right Checkmark can be used to reset the consecutive recovery faults cnt
          if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               left_vat.consec_recovery_faults_cnt = 0;
               right_vat.consec_recovery_faults_cnt = 0;
               start_song( medium_beep_song );
               new_key = 0;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }
          else if ( new_key == UP_ARROW_KEY )
               {
               //  Only 2 items in this prog mode: 2 and 3
               prog_step = 3;
               prog_substep = 0;
               new_key = 0;
               }
          else if ( new_key == DOWN_ARROW_KEY )
               {
               //  Only 2 items in this prog mode: 2 and 3
               prog_step = 3;
               prog_substep = 0;
               new_key = 0;
               }
          }

     // ----------  R e s e t   P a s s w o r d s  ----------
     else if ( prog_step == 3 )
          {
          //  I n i t ?
          if ( prog_substep == 0 )
               {
               prog_tmr = 0;
               //  Advance past the "init" step
               prog_substep++;
               }

          //  D i s p l a y s
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED + DOWN_ARROW_LED + PROG_EXIT_LED );
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, PROG_SUBMIT_LED );

               disp_msg( reset_passwords_msg, &main_disp.digit[0], 8 );

               put_ptr = &main_disp.digit[8];
               if ( prog_tmr > 0 )
                    put_text( "*DONE*" );
               else put_text( "RESET" );
               }

          //  U n h a n d l e d   K e y s ?
          //  Right Checkmark can be used to reset the consecutive recovery faults cnt
          if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               //  Reset all programmable passwords to default values
               memcpy( &sys3.setup_password4, &default_setup_password4, default_setup_password4[0]+1 );
               memcpy( &sys3.usage_password4, &default_usage_password4, default_usage_password4[0]+1 );
               memcpy( &sys3.level1_password4, &default_level1_password4, default_level1_password4[0]+1 );
               memcpy( &sys3.level2_password4, &default_level2_password4, default_level2_password4[0]+1 );
               memcpy( &sys3.get_mgr_password4, &default_get_mgr_password4, default_get_mgr_password4[0]+1 );
               memcpy( &sys3.level3_password8, &default_level3_password8, default_level3_password8[0]+1 );
               finish_sys3_edit_and_save( 3*16 );

               start_song( medium_beep_song );
               new_key = 0;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Return to the previous menu (if any)
               return_to_previous_prog_mode();
               do_menu_exit_sound();
               new_key = 0;
               }
          else if ( new_key == UP_ARROW_KEY )
               {
               //  Only 2 items in this prog mode: 2 and 3
               prog_step = 2;
               prog_substep = 0;
               new_key = 0;
               }
          else if ( new_key == DOWN_ARROW_KEY )
               {
               //  Only 2 items in this prog mode: 2 and 3
               prog_step = 2;
               prog_substep = 0;
               new_key = 0;
               }
          }

     // ---------- I N V A L I D ? ----------
     else { 
          prog_step = 0;
          }
     
     }


//---------------------------------------------------------------------------------------
//  d o _ l e v e l _ 1 _ p e n d i n g _ s t e p
//
//  This step simply displays the "LEVEL 1 PROG" message until the user releases the 
//  TMP+INFO button, or until the user holds the TMP+INFO buttons long enough to activate
//  the 2nd programming level.
//---------------------------------------------------------------------------------------
#define  L1_TO_L2_16THS  (4*16)

static void do_level_1_pending_step( void )
     {
     //  I n i t ?
     if ( prog_substep == 0 ) 
          {
          //  Sound the 1st level beep 
          start_song( p_h_prog_1st_beep );
          //  In case user was in Tmp Info display mode, cancel it now...
          tmp_info_disp_code = 0;
          //  Start the duration timer for level 2 activation 
          prog_tmr = L1_TO_L2_16THS;
          //  Move on past the "init" substep
          prog_substep = 1;
          }

     //  U p d a t e   D i s p l a y s
     if ( need_disp_update ) 
          {
          //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
          //  We only need to turn on whatever leds/dec pts we actively want on.
          msg_sub_digit[0] = '1';
          disp_msg( level_x_pending_msg, &main_disp.digit[0], 16 );
          }

     //  K e y   H a n d l e r
     //  On first level pending, we'll simply discard any other key presses
     new_key = 0;
     
     //  D o n e   w i t h   t h i s   s t e p ?
     //  This "pending" step lasts until the user either releases the TMP+INFO buttons,
     //  or continues holding it long enough that we activate the second programming level.
     if ( (key_is_pressed(TMP_KEY) == FALSE) || (key_is_pressed(INFO_KEY) == FALSE) ) 
          {
          //  User has released the PROG key -- activate the 1st Level Password Entry step
          prog_step = PM_LEVEL_1_PASSWORD;
          prog_substep = 0;
          }
     else if ( prog_tmr == 0 )  
          {
          // PROG key still being held... go to Level 2
          prog_step = PM_LEVEL_2_PENDING;
          prog_substep = 0;
          }
     
     }



//---------------------------------------------------------------------------------------
//  d o _ l e v e l _ 2 _ p e n d i n g _ s t e p
//
//  This step simply displays the "LEVEL 2" message until the user releases the TMP+INFO
//  button, or until the user holds the PROG button long enough to automatically kill
//  the Level 2 Pending step and go right to the Level 2 Password step.
//---------------------------------------------------------------------------------------

#define  L2_TO_L3_16THS  (4*16)

static void do_level_2_pending_step( void )
     {
     //  I n i t ?
     if ( prog_substep == 0 ) 
          {
          //  Sound the 2nd level song:  low-low-high.....
          start_song( p_h_prog_level2_song );
          //  Start the duration timer for max level 2 "pending" display
          prog_tmr = L2_TO_L3_16THS;
          //  Move on past the "init" substep
          prog_substep = 1;
          }
     
     //  U p d a t e   D i s p l a y s
     if ( need_disp_update )
          {
          //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
          //  We only need to turn on whatever leds/dec pts we actively want on.
          msg_sub_digit[0] = '2';
          disp_msg( level_x_pending_msg, &main_disp.digit[0], 16 );
          }

     //  K e y   H a n d l e r
     //  Don't take keys from buffer on level 2 -- we'll let user "type ahead" if he wants...

     //  D o n e   w i t h   t h i s   s t e p ?
     //  This "pending" step lasts until the user either releases the TMP+INFO buttons,
     //  or continues holding it long enough that we activate the second programming level.
     if ( (key_is_pressed(TMP_KEY) == FALSE) || (key_is_pressed(INFO_KEY) == FALSE) ) 
          {
          //  User has released the PROG key -- activate the 1st Level Password Entry step
          prog_step = PM_LEVEL_2_PASSWORD;
          prog_substep = 0;
          }
     else if ( prog_tmr == 0 )  
          {
          // PROG key still being held... go to Level 3
          prog_step = PM_LEVEL_3_PENDING;
          prog_substep = 0;
          }

     }



//---------------------------------------------------------------------------------------
//  d o _ l e v e l _ 3 _ p e n d i n g _ s t e p
//
//  This step simply displays the "LEVEL 2" message until the user releases the TMP+INFO
//  button, or until the user holds the PROG button long enough to automatically kill
//  the Level 2 Pending step and go right to the Level 2 Password step.
//---------------------------------------------------------------------------------------

#define  L3_PENDING_MAX_16THS  (10*16)

static void do_level_3_pending_step( void )
     {
     //  I n i t ?
     if ( prog_substep == 0 ) 
          {
          //  Sound the 3rd level song:  low-low-high.....
          start_song( p_h_prog_level3_song );
          //  Start the duration timer for max level 3 "pending" display
          prog_tmr = L3_PENDING_MAX_16THS;
          //  Move on past the "init" substep
          prog_substep = 1;
          }
     
     //  U p d a t e   D i s p l a y s
     if ( need_disp_update )
          {
          //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
          //  We only need to turn on whatever leds/dec pts we actively want on.
          msg_sub_digit[0] = '3';
          disp_msg( level_x_pending_msg, &main_disp.digit[0], 16 );
          }

     //  K e y   H a n d l e r
     //  Don't take keys from buffer on level 2 -- we'll let user "type ahead" if he wants...
     
     //  D o n e   w i t h   t h i s   s t e p ?
     //  This "pending" step lasts until the user either releases the PROG button,
     //  or until the "maximum level-2-pending display time" expires.  We put this max time
     //  in as a backup in case the user just keeps holding the button...
     if ( (key_is_pressed(TMP_KEY) == FALSE) || (key_is_pressed(INFO_KEY) == FALSE) 
                                   || (prog_tmr == 0) )
          {
          //  User has released the PROG key -- advance to next step (Sp Prog pwd entry)
          prog_step = PM_LEVEL_3_PASSWORD;
          prog_substep = 0;
          }

     }





//---------------------------------------------------------------------------------------
//  d o _ p r o g _ m e n u _ p w d _ e n t r y _ s t e p
//
//  This routine handles entry of the Level 1, Level 2, or Level 3 password.  If a valid
//  password is entered, the appropriate Level 1, 2, or 3 Menu is activated.  If an
//  invalid password is entered, the prog menu is terminated and returned to normal mode.
//---------------------------------------------------------------------------------------
static void do_prog_menu_pwd_entry_step( void )
     {                     
     uint8_t  req_prog_mode = 0;     //  Indicates which prog mode current step wants to activate

     //  Need to initialize for a new pwd entry?
     if ( prog_substep == 0 ) 
          {
          pw_pwd_entry_step = PWD_INIT;
          prog_substep = 1;
          }

     //  Now select the proper message and password for the current menu item
     switch ( prog_step )
          {
          case PM_LEVEL_1_PASSWORD:
               //  Set up parameters for Level 1 password 
               msg_sub_digit[0] = '1';
               pw_pwd_id_msg_ptr = &level_x_pwd_msg[0];
               pw_pwd_target_ptr = &sys3.level1_password4[0];
               req_prog_mode = LEVEL_1_PROG_MENU;
               //  Note that return from LEVEL 1 MENU should go back to normal operation
               //  (i.e. no "nested menu" to return back to)
               prog_menu_depth = 0;
               break;

          case PM_LEVEL_2_PASSWORD:
               //  Set up parameters for Level 2 password 
               msg_sub_digit[0] = '2';
               pw_pwd_id_msg_ptr = &level_x_pwd_msg[0];
               pw_pwd_target_ptr = &sys3.level2_password4[0];
               req_prog_mode = LEVEL_2_PROG_MENU;
               //  Note that return from LEVEL 2 MENU should go back to normal operation
               //  (i.e. no "nested menu" to return back to)
               prog_menu_depth = 0;
               break;

          case PM_LEVEL_3_PASSWORD:
               //  Set up parameters for Level 2 password 
               msg_sub_digit[0] = '3';
               pw_pwd_id_msg_ptr = &level_x_pwd_msg[0];
               //  Henny Penny 1-1-2-2-1-1-2-2 password
               pw_pwd_target_ptr = &sys3.level3_password8[0];
               req_prog_mode = LEVEL_3_PROG_MENU;
               //  Note that return from LEVEL 3 MENU should go back to normal operation
               //  (i.e. no "nested menu" to return back to)
               prog_menu_depth = 0;
               break;

          default:
               prog_mode_active = 0;

          }  // end of switch


     //  P a s s w o r d   E n t r y
     //  Call the password entry routine 
     BIT_SET( misc_leds, MENU_EXIT_LED );
     if ( prog_step == PM_LEVEL_3_PASSWORD )
          pw_do_pwd_entry16( 8 );    //  Henny Penny password is up to 8 digits
     else pw_do_pwd_entry16( 4 );    //  McDonald's passwords are always 4 digits

     //  P a s s w o r d   E n t r y   D o n e ?
     if ( pw_pwd_entry_step == PWD_ACCEPTED )
          {
          //  A c c e p t e d -- activate the requested programming mode directly
          prog_mode_active = req_prog_mode;
          prog_step = 0;
          }

     else if ( pw_pwd_entry_step == PWD_REJECTED )  
          {
          //  Password Rejected
          // >>> al_add_to_alog_1sub( LOG_PWD_REJECT, req_prog_mode );
          prog_step = EXIT_PROG_MODE;
          prog_substep = 0;
          }

     else if ( pw_pwd_entry_step == PWD_TIMEOUT )  
          {
          //  Password Timeout (no keys pressed for a long time)
          prog_step = EXIT_PROG_MODE;
          prog_substep = 0;
          }

     //  E l s e   U n h a n d l e d   K e y s ?
     else if ( new_key == RIGHT_X_KEY ) 
          {
          prog_step = EXIT_PROG_MODE;
          prog_substep = 0;
          }

     //  Else other keys invalid... 
     else if ( new_key != 0 )
          {
          do_bad_key_sound();
          }
     
     new_key = 0;
     
     
     }


//---------------------------------------------------------------------------------------
//  d o _ l e v e l _ x _ a c t i v a t i o n _ u s e r _ i o
//
//  This routine provides activation of the Level 1 menu or Level 2 menu, depending
//  on how long the user continues to hold the TMP+INFO button combination.
//---------------------------------------------------------------------------------------

void do_level_x_activation_user_io( void )

     {
     //  I n i t ? 
     if ( prog_step == 0 ) 
          {
          //  Move on to the first step (password)
          prog_step = PM_LEVEL_1_PENDING;
          prog_substep = 0;
          }


     //  A u t o - E x i t ?
     //  Auto-exit due to lack of key press is handled directly by the "do_pwd_entry()" routine,
     //  which will monitor the "keys idle" timer, sound warning beeps, etc.  If the password routine
     //  decides auto-exit is needed, it will call for exit by setting pw_pwd_entry_step = PWD_TIMEOUT.

     //  M a n u a l   E x i t ?
     //  User can manually exit from any of the password entry steps by pressing and HOLDING the PROG button.
     //  To save code, the Main Loop will call the "monitor_prog_p_h_function()" routine anytime the
     //  a "prog_p_h_code" function has been activated.  If the user holds PROG long enough, the "monitor..."
     //  routine will call for exit by setting prog_step = EXIT_PROG_MODE.

     //  if ( prog_p_h_code != 0) monitor_prog_p_h_function();  <<< called in Main to avoid duplicate code 


     // ----------  P r o g   M e n u   D i s p l a y  ----------
     switch ( prog_step )
          {
          case PM_LEVEL_1_PENDING:
               //  L1 pending is when user has held PROG button long enough for display to show "LEVEL 1 PROG".
               //  If user releases PROG button during this step, he will be given the level-1 pwd entry screen.
               //  If user continues to hold PROG button, will eventually transition to Level2 Pending step
               do_level_1_pending_step();
               break;

          case PM_LEVEL_2_PENDING:
               //  L2 pending is when user has held PROG button long enough for display to show "LEVEL 2".
               //  If user releases PROG button during this step, he will be given the level 2 pwd entry screen.
               //  If user continues to hold PROG button, will eventually be given the level 3 Pending step
               do_level_2_pending_step();
               break;

          case PM_LEVEL_3_PENDING:
               //  L3 pending is when user has held PROG button long enough for display to show "LEVEL 3".
               //  If user releases PROG button during this step, he will be given the level 3 pwd entry screen.
               //  If user continues to hold PROG button, will eventually be given the level 3 pwd entry screen anyway.
               do_level_3_pending_step();
               break;

          case PM_LEVEL_1_PASSWORD:
          case PM_LEVEL_2_PASSWORD:
          case PM_LEVEL_3_PASSWORD:
               //  Else entering the password for either level 1 or level 2
               do_prog_menu_pwd_entry_step();
               break;

          default:
               //  prog_step invalid?  Cancel this menu...
               prog_mode_active = FALSE;
          }
          
     //  H e a t / O u t p u t s   L E D ' s
     if ( need_disp_update )
          upd_outps_leds();


     // ----------  E x i t   P r o g   M o d e ?  -------------
     //  If prog_step == EXIT_PROG_MODE, its time to deactivate.  
     //  Exit due to auto-exit timeout, or via user request.
     if ( prog_step == EXIT_PROG_MODE )  
          {
          //  Time to exit Prog Menu mode 
          prog_mode_active = FALSE;
          start_song( general_exit_song );
          //  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
          //  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG -- 
          //  then we need to cancel the "p&h to exit" function right now...
          prog_p_h_code = 0;
          }
          
     }



//---------------------------------------------------------------------------------------
// d o _ l e v e l _ 1 _ p r o g _ m e n u _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_level_1_prog_menu_user_io( void )

     {
     //  I n i t ? 
     if (prog_step == 0) 
          {
          prog_step = 1;
          prog_substep = 0;
          prog_tmr = 2*16;
          }


     //  A u t o - E x i t ?
     check_prog_auto_exit();

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();


     //  Now call the user-io handler for the current step...
     if ( need_disp_update )
          {
          if ( prog_step > 1 )
               BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_SELECT_LED+MENU_EXIT_LED );

          put_ptr = &main_disp.digit[0];
          
          switch ( prog_step )
               {

               // ------ I N T R O D U C T I O N ------ 
               case 1:      // ........,,,,,,,,
                    msg_sub_digit[0] = '1';
                    disp_msg( level_x_prog_intro_msg, &main_disp.digit[0], 16 );
                    if ( prog_tmr == 0 )
                         {
                         prog_step++;
                         prog_substep = 0;
                         }
                    break;

     #define L1 1
               //  Steps 2..N+1 are the actual menu items L1-1 to L1-N 
               case L1+1:
                    disp_msg( level1_menu_prod_prog_msg, &main_disp.digit[0], 16 );
                    break;
     
               case L1+2:
                    disp_msg( level1_menu_aif_clock_msg, &main_disp.digit[0], 16 );
                    break;

               case L1+3:
                    disp_msg( level1_menu_deep_clean_msg, &main_disp.digit[0], 16 );
                    break;

               case L1+4:
                    disp_msg( level1_menu_fryer_setup_msg, &main_disp.digit[0], 16 );
                    break;

               default:
                    //  Else if not "EXIT" code, step is Invalid!
                    if ( prog_step != EXIT_PROG_MODE )
                         prog_step = 0;     
                    break;

               }
          }

#define FIRST_L1_MENU_ITEM (L1+1)
#define LAST_L1_MENU_ITEM  (L1+4)


     //  K e y   H a n d l e r
     //  (new_key is then reset to 0 below...)
     if ( new_key == 0 )
          {
          //  No key pressed... 
          }

     //  - - -  N a v i g a t i o n   K e y s  - - -
     else if ( new_key == UP_ARROW_KEY )
          {
          //  Step Up...
          if ( prog_step > FIRST_L1_MENU_ITEM )
               prog_step--;
          else prog_step = LAST_L1_MENU_ITEM;
          prog_substep = 0;
          }

     else if ( new_key == DOWN_ARROW_KEY )
          {
          //  Step Down...
          if ( prog_step < LAST_L1_MENU_ITEM )
               prog_step++;
          else prog_step = FIRST_L1_MENU_ITEM;
          prog_substep = 0;
          }

     else if ( new_key == RIGHT_CHECKMARK_KEY )
          {
          //  First, remember where we are right now...
          prog_menu_depth = 0;
          remember_current_prog_mode();

          //  Select the current menu item
          switch ( prog_step )
               {
               case L1+1:
                    prog_mode_active = PROD_PROG_MODE;
                    break;

               case L1+2:
                    prog_mode_active = AIF_CLK_PROG_MODE;
                    break;

               case L1+3:
                    prog_mode_active = CLEAN_OUT_ACTIVATION_MODE;
                    break;

               case L1+4:
                    prog_mode_active = SETUP_MODE;
                    break;

               default:
                    do_bad_key_sound();
                    break;
               }
          if ( prog_mode_active != LEVEL_1_PROG_MENU )
               {
               prog_step = 0;
               do_menu_activate_sound();
               }
          }
               
     //  - - -  E x i t   K e y s  - - -
     else if ( new_key == RIGHT_X_KEY )
          {
          //  Exit from this menu returns to normal operation
          prog_step = EXIT_PROG_MODE;
          }

     //  - - -  O t h e r  - - - 
     else if ( (prog_step == L1+1) && ((new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY)) )
          {
          //  Press and hold for "Adv Prod Prog" -- don't do "bad key sound"
          }

     else do_bad_key_sound();


     new_key = 0;
     

     if ( prog_step == EXIT_PROG_MODE )
          {
          //  Exit from this menu returns to normal operation
          prog_mode_active = FALSE;
          start_song( general_exit_song );
          }

     } 


 
//---------------------------------------------------------------------------------------
// d o _ l e v e l _ 2 _ p r o g _ m e n u _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_level_2_prog_menu_user_io( void )
{
     uint8_t temp_byte;
	  uint16_t orig_value;    //  Used with programming filter_cycles, filter_time

     //  I n i t ? 
     if ( prog_step == 0 )
          {
          prog_step = 1;
          prog_substep = 0;
          prog_tmr = 2*16;
          }


     //  A u t o - E x i t ?
     check_prog_auto_exit();

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();


#define L2 1
#define FIRST_L2_MENU_ITEM (L2+1)
#define LAST_L2_MENU_ITEM  (L2+6)

     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     //  L2+0: "LEVEL 2" intro msg
     //  L2+1: PROD COMP           |    
     //  L2+2: E-LOG                |
     //  L2+3: PASSWORD             |  These items all activate a deeper prog mode
     //  L2+4: ALERT TONE          |

     if ( prog_step <= L2+4 )
          {
          //  H a n d l e r   f o r   n o r m a l   m e n u   i t e m s
          if ( need_disp_update )
               {
               if ( prog_step > 1 )
                    BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_SELECT_LED+MENU_EXIT_LED );

               put_ptr = &main_disp.digit[0];
          
               switch ( prog_step )
                    {

                    // ------ I N T R O D U C T I O N ------ 
                    case 1:      // ........,,,,,,,,
                         msg_sub_digit[0] = '2';
                         disp_msg( level_x_prog_intro_msg, &main_disp.digit[0], 16 );
                         if ( prog_tmr == 0 )
                              {
                              prog_step++;
                              prog_substep = 0;
                              }
                         break;

                    //  Steps 2..N+1 are the actual menu items L2-1 to L2-N 
                    case L2+1:   // ........,,,,,,,,
                         disp_msg( level2_menu_prod_comp_msg, &main_disp.digit[0], 16 );
                         break;
     
                    case L2+2:
                         disp_msg( level2_menu_e_log_msg, &main_disp.digit[0], 16 );
                         break;

                    case L2+3:
                         disp_msg( level2_menu_passwords_msg, &main_disp.digit[0], 16 );
                         break;

                    case L2+4:
                         disp_msg( level2_menu_alert_tone_msg, &main_disp.digit[0], 16 );
                         break;
                    }
               }

          //  K e y   H a n d l e r
          //  (new_key is then reset to 0 below...)
          if ( new_key == 0 )
               {
               //  No key pressed... 
               }

          //  - - -  N a v i g a t i o n   K e y s  - - -
          else if ( new_key == UP_ARROW_KEY )
               {
               //  Step Up...
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_BACK;
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_FWD;
               }

          else if ( new_key == RIGHT_CHECKMARK_KEY )
               {
               //  First, remember where we are right now...
               prog_menu_depth = 0;
               remember_current_prog_mode();

               //  Select the current menu item
               switch ( prog_step )
                    {
                    case L2+1:
                         prog_mode_active = PROD_COMP_PROG_MODE;
                         break;

                    case L2+2:
                         prog_mode_active = E_LOG_INFO_MODE;
                         break;

                    case L2+3:
                         prog_mode_active = PASSWORD_PROG_MODE;
                         break;

                    case L2+4:
                         prog_mode_active = ALERT_TONE_PROG_MODE;
                         break;

                    default:
                         do_bad_key_sound();
                         break;
                    }
               if ( prog_mode_active != LEVEL_2_PROG_MENU )
                    {
                    //  Activating another prog mode...
                    prog_step = 0;
                    do_menu_activate_sound();
                    }
               }
               
          //  - - -  E x i t   K e y s  - - -
          else if ( new_key == RIGHT_X_KEY )
               {
               //  Exit from this menu returns to normal operation
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = EXIT_THIS_MODE;
               }

          //  - - -  O t h e r  - - - 
          else if ( (prog_step == L2+1) && ((new_key == LEFT_TMR1_KEY) || (new_key == LEFT_TMR2_KEY)) )
               {
               //  Press and hold for "Adv Prod Prog" -- don't do "bad key sound"
               }

          else do_bad_key_sound();

          new_key = 0;
          }
     
     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

     //  L2+5: FLTR AFTR
     //  Fifth item on menu is actually a programming step -- not just a menu item
     else if ( prog_step == L2+5 )
          {
          //  GLOBAL:  Global Filter Cycles allowance (0 ==> filter prompts disabled)
          if ( sys1.fryer_type & ft_SPLIT_VAT )
               temp_byte = default_split_vat_global_filter_cycles; 
          else temp_byte = default_full_vat_global_filter_cycles; 

          orig_value = sys3.global_filter_cycles;

          prog_sys_numeric_byte_var( &sys3.global_filter_cycles, 0, 99,
                                     temp_byte, level2_menu_filter_after_msg, 9, 3 );

          //  New value entered?
          if ( sys3.global_filter_cycles != orig_value )
               {
               //  "Filter After" is a global parameter, but ModBus/LonWorks thinks
               //  it is a per-product setting.  If we update the global value here,
               //  send msg to gateway that indicates "all products were updated".
               _queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, 0xFF );   //  "FF" = All Products
               }
          }

     //  L2+6: FLTR TIME
     //  Sixth item on menu is actually a programming step -- not just a menu item
     else if ( prog_step == L2+6 )
          {
          //  GLOBAL:  Global Filter Time (HH:MM) (0 ==> "filter time" disabled)
          //  This variable activates an AutoFilter after a given time of non-use
          //  of the fryer, even if the filter cycles count has not yet been reached.

			 orig_value = sys3.global_filter_time;

          prog_sys_time_xx_xx_var( &sys3.global_filter_time, 0, 18*60,
                                     default_global_filter_time, level2_menu_filter_time_msg );

          //  New value entered?
          if ( sys3.global_filter_time != orig_value )
               {
               //  "Filter Time" is a global parameter, but ModBus/LonWorks thinks
               //  it is a per-product setting.  If we update the global value here,
               //  send msg to gateway that indicates "all products were updated".
               _queue_gateway_event( VE_LONWORKS_VAT_MENU_CHANGED, 0xFF );   //  "FF" = All Products
               }
          }

     //  Else invalid? (Unless time-out auto-exit)
     else {
          if ( prog_step != EXIT_PROG_MODE )
               prog_step = 0;
          }


     // - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
     //  D i s p a t c h e r :  Current step done?
     if ( prog_substep == THIS_STEP_DONE )
          {
          if ( prog_travel_code == EXIT_THIS_MODE )
               {
               prog_step = EXIT_PROG_MODE;
               prog_substep = 0;
               }
          else if ( prog_travel_code == STEP_BACK )
               {
               //  Step Up...
               if ( prog_step > FIRST_L2_MENU_ITEM )
                    prog_step--;
               else prog_step = LAST_L2_MENU_ITEM;
               prog_substep = 0;
               }
          else {
               //  Step Down...
               if ( prog_step < LAST_L2_MENU_ITEM )
                    prog_step++;
               else prog_step = FIRST_L2_MENU_ITEM;
               prog_substep = 0;
               }
          }


     //  E x i t   f r o m   L e v e l - 2   M e n u ?
     if ( prog_step == EXIT_PROG_MODE )
          {
          //  Exit from this menu returns to normal operation
          prog_mode_active = FALSE;
          start_song( general_exit_song );
          }


}


 
//---------------------------------------------------------------------------------------
// d o _ l e v e l _ 3 _ p r o g _ m e n u _ u s e r _ i o
//
//---------------------------------------------------------------------------------------

void do_level_3_prog_menu_user_io( void )

     {
     //  I n i t ? 
     if (prog_step == 0) 
          {
          prog_step = 1;
          prog_substep = 0;
          prog_tmr = 2*16;
          }


     //  A u t o - E x i t ?
     check_prog_auto_exit();

     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();


     //  Now call the user-io handler for the current step...
     if ( need_disp_update )
          {
          if ( prog_step > 1 )
               BIT_SET( misc_leds, DOWN_ARROW_LED+UP_ARROW_LED+MENU_SELECT_LED+MENU_EXIT_LED );

          put_ptr = &main_disp.digit[0];
          
          switch ( prog_step )
               {

               // ------ I N T R O D U C T I O N ------ 
               case 1:      // ........,,,,,,,,
                    msg_sub_digit[0] = '3';
                    disp_msg( level_x_prog_intro_msg, &main_disp.digit[0], 16 );
                    if ( prog_tmr == 0 )
                         {
                         prog_step++;
                         prog_substep = 0;
                         }
                    break;


     #define L3 1
               //  Steps 2..N+1 are the actual menu items L3-1 to L3-N 
               case L3+1:   // ........,,,,,,,,
                    put_text( "A. TECH  RESETS" );               
                    break;
     
               case L3+2:   // ........,,,,,,,,
                    put_text( "B. SPCL PROG" );               
                    break;
     
               case L3+3:   // ........,,,,,,,,
                    put_text( "C. CLOCKSET" );               
                    break;
     
               case L3+4:
                    put_text( "D. DATA COMM" );               
                    break;

               case L3+5:
                    put_text( "E. HEAT CTRL" );               
                    break;

               case L3+6:
                    put_text( "F. TECH MODE" );               
                    break;

               case L3+7:
                    put_text( "G. STATSMODE" );               
                    break;

					case L3+8:
                    put_text( "H. FLASHSOFTWARE" );               
                    break;
						  
               default:
                    //  Else if not "EXIT" code, step is Invalid!
                    if ( prog_step != EXIT_PROG_MODE )
                         prog_step = 0;     
                    break;

               }
          }

#define FIRST_L3_MENU_ITEM (L3+1)
#define LAST_L3_MENU_ITEM  (L3+8)


     //  K e y   H a n d l e r
     //  (new_key is then reset to 0 below...)
     if ( new_key == 0 )
          {
          //  No key pressed... 
          }

     //  - - -  N a v i g a t i o n   K e y s  - - -
     else if ( new_key == UP_ARROW_KEY )
          {
          //  Step Up...
          if ( prog_step > FIRST_L3_MENU_ITEM )
               prog_step--;
          else prog_step = LAST_L3_MENU_ITEM;
          prog_substep = 0;
          }

     else if ( new_key == DOWN_ARROW_KEY )
          {
          //  Step Down...
          if ( prog_step < LAST_L3_MENU_ITEM )
               prog_step++;
          else prog_step = FIRST_L3_MENU_ITEM;
          prog_substep = 0;
          }

     else switch ( new_key )
          {
          case RIGHT_CHECKMARK_KEY:
               //  First, remember where we are right now...
               prog_menu_depth = 0;
               remember_current_prog_mode();

               //  Select the current menu item
               switch ( prog_step )
                    {
                    case L3+1:
                         prog_mode_active = TECH_RESETS_MODE;
                         break;

                    case L3+2:
                         prog_mode_active = SPECIAL_PROG_MODE;
                         break;

                    case L3+3:
                         prog_mode_active = CLOCK_SET_MODE;
                         break;

                    case L3+4:
                         prog_mode_active = DATA_COM_PROG_MODE;
                         break;

                    case L3+5:
                         prog_mode_active = HEAT_CTRL_PROG_MODE;
                         break;

                    case L3+6:
                         prog_mode_active = TECH_MODE;
                         break;

                    case L3+7:
                         prog_mode_active = STATS_MODE;
                         break;

						  case L3+8:
							  	 prog_mode_active = FLASH_SOFTWARE_MODE;
						  		 break;	
								 
						  default:
                         do_bad_key_sound();
                         break;
                    }
               if ( prog_mode_active != LEVEL_3_PROG_MENU )
                    {
                    prog_step = 0;
                    do_menu_activate_sound();
                    }
               break;               
               
          //  - - -  E x i t   K e y s  - - -
          case RIGHT_X_KEY:
               //  Exit from this menu returns to normal operation
               prog_step = EXIT_PROG_MODE;
               break;               


          default:
               do_bad_key_sound();

          }

     new_key = 0;
     

     if ( prog_step == EXIT_PROG_MODE )
          {
          //  Exit from this menu returns to normal operation
          prog_mode_active = FALSE;
          start_song( general_exit_song );
          }
     
     } 





//  end of file 



