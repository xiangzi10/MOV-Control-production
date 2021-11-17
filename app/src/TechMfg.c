/* *********************************************************************** */
/*                                                                         */
/*                            T e c h M f g . C                            */
/*                                                                         */
/*            ( i n c l u d i n g   M f g   T e s t   m o d e )            */
/*                                                                         */
/*  This file provides "Tech Io" mode, as well as "Mfg Test" mode.         */
/* *********************************************************************** */

#define  FILE_TechMfg_C

#include <stdio.h>
#include <string.h>

#include "MyDefs.h"

// >>> DEBUG. cjv.
#include "LovBoard.h"

#include "api_fat.h" // hcc FAT File System includes
#include "Display_public.h"
// #include "psp_usbh_stm32f20x_hw.h"
#include "api_usb_host.h"

#include "SafetyCircuit_public.h"
#include "USBPower_public.h"

//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "Analog.h"      /*  Analog inputs, calibration, etc.  */
#include "CookMode.h"
#include "DataEntr.h"
#include "DefXXXXX.h"    /*  Defaults and customer-specific settings, etc.  */
#include "DigInp.h"      /*  Digital inputs  */
#include "Display.h"
#include "eeFileIo.h"
#include "Errors.h"
#include "FryrMode.h"
#include "HeatCtrl.h"    /*  Heat output on/off control routines  */
#include "HPInfoMode.h"
#include "KeyInp.h"
#include "Misc.h"        /*  "Press and hold to Exit" routines...  */
#include "Msgs.h"
#include "OutpCtrl.h"    /*  Output Control req setpt tmps, etc (Mfg test)  */
#include "Products.h"
#include "Prog.h"        /*  prog_mode_active code and definitions; prog_step vars, etc.  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.
#include "Put.h"
#include "pw_Passwords.h"
#include "PwrOnOff.h"
#include "SpkrCtrl.h"
#include "Stats.h"
#include "sv_SplitVatUserIo.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"

/*  E X T E R N A L   V A R I A B L E S  */
void	prog_sys_ctrl_position_id(void);
extern const char hex_char[16];

extern uint8_t  lowlvl_spkr_vol;


/*  P A S S W O R D   E N T R Y    ( f o r   M F G   M O D E )
 *  Since Mfg Mode is not accessed through the normal Programming Menu, it must take care of
 *  its own password stuff.  These variables and routines are in the ProgMenu.C module.  */
extern const uint8_t *pwd_id_msg_ptr;
extern const uint8_t *pwd_target_ptr;
extern uint8_t  pwd_step_fwd_back_ok;

extern void do_prog_menu_pwd_entry_step( void );
extern void do_reject_pwd_step( void );



/*  E X T E R N A L   R O U T I N E S   */
extern int synopsys_uh_hw_start ( t_usbh_unit_id unit );
extern int synopsys_uh_hw_stop ( t_usbh_unit_id unit );

extern void disp_sys_err_code_and_msg( vat_data_type *this_vat );
extern void play_err_siren( void );
extern void do_quick_config_step( void );


/*
// >>> DEBUG cjv.
extern int stm32uh_hw_start ( void );
extern int stm32uh_hw_stop ( void );
*/



void TestUSBPort( void );
static void do_comm_intf(void );


/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  T e x t 
extern const char lcode_key_text6[MAX_LCODE+1][7];     /*  "1=ENGL", "2=FREN", etc  */
extern const char sys_basket_config_text6[2][7];
extern const char lcode_key_text8[MAX_LCODE+1][9];     /*  "1=ENGL", "2=FREN", etc  */

//   M e s s a g e s

extern const char USB_test_msg[];
// extern const char USB_power_msg[];

extern const char tech_mode_intro_msg[];

extern const char tech_software_id_msg[];

extern const char tech_fryer_type_msg[];

extern const char tech_rtd_i_2pt_cal_msg[];
extern const char tech_rtd_i_ofs_cal_msg[];

extern const char tech_left_safety_circuit_msg[];
extern const char tech_right_safety_circuit_msg[];

extern const char tech_left_oil_tmp_coh_msg[];
extern const char tech_right_oil_tmp_coh_msg[];
extern const char tech_cpu_tmp_coh_msg[];
extern const char tech_ad_ch_x_msg[];

extern const char tech_all_on_test_msg[];
extern const char tech_seg_test_msg[];
extern const char tech_digit_test_msg[];
extern const char tech_dec_pt_test_msg[];
extern const char tech_led_test_msg[];
extern const char tech_pushbutton_test_msg[];

extern const char tech_dig_inputs_msg[];

extern const char tech_drain_sensor_msg[];

extern const char tech_pwr_on_hours_msg[];
extern const char tech_draft_fan_on_hours_msg[];
extern const char tech_gas_modules_on_hours_msg[];
extern const char tech_heat_on_hours_msg[];
extern const char tech_melt_hours_msg[];
extern const char tech_cook_hours_msg[];
extern const char tech_standby_idle_hours_msg[];
extern const char tech_filter_hours_msg[];

extern const char tech_prod_usage_cnts_msg[];
extern const char tech_cook_start_cnts_msg[];
extern const char tech_cook_stop_cnts_msg[];

extern const char tech_pwr_up_cnt_msg[];

extern const char tech_pilot_try_cnt_msg[];
extern const char tech_pilot_success_cnt_msg[];
extern const char tech_xxxx_dropout_cnt_msg[];
extern const char tech_reset_ign_mod_cnt_msg[];

extern const char tech_error_cnt_msg[];

extern const char tech_xxxx_ram_fade_cnt_msg[];

extern const char tech_ram_data_trashed_cnt_msg[];
extern const char tech_data_total_loss_cnt_msg[];

extern const char tech_user_init_cnt_msg[];
extern const char tech_auto_init_cnt_msg[];

extern const char tech_reset_all_stats_id_msg[];
extern const char tech_total_init_id_msg[];

extern const char tech_error_log_msg[];
extern const char tech_pwr_up_log_msg[];

extern const char eeprom_write_error_msg[];

//  manufacturing mode...
extern const char mfg_pwd_msg[];

extern const char mfg_mode_intro_msg[];

extern const char mfg_calibrate_all_six_probes_msg[];

extern const char mfg_left_oil_tmp_2pt_cal_msg[];

extern const char mfg_right_oil_tmp_2pt_cal_msg[];

extern const char mfg_audio_test_msg[];

extern const char mfg_drain_and_return_valves_msg[];

extern const char mfg_fryer_run_test_msg[];

extern const char mfg_drain_vats_msg[];

extern const char is_pot_filled_yes_no_with_beeps_msg[];
extern const char yes_no_then_blanks_short_msg[];

extern const char sp_deg_f_c_msg[];
extern const char sp_language_msg[];
extern const char setup_world_zone_msg[];

extern const char setup_fryer_split_full_msg[];
extern const char setup_fryer_gas_elec_msg[];

extern const char sp_old_down_up_layout_msg[];

extern const char heating_elements_must_be_down_msg[];


// Sounds / Song playing

extern const song_type  general_exit_song[];
extern const song_type  menu_exit_song[];
extern const song_type  mfg_intro_song[];
extern const song_type  good_event_song[];
extern const song_type  short_beep_song[];
extern const song_type  medium_beep_song[];
extern const song_type  cancel_song[];
extern const song_type  query_song[];
extern const song_type  data_entry_accept_song[];
 
extern const song_type  mfg_elec_assy_test_song[];
extern const song_type  mfg_fryer_test_song[];
extern const song_type  mfg_panel_test_song[];

extern const song_type  mfg_audio_test_song[];

extern const song_type  lower_elements_reminder_song[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */







/* ---------------- V A R I A B L E   D E C L A R A T I O N S --------------- */


/*   T E C H   M O D E   &   M F G   T E S T   M O D E
*
*  Manufacturing Test mode is kind of a specialized version of Tech Mode.
*  It uses many of the tech mode routines -- as well as a few of its own --
*  and uses the "tech_mode_step" and "tech_mode_substep" variables, etc.
*
*  Mfg Test mode has its own "active" flag and its own do_mfg_test_mode_user_io
*  routine (called from main).
*
*  Mfg Test mode is designed to be convenient to in-house mfg procedures,
*  and consequently is ordered somewhat differently than normal tech mode.
*  Also, it skips tech-mode features which are of no interrest to mfg --
*  namely the statistics reporting, etc. -- and provides some capabilities
*  which are not normally part of Tech Mode -- ie configuration SCR-6 or -8
*  (which immediately re-initializes the product programs, etc.)
*
*  */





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

/*  p r o g _ t r a v e l _ c o d e :
 *  Additional travel codes defined for use with password entry routine...  */
#define  GO_XX_PROG_MODE    4      /*  Good password entered -- activate the appropriate program mode  */
#define  GO_PWD_REJECT      5      /*  Jump directly to the "reject password" step  */

#define  MFG_GO_ELEC_ASSY_TEST  6
#define  MFG_GO_FRYER_TEST      7
#define  MFG_GO_PANEL_TEST      8





/*  " L o c a l "   V a r i a b l e s  */
/* These variablesa are declared static to hide them from other   */
/* routines, and to let us use simple names without fear of conflict */
/* from other routines.                                              */




static uint8_t  disp_test_step; /*  Display Tests test step  */

// static uint8_t  outp_test_step; /*  Mfg mode Output Cycling test step  */

static uint8_t  pbtn_test_key;







/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
 *  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
 *  the user might have more changes coming.  This avoids writing to eeprom for every single increment
 *  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
 *  we have avoided an unnecessary write to our limited-write-cycles eeprom chip.  */
#define TECH_SYS_SAVE_DELAY_16THS  (3*16)


/*  Same thing for stats (reset high values, hours, counts, etc.)  However, since the stats record is
 *  written to the eeprom many, many times in normal operation (every 2 hours?), we are a lot more
 *  conservative about its "avoid unnecessary writes" -- so we'll wait 15 seconds before saving...  */
#define TECH_STATS_SAVE_DELAY_SECS  (15) 



/*  Key auto-repeat rate for stepping through items... (i.e. fwd and backward)  */
#define TECH_STEP_KEY_REPEAT  FAST_KEY_REPEAT
#define MFG_STEP_KEY_REPEAT  FAST_KEY_REPEAT






/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( TechMfg_Code )

// #pragma function=banked





/*-----------------------------------------------------------------------------
*  s i g n a l _ e e p r o m _ w r i t e _ e r r o r
*
*  Normally, errors are not reported in tech mode or manufacturing test mode.
*  One exception, however, is an eeprom write error.  We need to report this
*  error -- especially in Mfg Test -- so that the user is aware that calibration
*  and initialization data, etc, is not being saved correctly.
*-----------------------------------------------------------------------------*/
static void signal_eeprom_write_error( void )
{
	//  D i s p l a y   U p d a t e
	if ( need_disp_update )
	{
		//  Report the write error -- normal error mode routines are blocked in tech/mfg mode
		put_ptr = &main_disp.digit[2];
		put_text( "E-46" );
		
		if (ee_eeprom_write_error_yna == YN_YES)
		{
			disp_msg( E46W_eepromWriteErrorMsg, &main_disp.digit[8], 8 );
		}
		else if (ee_eeprom_card_error_yna == YN_YES)
		{
			disp_msg( E46C_memoryCardMissingErrorMsg, &main_disp.digit[8], 8 );
		}
		else disp_msg( E46_eepromErrorMsg, &main_disp.digit[8], 8 );
		
		//  B u z z e r   O n ?
		//  Yes -- turn the buzzer on for as long as we show the eror.
		//  As soon as the user presses any key, we will stop calling this routine.
		disp_io_req_spkr_tone = ALERT_TONE;
	}

	//  K e y   H a n d l e r
	if ( new_key != 0 )
	{
		//  Error is cleared by the acknowledgement
		if (ee_eeprom_write_error_yna == YN_YES)
		{
			ee_eeprom_write_error_yna = YN_ACKD;
		}
		else if (ee_eeprom_card_error_yna == YN_YES)
		{
			ee_eeprom_card_error_yna = YN_ACKD;
		}	

		left_vat.sys_err_code = E0_NO_ERROR;
		right_vat.sys_err_code = E0_NO_ERROR;

		new_key = 0;
	}
}


/*-----------------------------------------------------------------------------
*  s h o w _ s o f t w a r e _ i d 
*
*-----------------------------------------------------------------------------*/
static void show_software_id( void )
     {
     //  I n i t ?
     if (prog_substep == 0)
          {
          // reset the id message display
          prog_id_msg_step = 0;

          prog_substep = 1;
          }

     //  D I S P L A Y S
     if ( need_disp_update )
          {
          //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
          //  We only need to turn on whatever leds/dec pts we actively want on.

          //  press & hold [1] to view Henny Penny part number
          //  press & hold [2] to view Software ID
          //  press & hold [3] to view Software Release Level (SRL)
          //  press & hold [10] to view CPU board type
          //  else normal "legend" display

          put_ptr = &main_disp.digit[0];

          if ( key_is_pressed(NUMBER_1_KEY) )
               {
               //  Display the Henny Penny Part Number for software
               BIT_SET( number_btn_leds, N1_BTN_LED );
               put_text( "HP P/N =" );
     
               put_ptr = &main_disp.digit[8];
               put_text( software_hp_part_num_text7 );
               }

          else if ( key_is_pressed(NUMBER_2_KEY) )
               {
               //  Display the Customer ID text
               BIT_SET( number_btn_leds, N2_BTN_LED );
               put_text( "ID =" );
     
               put_ptr = &main_disp.digit[8];
               put_text( software_id_text8 );
               }

          else if ( key_is_pressed(NUMBER_3_KEY) )
               {
               //  Display the SRL -- Software Release Level
               BIT_SET( number_btn_leds, N3_BTN_LED );
               put_text( "SRL =" );
     
               put_ptr = &main_disp.digit[8];
               put_text( software_release_text8 );
               }

          else if ( key_is_pressed(NUMBER_10_KEY) )
               {
               //  Display the CPU board hardware type
               BIT_SET( number_btn_leds, N10_BTN_LED );
               put_text( "CPU BD =" );
 
					// First ARM board was version H (ad_cpu_id == CPU_VER_H).  If other revisions occur, 
					// compare against ad_cpu_id > CPU_VER_H.
               put_ptr = &main_disp.digit[8];
               put_text( "VER. H" );
               }
     
          else {
               disp_prog_step_id( tech_software_id_msg, 8 );

               //  Display the customer ID, just to make it really obvious (no accidental "wrong software")
               put_ptr = &main_disp.digit[8];
               put_text( software_id_text8 );

               //  Buttons 1..3 and 12 are active here.
               //  Navigation button leds are handled by caller.
               number_btn_leds = N1_BTN_LED+N2_BTN_LED+N3_BTN_LED + N10_BTN_LED;
               }

          }

     //  K e y   H a n d l e r
     //  Keys not handled locally here are passed back to caller
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }

     else if ( (new_key == NUMBER_1_KEY) || (new_key == NUMBER_2_KEY)
               || (new_key == NUMBER_3_KEY) || (new_key == NUMBER_10_KEY) )
          {
          //  Reset id step for when we return to legend display
          prog_id_msg_step = 0;    
          new_key = 0;
          }
          
     //  else all other keys passed back to caller for navigation, etc.
     
     }


/*-----------------------------------------------------------------------------------------------------------
 *  s h o w _ f r y e r _ t y p e 
 *
 *  This routine will display the auto-detected fryer type -- if available.  If the detection routine has not
 *  yet been able to make a determination, then a message indicating the "VHD" interlocks are needed will
 *  be displayed.
 *-----------------------------------------------------------------------------------------------------------*/
static void show_fryer_type( void )
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /* reset the id message display */
          prog_id_msg_step = 0;
          prog_tmr = 0;
          prog_substep = 1;
          }

     /*  D I S P L A Y S  */
     if ( need_disp_update )
          {
          /*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
           *  We only need to turn on whatever leds/dec pts we actively want on.  */
          disp_prog_step_id( tech_fryer_type_msg, 8 );

          //  Navigation button leds are handled by caller.

          /*  If available, display the detected fryer type...  */
          put_ptr = &main_disp.digit[8];
          if ( sys1.fryer_type & ft_SPLIT_VAT )
               put_text( "SPLT" );
          else put_text( "FULL" );

          put_ptr = &main_disp.digit[12];
          if ( sys1.fryer_type & ft_GAS )
               put_text( " GAS" );
          else put_text( "ELEC" );
          

          }

     //  K e y   H a n d l e r
     //  No keys handled locally -- all keys passed back to caller for navigation, etc.
     
     }



/*-----------------------------------------------------------------------------
*  d o _ t m p _ i n p _ c a l _ o f s _ h i g h
*
*  This routine lets the user calibrate the current oven_air_tmp input.
*-----------------------------------------------------------------------------*/

static void do_tmp_inp_cal_ofs_high( const char *analog_id_msg_ptr, analog_input_t *tmp_input_ptr,
                                int16_t *user_offset_ptr,  uint8_t *user_offset_yn_ptr, 
                                int16_t *high_tmp_ptr )
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /*  Reset the id message display stuff  */
          prog_id_msg_step = 0;

          prog_substep++;     /* Substep 1 is normal display */
          }

     /* S U B S T A T E S :
      *  Substate #1 is the normal mode.  Substates 2, 3, and 4 are invoked
      *  by pressing and holding the corresponding lower-display button.
      *
      *    1 -- normal temperature display
      *    2 -- p&h button #1: view/set calibration -- as temperature value
      *    3 -- p&h button #2: view/set calibration -- as offset
      *    4 -- p&h button #3: view/reset highest recorded value  */
     
     /*  Substeps 2..4 are "push and hold" substeps -- return to "normal" substep 1 when button released.  */
     if ( (prog_substep > 1) && (key_is_pressed(prog_hold_key) == FALSE) )
          {
          /*  Return to the normal display substep  */
          prog_substep = 1;
          /*  Reset the id message display stuff  */
          prog_id_msg_step = 0;
          }


     /* - - - - - - - -  S u b  1 -- N o r m a l   D i s p l a y  - - - - - - - - - */
     if ( prog_substep == 1 )
          {
          /*  D i s p l a y s  */
          if (need_disp_update)
               {
               //  Navigation button leds are handled by caller.
               number_btn_leds = N1_BTN_LED+N2_BTN_LED+N3_BTN_LED;

               /*  Display the temperature input ID  */
               disp_prog_step_id( analog_id_msg_ptr, 8 );

               /*  If this is the main probe input, and we have an open or shorted probe, we'll alternate
                *  between "E-6" and the displayed status value.  Ass'y people know what E-6 means.  */
               put_ptr =  &main_disp.digit[8];
               if ( (ad_abnormal_yn == YN_YES) && (blink_tmr & BLINK_2SEC) )
                    put_text( "E-47" );
               else if ( (tmp_input_ptr == &rtd[LEFT_TMP]) && (rtd[LEFT_TMP].status >= AINP_FAILED)
                                         && (blink_tmr & BLINK_2SEC) )
                    put_text( "E-6L" );
               else if ( (tmp_input_ptr == &rtd[RIGHT_TMP]) && (rtd[RIGHT_TMP].status >= AINP_FAILED)
                                         && (blink_tmr & BLINK_2SEC) )
                    put_text( "E-6R" );
               else put_tmp_reading( (*tmp_input_ptr).user_value, (*tmp_input_ptr).status  );
               }
     
          //  K e y   H a n d l e r
          //  Only local keys handled here.  All other keys --
          //  i.e. for navigation, etc. -- are left in "new_key" for caller to handle.
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( (new_key == NUMBER_1_KEY) || (new_key == NUMBER_2_KEY)
                              || (new_key == NUMBER_3_KEY) )
               {
               //  Remember what key the user is holding...
               prog_hold_key = new_key;
               //  Keys 1..3 need to go to substeps 2..4
               prog_substep = 2 + (new_key - NUMBER_1_KEY);
               new_key = 0;
               }

          //  Else all other keys passed back to caller

          }     
     
     /* - - - - - - -  S u b  2 -- T m p   C a l i b r a t i o n  - - - - - - - - - - - */
     /* - - - - - - -  S u b  3 -- O f f s e t   C a l i b r a t i o n  - - - - - - - - */

     else if ( (prog_substep == 2) || (prog_substep == 3) )
          {
          /*  Still holding button -- still in Calibrate mode...  */

          /*  D i s p l a y s  */
          if ( need_disp_update )
               {
               /*  Programming arrows ON if value is in normal range (not Hi, Lo, Failed, etc)  */
               if ( (*tmp_input_ptr).status == AINP_NORMAL )
                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

               /*  Either we're displaying regular tmp.user_value, or offset value  */
               if ( prog_substep == 2 )
                    {
                    /*  Currently doing "press and hold button #1"  */
                    BIT_SET( number_btn_leds, N1_BTN_LED );
                    /*  Temperature Calibration  */
                    put_ptr = &main_disp.digit[0];
                    put_text( "CAL ADJ" );
                    put_ptr = &main_disp.digit[8];
                    put_tmp_reading( (*tmp_input_ptr).user_value, (*tmp_input_ptr).status );
                    }
               else {
                    /*  Currently doing "press and hold button #2"  */
                    BIT_SET( number_btn_leds, N2_BTN_LED );
                    /*  Else must be Offset display:  "-xx�F"   */
                    /*  Identify "OFFSET" display  */
                    put_ptr = &main_disp.digit[0];
                    put_text( "OFST ADJ" );

                    prog_tmp1_f = (*user_offset_ptr);
                    if ( prog_tmp1_f < 0 )
                         {
                         /*  If neg calib offset, show "-"   */
                         /*  & conv to positive for display  */
                         main_disp.digit[8] = '-';
                         prog_tmp1_f = -prog_tmp1_f;
                         }
                    put_ptr = &main_disp.digit[9];
                    put_2dig( prog_tmp1_f, ZBLANK_YES );
                    main_disp.digit[11] = CHAR_DEGREE;
                    main_disp.digit[12] = 'F';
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
               if (   ( (*tmp_input_ptr).status == AINP_NORMAL )
                   && ( (*user_offset_ptr) < MAX_POS_RTD_USER_OFFSET_F )  )
                    {
                    /*  Increment the user offset & update sys.checkvalue  */
                    (*user_offset_ptr)++;
                    (*user_offset_yn_ptr) = YN_YES;
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    /*  Also, increment the displayed temperature value.         */
                    /*  (ie don't need to wait for next tmp calc to see change)  */
                    (*tmp_input_ptr).user_value++;
                    }
               else do_bad_key_sound();
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               if (    ( (*tmp_input_ptr).status == AINP_NORMAL )
                    && ( (*user_offset_ptr) > MAX_NEG_RTD_USER_OFFSET_F )  )
                    {
                    /*  Decrement the user offset & update sys.checkvalue  */
                    (*user_offset_ptr)--;
                    (*user_offset_yn_ptr) = YN_YES;
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    /*  Also, decrement the displayed temperature value.         */
                    /*  (ie don't need to wait for next tmp calc to see change)  */
                    (*tmp_input_ptr).user_value--;
                    }
               else do_bad_key_sound();
               }

          else do_bad_key_sound();


          //  While holding button to do calibration, all other keys
          //  are discarded.  Navigation keys are NOT passed back to caller.
          new_key = 0;

          }     
     
     /* - - - - - - - -  S u b  4 -- R e c o r d   H i g h  - - - - - - - - - */
     else if ( prog_substep == 4 )
          {
          /*  D i s p l a y s  */
          if ( need_disp_update )
               {
               put_ptr = &main_disp.digit[0];
               put_text( "HIGHEST" );

               put_ptr = &main_disp.digit[8];
               put_tmp_value( (*high_tmp_ptr) );

               /*  Currently doing "press and hold button #3"  */
               /*  Down arrow ON -- resets highest value to 0  */
               number_btn_leds = N3_BTN_LED;
               BIT_SET( misc_leds, DOWN_ARROW_LED );
               }


          //  K e y   H a n d l e r
          //  (new_key is then reset to 0 below...)
          if ( new_key == 0 )
               {
               //  No key pressed... 
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               /*  Reset stats record high value and calc new checkvalue  */
               (*high_tmp_ptr) = 0;
               st_finish_stats_updates_and_save( TECH_STATS_SAVE_DELAY_SECS ); 
               /*  new checkvalue; ee save; etc  */
               }
 
          else do_bad_key_sound();
          
          new_key = 0;
          }     

     /* - - - - - - - -  S u b > 4 ? ? ?  -- I n v a l i d ? ? ?  - - - - - - - - - */
     else prog_substep = 1;

     
     }




/*-----------------------------------------------------------------------------------------------------------
 *  d o _ r t d _ i _ o f s _ c a l
 *
 *  This routine lets the user calibrate the indicated rtd temperature input.
 *----------------------------------------------------------------------------------------------------------- */

static void do_rtd_i_ofs_cal( uint8_t i )

     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /*  Reset the id message display stuff  */
          prog_id_msg_step = 0;

          prog_substep++;     /* Substep 1 is normal display */
          }

     //  S U B S T E P S :
     //  Substate #1 is the normal mode.  Substates 2, and 3 are invoked 
     //  by pressing and holding the corresponding lower-display button.
     //
     //    1 -- normal temperature display
     //    2 -- press and hold [1] to view/set calibration viewing temperature
     //    3 -- press and hold [2] to view/set calibration viewing calib offset   
     
     //  Substeps 2..4 are "push and hold" substeps -- return to "normal" substep 1 when button released.
     if ( (prog_substep > 1) && (key_is_pressed(prog_hold_key) == FALSE) )
          {
          //  Return to the normal display substep
          prog_substep = 1;
          //  Reset the id message display stuff
          prog_id_msg_step = 0;
          }

     //  If doing a "press and hold", cancel the navigation button leds 
     if ( need_disp_update && (prog_substep > 1) )
          BIT_CLEAR( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED
                     +LEFT_ARROW_LED+RIGHT_ARROW_LED+RIGHT_TMR2_BTN_LED+RIGHT_X_LED );


     /* - - - - - - - -  S u b  1 -- N o r m a l   D i s p l a y  - - - - - - - - - */
     if ( prog_substep == 1 )
          {
          //  D i s p l a y s
          if (need_disp_update)
               {

               //  Navigation button leds are handled by caller.
               BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED );

               //  Normal display...  Show the "adjusted" tmp.user_value as 123.45 
               put_ptr = &msg_sub_digit[0];
               switch ( i )
                    {
                    case LEFT_TMP:
                         put_text( "LF TMP " );
                         break;
                    case RIGHT_TMP:
                         put_text( "RT TMP " );
                         break;
                    }

               disp_prog_step_id( tech_rtd_i_ofs_cal_msg, 8 );

               put_ptr =  &main_disp.digit[8];

               if ( (ad_abnormal_yn == YN_YES) && (blink_tmr & BLINK_2SEC) )
                    put_text( " E-47" );
               else {
                    put_tmp_reading( rtd[i].user_value, rtd[i].status  );
                    }
               }

          //  K e y   H a n d l e r
          //  (new_key is reset to 0 below -- no keys are passed on from this routine)
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_2_KEY) )
               {
               //  Remember what key the user is holding...
               prog_hold_key = new_key;
               //  Keys 1..2 need to go to substeps 2..3
               prog_substep = 2 + (new_key - NUMBER_1_KEY);
               new_key = 0;
               }

          //  Else any other keys -- for navigation, etc. -- are passed back to the caller

          }     
     
     /* - - - - - - -  S u b  2 -- T m p   C a l i b r a t i o n  - - - - - - - - - - - */
     /* - - - - - - -  S u b  3 -- O f f s e t   C a l i b r a t i o n  - - - - - - - - */

     else if ( (prog_substep == 2) || (prog_substep == 3) )
          {
          //  Still holding button -- still in Calibrate mode...

          //  D i s p l a y s 
          if ( need_disp_update )
               {
               //  Programming arrows ON if value is in normal range (not Hi, Lo, Failed, etc)
               if ( (rtd[i].status == AINP_NORMAL) && (blink_tmr & BLINK_2HZ) )
                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

               //  Either we're displaying regular tmp.user_value, or offset value
               if ( prog_substep == 2 )
                    {
                    //  Currently doing "press and hold button #1"
                    BIT_SET( number_btn_leds, N1_BTN_LED );
                    //  Temperature Calibration
                    put_ptr = &main_disp.digit[0];
                    put_text( "CAL ADJ" );
                    put_ptr = &main_disp.digit[8];
                    put_tmp_reading( rtd[i].user_value, rtd[i].status );
                    }
               else {
                    //  Currently doing "press and hold button #2"
                    BIT_SET( number_btn_leds, N2_BTN_LED );
                    //  Else must be Offset display:  "-xx�F" 
                    //  Identify "OFFSET" display
                    put_ptr = &main_disp.digit[0];
                    put_text( "OFST ADJ" );

                    prog_tmp1_f = sys1.rtd_user_offset[i];
                    if ( prog_tmp1_f < 0 )
                         {
                         //  If neg calib offset, show "-"
                         //  & conv to positive for display
                         main_disp.digit[8] = '-';
                         prog_tmp1_f = -prog_tmp1_f;
                         }
                    put_ptr = &main_disp.digit[9];
                    put_2dig( prog_tmp1_f, ZBLANK_YES );
                    main_disp.digit[11] = CHAR_DEGREE;
                    main_disp.digit[12] = 'F';
                    }

               }

          //  K e y   H a n d l e r
          //  (new_key is reset to 0 below -- no keys are passed on from this routine)
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( new_key == UP_ARROW_KEY )
               {
               if (   ( rtd[i].status == AINP_NORMAL )
                   && ( sys1.rtd_user_offset[i] < MAX_POS_RTD_USER_OFFSET_F )  )
                    {
                    //  Increment the user offset & update sys.checkvalue
                    sys1.rtd_user_offset[i]++;
                    sys1.rtd_user_offset_yn[i] = YN_YES;
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    //  Also, increment the displayed temperature value.
                    //  (ie don't need to wait for next tmp calc to see change)
                    rtd[i].user_value++;
                    }
               else do_bad_key_sound();
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               if (   ( rtd[i].status == AINP_NORMAL )
                   && ( sys1.rtd_user_offset[i] > MAX_NEG_RTD_USER_OFFSET_F )  )
                    {
                    //  Decrement the user offset & update sys.checkvalue
                    sys1.rtd_user_offset[i]--;
                    sys1.rtd_user_offset_yn[i] = YN_YES;
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    //  Also, decrement the displayed temperature value.
                    //  (ie don't need to wait for next tmp calc to see change)
                    rtd[i].user_value--;
                    }
               else do_bad_key_sound();
               }

          else do_bad_key_sound();

          new_key = 0;
          }     
     
     /* - - - - - - - -  S u b > 3 ? ? ?  -- I n v a l i d ? ? ?  - - - - - - - - - */
     else prog_substep = 1;
     
     }


/*-----------------------------------------------------------------------------
*  d o _ p u s h b u t t o n _ t e s t
*
*-----------------------------------------------------------------------------*/

#define PUSHBUTTON_TEST_HANG_16THS (32)

static void do_pushbutton_test( const uint8_t nav_mode )
                    //  LEFT_RIGHT_NAV_MODE or UP_DOWN_NAV_MODE
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /* reset the id message display */
          prog_id_msg_step = 0;
          pbtn_test_key = 0;
          prog_tmr = 0;
          /*  Begin on the legend step  */
          prog_substep = 1;
          }

     /*  SubStep 2 is the "testing" step -- showing the pushbutton indications .  */
     /*  See if its time to drop back to the "legends" step (key inputs idle...)  */
     if ( (prog_substep == 2) && (prog_tmr == 0) )
          {
          prog_substep = 1;   /*  return to "legend" step  */
          prog_id_msg_step = 0;    /*  force fresh id msg  */
          }

     /*  D I S P L A Y S  */
     if ( need_disp_update )
          {
          /*  NOTE:  We only update the displays every 1/8th of a second.  */
          /*  We generally check which keys are currently being held here  */
          /*  and update the display indicators appropriately.  If the     */
          /*  user presses and releases a button quickly -- ie held for    */
          /*  less than 1/8 second -- it may be released already.  It      */
          /*  would still be nice to give some recognition of that button  */
          /*  press, so we remember it in "pbtn_test_key" and we'll check  */
          /*  it (and reset it) here.                                      */

          /*  NOTE:  ALL leds and decimal points are turned OFF   */
          /*  at the top of the Main Loop.  We only need to turn  */
          /*  on whatever leds/dec pts we actively want on.       */

          if ( prog_substep == 2 )
               {
               /*  Make sure all LED's are off -- we'll use LEDs variable below
                *  to detect whether or not we found any keys pressed here...  */
               misc_leds = 0;
               number_btn_leds = 0;

               /*  Currently in "button test" mode...  */
               put_ptr = &main_disp.digit[0];
               put_text( "_--_____---- --_" );

               //    A B 1 2 3 4 5      L D U R   X Y 
               //  P     6 7 8 9 0                    P
               //  _ _ _ _ _ _ _ _      _ _ _ _ _ _ _ _ 

               /*  Indicate which keys are currently pressed...  */

               //  T I M E R   B U T T O N S   ( A B C D )
               if ( key_is_pressed(LEFT_TMR1_KEY) || (pbtn_test_key==LEFT_TMR1_KEY) )
                    {
                    BIT_SET( misc_leds, LEFT_TMR1_BTN_LED );
                    main_disp.digit[1] = 'A';
                    }

               if ( key_is_pressed(LEFT_TMR2_KEY) || (pbtn_test_key==LEFT_TMR2_KEY) )
                    {
                    BIT_SET( misc_leds, LEFT_TMR2_BTN_LED );
                    main_disp.digit[2] = 'B';
                    }

               if ( key_is_pressed(RIGHT_TMR1_KEY) || (pbtn_test_key==RIGHT_TMR1_KEY) )
                    {
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                    main_disp.digit[13] = 'X';
                    }
               if ( key_is_pressed(RIGHT_TMR2_KEY) || (pbtn_test_key==RIGHT_TMR2_KEY) )
                    {
                    BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );
                    main_disp.digit[14] = 'Y';
                    }

               //  P R O G R A M M I N G   B U T T O N S    
               if ( key_is_pressed(LEFT_ARROW_KEY) || (pbtn_test_key==LEFT_ARROW_KEY) )
                    {
                    BIT_SET( misc_leds, LEFT_ARROW_LED );
                    main_disp.digit[8] = 'L';
                    }
               if ( key_is_pressed(UP_ARROW_KEY) || (pbtn_test_key==UP_ARROW_KEY) )
                    {
                    BIT_SET( misc_leds, UP_ARROW_LED );
                    if ( up_arrow_keycode == TMP_KEY )
                         main_disp.digit[9] = 'U';			// Up-Down decal operation.
                    else main_disp.digit[10] = 'U';		// Down-Up decal or EA operation.
                    }
               if ( key_is_pressed(DOWN_ARROW_KEY) || (pbtn_test_key==DOWN_ARROW_KEY) )
                    {
                    BIT_SET( misc_leds, DOWN_ARROW_LED );
                    if ( down_arrow_keycode == INFO_KEY )
                         main_disp.digit[10] = 'D';		// Up-Down decal operation.
                    else main_disp.digit[9] = 'D';			// Down-Up decal or EA operation.
                    }
               if ( key_is_pressed(RIGHT_ARROW_KEY) || (pbtn_test_key==RIGHT_ARROW_KEY) )
                    {
                    BIT_SET( misc_leds, RIGHT_ARROW_LED );
                    main_disp.digit[11] = 'R';
                    }

               //  F I L T E R   B U T T O N S   &   N U M B E R   B U T T O N S
               if ( key_is_pressed(NUMBER_1_KEY) || (pbtn_test_key==NUMBER_1_KEY) )
                    {
                    BIT_SET( number_btn_leds, N1_BTN_LED );
                    main_disp.digit[3] = '1';
                    }
               if ( key_is_pressed(NUMBER_2_KEY) || (pbtn_test_key==NUMBER_2_KEY) )
                    {
                    BIT_SET( number_btn_leds, N2_BTN_LED );
                    main_disp.digit[4] = '2';
                    }
               if ( key_is_pressed(NUMBER_3_KEY) || (pbtn_test_key==NUMBER_3_KEY) )
                    {
                    BIT_SET( number_btn_leds, N3_BTN_LED );
                    main_disp.digit[5] = '3';
                    }
               if ( key_is_pressed(NUMBER_4_KEY) || (pbtn_test_key==NUMBER_4_KEY) )
                    {
                    BIT_SET( number_btn_leds, N4_BTN_LED );
                    main_disp.digit[6] = '4';
                    }
               if ( key_is_pressed(NUMBER_5_KEY) || (pbtn_test_key==NUMBER_5_KEY) )
                    {
                    BIT_SET( number_btn_leds, N5_BTN_LED );
                    main_disp.digit[7] = '5';
                    }


               if ( key_is_pressed(NUMBER_6_KEY) || (pbtn_test_key==NUMBER_6_KEY) )
                    {
                    BIT_SET( number_btn_leds, N6_BTN_LED );
                    main_disp.digit[3] = '6';
                    }

               if ( key_is_pressed(NUMBER_7_KEY) || (pbtn_test_key==NUMBER_7_KEY) )
                    {
                    BIT_SET( number_btn_leds, N7_BTN_LED );
                    main_disp.digit[4] = '7';
                    }

               if ( key_is_pressed(NUMBER_8_KEY) || (pbtn_test_key==NUMBER_8_KEY) )
                    {
                    BIT_SET( number_btn_leds, N8_BTN_LED );
                    main_disp.digit[5] = '8';
                    }

               if ( key_is_pressed(NUMBER_9_KEY) || (pbtn_test_key==NUMBER_9_KEY) )
                    {
                    BIT_SET( number_btn_leds, N9_BTN_LED );
                    main_disp.digit[6] = '9';
                    }

               if ( key_is_pressed(NUMBER_10_KEY) || (pbtn_test_key==NUMBER_10_KEY) )
                    {
                    BIT_SET( number_btn_leds, N10_BTN_LED );
                    main_disp.digit[7] = '0';
                    }


               //   P O W E R   B U T T O N S
               if ( key_is_pressed(LEFT_ON_OFF_KEY) || (pbtn_test_key==LEFT_ON_OFF_KEY) )
                    {
                    BIT_SET( misc_leds, LEFT_ON_OFF_BTN_LED );
                    main_disp.digit[0] = 'P';
                    }

               if ( key_is_pressed(RIGHT_ON_OFF_KEY) || (pbtn_test_key==RIGHT_ON_OFF_KEY) )
                    {
                    BIT_SET( misc_leds, RIGHT_ON_OFF_BTN_LED );
                    main_disp.digit[15] = 'P';
                    }

               //  If we found any keys pressed, keep the hang timer stuffed full.
               //  We'll let it count down only when no keys are pressed...
               if ( (misc_leds != 0)  || (number_btn_leds != 0) )
                    prog_tmr = PUSHBUTTON_TEST_HANG_16THS;

               //  Reset the "remembered" key press (if any) 
               pbtn_test_key = 0;
               }

          else {
               //  Else normal "legend" step -- not testing yet...
               disp_prog_step_id( tech_pushbutton_test_msg, 8 );
               put_ptr = &main_disp.digit[8];
               put_text( "BTNS" );
               //  Navigation button leds are handled by caller.
               }

          }

     //  K e y   H a n d l e r
     //  (new_key is reset to 0 below -- no keys are passed on from this routine)
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }

     //  - - -  E x i t   K e y s  - - -
     //  Exit Keys work ONLY if we are on the "Legend" display (substep 1).
     //  If currently on Key Test (substep 2), just show buttons have been pressed.
     else if ( (prog_substep == 1) && (nav_mode == LEFT_RIGHT_NAV_MODE) 
               && ((new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY)) )
          {
          //  If key is any of the possible navigation keys,
          //  leave the key in the "new_key" variable for caller to handle.
          //  ==> Mfg Mode uses Left and Right for navigation.
          }

     else if ( (prog_substep == 1) && (nav_mode == UP_DOWN_NAV_MODE)  
               && ((new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY)
                               || (new_key == RIGHT_X_KEY)) )
          {
          //  If key is any of the possible navigation keys,
          //  leave the key in the "new_key" variable for caller to handle.
          //  ==> Tech Mode uses Up, Down, and X (Exit) for navigation.
          }

     else {
          //  Most buttons simply force us to "indicator" display mode --
          //  (we might already be in this mode...)
          prog_substep = 2;
          //  Load up the "hang timer"... We'll also keep it 
          //  stuffed full as long as any buttons are pressed.
          prog_tmr = PUSHBUTTON_TEST_HANG_16THS;

          new_key = 0;
          }

     }




/*-----------------------------------------------------------------------------
*  d o _ d i s p l a y _ t e s t s 
*
*    disp_test_num 0 = "all-on" test
*    disp_test_num 1 = segments test
*    disp_test_num 2 = digits test
*    disp_test_num 3 = dec pts test
*    disp_test_num 4 = leds test
*-----------------------------------------------------------------------------*/

#define DISP_ALL_ON_HANG_16THS     (4)
#define DISP_STEP_HANG_16THS      (16)
#define DISP_TEST_AUTO_STEP_16THS  (8)


uint8_t max_step_this_test;

static void do_disp_test( uint8_t disp_test_num )
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /*  reset the id message display  */
          prog_id_msg_step = 0;
          
          /*  begin on the "legend" substep  */
          prog_substep = 1;
          }


     /*  Whatever test we're doing, figure out the last step in the sequence...  */
     switch ( disp_test_num )
          {
          case 0:   /*  All On  */
               max_step_this_test = 0;
               break;
          case 1:   /*  Segments Test  */
               max_step_this_test = max_seg_test_step;
               break;
          case 2:   /*  Digits Test  */
               max_step_this_test = max_digit_test_step;
               break;
          case 3:   /*  Decimal Points Test  */
               max_step_this_test = max_dec_pt_test_step;
               break;          
          case 4:   /*  LED's Test  */
               max_step_this_test = max_led_test_step;
               break;
          }
     
     

     /*  W h a t   m o d e   a r e   w e   i n ?   */
     if ( prog_substep == 2 )
          {
          /*  O n - D e m a n d   (ALL ON test)  
           *  This type of test stays on for as long as the user holds a button in.
           *  Has the user released the button yet?  If not, keep hang timer stuffed full.  */
          if ( key_is_pressed(prog_hold_key) )
               prog_tmr = DISP_ALL_ON_HANG_16THS;
          if ( prog_tmr == 0 )
               {
               prog_substep = 1;
               prog_id_msg_step = 0;    /*  force fresh id message  */
               }
          }               
     else if ( prog_substep == 3 )
          {
          /*  A u t o - S t e p :  time for next step?  */
          /*  If auto-step tmr = 0, go to next step.    */
          if ( prog_tmr == 0 )
               {
               disp_test_step++;
               prog_tmr = DISP_TEST_AUTO_STEP_16THS;
               /*  If test pattern complete, back to legends  */
               if ( disp_test_step > max_step_this_test )
                    {
                    prog_substep = 1;
                    prog_id_msg_step = 0;    /*  force fresh id message  */
                    }
               }
          }               
     else if ( prog_substep == 4 )
          {
          /*  M a n u a l - S t e p :  time to return to legend?  */
          /*  If key is still held in, keep the hang timer stuffed full.  */
          if ( key_is_pressed(prog_hold_key) )
               prog_tmr = DISP_STEP_HANG_16THS;
          /*  If hang delay timer hits 0, back to legends step... */
          if ( prog_tmr == 0 )
               {
               prog_substep = 1;
               prog_id_msg_step = 0;    /*  force fresh id message  */
               }
          }               
     else {
          /*  *Invalid?*  Else if not 2 or 3 or 4, should be == 1...  */
          prog_substep = 1;
          }
     

     /*  D I S P L A Y S  */
     if (need_disp_update)
          {
          if ( prog_substep == 1 )
               {
               //  Navigation button leds are handled by caller.
               
               /*  L e g e n d   D i s p l a y   */
               /*  NOTE:  ALL leds and decimal points are turned OFF   */
               /*  at the top of the Main Loop.  We only need to turn  */
               /*  on whatever leds/dec pts we actively want on.       */
               put_ptr = &main_disp.digit[8];
               switch ( disp_test_num )
                    {
                    case 0:
                         put_text( "ALL" );
                         disp_prog_step_id( tech_all_on_test_msg, 8 );
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                        break;
                    case 1:
                         put_text( "SEGS" );
                         disp_prog_step_id( tech_seg_test_msg, 8 );
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                         break;
                    case 2:
                         put_text( "DIGS" );
                         disp_prog_step_id( tech_digit_test_msg, 8 );
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                         break;
                    case 3:
                         put_text( "D-PTS" );
                         disp_prog_step_id( tech_dec_pt_test_msg, 8 );
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                         break;          
                    case 4:
                         put_text( "LEDS" );
                         disp_prog_step_id( tech_led_test_msg, 8 );
                         BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                         break;
                    }
               }

          else {
               /*  T e s t   P a t t e r n   D i s p l a y   */
               /*  On Demand, Manual Step, or Automatic Step through test pattern  */

               /*  Keep all the LED's cleared -- Heat led, Arrow leds, etc.,    */
               /*  might have already been turned on by normal tech mode code.  */
               misc_leds = 0;
               number_btn_leds = 0;
               /*  Now display the appropriate test pattern information  */
               switch ( disp_test_num )
                    {
                    case 0: disp_all_on_test(  );
                            break;
                    case 1: disp_seg_test( disp_test_step );
                            break;
                    case 2: disp_digit_test( disp_test_step );
                            break;
                    case 3: disp_dec_pt_test( disp_test_step );
                            break;
                    case 4: disp_led_test( disp_test_step );
                            break;
                    }        
               }               
          }


     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new keys pressed...
          }
          
     else if ( new_key == RIGHT_TMR1_KEY )
          {
          //  RIGHT START/STOP BUTTON :  Automatic testing... 
          if ( disp_test_num == 0 )
               {
               //  If ALL-ON TEST:  any button goes to "on demand" mode
               prog_substep = 2;
               prog_tmr = DISP_ALL_ON_HANG_16THS;
               prog_hold_key = new_key;
               }
          else {
               //  Else other tests:  TMP button begins Auto-Step
               if ( prog_substep != 3 )
                    {
                    //  Begin the auto-cycling
                    prog_substep = 3;
                    disp_test_step = 0;
                    prog_tmr = DISP_TEST_AUTO_STEP_16THS;
                    }
               else {
                    //  Already auto-cycling -- cancel it; back to legend.
                    prog_substep = 1;
                    prog_id_msg_step = 0;    //  force fresh id message
                    }
               }
          new_key = 0;
          }

     else if ( (new_key >= first_prod_key) && (new_key <= last_prod_key) )
          {
          //  NUMBER KEYS:  Manual STEP through test sequence...
          if ( disp_test_num == 0 )
               {
               //  If ALL-ON TEST:  any button goes to "on demand" mode
               prog_substep = 2;
               }
          else {
               //  Else other tests: bottom buttons begin or advance Manual-Step
               if ( prog_substep != 4 )
                    {
                    //  Just starting this test sequence...
                    prog_substep = 4;
                    disp_test_step = 0;
                    }
               else {
                    //  Else already doing manual-step: advance to the next test step.
                    disp_test_step++;
                    if ( disp_test_step > max_step_this_test )
                         disp_test_step = 0;
                    }     
               }
          //  Load up the hang-time timer...
          prog_tmr = DISP_STEP_HANG_16THS;
          prog_hold_key = new_key;

          new_key = 0;
          }

     //  Else all other keys -- i.e. for navigation, etc. --
     //     are passed back to caller for handling

     }




/*-----------------------------------------------------------------------------
*  d o _ t e c h _ m o d e _ u s e r _ i o
*
*  This routine provides Tech io (diagnostic services support) mode.
*-----------------------------------------------------------------------------*/

void do_tech_mode_user_io( void )

     {
     /*  I n i t ?  */
     if (prog_step == 0) 
          {
          /*  Start out on the password access step  */
          prog_step = 1;
          prog_substep = 0;
          }


     /*  H e a t   L E D
      *  For all normal operating modes -- including menu activations --  we'll update the HEAT_ON_LED 
      *  to indicate status of the heating system.  The "update_heat_led" routine is located in the 
      *  "outputs control" module, since what we do with the HEAT_ON_LED is highly dependent on the 
      *  type of heating system we have, etc.  For example, with a gas system we might blink the LED while
      *  trying to establish the pilot flame.  Once the pilot has been established, we will simply turn 
      *  the HEAT_ON_LED on and off to match the current ON/OFF status of the main burner output.  */
     if ( need_disp_update )
          upd_outps_leds();

     /*  "Step = 99" is the "exiting" step (due to auto-exit or user exit).    */
     /*  (Handle separately here to make "switch/case" below more efficient.)  */
     if ( prog_step == EXIT_PROG_MODE )
          {
          }

     /*  The only error we report in TECH MODE is an "eeprom write error" --  */
     /*  ie init or write to eeprom did not work.                             */
     /*  Error flag is reset (& we resume normal) when user presses any key.  */
     else if (( ee_eeprom_write_error_yna == YN_YES ) || (ee_eeprom_card_error_yna == YN_YES))
          {
          signal_eeprom_write_error();          
          }


     /*  Else handle the current tech mode step  */
     else {
          //  Tech Mode is navigated using UP ARROW and DOWN ARROW keys.
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+RIGHT_X_LED+RIGHT_TMR2_BTN_LED );
               }

          /*  First of all, set the "logical step id number" for user display.        */
          /*  For example, the first real parameter step below is on prog_step == 2,  */
          /*  but the user needs to see this as "T-1", so we'll set prog_id_num = 1.  */ 
          /*  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)     */
          prog_id_num = prog_step - 1;       /*  prog step 2  ==>  id num 1, etc.  */

          /*  Now handle the current tech mode step  */
          switch ( prog_step )
               {
               /* ------------ I N T R O D U C T I O N : ----------- */
               /* - - - Introduction Msg on entry to Tech Mode - - - */
               case 1:
                    do_prog_mode_intro( tech_mode_intro_msg );
                    break;
     
#define T 1
     
               /* - - - Software ID - - - */
               case T+1:
                    show_software_id();
                    break;

               /* - - - Fryer Type (GAS or ELEC) - - - */
               case T+2:
                    show_fryer_type();
                    break;

               /* - - - Pushbuttons Test - - - */
               case T+3:
                    //  Override: by setting the "ignore" flag, we will be able to turn 
                    //  the power buttons on and off on this step -- to test them -- 
                    //  without the controller to do the normal power off, power on stuff.
                    req_pwr_sw_on_off_ignore = TRUE;

                    do_pushbutton_test( UP_DOWN_NAV_MODE );
                    break;

               /* - - - Display Tests - - - */
               case T+4:
                    do_disp_test( 0 );    /*  "All On" Test  */
                    break;
     
               case T+5:
                    do_disp_test( 1 );    /*  Segments Test  */
                    break;
     
               case T+6:
                    do_disp_test( 2 );    /*  Digits Test  */
                    break;
     
               case T+7:
                    do_disp_test( 3 );    /*  Decimal Points Test  */
                    break;
     
               case T+8:
                    do_disp_test( 4 );    /*  Leds Test  */
                    break;
     
               // - - - Probe Calibrations - - -
               case T+9:
                    do_rtd_i_ofs_cal( LEFT_TMP );
                    break;

               case T+10:
                    do_rtd_i_ofs_cal( RIGHT_TMP );
                    break;

               case T+11:
                    /*  User offset calibration, view max recorded temp  */
                    do_tmp_inp_cal_ofs_high( tech_cpu_tmp_coh_msg, &cpu_tmp,
                                               &sys1.cpu_tmp_user_offset, &sys1.cpu_tmp_user_offset_yn,
                                               &stats1.highest_cpu_tmp_f );
                    break;
     
               case T+12:
                    /*  View any a-to-d channel in volts...  */
                    show_ad_ch_x_inp_info( UP_DOWN_NAV_MODE );
                    break;


               /* - - - Digital inputs  - - - */
               case T+13:
                    //  View digital input bits... 
                    show_io_board_inps_info( UP_DOWN_NAV_MODE,   //  Show Left?  Show Gas?
                                             (sys1.fryer_type & ft_SPLIT_VAT), (sys1.fryer_type & ft_GAS) );
                    break;
     
               /* - - - Output Tests - - - */
               case T+14:
                    if ( sys1.fryer_type & ft_GAS )
                         show_gas_heat_outps_info( 'E', (sys1.fryer_type & ft_SPLIT_VAT) );  
                    else show_elec_heat_outps_info( 'E', (sys1.fryer_type & ft_SPLIT_VAT) );  
                                                  //  'E' ==> Either mode allowed (manual or automatic).
                    break;                        //  Start in auto, but manual ctrl of outputs is allowed
     

               // - - -  P r o g r a m   N e w   P a s s w o r d  - - -               
               case T+15:

                    pw_prog_sys_password_var( 'T' );      // 'T'ech password 

                    break;


               /* - - - Total Initialize (Init all settings AND reset stats) - - - */
               case T+16:
                    do_sys_or_total_init_step( 'T' );       /*  'T' = Total init...  */

                    break;
     
     
               default:
                    /* Invalid? Reset to "init" step */
                    prog_step = 0;     
                    break;
     
               } /* end of switch */
     
#define FIRST_TECH_STEP (T+1)          /*  prog_step value for first actual test step  */
#define LAST_TECH_STEP  (T+16)         /*  prog_step value for last actual test step  */

          }

     //  - - -  U n h a n d l e d   K e y s  - - -
     //  TECH MODE uses the McDonalds style Up/Down button navigation
     if ( new_key == UP_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_BACK;
          }

     else if ( new_key == DOWN_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = STEP_FWD;
          }

     else if ( new_key == RIGHT_X_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          prog_travel_code = EXIT_THIS_MODE;
          }

     else if ( new_key != 0 )
          {
          do_bad_key_sound();
          }

     new_key = 0;

     
     /* ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ---- */
     /*  This code watches for a signal that the current programming step is    */
     /*  done.  When the current step IS done, this code examines the request   */
     /*  in the "travel_code" variable, and decides what the next "prog_step"   */
     /*  value must be in order to meet that request.                           */
     if ( prog_substep == THIS_STEP_DONE )
          {
          //  ---------------- Exit from Product Prog Mode? -------------------
          if ( prog_travel_code == EXIT_THIS_MODE )
               {
               prog_step = EXIT_PROG_MODE;
               get_key();
               get_key();
               }

          else if ( prog_travel_code == STEP_BACK )
               {
               /*  STEP BACK...  */
               if ( prog_step > FIRST_TECH_STEP )
                    prog_step--;
               else prog_step = LAST_TECH_STEP;
               }

          else {
               /*  STEP_FWD...  */
               if ( prog_step < LAST_TECH_STEP )
                    prog_step++;
               else prog_step = FIRST_TECH_STEP;
               }

          /*  Reset the substep...  */
          prog_substep = 0;

          /*  No "prog_step_letter" subordinate parameters in this prog mode...  */
          prog_step_letter = 0;
          }


     //  E x i t ?   Step == "EXIT"  ==> time to exit Stats mode.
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

     
     }    /* end of do_tech_mode_user_io */


/*  Release the "T" define we were using for case statements  */
#undef T




//---------------------------------------------------------------------------------------
//   m f g _ s h o w _ b r i e f _ s t e p _ i d
//
//  This routine displays a very simple mfg test step ID in the left display window.
//  If currently in EA test mode, the display shows "EA-1", "EA-2", etc.
//  If currently in Fryer Test mode, the display shows "FT-1", "FT-2", etc.
//
//  Caller should use "prog_id_msg_tmr" for the display timer.  This routine will
//  only display blanks during the last 1/4 second of time in the prog_id_msg_tmr.
//---------------------------------------------------------------------------------------

void mfg_show_brief_step_id( void )
     {
     //  Brief blank period during last 1/4 second
     if ( prog_id_msg_tmr >= 4 )
          {
          put_ptr = &main_disp.digit[0];

          if ( prog_mfg_mode_type == MFG_FRYER_TEST )
               put_text( "FT-" );  //  Fryer Test
          else if ( prog_mfg_mode_type == MFG_PANEL_TEST )
               put_text( "PT-" );  //  Fryer Test
          else put_text( "EA-" );  //  Elec Assy board test

          //  Now display the logical ID number
          if ( prog_id_num <= 9 )
               put_1dig( prog_id_num );
          else put_2dig( prog_id_num, ZBLANK_NO );
          }
      }

/*-----------------------------------------------------------------------------
 *  c h o o s e _ e a _ f r y e r _ o r _ p a n e l _ t e s t
 *
 *-----------------------------------------------------------------------------*/

#define TEST_CHOICE_HANG_16THS (16)

static void choose_ea_fryer_or_panel_test( void )
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /* reset the id message display */
          prog_id_msg_step = 0;

          prog_substep = 1;
          }

     /*  D I S P L A Y S  */
     if ( need_disp_update )
          {
          /*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
           *  We only need to turn on whatever leds/dec pts we actively want on.  */
          put_ptr = &main_disp.digit[0];
          if ( prog_substep == 2 )
               {
               //  Hang time -- user just made a selection...
               if ( prog_travel_code == MFG_GO_ELEC_ASSY_TEST )
                    {
                    put_text( " EL ASSY  TEST" );
                    BIT_SET( number_btn_leds, N1_BTN_LED );
                    BIT_SET( misc_leds, LEFT_TMR1_BTN_LED+LEFT_TMR2_BTN_LED );
                    }
               else if ( prog_travel_code == MFG_GO_FRYER_TEST )
                    {
                    put_text( " FRYER    TEST"   );
                    BIT_SET( number_btn_leds, N2_BTN_LED );
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
                    }
               else {
                    put_text( " PANEL    TEST"   );
                    BIT_SET( number_btn_leds, N3_BTN_LED );
                    BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );
                    }
               if ( prog_tmr == 0 )
                    prog_substep = THIS_STEP_DONE;
               }
          else {
               //  User still hasn't made a selection yet...
               put_text( "EL ASSY FRYR PNL" );

               //  Want user to select the [1] EA Test, [2] Fryer Test, or [3] Panel Test button 
               BIT_SET( misc_leds, LEFT_TMR1_BTN_LED + LEFT_TMR2_BTN_LED
                                 + RIGHT_TMR1_BTN_LED + RIGHT_TMR2_BTN_LED );

               BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED+N3_BTN_LED );

               /* ******************************************************
               if ( blink_tmr & BLINK_4HZ )
                    {
                    if ( blink_tmr & BLINK_1HZ )
                         BIT_CLEAR( number_btn_leds, N1_BTN_LED );
                    else BIT_CLEAR( number_btn_leds, N2_BTN_LED );  
                    }
                  ****************************************************** */
               }
               
          }


     //  K E Y   H A N D L E R
     //  Now see what new key (if any) was pressed.
     if ( (new_key != 0) && (prog_substep > 1) )
          do_bad_key_sound();
     
     else switch ( new_key )
          {
          case 0:
               /* no key pressed... */
               break;

          //  We have 2 "press and hold" substeps, activated by buttons [1] to [2].
          case NUMBER_1_KEY:
          case LEFT_TMR1_KEY:
          case LEFT_TMR2_KEY:
               //  This step DONE.  Tell dispatcher to jump to start of Controller tests
               prog_travel_code = MFG_GO_ELEC_ASSY_TEST;
               start_song( mfg_elec_assy_test_song );

               //  We'll hang around here briefly to display user's selection 
               prog_substep = 2;
               prog_tmr = TEST_CHOICE_HANG_16THS;
               break;

          case NUMBER_2_KEY:
          case RIGHT_TMR1_KEY:
               //  This step DONE.  Tell dispatcher to jump to start of Fryer tests
               prog_travel_code = MFG_GO_FRYER_TEST;
               start_song( mfg_fryer_test_song );
               //  We'll hang around here briefly to display user's selection
               prog_substep = 2;
               prog_tmr = TEST_CHOICE_HANG_16THS;
               break;    

          case NUMBER_3_KEY:
          case RIGHT_TMR2_KEY:
               //  This step DONE.  Tell dispatcher to jump to start of Fryer tests
               prog_travel_code = MFG_GO_PANEL_TEST;
               start_song( mfg_panel_test_song );
               //  We'll hang around here briefly to display user's selection
               prog_substep = 2;
               prog_tmr = TEST_CHOICE_HANG_16THS;
               break;    

          default:
               do_bad_key_sound();
          }

     new_key = 0;

     }

//---------------------------------------------------------------------------------------
//  m f g _ c a l i b r a t e _ a l l _ s i x _ p r o b e s
//
//  This routine lets the user calibrate all six RTD inputs at the same time
//---------------------------------------------------------------------------------------

static void mfg_calibrate_both_probes( void )

     #define CAL2_STABILIZE_16THS  (2*16)
     {
     //  This var must be static
     static uint8_t view_num;         //  Logical order index: LTmp, LLvl1, LLvl2, RTmp, RLvl1, RLvl2
     int16_t        TempInt16;

     //  These variables declared "static" for efficiency only
     static uint8_t in_100_range_cnt;      //  # probes within range for 100� calibration
     static uint8_t in_500_range_cnt;      //  # probes within range for 500� calibration
     static uint8_t on_100_cnt;            //  # probes exactly on 100�
     static uint8_t on_500_cnt;            //  # probes exactly on 500�
     static uint8_t in_100_range[2];       //  rtd[n] within range for 100� calibration
     static uint8_t in_500_range[2];       //  rtd[n] within range for 500� calibration
     static uint8_t on_100_or_500[2];      //  rtd[n] exactly on 100� or 500�

     static uint8_t rtd_num;          //  index into rtd[n] analog inputs array (not same as view order)

     static uint8_t i;                //  working index

     //  NOTE: The rtd[] array is NOT indexed the same as the button order we use.
     //  rtd[0] is left tmp probe, rtd[1] is right tmp probe, rtd[2] is left level 1, etc.
     

     //  These arrays are indexed 0..5 by BUTTON ORDER -- not the same as rtd[] index order
     //Const char probe_id[6][8] = { "LF TMP ", "LF LVL1", "LF LVL2", "RT TMP ", "RT LVL1", "RT LVL2" };
     //const uint8_t probe_num[6] = { LEFT_TMP, LEFT_LEVEL1, LEFT_LEVEL2, RIGHT_TMP, RIGHT_LEVEL1, RIGHT_LEVEL2 };
     const char probe_id[2][8]  = { "LF TMP ", "RT TMP " };
     const uint8_t probe_num[2] = { LEFT_TMP, RIGHT_TMP };


     //  I n i t ? 
     if (prog_substep == 0)
          {
          //  Reset the id message display stuff
          prog_id_msg_step = 0;
          prog_hold_key = 0;
          prog_tmr = CAL2_STABILIZE_16THS;
          prog_substep = 1;
          }


     //  Summarize the status of each probe
     in_100_range_cnt = 0;    //  # probes within range for 100� calibration
     in_500_range_cnt = 0;    //  # probes within range for 500� calibration
     on_100_cnt = 0;          //  # probes exactly on 100�
     on_500_cnt = 0;          //  # probes exactly on 500�

     for ( rtd_num = 0; rtd_num <= 1; rtd_num++ )
          {
          //  Check the *raw* value: within acceptance range for calibrations?
          TempInt16 = ( rtd[rtd_num].raw_value + 0x80 ) >> 4;
          in_100_range[rtd_num] = FALSE;
          in_500_range[rtd_num] = FALSE;

          //  Is this *raw* input within the calibration range for a 100� reference?
          if ( (TempInt16 >= MIN_RTD_CALIB_RDG1_TMP_F)
                     && (TempInt16 <= MAX_RTD_CALIB_RDG1_TMP_F)  )
               {
               in_100_range[rtd_num] = TRUE;
               in_100_range_cnt++;
               }
          //  Is this *raw* input within the calibration range for a 500� reference?
          else if ( (TempInt16 >= MIN_RTD_CALIB_RDG2_TMP_F)
                     && (TempInt16 <= MAX_RTD_CALIB_RDG2_TMP_F)  )
               {
               in_500_range[rtd_num] = TRUE;
               in_500_range_cnt++;
               }

          //  Is this *calibrated* input (user value) exactly on 100� or 500�?
          on_100_or_500[rtd_num] = FALSE;

          if ( rtd[rtd_num].user_value == 100 )
               {
               on_100_or_500[rtd_num] = TRUE;
               on_100_cnt++;
               }
          else if ( rtd[rtd_num].user_value == 500 )
               {
               on_100_or_500[rtd_num] = TRUE;
               on_500_cnt++;
               }
          }

     //  C a l i b r a t i o n   D e l a y   T i m e r 
     //  We'd like to wait a couple seconds after all probes come into calibration
     //  range for the values to stabilize before we allow a calibration action.
     //  If all 6 are within 100-range, or all 6 are within 500-range, let the
     //  delay timer count down.  Otherwise, stuff the timer full if any out of range.
     if ( (in_100_range_cnt == 2) || (in_500_range_cnt == 2) )
          {
          //  If delay timer > 0, let it count down to 0
          }
     else prog_tmr = CAL2_STABILIZE_16THS;


     //  Substates
     //    1 -- All 2: Calibrate all 2
     //    2 -- All 2: Push & hold button to view individual probe display
     //    3 -- Individual: normal temperature display
     //    4 -- Individual: press and hold [1] to view/set calibration 1 value
     //    5 -- Individual: press and hold [2] to view/set calibration 2 value
     //    6 -- Individual: press and hold [3] to view raw (uncalibrated) value  */

     // - - - - - - - -  S u b  1  --  C a l i b r a t e   A l l   6  - - - - - - - - -
     if ( prog_substep == 1 )
          {
          //  D i s p l a y s 
          if ( need_disp_update )
               {
               //  Navigation button leds are handled by caller.
               disp_prog_step_id( mfg_calibrate_all_six_probes_msg, 8 );
               BIT_SET( misc_leds, DOWN_ARROW_LED );

               //  Set the LED's for buttons 1..6
               for ( i = 0; i <= 1; i++ )
                    { 
                    rtd_num = probe_num[i]; 
                    //  LED on solid if exactly on 100 or 500.  Blinking if within calib range.
                    if ( (on_100_or_500[rtd_num]) 
                           || ((in_100_range[rtd_num] || in_500_range[rtd_num]) && (blink_tmr & BLINK_2HZ)) )
                         BIT_SET( number_btn_leds, prod_leds_tbl[i] );
                    //  Else if LED is off, this probe is outside of calibration ranges
                    }

               put_ptr =  &main_disp.digit[8];
               if ( (ad_abnormal_yn == YN_YES) && (blink_tmr & BLINK_2SEC) )
                    put_text( " E-47" );
               else {
                    put_text( "100 500 " );
                    //  Checkmark if ALL probes exactly on 100 or all exactly on 500
                    if ( on_100_cnt == 2 )
                         main_disp.digit[11] = CHAR_CHECKMARK;
                    else if ( on_500_cnt == 2 )
                         main_disp.digit[15] = CHAR_CHECKMARK;
                    }
                    
               //  If ALL probes are in range to do 100� calib, light the Tmr1 LED
               if ( (in_100_range_cnt == 2) && (prog_tmr == 0) )
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
               //  Else if ALL probes are in range to do 500� calib, light the Tmr2 LED
               else if ( (in_500_range_cnt == 2) && (prog_tmr == 0) )
                    BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );
               }

          //  K e y   H a n d l e r
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( new_key == RIGHT_TMR1_KEY )
               {
               //  "Calibrate 100" button:  ALL 6 probes must be in calibration range
               if ( (in_100_range_cnt == 2) && (prog_tmr == 0) )
                    {
                    //  Re-calibrate the 100� point for each of the 6 probes
                    for ( i = 0; i <= 1; i++ )
                         {
                         //  Update (X1,Y1) values, recalc m & b.
                         //  X values are [12i:4f].  Y values are [12i:4f].
                         sys1.rtd_calib_mx_b[i].x1 = rtd[i].raw_value;
                         sys1.rtd_calib_mx_b[i].y1 = RTD_CALIB_REF1_TMP_F << 4;
                         calc_int_mx_b_parms( &sys1.rtd_calib_mx_b[i] );
                         sys1.rtd_calib_yn[i] = YN_YES;
                         //  Zero-out the user calib offset!
                         sys1.rtd_user_offset[i] = 0;
                         }
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    start_song( good_event_song );
                    }
               else do_bad_key_sound(); 

               new_key = 0;
               }

          else if ( new_key == RIGHT_TMR2_KEY )
               {
               //  "Calibrate 500" button:  ALL 6 probes must be in calibration range
               if ( (in_500_range_cnt == 2) && (prog_tmr == 0) )
                    {
                    //  Re-calibrate the 100� point for each of the 6 probes
                    for ( i = 0; i <= 1; i++ )
                         {
                         //  Update (X1,Y1) values, recalc m & b.
                         //  X values are [12i:4f].  Y values are [12i:4f].
                         sys1.rtd_calib_mx_b[i].x2 = rtd[i].raw_value;
                         sys1.rtd_calib_mx_b[i].y2 = RTD_CALIB_REF2_TMP_F << 4;
                         calc_int_mx_b_parms( &sys1.rtd_calib_mx_b[i] );
                         sys1.rtd_calib_yn[i] = YN_YES;
                         //  Zero-out the user calib offset!
                         sys1.rtd_user_offset[i] = 0;
                         }
                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    start_song( good_event_song );
                    }
               else do_bad_key_sound(); 

               new_key = 0;
               }

          else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_2_KEY) )
               {
               //  Press and hold 1..6 to view individual probes 1..6 (index 0..5)
               prog_hold_key = new_key;
               view_num = prog_hold_key - NUMBER_1_KEY;
               prog_substep = 2;

               new_key = 0;
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               //  Step DOWN to do old C1/C2 calibrate for individual probes
               view_num = 0;
               prog_substep = 3;

               new_key = 0;
               }

          //  Else any other keys -- for navigation, etc. -- are passed back to the caller

          }     
     
     // - - - - - - - -  S u b  2  --  V i e w   I n d i v i d u a l   P r o b e  - - - - - - - - -
     else if ( prog_substep == 2 )
          {
          //  "view_num" is index 0..5 to match button order.  *NOT* the same as rtd[] indexes.
          rtd_num = probe_num[view_num];

          //  D i s p l a y s 
          if ( need_disp_update )
               {
               //  Navigation button leds are handled by caller.
               BIT_SET( number_btn_leds, prod_leds_tbl[view_num] );

               put_ptr = &main_disp.digit[0];
               put_text( probe_id[view_num] );

               if ( on_100_or_500[rtd_num] )
                    main_disp.digit[9] = CHAR_CHECKMARK;

               put_ptr =  &main_disp.digit[11];
               put_12i_xxx( rtd[rtd_num].user_value_4f );
               BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
               put_4f_xx( rtd[rtd_num].user_value_4f );
               }

          //  Stay in substep 2 until user releases the button
          if ( key_is_pressed(prog_hold_key) == FALSE )
               {
               prog_hold_key = 0;
               prog_substep = 1;
               }
          //  K e y   H a n d l e r
          //  Any other keys -- for navigation, etc. -- are passed back to the caller

          }     
     
     /* - - - - - - - -  S u b  3  --  I n d i v i d u a l   D i s p l a y  - - - - - - - - - */
     else if ( prog_substep == 3 )
          {
          rtd_num = probe_num[view_num];
         
          //  D i s p l a y s 
          if ( need_disp_update )
               {
               //  Navigation button leds are handled by caller.
               BIT_SET( misc_leds, UP_ARROW_LED );
               if ( view_num < 1 )
                    BIT_SET( misc_leds, DOWN_ARROW_LED );

               BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED+N3_BTN_LED );

               //  Normal display...  Show the "adjusted" tmp.user_value as 123.45 
               put_ptr = &main_disp.digit[0];
               put_text( probe_id[view_num] );

               put_ptr =  &main_disp.digit[11];
               if ( (ad_abnormal_yn == YN_YES) && (blink_tmr & BLINK_2SEC) )
                    put_text( " E-47" );
               else if ( rtd[rtd_num].status != AINP_NORMAL )
                    //  If status not okay, use normal routine to display status code
                    put_tmp_reading( rtd[rtd_num].user_value, rtd[rtd_num].status  );
               else {
                    //  Else display the raw temp value 123.45.
                    //  [12i:4f] format: Correctly displays from -99.xx to 999.xx.
                    put_12i_xxx( rtd[rtd_num].user_value_4f );
                    main_disp.dec_pts = DIG13_DEC_PT;
                    put_4f_xx( rtd[rtd_num].user_value_4f );
                    }
               }

          //  K e y   H a n d l e r
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_2_KEY) )
               {
               //  Remember what key the user is holding...
               prog_hold_key = new_key;
               //  Keys 1..3 need to go to substeps 4..6
               prog_substep = 4 + (new_key - NUMBER_1_KEY);

               new_key = 0;
               }

          else if ( new_key == UP_ARROW_KEY )
               {
               //  Step back to previous probes.  
               //  If already on view 0, step back to "Calibrate All 6" step
               if ( view_num > 0 )
                    view_num--;
               else prog_substep = 1;

               new_key = 0;
               }

          else if ( new_key == DOWN_ARROW_KEY )
               {
               //  Step back to previous probes.  
               if ( view_num < 1 )
                    view_num++;
               else do_bad_key_sound();

               new_key = 0;
               }
          //  Else any other keys -- for navigation, etc. -- are passed back to the caller

          }     
     
     /* - - - - - - - -  S u b  4 --  T 1   C a l i b r a t i o n  - - - - - - - - - */
     else if ( prog_substep == 4 )
          {
          //  Still holding button -- still in Calibrate mode...
          rtd_num = probe_num[view_num];
          
          //  D i s p l a y s
          if ( need_disp_update )
               {
               //   C 1   R 1 0 0 �          1 2 3.4 5
               //   - - - - - - - -    - - - - - - - -
               put_ptr = &main_disp.digit[0];
               put_text( "C1 R" );
               put_3dig( RTD_CALIB_REF1_TMP_F, ZBLANK_YES );          
               main_disp.digit[7] = CHAR_DEGREE;
               
               //  Currently doing "press and hold button #1"
               number_btn_leds = N1_BTN_LED;
               //  Programming arrows ON if value is in normal range (not Hi, Lo, Failed, etc)
               if ( rtd[rtd_num].status == AINP_NORMAL )
                    BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );

               //  Display the calibration value 123.45.  
               //  [12i:4f] format: Correctly displays from -99.xx to 999.xx.
               put_ptr = &main_disp.digit[11];
               put_12i_xxx( sys1.rtd_calib_mx_b[rtd_num].x1 );
               BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
               put_4f_xx( sys1.rtd_calib_mx_b[rtd_num].x1 );
               }

          //  Key still being held?
          if ( key_is_pressed(prog_hold_key) == FALSE )
               {
               //  Return to the normal, individual display substep 
               prog_substep = 3;
               prog_id_msg_step = 0;
               }
               
          //  K e y   H a n d l e r
          //  (new_key is reset to 0 below -- no keys are passed on from this routine)
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( new_key == RIGHT_TMR2_KEY ) 
               {
               TempInt16 = rtd[rtd_num].raw_value >> 4;
               if ( (TempInt16 >= MIN_RTD_CALIB_RDG1_TMP_F )
                          && (TempInt16 <= MAX_RTD_CALIB_RDG1_TMP_F)  )
                    {
                    //  Update (X1,Y1) values, recalc m & b.
                    //  X values are [12i:4f].  Y values are [12i:4f].
                    sys1.rtd_calib_mx_b[rtd_num].x1 = rtd[rtd_num].raw_value;
                    sys1.rtd_calib_mx_b[rtd_num].y1 = RTD_CALIB_REF1_TMP_F << 4;
                    calc_int_mx_b_parms( &sys1.rtd_calib_mx_b[rtd_num] );
                    sys1.rtd_calib_yn[rtd_num] = YN_YES;
                    //  Zero-out the user calib offset!
                    sys1.rtd_user_offset[rtd_num] = 0;

                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    }
               else do_bad_key_sound();
               }

          else do_bad_key_sound();

          new_key = 0;

          }     
     
     /* - - - - - - - -  S u b  5 -- T 2  C a l i b r a t i o n  - - - - - - - - */
     else if ( prog_substep == 5 )
          {
          //  Still holding button -- still in "Calibrate T2" substep
          rtd_num = probe_num[view_num];

          //  D i s p l a y s
          if ( need_disp_update )
               {
               //   C 2   R 5 0 0 �          1 2 3.4 5
               //   - - - - - - - -    - - - - - - - -
               put_ptr = &main_disp.digit[0];
               put_text( "C2 R" );
               put_3dig( RTD_CALIB_REF2_TMP_F, ZBLANK_YES );          
               main_disp.digit[7] = CHAR_DEGREE;

               //  Currently doing "press and hold button #2"
               number_btn_leds = N2_BTN_LED;
               //  Programming arrows ON if value is in normal range (not Hi, Lo, Failed, etc)
               if ( rtd[rtd_num].status == AINP_NORMAL )
                    BIT_SET( misc_leds, RIGHT_TMR2_BTN_LED );

               //  Display the calibration value 123.45.  
               //  [12i:4f] format: Correctly displays from -99.xx to 999.xx.
               put_ptr = &main_disp.digit[11];
               put_12i_xxx( sys1.rtd_calib_mx_b[rtd_num].x2 );
               BIT_SET( main_disp.dec_pts, DIG13_DEC_PT );
               put_4f_xx( sys1.rtd_calib_mx_b[rtd_num].x2 );
               }
               
          //  Key still being held?
          if ( key_is_pressed(prog_hold_key) == FALSE )
               {
               //  Return to the normal, individual display substep 
               prog_substep = 3;
               prog_id_msg_step = 0;
               }
               
          //  K e y   H a n d l e r
          //  (new_key is reset to 0 below -- no keys are passed on from this routine)
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }

          else if ( new_key == RIGHT_TMR2_KEY )
               {
               TempInt16 = rtd[rtd_num].raw_value >> 4;
               if ( (TempInt16 >= MIN_RTD_CALIB_RDG2_TMP_F )
                          && (TempInt16 <= MAX_RTD_CALIB_RDG2_TMP_F)  )
                    {
                    //  Update (X1,Y1) values, recalc m & b.
                    //  X values are [12i:4f].  Y values are [12i:4f].
                    sys1.rtd_calib_mx_b[rtd_num].x2 = rtd[rtd_num].raw_value;
                    sys1.rtd_calib_mx_b[rtd_num].y2 = RTD_CALIB_REF2_TMP_F << 4; 
                    calc_int_mx_b_parms( &sys1.rtd_calib_mx_b[rtd_num] );
                    sys1.rtd_calib_yn[rtd_num] = YN_YES;
                    //  Zero-out the user calib offset!
                    sys1.rtd_user_offset[rtd_num] = 0;

                    finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
                    }
               else do_bad_key_sound();
               }

          else do_bad_key_sound();

          new_key = 0;
          }     

     /* - - - - - - -  S u b  6 --  V i e w   U n a d j u s t e d   I n p u t  - - - - - - - */
     else if ( prog_substep == 6 )
          {
          //  Still holding button -- still viewing "unadjusted" value...
          rtd_num = probe_num[view_num];

          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  Top display identifies "unadjusted"
               put_ptr = &main_disp.digit[0];
               put_text( "RAW INP" );

               //  Currently doing "press and hold button #3"
               number_btn_leds = N3_BTN_LED;

               put_ptr = &main_disp.digit[11];
               if ( rtd[rtd_num].status != AINP_NORMAL )
                    //  If Open, Short, High, Low, use normal tmp display...
                    put_tmp_reading( rtd[rtd_num].user_value, rtd[rtd_num].status  );
               else {
                    //  Display the raw (uncalibrated) value 123.45.  
                    //  [12i:4f] format: Correctly displays from -99.xx to 999.xx.
                    put_ptr = &main_disp.digit[11];
                    put_12i_xxx( rtd[rtd_num].raw_value );
                    main_disp.dec_pts = DIG13_DEC_PT;
                    put_4f_xx( rtd[rtd_num].raw_value );
                    }
               }

          //  Key still being held?
          if ( key_is_pressed(prog_hold_key) == FALSE )
               {
               //  Return to the normal, individual display substep 
               prog_substep = 3;
               prog_id_msg_step = 0;
               }
               
          //  K e y   H a n d l e r
          //  (new_key is reset to 0 below -- no keys are passed on from this routine)
          if ( new_key != 0 )
               {
               do_bad_key_sound();
               new_key = 0;
               }

          }     
     
     /* - - - - - - - -  S u b > 6 ? ? ?  -- I n v a l i d ? ? ?  - - - - - - - - - */
     else prog_substep = 1;
     
     }



/*----------------------------------------------------------------------------------------------------------------
 *  m f g _ d o _ s a f e t y _ c i r c u i t _ t e s t 
 *
 *  This routine will assist testing the safety circuit, which is the rtd-input based output-disable circuit
 *  that should disable the heat output anytime the rtd input is disconnected, or is above 450�F (typ.).
 *
 *  This routine uses the "a-to-d channel x" input to monitor the comparator that feeds the transistor.
 *---------------------------------------------------------------------------------------------------------------- */

#define SCT_STABILIZE_16THS  (2*16)
#define SCT_TOO_FAST_MSG_16THS (2*16)

#define SCT_MIN_CUT_IN_TMP_F (380)
#define SCT_MAX_CUT_IN_TMP_F (425)
#define SCT_MIN_CUT_OUT_TMP_F (430)
#define SCT_MAX_CUT_OUT_TMP_F (470)

static void mfg_do_safety_circuit_test( vat_data_type *this_vat )
{
	uint8_t safetyCircuitStatus;

	/*  I n i t ?  */
	if ( prog_substep == 0 )
	{
		/*  reset the id message display  */
		prog_id_msg_step = 0;

		oc_heat_req_direct_io_ctrl = TRUE;
		
		left_vat.outp_ctrl_data = 0;
		right_vat.outp_ctrl_data = 0;

		prog_substep = 1;
		prog_tmr = SCT_STABILIZE_16THS;
	}

	//  Request "fast tmp updates" override.  We need to do this continually.
	//  This will eliminate filtering on the two main tmp inputs, and will increase
	//  the rate we calculate new temperatures, etc.
	force_fast_tmp_updates();
	
	if ( this_vat == &left_vat )
	{
		safetyCircuitStatus = GetSafetyCircuitStatus(LEFT_SAFETY_CIRCUIT);
	}
	else // right_vat
	{
		safetyCircuitStatus = GetSafetyCircuitStatus(RIGHT_SAFETY_CIRCUIT);
	}	
	
	/*  Keep just the heat output on.  If we are in cut-out mode, the safety circuit should disable
	 *  the heat output even though we are trying to turn it on.  THE TEST OPERATOR WILL NEED TO 
	 *  CONFIRM THAT THE HEAT OUTPUT ACTUALLY TURNS OFF WHEN THE COMPARATOR CIRCUIT CUTS OUT.
	 *  (Note: in test fixture, we can turn the heat output of the gas fryer on and off even if
	 *  the normal interlocks -- fan, drain, etc. -- are not satisfied.  Also, we do not need to
	 *  turn the ignition module on in order to operate the main burner heat output.)  */
	oc_heat_req_direct_io_ctrl = TRUE;
	oc_oil_mgmt_req_direct_io_ctrl = TRUE;
	
	(*this_vat).outp_ctrl_data = fm_HEAT_ON;

	/*  substep 1:  Legend step -- waiting for Start button to begin test...?
	 *  substep 2:  Initial delay -- waiting for ad-channel "x" input to stabilize
	 *  substep 3:  Safety circuit "good" -- watching for cut-out (typ at 450�F)
	 *  substep 4:  Safety circuit "out" -- watching for cut-in (typ at 400�F) 
	 *  substep 5:  "Too Fast" warning -- if user turned pot too fast to catch cut-out or cut-in,
	 *               we'll display warning message and then reset to try again.
	 * 
	 *  Use prog_tmp1_f variable to remember the cut-IN temperature.
	 *  Use prog_tmp2_f to remember the cut-OUT temperature.  */

	switch ( prog_substep )
	{
	case 2:        /*  Initial delay before starting test  */
	case 5:        /*  Delay for "too fast" message before restarting test  */
		/*  When prog_tmr delay expires, start out in appropriate test phase...  */
		if ( prog_tmr == 0 )
		{
			/*  Delay is done: starting out with sc enabled or disabled?  */
			if ( safetyCircuitStatus == SC_NORMAL )
				prog_substep = 3;   /*  Currently "In" -- watch for cut-out  */
			else prog_substep = 4;   /*  Currently "Out" -- watch for cut-in  */
		}
		break;

	case 3:
		/*  Currently "in":  Watching for cut-out...  (temperature going up)  */
		if ( safetyCircuitStatus == SC_TRIPPED )
		{
			/*  Safety Circuit has just cut out...  grab the "cut-out" temperature... */
			prog_tmp2_f = (*this_vat).oil_tmp_f;
			/*  Was the user going too fast?  Ie tmp jump from last time too big to
							*  get a reliable reading of the cut-out point?  If so, warn user & reset.
							*  (Note: "tmp last time" always recorded in tmp3 as we leave this routine)  */
			if ( prog_tmp2_f - prog_tmp3_f > 3 )    /*  Allow 3�F jump: value = +0, +1, or +2 of true.  */
			{
				/*  Go to the "TOO FAST" message display substep  */
				prog_substep = 5;
				prog_tmr = SCT_TOO_FAST_MSG_16THS;
				do_bad_key_sound();
				/*  Reset the test values...  */
				prog_tmp1_f = 0;    /*  We'll use 0 for "no value yet"  */
				prog_tmp2_f = 0;
			}
			/*  Else got a good reading -- Now switch over to the "watch for cut-in" state.  */
			else {
				prog_substep = 4;
				/*  If reading within tolerance, sound "good" sound -- else "bad" sound.  */
				if ( (prog_tmp2_f >= SCT_MIN_CUT_OUT_TMP_F) && (prog_tmp2_f <= SCT_MAX_CUT_OUT_TMP_F) )
					start_song( good_event_song );
				else do_bad_key_sound();
				/*  We'll check for device driver cutout in 1/4 second  */
				prog_tmr = 4;
			}
		}
		break;

	case 4:
		/*  Currently cut-out: Watching for cut-in... (temperature going down)  */
		if ( safetyCircuitStatus == SC_NORMAL )
		{
			/*  Safety Circuit has just cut back in...  grab the "cut-in" temperature... */
			prog_tmp1_f = (*this_vat).oil_tmp_f;
			/*  Was the user going too fast?  Ie tmp jump from last time too big to
							*  get a reliable reading of the cut-in point?  If so, warn user & reset.
							*  (Note: "tmp last time" always recorded in tmp3 as we leave this routine)  */
			if ( prog_tmp3_f - prog_tmp1_f > 3 )      /*  Allow 3�F jump: value = -0, -1, or -2 of true.  */
			{
				/*  Go to the "TOO FAST" message display substep  */
				prog_substep = 5;
				prog_tmr = SCT_TOO_FAST_MSG_16THS;
				do_bad_key_sound();
				/*  Reset the test values...  */
				prog_tmp1_f = 0;    /*  We'll use 0 for "no value yet"  */
				prog_tmp2_f = 0;
			}
			/*  Else got a good reading -- Now switch over to the "watch for cut-out" state  */
			else 
			{
				prog_substep = 3;
				/*  If reading within tolerance, sound "good" sound -- else "bad" sound.  */
				if ( (prog_tmp1_f >= SCT_MIN_CUT_IN_TMP_F) && (prog_tmp1_f <= SCT_MAX_CUT_IN_TMP_F) )
					start_song( good_event_song );
				else do_bad_key_sound();
				/*  We'll check for device driver cut-in in 1/4 second  */
				prog_tmr = 4;
			}
		}
		break;
	}


	/*  D I S P L A Y S  */
	if (need_disp_update)
	{
		/*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
			*  We only need to turn on whatever leds/dec pts we actively want on.  */

		BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED );

		/*  What substep are we on?  ie what do we need to display?  */          
		if ( prog_substep == 1 )
		{
			/*  Display the step id...  */
			if ( this_vat == &left_vat )
				disp_prog_step_id( tech_left_safety_circuit_msg, 8 );
			else disp_prog_step_id( tech_right_safety_circuit_msg, 8 );

			put_ptr = &main_disp.digit[8];
			put_text( "DSC ");
			if ( this_vat == &left_vat )
				put_text( "LEFT" );
			else put_text( "RGHT" );
			//  Blink the led above the right-side TIMER2 BUTTON 
			if ( blink_tmr & BLINK_2HZ )
				BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
		}
		else 
		{
			put_ptr = &main_disp.digit[0];
			put_tmp_reading( (*this_vat).oil_tmp_f, (*this_vat).oil_tmp_status );
			
			if ( prog_substep == 2 )
			{
				/*  Display a brief "wait" message  */
				put_ptr = &main_disp.digit[9];
				put_text( "WAIT..." );
			}
			else if ( prog_substep == 5 )
			{
				/*  Display a brief "wait" message  */
				put_ptr = &main_disp.digit[8];
				put_text( "TOO FAST" );
			}
			else {
				/*  Current safety-circuit status...  We'll actually show status as a prompt to the user:
							*  - if input is "in", we'll show '+' to tell user he should *increase* tmp to find cut-out.
							*  - if input is "out", we'll show '-' to tell user to *decrease* tmp to find cut-in.  */
				if ( !(key_is_pressed(LEFT_TMR1_KEY)) && (blink_tmr & BLINK_4HZ) )
				{
					if ( safetyCircuitStatus == SC_TRIPPED )
						main_disp.digit[5] = '-';
					else main_disp.digit[5] = '+';
				}
				/*  Cut-in temperature...  */
				put_ptr = &main_disp.digit[8];
				if ( prog_tmp1_f == 0 )
					put_text( "---" );               
				else 
				{
					/*  Display the recorded "cut-in" temperature value  */
					put_3dig( prog_tmp1_f, ZBLANK_YES );
					/*  Checkmark if value in range.  Blinking 'X' if not in range  */
					if ( (prog_tmp1_f >= SCT_MIN_CUT_IN_TMP_F) && (prog_tmp1_f <= SCT_MAX_CUT_IN_TMP_F) )
						main_disp.digit[11] = CHAR_CHECKMARK;
					else if ( blink_tmr & BLINK_4HZ )
						main_disp.digit[11] = 'X';
				}
				/*  Cut-out temperature...  */
				put_ptr = &main_disp.digit[12];
				if ( prog_tmp2_f == 0 )
					put_text( "---" );               
				else 
				{
					/*  Display the recorded "cut-out" temperature value  */
					put_3dig( prog_tmp2_f, ZBLANK_YES );
					/*  Checkmark if value in range.  Blinking 'X' if not in range  */
					if ( (prog_tmp2_f >= SCT_MIN_CUT_OUT_TMP_F) && (prog_tmp2_f <= SCT_MAX_CUT_OUT_TMP_F) )
						main_disp.digit[15] = CHAR_CHECKMARK;
					else if ( blink_tmr & BLINK_4HZ )
						main_disp.digit[15] = 'X';
				}
			}
		}
	}

	//  K E Y   H A N D L E R 
	//  Now see what new key (if any) was pressed.
	if ( new_key == 0 )
	{
		//  No new key pressed
	}
	
	else if ( new_key == RIGHT_TMR1_KEY )
	{
		//  If coming from step 1 legends, we might still be counting down the
		//  initial "stabilizing" delay -- let the timer keep timing.
		//  If coming from step 3 or 4, however, delay was long ago complete --
		//  reset the prog_tmr now so that step 2 instantly goes on to 3 or 4.
		if ( prog_substep > 2 )
			prog_tmr = 0;
		prog_substep = 2;
		//  Reset the test values... 
		prog_tmp1_f = 0;    //  We'll use 0 for "no value yet" 
		prog_tmp2_f = 0;

		new_key = 0;
	}

	//  Else all other keys -- navigation, etc. -- passed back to caller
	
	
	/*  We use tmp3 to remember "pot tmp last time we were here".  This is how we detect
	 *  if the user is turning the pot too fast to get a good reading.  We'll let the user
	 *  turn fast *except* at the cut-out or cut-in points.  At cut-out or cut-in, we will
	 *  look at the current temperature, compare it to "temperature last time", and decide if
	 *  the difference between the two is too big to be confident in the cut-out or cut-in
	 *  value we just grabbed.  */
	prog_tmp3_f = (*this_vat).oil_tmp_f;

}



/*-----------------------------------------------------------------------------
 *  m f g _ d o _ a u d i o _ t e s t
 *
 *-----------------------------------------------------------------------------*/
#define AUDIO_VOL_STEP_16THS  (8)
#define AUDIO_TEST_TONE       TONE(1000)

static void mfg_do_audio_test( void )
     {
     /*  I n i t ?  */
     if (prog_substep == 0)
          {
          /* reset the message display */
          prog_id_msg_step = 0;
          prog_hold_key = NUMBER_1_KEY;      /*  assign some dummy value for now...  */          
          prog_substep++;
          }

     /*  D I S P L A Y S  */
     if (need_disp_update)
          {
          /*  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
           *  We only need to turn on whatever leds/dec pts we actively want on.   */

          /*  Light the "BACK" and "NEXT" arrows...  */
          BIT_SET( misc_leds, PROG_BACK_LED+PROG_NEXT_LED );

          /*  If song is playing, show the volume setting... Keep SS Led on steady */
          if ( prog_substep == 2 )
               {
               /*  Display the "TESTING..." legend & current test volume setting  */
               put_ptr = &main_disp.digit[0];
               put_text( "TESTING  VOL=" );
               put_2dig( prog_index, ZBLANK_YES );

               /*  Timer button led on STEADY while running the test pattern  */
               BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );

               /*  Request the speaker Tone and Volume Override values  */
               disp_io_req_spkr_tone = AUDIO_TEST_TONE;
               disp_io_req_spkr_vol = prog_index;
               }

          /*  Else normal substep 1:  Continuous tone if any of the number buttons are held  */
          else {
               /*  Display tech step id (this routine not used in mfg. mode)  */
               disp_prog_step_id( mfg_audio_test_msg, 8 );
               
               /*  Display the "hint" legend at the right side of the display  */
               put_ptr = &main_disp.digit[11];
               put_text( "AUDIO" );

               /*  If doing a "press and hold tone", sound the tone...  */
               if ( key_is_pressed(prog_hold_key) )
                    disp_io_req_spkr_tone = AUDIO_TEST_TONE;
               /*  Else not doing press-and-hold -- blink the Timer button LED  */
               else if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
               }


          }


     /*  A u t o m a t i c   T e s t   S e q u e n c e ?
      *  We use prog_index to generate volume steps 10..1, timed by prog_tmr. */
     if ( (prog_substep == 2) && (prog_tmr == 0) )
          {
          /*  Current volume step is done -- down to the next one!  */
          if ( prog_index > 1 )
               {
               prog_index--;  /*  Index is volume we want  */
               prog_tmr = AUDIO_VOL_STEP_16THS;
               }
          /*  Else just finished last volume step -- back to normal legend display  */
          else prog_substep = 1;
          }

     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( new_key == RIGHT_TMR1_KEY )
          {
          //  Begin the automatic volume test sequence
          prog_substep = 2;
          prog_index = SPKR_MAX_VOL;
          prog_tmr = AUDIO_VOL_STEP_16THS;

          new_key = 0;
          }

     else if ( (new_key >= first_prod_key) && (new_key <= last_prod_key) )
          {
          //  Buttons 1..N are "press and hold for continuous tone" keys --
          //  remember which button -- make sure we don't do "bad key" sound
          prog_hold_key = new_key;
          prog_substep = 1;

          new_key = 0;
          }

     //  Else all other keys -- navigation, etc. -- passed back to caller


     }




//---------------------------------------------------------------------------------------
//   m f g _ d o _ s p l i t _ f u l l _ s e l e c t _ s t e p
//
//  We have a custom version of this routine here because in Mfg Mode we use a different
//  navigation system (left-right buttons) than we do in the normal control menus.
//---------------------------------------------------------------------------------------

static void mfg_do_split_full_select_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          prog_id_msg_step = 0;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Navigation button leds are handled by caller.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

          //  Display the ID message sequence in first 8 digits 
          disp_prog_step_id( setup_fryer_split_full_msg, 8 );

          //  Display current SPLIT or FULL status
          put_ptr = &main_disp.digit[8];
          if ( sys1.fryer_type & ft_SPLIT_VAT )
               put_text( "SPLIT" );
          else put_text( "FULL" );
          }
     
     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
          {
          //  Toggle between Split Vat and Full Vat
          sys1.fryer_type = sys1.fryer_type ^ ft_SPLIT_VAT;
          finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

          //  These routines set the proper drain, wash, rinse, fill times, etc.
          if ( sys1.fryer_type & ft_SPLIT_VAT )
               init_split_vat_settings();
          else init_full_vat_settings();

          finish_sys2_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
          finish_sys3_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
          
          new_key = 0;
          }

     //  Else navigation keys, etc, are passed back to the caller for handling

     }


//---------------------------------------------------------------------------------------
//   m f g _ d o _ g a s _ e l e c _ s e l e c t _ s t e p
//
//  We have a custom version of this routine here because in Mfg Mode we use a different
//  navigation system (left-right buttons) than we do in the normal control menus.
//---------------------------------------------------------------------------------------

static void mfg_do_gas_elec_select_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          prog_id_msg_step = 0;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Navigation button leds are handled by caller.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

          //  Display the ID message sequence in first 8 digits 
          disp_prog_step_id( setup_fryer_gas_elec_msg, 8 );

          //  Display current SPLIT or FULL status
          put_ptr = &main_disp.digit[8];
          if ( sys1.fryer_type & ft_GAS )
               put_text( "GAS" );
          else put_text( "ELEC" );
          }
     
     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
          {
          //  Toggle between Split Vat and Full Vat
          sys1.fryer_type = sys1.fryer_type ^ ft_GAS;
          finish_sys1_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

          //  Heat Ctrl settings, etc., different for gas vs elec
          if ( sys1.fryer_type & ft_GAS )
               init_gas_fryer_settings();
          else init_elec_fryer_settings();

          finish_sys2_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
          finish_sys3_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );
          
          //  Have separate setpoints for Gas and Elec                    
          init_all_prods_and_save();

          new_key = 0;
          }

     //  Else navigation keys, etc, are passed back to the caller for handling

     }


//---------------------------------------------------------------------------------------
//   m f g _ d o _ d e g _ f _ c _ s e l e c t _ s t e p
//
//  We have a custom version of this routine here because in Mfg Mode we use a different
//  navigation system (left-right buttons) than we do in the normal control menus.
//---------------------------------------------------------------------------------------

static void mfg_do_deg_f_c_select_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          prog_id_msg_step = 0;
          //  Advance past the "init" step
          prog_substep++;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Navigation button leds are handled by caller.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

          //  Display the ID message sequence in first 8 digits 
          disp_prog_step_id( sp_deg_f_c_msg, 8 );
               
          //  "deg_c_pref" settings:  0 ==> " �F ",  1 ==> " �C "
          main_disp.digit[9] = CHAR_DEGREE;
          if ( sys3.deg_c_pref == FALSE )     /*  deg_c_pref?  */
               main_disp.digit[10] = 'F';    /*  False ==> �F */
          else main_disp.digit[10] = 'C';    /*  True ==> �C  */
          }
     
     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
          {
          //  Copy data entry value back into original sys variable
          if ( sys3.deg_c_pref == FALSE )
               sys3.deg_c_pref = TRUE;
          else sys3.deg_c_pref = FALSE;
          finish_sys3_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 
          new_key = 0;
          }

     //  Else navigation keys, etc, are passed back to the caller for handling

     }


//---------------------------------------------------------------------------------------
//   m f g _ d o _ l a n g u a g e _ s e l e c t _ s t e p
//
//  We have a custom version of this routine here because in Mfg Mode we use a different
//  navigation system (left-right buttons) than we do in the normal control menus.
//---------------------------------------------------------------------------------------

static void mfg_do_language_select_step( void )
     {
     //  I n i t ? 
     if (prog_substep == 0)
          {
          prog_id_msg_step = 0;

          //  Advance past the "init" step
          prog_substep++;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Navigation button leds are handled by caller.
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

          //  Display the ID message sequence in first 8 digits 
          disp_prog_step_id( sp_language_msg, 8 );
               
          //  Display the language setting  (typ "1=ENGL", "2=FREN", etc.)
          put_ptr = &main_disp.digit[8];
          put_text( lcode_key_text8[sys3.language_code] );
          }
     
     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No new key pressed
          }

     else if ( new_key == UP_ARROW_KEY )
          {
          //  Copy data entry value back into original sys variable
          if ( sys3.language_code < MAX_LCODE )
               sys3.language_code++;
          else sys3.language_code = 0;

          if ( sys3.language_code != LCODE_ENGLISH )
               sys3.second_language_code = LCODE_ENGLISH;

          finish_sys3_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

          set_all_prods_lcoded_name_and_abbrev_and_save();
          new_key = 0;
          }

     else if (new_key == DOWN_ARROW_KEY )
          {
          //  Copy data entry value back into original sys variable
          if ( sys3.language_code > 0 )
               sys3.language_code--;
          else sys3.language_code = MAX_LCODE;

          if ( sys3.language_code != LCODE_ENGLISH )
               sys3.second_language_code = LCODE_ENGLISH;

          finish_sys3_edit_and_save( TECH_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

          set_all_prods_lcoded_name_and_abbrev_and_save();
          new_key = 0;
          }

     //  Else navigation keys, etc, are passed back to the caller for handling

     }


//---------------------------------------------------------------------------------------
//  d o _ o n e _ s i d e _ m f g _ r u n t e s t 
//
//---------------------------------------------------------------------------------------


//  this_vat.runtest_state:
#define FT_LEGEND        1

#define FT_IS_POT_FILLED 2    //  "IS POT FILLED?"  / "1=YES  2=NO"

#define FT_GAS_IGN       3    //  Gas Fryers only: ignition sequence

#define FT_MANUAL_HT_OFF 4    //  Manual mode, heat off mode
#define FT_MANUAL_HT_ON  5    //  Manual mode, heat on (subject to tmp limit)
#define FT_STOPPED       6    //  brief STOPPED display...

#define FT_ERROR         7    //  Error state -- burner shutdown... 


#define FT_MANUAL_BURN_MAX_ON_16THS  (10*16)
#define FT_FULL_BURN_SETPT_F  (350)
#define FT_FULL_BURN_INTRO_16THS  (3*16+1)
#define FT_STOPPED_16THS (24)

#define FT_DISP_CYCLE_16THS (6*16)
#define FT_DISP_TMP_16THS (3*16)

void do_one_side_mfg_runtest( vat_data_type *this_vat )
{
     uint8_t  this_vat_first_num_key;
	  uint16_t temp_word;

     //  I n i t ?
     if ( (*this_vat).runtest_step == 0 )
          {
          //  reset the id message display
          prog_id_msg_step = 0;

          //  Reset all error-detection stuff, reset all error codes
          tot_reset_err_checking_sys();

          //  Start out requiring confirmation that pot is filled
          (*this_vat).is_pot_filled_code = ipf_NEED_CONFIRMATION;

          //  start out on the "legend/not testing" state 
          (*this_vat).runtest_step = FT_LEGEND;
          }

     //  First number key on each side?
     if ( this_vat == &left_vat )
          this_vat_first_num_key = 1;
     else this_vat_first_num_key = 6;


     //  State transitions according to button presses:
     //  ----------------------------------------------
     //  Substep 1: FT_LEGEND: Normal legend display -- nothing active yet -- TIMER = Start: goes to FT_IS_POT_FILLED
     // 
     //  Substep 2: FT_IS_POT_FILLED:  Is pot filled?  [1] goes to sub3 or 4; [2] or TIMER returns to FT_STOPPED
     //
     //  Substep 3: FT_GAS_IGN: Ignition sequence for gas fryers    [1] goes to sub4;  TIMER returns to FT_STOPPED
     // 
     //  Substep 4: FT_MANUAL: Manual burn: 1 toggles main burner; 2 goes to Full Burn; TIMER goes to FT_STOPPED.
     //  Substep 5: FT_FULL_BURN: Full burn heat-up.  1 goes to Manual; TIMER goes to FT_STOPPED.
     //  Substep 6: FT_STOPPED:   Brief "STOPPED" display after Ign, Manual, or Full Burn canceled.  Then to FT_LEGEND.
     //   
     //  Substep 7: FT_ERROR:  Error state -- TIMER clears error flags, goes to FT_LEGEND

     //  E r r o r   O v e r r i d e ?
     //  All errors go to ERROR substep error handler.
     if ( ((*this_vat).sys_err_code > E0_NO_ERROR) && ((*this_vat).sys_err_code <= MAX_E_CODE) )
          {
          if ( ((*this_vat).runtest_step == FT_LEGEND) || ((*this_vat).runtest_step == FT_STOPPED) )
               {
               //  Errors won't affect the legend or "stopped" displays...
               }
          //  Else not ignition error, or no retries left: go to Error substate (if not there already)
          else if ( (*this_vat).runtest_step != FT_ERROR )
               {
               (*this_vat).runtest_step = FT_ERROR;
               //  Init the sequencer for our siren sound -- for now, we repeat siren every 15 seconds.
               //  Reset repeat timer to 0 so code above will immediately reset and restart the siren.
               song_repeat_tmr_16hz = 0;
               }
          }
                                                
     //  C a n c e l   N a v i g a t i o n ?
     //  Can only navigate left or right if both vats are on the Legend step.
     //  If *this vat* is past the Legend step, turn the left/right arrow leds off
     //  and discard any left/right arrow keys we see.  Else navigation keys handled
     //  by mfg test main block.
     if ( (*this_vat).runtest_step > FT_LEGEND )
          {
          BIT_CLEAR( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
          if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )
               {
               do_bad_key_sound();
               new_key = 0;
               }
          }
          
     //  O u t p u t s   C o n t r o l
     //  Electric: Steps FT_MANUAL & FT_FULL_BURN both want heat system enabled.  Else keep everything off.
     //  Signal to Mfg main block below that we are taking control of the outputs...
     oc_heat_req_direct_io_ctrl = TRUE;
     oc_oil_mgmt_req_direct_io_ctrl = TRUE;

     //  Some displays alternate between info and temperature.  To coordinate both sides,
     //  we'll use the common "prog_tmr" for this timing.  If split vat, will get reloaded
     //  only when we call routine for left_vat.  Else if full vat, reloaded when it hits 0.
     if ( (prog_tmr == 0) && ((this_vat == &left_vat) || !(sys1.fryer_type & ft_SPLIT_VAT)) )
          prog_tmr = FT_DISP_CYCLE_16THS;    //  3 seconds info, then 3 seconds temperature

     //  N O T E :
     //  It doesn't matter if either vat is actually in the logical "Power ON" state.
     //  this_vat.fryer_on_off_mode is just a logic value, and we are taking direct
     //  manual control of the outputs here.  There are no physical power switch interlocks.

     //  What runtest step are we on?  ie what do we need to display?
     switch ( (*this_vat).runtest_step )
          {
          case FT_LEGEND:
               //  D I S P L A Y S
               if ( need_disp_update )
                    {
                    //  Can only step left/right when (both vats) on Legend step.
                    //  Mfg main loop (below) sets the Left Arrow, Right Arrow LED's on.

                    put_ptr = (*this_vat).disp8_ptr;
                    put_text( "HEATTEST" );
                    if ( blink_tmr & BLINK_2HZ )
                         BIT_SET( misc_leds, (*this_vat).yes_btn_led );
                    }
     
               //  O u t p u t s   c o n t r o l :  
               //  Keep all outputs off (but leave drain open if it was already open)
               (*this_vat).req_heat_system_enable = FALSE;
               BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_OUTPS );
               BIT_CLEAR( (*this_vat).outp_ctrl_data, (fm_OIL_MGMT_OUTPS-fm_DRAIN_VALVE_OPEN) );

               //  K E Y   H A N D L E R
               //  Now see what new key (if any) was passed here in new_key
               if ( new_key == 0 )
                    {
                    // no new keys pressed
                    }

               else if ( new_key == (*this_vat).yes_btn )
                    {
                    //  Begin the test sequence: first step is to confirm pot filled
                    if ( (*this_vat).is_pot_filled_code > 0 )
                         (*this_vat).runtest_step = FT_IS_POT_FILLED;
                    //  Else if already confirmed from a previous Start,
                    //  can skip the "is pot filled" and get right to work
                    else if ( sys1.fryer_type & ft_GAS )
                         (*this_vat).runtest_step = FT_GAS_IGN;
                    else (*this_vat).runtest_step = FT_MANUAL_HT_OFF;


                    reset_msg_disp( (*this_vat).disp8_ptr );
                    start_song( short_beep_song );
                    //  reset the id message display
                    prog_id_msg_step = 0;

                    new_key = 0;    // consumed
                    }
               //  Else leave key valye in new_key for other side or main block below to handle.
               //  Note: All states other than Legend will discard BACK, NEXT keys (Info & Prog).
               //  BACK and NEXT will survive back to main block only if *both* sides in Legend state.

               break;

          case FT_IS_POT_FILLED:
               //  D I S P L A Y S
               if ( need_disp_update )
                    {
                    disp_msg( is_pot_filled_yes_no_with_beeps_msg, (*this_vat).disp8_ptr, 8 );
     
                    //  Want user to confirm with the Checkmark (Yes) or the X (Cancel) button
                    BIT_SET( misc_leds, (*this_vat).yes_btn_led + (*this_vat).no_btn_led );
                    if ( blink_tmr & BLINK_4HZ )
                         {
                         if ( blink_tmr & BLINK_1HZ )
                              BIT_CLEAR( misc_leds, (*this_vat).yes_btn_led );
                         else BIT_CLEAR( misc_leds, (*this_vat).no_btn_led );  
                         }
                    }
     
               //  O u t p u t s   c o n t r o l :  Keep all outputs off.
               //  NOTE: If drain was open up to this point, it will now close.
               (*this_vat).req_heat_system_enable = FALSE;
               BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_OUTPS );
               BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_OIL_MGMT_OUTPS );

               //  K E Y   H A N D L E R   (and check for -OFF- mode)
               //  Now see what new key (if any) was passed here
               if ( new_key == 0 )
                    {
                    // no new keys pressed
                    }
               else if ( new_key == (*this_vat).yes_btn )
                    {
                    (*this_vat).is_pot_filled_code = 0;
                    //  Gas: need to turn fan on and ignite the pilot flame
                    //  Electric: go right to the Manual heater operation step.
                    if ( sys1.fryer_type & ft_GAS )
                         (*this_vat).runtest_step = FT_GAS_IGN;
                    else (*this_vat).runtest_step = FT_MANUAL_HT_OFF;
                    start_song( good_event_song );
                    new_key = 0;
                    prog_tmr = FT_DISP_CYCLE_16THS;
                    }
               else if ( new_key == (*this_vat).no_btn ) 
                    {
                    //  Show "STOPPED..." then return to normal "legend" display step
                    (*this_vat).runtest_step = FT_STOPPED;
                    (*this_vat).disp_tmr = FT_STOPPED_16THS;
                    start_song( cancel_song );
                    new_key = 0;
                    }
               break;
          
         
          case FT_GAS_IGN:       //  NOTE: We should never be in the Ignition state for Electric fryer

               //  Turn on the draft fan, and redundant gas valve (if used)
               BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_PRIMARY_ON+fm_GAS_DRAFT_FAN_ON );

               //  Once fan pressure switch has activated, turn on the ignition module
               if ( ((*this_vat).input_status & fm_NO_DRAFT) == 0 )
                    {
                    BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON );
                    //  Do we have ignition? 
                    if ( (*this_vat).input_status & fm_GAS_IGN_MV_INP )
                         {
                         (*this_vat).runtest_step = FT_MANUAL_HT_OFF;
                         start_song( good_event_song );
                         }
                    }
               else BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON );

               //  Keep the main heat output OFF 
               BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_ON );

               //  D I S P L A Y S 
               if ( need_disp_update )
                    {
                    put_ptr = (*this_vat).disp8_ptr;
                    put_text( "FAN-IGN-" );
                    if ( ((*this_vat).input_status & fm_NO_DRAFT) == 0 )
                         *((*this_vat).disp8_ptr+3) = CHAR_CHECKMARK;

                    if ( (*this_vat).input_status & fm_GAS_IGN_MV_INP )
                         *((*this_vat).disp8_ptr+7) = CHAR_CHECKMARK;
                    
                    //  Light the led above the CANCEL BUTTON 
                    BIT_SET( misc_leds, (*this_vat).no_btn_led );
                    }

               //  K E Y   H A N D L E R
               //  Now see what new key (if any) was pressed.
               if ( new_key == (*this_vat).no_btn ) 
                    {
                    //  Show "STOPPED..." then return to normal "legend" display step
                    (*this_vat).runtest_step = FT_STOPPED;
                    (*this_vat).disp_tmr = FT_STOPPED_16THS;
                    start_song( cancel_song );
                    new_key = 0;
                    }

               break;
          

          case FT_MANUAL_HT_OFF:
          case FT_MANUAL_HT_ON:
               //  D I S P L A Y S :    " HT STOP"  if heat off,  " 1:23 STOP" if on
               if ( need_disp_update )
                    {
                    //  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.  
                    //  We only need to turn on whatever leds/dec pts we actively want on.
                    BIT_SET( number_btn_leds, N10_BTN_LED );   // #10 to view CPU temperature

                    //  If Heat OFF:  "  HT  STOP"
                    //  If Heat ON:   " 1:23 STOP"  alternate with "158� STOP"
                    BIT_SET( misc_leds, (*this_vat).yes_btn_led + (*this_vat).no_btn_led );

                    put_ptr = (*this_vat).disp8_ptr;

                    //  Display the current pot temperature 
                    if ( key_is_pressed(TMP_KEY) )
                         {
                         //  This prints "123�F", but we'll overwrite the "F" with "STOP"
                         put_tmp_reading( (*this_vat).oil_tmp_f, (*this_vat).oil_tmp_status );
                         }
                    else if ( (*this_vat).runtest_step == FT_MANUAL_HT_OFF )
                         {
                         put_text( " HT " );      //  Just show " HT STOP"
                         }
                    //  Else must be manual heat ON step (running the test)
                    else if ( (*this_vat).disp_tmr > 0 )
                         {
                         //  Just started -- show "*ON*" display for a few seconds
                         put_text( "*ON*" );
                         }
                    else if ( prog_tmr < FT_DISP_TMP_16THS )
                         {
                         //  This prints "123�F", but we'll overwrite the "F" with "STOP"
                         put_tmp_reading( (*this_vat).oil_tmp_f, (*this_vat).oil_tmp_status );
                         }
                    else {
                         //  Else show elapsed time in manual on mode
                         //  We'll accommodate time up to 68:15 (over an hour) -- 
                         //  though I don't expect we'll ever really run it that long
                         temp_word = ((*this_vat).misc_clk_16hz_real_time+0x08) >> 4;

                         put_2dig( temp_word/60, ZBLANK_YES );
                         put_2dig( temp_word%60, ZBLANK_NO );

                         if ( ((*this_vat).misc_clk_16hz_real_time & 0x000F) >= 8 )
                              {
                              if ( this_vat == &left_vat )
                                   BIT_SET( main_disp.dec_pts, DIG1_COLON );
                              else BIT_SET( main_disp.dec_pts, DIG9_COLON );
                              }
                         }
                    //  Last display always show "STOP"
                    put_ptr = (*this_vat).disp8_ptr + 4;
                    put_text( "STOP" );
                    }
     
               //  O u t p u t s   c o n t r o l :
               //  Manual On/Off -- but limited by temperature
               (*this_vat).req_heat_system_enable = TRUE;

               //  Enable the primary contactor
               BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_PRIMARY_ON );
               if ( sys1.fryer_type & ft_GAS )
                    BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON+fm_GAS_IGN_MOD_ON );
               
               //  If we lose fan or pilot flame, go back to ignition step
               if ( (sys1.fryer_type & ft_GAS)  
                      && ( ((*this_vat).input_status & fm_NO_DRAFT)
                            || (((*this_vat).input_status & fm_GAS_IGN_MV_INP) == 0)) )
                    {
                    //  Loss of fan pressure or loss of pilot flame: Back to ignition step
                    (*this_vat).runtest_step = FT_GAS_IGN;
                    }

               //  Manual heat off?  Keep the heat off, of course
               else if ( (*this_vat).runtest_step == FT_MANUAL_HT_OFF )
                    {
                    BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_ON );
                    }               

               //  Else Manual heat on: heat on, unless we get clear up to setpoint
               else {
                    //  1 degree hysteresis at setpoint
                    if ( (*this_vat).oil_tmp_f > FT_FULL_BURN_SETPT_F )
                         BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_ON );
                    else if ( (*this_vat).oil_tmp_f < FT_FULL_BURN_SETPT_F )
                         BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_ON );
                    }

               //  K E Y   H A N D L E R  (and check for -OFF- mode)
               //  Now see what new key (if any) was passed here.
               if ( new_key == 0 )
                    {
                    // no new keys pressed
                    }

               else if ( new_key == (*this_vat).yes_btn )  
                    {   //  Tmr1: Toggle main burners on or off
                    if ( (*this_vat).runtest_step == FT_MANUAL_HT_ON )
                         {
                         (*this_vat).runtest_step = FT_MANUAL_HT_OFF;
                         start_song( medium_beep_song );
                         }
                    else {     
                         (*this_vat).runtest_step = FT_MANUAL_HT_ON;
                         start_song( medium_beep_song );
                         //  Reset the "manual burn" clock... 
                         //  (Synchronize to left side so both sides change seconds at same time)
                         (*this_vat).misc_clk_16hz_real_time = 
                                        left_vat.misc_clk_16hz_real_time & 0x0F;
                         //  Put a little time into prog_tmr for "FULL BURN" intro display
                         (*this_vat).disp_tmr = FT_FULL_BURN_INTRO_16THS;
                         prog_tmr = FT_DISP_CYCLE_16THS;
                         }
                    
                    new_key = 0;
                    }
          
               else if ( new_key == (*this_vat).no_btn )
                    {    //  Show "STOPPED..." then return to normal "legend" display step
                    (*this_vat).runtest_step = FT_STOPPED;
                    (*this_vat).disp_tmr = FT_STOPPED_16THS;
                    start_song( cancel_song );
                    
                    new_key = 0;
                    }

               else if ( new_key == TMP_KEY)
                    {    //  Press and hold to view oil  temperature
                    new_key = 0;
                    }
          
               break;          



          case FT_STOPPED:
               //  D I S P L A Y S 
               if ( need_disp_update )
                    {
                    put_ptr = (*this_vat).disp8_ptr;
                    put_text( "STOPPED");

                    //  Light the led above the right-side TIMER BUTTON
                    if ( blink_tmr & BLINK_4HZ )
                         BIT_SET( misc_leds, (*this_vat).no_btn_led );
                    }
     
               //  O u t p u t s   c o n t r o l :  Keep all outputs off.
               (*this_vat).req_heat_system_enable = FALSE;
               (*this_vat).outp_ctrl_data = 0;

               //  K E Y   H A N D L E R
               //  Discard any keys pressed during this brief display step 
               if ( new_key == 0 )
                    {
                    // no new keys pressed
                    }
               else if ( (new_key == (*this_vat).yes_btn)
                         || ((new_key >= this_vat_first_num_key)
                               && (new_key <= this_vat_first_num_key+4)) )
                    {
                    //  Ignore any regular keys from this side.
                    //  Also, FWD/NEXT allowed only if both sides on "Legend" step.
                    do_bad_key_sound();
                    new_key = 0;
                    }

               //  D o n e ? 
               if ( (*this_vat).disp_tmr == 0 ) 
                    {
                    //  Return to the normal "legend" display step 
                    (*this_vat).runtest_step = FT_LEGEND;
                    }
               break;

          case FT_ERROR:
               //  Auto transition?  IE if E-15 drain error disappears, etc.
               if ( (*this_vat).sys_err_code == E0_NO_ERROR )
                    {
                    //  Error is gone -- exit error display mode...
                    (*this_vat).runtest_step = FT_LEGEND;
                    }

               else {
                    //  Play the "error siren" sound until user cancels via TIMER button
                    play_err_siren();

                    //  D I S P L A Y S
                    if ( need_disp_update )
                         {
                         disp_sys_err_code_and_msg( this_vat );
          
                         //  Blink the led above the TIMER BUTTON 
                         if ( blink_tmr & BLINK_2HZ )
                              BIT_SET( misc_leds, (*this_vat).yes_btn_led );
                         }
     
                    //  O u t p u t s   c o n t r o l :  Keep all outputs off.
                    (*this_vat).req_heat_system_enable = FALSE;
                    (*this_vat).outp_ctrl_data = 0;

                    //  K E Y   H A N D L E R   (and check for -OFF- mode)
                    //  Now see what new key (if any) was pressed.
                    if ( new_key == 0 )
                         {
                         // no new keys pressed
                         }
                    else if ( new_key == (*this_vat).yes_btn )
                         {
                         //  Reset all error-detection stuff
                         tot_reset_err_checking_sys();
                         (*this_vat).is_pot_filled_code = 0;
                         //  Go to the "STOPPED..." step before returning to legend display
                         (*this_vat).runtest_step = FT_STOPPED;
                         (*this_vat).disp_tmr = FT_STOPPED_16THS;
                         start_song( cancel_song );
                         new_key = 0;
                         }
                    }
               break;          

          default:
               (*this_vat).runtest_step = 0;
          }

     }


//---------------------------------------------------------------------------------------
//  m f g _ d o _ h e a t _ t e s t s
//
//---------------------------------------------------------------------------------------

static void mfg_do_heat_tests( void )
     {
     //  I n i t i a l i z e
     if ( prog_substep == 0 )
          {
          tot_reset_err_checking_sys();
          left_vat.runtest_step = 0;
          right_vat.runtest_step = 0;
          prog_id_msg_tmr = 20;      //  brief "FT-26" display if split vat
          prog_substep = 1;
          }

     //  Brief intro display (only needed for split vat)
     if ( (prog_id_msg_tmr > 0) && (need_disp_update) && (sys1.fryer_type & ft_SPLIT_VAT) )
          {
          mfg_show_brief_step_id();

          put_ptr = &main_disp.digit[8];
          put_text( "HEATTEST" );
          }
     //  Else we're in working mode...
     else {     
          if ( sys1.fryer_type & ft_SPLIT_VAT )
               {
               //  Split Vat: Left Side = Left Vat Heat Test
               do_one_side_mfg_runtest( &left_vat );
               }
          else {
               //  Full Vat: Left Side = constant "FT-26"
               put_ptr = &main_disp.digit[0];
               put_text( "FT-" );  //  Fryer Test
               put_2dig( prog_id_num, ZBLANK_NO );
               }
          //  We always have a right-vat heat test     
          do_one_side_mfg_runtest( &right_vat );
          }


     //  N a v i g a t i o n   K e y s :
     //  Left/Right Arrow Keys work ONLY when both sides are on Legend display.
     //  Can't step Left/Right if any part of heat test is active. 
     //  The "do_one_side_mfg_runtest()" routine above will discard arrow keys if 
     //  received while either vat is past the Legend display step.  Otherwise,
     //  Left/Right keys are left in "new_key" for global handling below.

     }





//---------------------------------------------------------------------------------------
// toggleUSBPower - Debug testing of USB power switch (on/off).
//---------------------------------------------------------------------------------------
void toggleUSBPower( void )
{
int USBPowerStatus;

/*
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		
		//  Advance past the "init" step
		prog_substep++;
	}
*/

	USBPowerStatus = GetUSBPortPowerSetting();
	
	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Navigation button leds are handled by caller.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
		BIT_SET( number_btn_leds, N1_BTN_LED );
		
		//  Display the ID message sequence in first 8 digits 
		// disp_prog_step_id( USB_power_msg, 8 );
		put_ptr = &main_disp.digit[0];
		put_text( "USB PWR" );
		
		//  Display VBUS (USB power) status.
		put_ptr = &main_disp.digit[8];
		if (USBPowerStatus == 0) put_text( "OFF" );
		else put_text( "ON" );
	}
	
	//  K E Y   H A N D L E R 
	//  Now see what new key (if any) was pressed.
	if ( new_key == 0 )
	{
		//  No new key pressed
	}
	
	else if (( new_key == UP_ARROW_KEY ) || (new_key == DOWN_ARROW_KEY ))
	{
		if (USBPowerStatus == 0) 
		{
			synopsys_uh_hw_start ( 0 );
		}		
		else
		{
			synopsys_uh_hw_stop ( 0 );
		}
		
		new_key = 0;
	}

//  Else navigation keys, etc, are passed back to the caller for handling

}

//---------------------------------------------------------------------------------------
// testUSBDrive - 
// 1. Always create the test file.
// 2. Write text to test file and verify size of text. 
// 3. Read file contents, check against original data.
// 4. Delete test file when done with test.
//---------------------------------------------------------------------------------------
static uint8_t testUSBStep;
static uint8_t testUSBError;

F_FILE *TestFileHandle;
char fileName[] = "test file.txt";
char filebuf[] = "test text";
char filebuf2[10];

#define DISPLAY_MSG_TIME_16THS 32 

enum
{
	USB_NO_ERROR,
	DRIVE_CORRUPT_OR_MISSING,
	OPEN_FILE_ERROR,
	WRITE_ERROR,
	SEEK_ERROR,
	READ_ERROR,
	COMPARE_CONTENT_ERROR
};	


void testUSBDrive (void)
{
	long result;

	if (testUSBStep == 0)
	{
		testUSBError = 0;
		testUSBStep++;			
	}	

	if (testUSBStep == 1)
	{
		//  D i s p l a y s
		if ( need_disp_update )
		{
			BIT_SET( number_btn_leds, N2_BTN_LED );	
			BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );			
			put_ptr = &main_disp.digit[0];
			put_text( "FILETEST" );
		}

		// K E Y   H A N D L E R 
		// Watch for check button to start test.
		if ( new_key == 0 )
		{
			//  No new key pressed
		}
		else if (new_key == RIGHT_TMR1_KEY)
		{
			testUSBStep = 2;
			new_key = 0;
		}
	}
	else if (testUSBStep == 2) // Testing.
	{
		// Run test.	
		
		result = f_chdrive(DRV_B);

		if (result == F_NO_ERROR)
		{
			// Create file always.  File handle will be 0 if file can not be created.
			if ( TestFileHandle = f_open(fileName,"w+") )
			{
				// Write test text to file and check size.
				if ((f_write(filebuf, 1, sizeof(filebuf), TestFileHandle)) == sizeof(filebuf))
				{
					// Reset file stream pointer to start of file.
					result = f_seek(TestFileHandle, 0, SEEK_SET);
					
					if (result == F_NO_ERROR)
					{
						// Read file contents, check against original data.	
						if((f_read(filebuf2,1,sizeof(filebuf), TestFileHandle)) == sizeof(filebuf)) 
						{
							// Compare file contents.
							result = strcmp(filebuf, filebuf2);
							
							if (result == F_NO_ERROR)
							{
								// Close file.
								f_close(TestFileHandle);
								
								// Delete file when done with test.
								f_delete(fileName);
								
								// testUSBError = result;
								
								// >>> FAKE OUT FOR TESTING
								testUSBError = 0;
								start_song( good_event_song );
							}
							else // Compare error.
							{
								testUSBError = COMPARE_CONTENT_ERROR;
							}	
						}
						else // Read error.
						{
							testUSBError = READ_ERROR;
						}	
					}		
					else // Seek error.
					{
						testUSBError = SEEK_ERROR;
					}	
				}
				else // Write error.
				{
					testUSBError = WRITE_ERROR;
				}	
			}
			else // Open file error.
			{
				testUSBError = OPEN_FILE_ERROR;
			}	
		}
		else // Drive corrupt or missing.
		{
			testUSBError = DRIVE_CORRUPT_OR_MISSING;
		}	

		// Move on to success/error display step.
		prog_tmr = DISPLAY_MSG_TIME_16THS;
		testUSBStep = 3;
	}
	else if (testUSBStep == 3) // Message handling.
	{
		if ( need_disp_update )
		{
			put_ptr = &main_disp.digit[0];
			switch (testUSBError)
			{
			case USB_NO_ERROR:
				put_ptr = &main_disp.digit[0];
				put_text( "FILETEST" );
				put_ptr = &main_disp.digit[8];
				put_text( "SUCCESS" );	
				break;
			case DRIVE_CORRUPT_OR_MISSING:
				put_text( "MISSING/" );
				put_ptr = &main_disp.digit[8];
				put_text( "CORRUPT" );
				break;
			case OPEN_FILE_ERROR:
				put_text( "FILEOPEN" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
				break;
			case WRITE_ERROR:
				put_text( "WRITE" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
				break;	
			case SEEK_ERROR:
				put_text( "SEEK" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
				break;
			case READ_ERROR:
				put_text( "READ" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
				break;
			case COMPARE_CONTENT_ERROR:
				put_text( "DATA" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
				break;	
			default:
				put_text( "NO" );
				put_ptr = &main_disp.digit[8];
				put_text( "ERROR" );
			}
		}
		
		if (prog_tmr == 0) 
		{
			testUSBStep = 1;
		}
	}
	else // default. 
	{
		testUSBStep = 0;
	}
}	

//---------------------------------------------------------------------------------------
// removeUSBStick
//---------------------------------------------------------------------------------------

void removeUSBStick (void)
{
	
	//  D i s p l a y s
	if ( need_disp_update )
	{
		BIT_SET( number_btn_leds, N3_BTN_LED );	
		
		put_ptr = &main_disp.digit[0];
		put_text( "REMOVE" );

	}

}	


//---------------------------------------------------------------------------------------
// TestUSBPort
//---------------------------------------------------------------------------------------




/*-----------------------------------------------------------------------------
*  d o _ m f g _ t e s t _ m o d e _ u s e r _ i o
*
*  This routine provides Product Programming mode.
*-----------------------------------------------------------------------------*/
void do_mfg_test_mode_user_io( void )
{
     /*  I n i t ?  */
     if (prog_step == 0)
          {
          /*  Play the "mfg mode" song:  med-hi-lo  */
          start_song( mfg_intro_song );

          mvcResetMovComStats();

          /*  Start out on the password access step  */
          prog_step = 1;
          prog_step_letter = 0;
          prog_substep = 0;
          prog_mfg_mode_type = MFG_INTRO;
          }

     //  H e a t   L E D ' s   --   Only during Fryer Test mode
     //  We'll turn the HEAT_ON_LED on and off to match the current ON/OFF status of the
     //  "heat" output(s).  We do this *before* calling the current test routine, so if
     //  we are doing the LED's test, the LED's test routine can turn these heat LED's
     //  back off.  (But we normally don't have indiv LED's test in Fryer Test mode anyway)
     if ( need_disp_update && (prog_mfg_mode_type == MFG_FRYER_TEST) )
          upd_outps_leds();

     //  For our convenience, we will always operate Mfg test in Fahrenheit mode --
     //  even if this version of software defaults to Celsius operation.
     req_deg_f_override = TRUE;

     //  T a k e   D i r e c t   C o n t r o l   O f   O u t p u t s . . .
     //  The Main Loop code will not perform ANY output control activity while Mfg mode is active.
     //  The current Mfg routine will be able to do anything it wants to the outputs directly.  However,
     //  any routine that wants to take control of the outputs must signal so by setting the appropriate
     //  "request direct io control" flag.
     oc_heat_req_direct_io_ctrl = FALSE;

     left_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
     right_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;


     // ============================  M F G   I N T R O   S T E P S  ============================
     //  This section covers Intro message, Password entry, and Selection of Controller or Fryer Test
     if ( prog_mfg_mode_type == MFG_INTRO )
     {
          switch ( prog_step )
               {
               // - - - Introduction Msg on entry to Mfg Mode - - -
               case 1:
                    do_prog_mode_intro( mfg_mode_intro_msg );
                    break;

               /*  Other program modes are activated from the Programming Menu, which requires the user
                *  to enter a valid password before the selected programming mode is even activated.
                *  Since Mfg mode is *not* activated through the prog menu, we need to take care of
                *  the password stuff by calling password routines (in ProgMenu.C) directly.  */

               case 2:
                    //  Need to init the password entry stuff?
                    if ( prog_substep == 0 )
                         {
                         pw_pwd_entry_step = PWD_INIT;
                         prog_substep = 1;
                         }
                    //  Set up parameters for Tech/Mfg Programming password
                    pw_pwd_id_msg_ptr = &mfg_pwd_msg[0];
                    pw_pwd_target_ptr = &mfg_mode_password8[0];

                    //  Call the password entry routine.
                    pw_do_pwd_entry16( 8 );

                    //  When password entry complete or terminated, pwd_entry_step = PWD_ACCEPTED,
                    //  PWD_REJECTED, or PWD_TIMEOUT.  (Can test for " >= PWD_DONE" to catch any of these)
                    if ( pw_pwd_entry_step >= PWD_DONE )
                         {
                         //  Dispatcher code below will check accepted/rejected, etc.
                         prog_substep = THIS_STEP_DONE;
                         }
                    break;

               case 3:
                    //  This routine prompts the user to make a choice, then indicates the choice
                    //  to the "dispatcher" code below via the "travel_code" value.
                    choose_ea_fryer_or_panel_test();
                    break;

               default:
                    /* Invalid? Reset to "init" step */
                    prog_step = 0;
                    break;

               } /* end of switch */


          //  U n h a n d l e d   K e y s ?
          if ( new_key != 0 )
               {
               do_bad_key_sound();
               new_key = 0;
               }

          // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
          //  This code watches for a signal that the current programming step is done.  When the current step
          //  IS done, this code examines the request in the "travel_code" variable, and decides what the next
          //  "prog_step" value must be in order to meet that request.
          if ( prog_substep == THIS_STEP_DONE )
               {
               //  Where do we go from here?  Special handling for Password Entry...

               //  Password entry step:  Accept?  Reject?  Timeout?
               if ( prog_step == 2 )
                    {
                    if ( pw_pwd_entry_step == PWD_ACCEPTED )
                         {
                         //  Just activated Mfg Mode: go to next step
                         prog_step++;
                         //  Reset *all* error-detection stuff, incl. "is pot filled" and "low amps" delay.
                         // >>> tot_reset_err_checking_sys();
                         }
                    else {
                         prog_step = EXIT_PROG_MODE;   //  Else Rejected or Time-out...
                         //  Password Rejected?
                         // >>> if ( pw_pwd_entry_step == PWD_REJECTED )
                         // >>>     al_add_to_alog_1sub( LOG_PWD_REJECT, MFG_PROG_MODE );
                         }
                    }
               //  Else did user just select Controller Test, Fryer Test, or Panel Test?
               else if ( prog_step == 3 )
                    {
                    if ( prog_travel_code == MFG_GO_ELEC_ASSY_TEST )
                         {
                         prog_mfg_mode_type = MFG_ELEC_ASSY_TEST;
                         prog_step = 1;
                         tot_reset_err_checking_sys();
                         }
                    else if ( prog_travel_code == MFG_GO_FRYER_TEST )
                         {
                         prog_mfg_mode_type = MFG_FRYER_TEST;
                         prog_step = 1;
                         tot_reset_err_checking_sys();
                         }
                    else if ( prog_travel_code == MFG_GO_PANEL_TEST )
                         {
                         prog_mfg_mode_type = MFG_PANEL_TEST;
                         prog_step = 1;
                         tot_reset_err_checking_sys();
                         }
                    else prog_step = 0;      // invalid??? -- start over...
                    }
               // Else only other step is "intro" message -- always step forward
               else {
                    prog_step++;
                    }

               //  Reset the substep...   Prog step "letters" not used in Mfg Mode
               prog_substep = 0;
               prog_step_letter = 0;
               }
     }

     // ==========================  M F G   C O N T R O L L E R   T E S T  ==========================
     //  This section covers Controller Test mode, where bare CPU boards are tested in a test fixture.
     else if ( prog_mfg_mode_type == MFG_ELEC_ASSY_TEST )
     {
#define EA 0
          //  Note: the select EA or FT step resets prog_step to 1 when either mode is selected.
          prog_id_num = prog_step - EA;

          //  Mfg Mode is navigated using LEFT ARROW and RIGHT ARROW keys.
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
               }

          //  Note: It's pretty easy when testing bare boards to bump one of the
          //  power switch buttons.  Once we make it into Control Test mode (EA test),
          //  we'll ignore the pwr switch buttons -- use text fixture pwr sw, if needed.
          //  However, we WILL exit (below) if BOTH on/off buttons pressed at same time.
          req_pwr_sw_on_off_ignore = TRUE;

          //  The only error we report in MFG MODE is an "eeprom write error" -- ie init or write to
          //  eeprom did not work.  Error flag is reset (& we resume normal) when user presses any key.
          if (( ee_eeprom_write_error_yna == YN_YES ) || (ee_eeprom_card_error_yna == YN_YES))
               {
               signal_eeprom_write_error();
               }
          else switch ( prog_step )
               {
               /* - - - Software ID - - - */
               case EA+1:
                    show_software_id();
                    break;

               /* - - - Pushbuttons Test - - - */
               #define EA_BTN_TEST (EA+2)
               case EA+2:
                    //  Override: by setting the "ignore" flag, we will be able to turn
                    //  the power buttons on and off on this step -- to test them --
                    //  without the controller to do the normal power off, power on stuff.
                    req_pwr_sw_on_off_ignore = TRUE;

                    do_pushbutton_test( LEFT_RIGHT_NAV_MODE );
                    break;


               /* - - - Display Tests - - - */
               case EA+3:
                    do_disp_test( 0 );    /*  "All On" Test  */
                    break;

               case EA+4:
                    do_disp_test( 1 );    /*  Segments Test  */
                    break;

               case EA+5:
                    do_disp_test( 2 );    /*  Digits Test  */
                    break;

               case EA+6:
                    do_disp_test( 3 );    /*  Decimal Points Test  */
                    break;

               case EA+7:
                    do_disp_test( 4 );    /*  Leds Test  */
                    break;


               /* - - - Analog Inputs - - - */

               case EA+8:
                    mfg_calibrate_both_probes();
                    //  mfg_do_rtd_i_2pt_cal( LEFT_TMP );
                    break;

               case EA+9:     //  Test the left side driver safety circuit
                    mfg_do_safety_circuit_test( &left_vat );
                    break;

               case EA+10:    //  Test the right side driver safety circuit
                    mfg_do_safety_circuit_test( &right_vat );
                    break;


               case EA+11:    //  CPU Temperature Calibration
                    do_tmp_inp_cal_ofs_high( tech_cpu_tmp_coh_msg, &cpu_tmp,
                                               &sys1.cpu_tmp_user_offset, &sys1.cpu_tmp_user_offset_yn,
                                               &stats1.highest_cpu_tmp_f );
                    break;

               // - - - Digital inputs  - - -
               case EA+12:
                    //  View digital input bits...
                    show_io_board_inps_info( LEFT_RIGHT_NAV_MODE, TRUE, TRUE ); //  Show Left?  Show Gas?
                    break;

               // - - - Output Tests - - -
               case EA+13:
                    //  Always use Gas outputs for EA (elec doesn't use all outputs)
                    //  'M' ==> ALWAYS in manual control for EA test mode
                    //  'TRUE' ==> ALWAYS show left vat outputs in EA test mode
                    show_gas_heat_outps_info( 'M', TRUE );
                    break;

				  // - - - Board-to-Board Communications Check ---
				  case EA+14:
						  show_mov_com_info(LEFT_RIGHT_NAV_MODE);
						  break;

               // - - - Speaker (Audio) Output Test - - -
               case EA+15:
                    mfg_do_audio_test();
                    break;

               //  - - -  S e t   D a t e   A n d   T i m e  - - -
               //  Set Date before Time, since date can activate/deactivate Daylight Saving Time
               case EA+16:
                    prog_tod_date_var( 'M' );     //  Month
                    break;

               case EA+17:
                    prog_tod_date_var( 'D' );     //  Day
                    break;

               case EA+18:
                    prog_tod_date_var( 'Y' );     //  Year
                    break;

               case EA+19:
                    prog_tod_time_var( 'H' );     //  Hours
                    break;

               case EA+20:
                    prog_tod_time_var( 'M' );     //  Minutes
                    break;


               /* - - - Total Initialize (Init all settings AND reset stats) - - - */
               case EA+21:
                    //  If good temp probes on both Left and Right sides, will init as
                    //  a SplitVat fryer.  But typically, will have 1 probe --> Full Vat.
                    do_sys_or_total_init_step( 'T' );       /*  'T' = Total init...  */
                    break;

               //   - - - - - - - - -  A f t e r   i n i t i a l i z e   - - - - - - - - -
               //   �F/�C, and select Language before pwr down & ship
               case EA+22:
                    mfg_do_deg_f_c_select_step();
                    break;

               case EA+23:
                    mfg_do_language_select_step();
                    break;

					case EA+24:
						TestUSBPort();
						break;

#define FIRST_CT_STEP (EA+1)
#define LAST_CT_STEP (EA+24)

               default:
                    //  Invalid? Reset to "init" step
                    prog_step = 0;
               }


          //  - - -  U n h a n d l e d   K e y s  - - -
          //  MFG MODE retains the traditional Henny Penny Left/Right arrow navigation.
          if ( new_key == LEFT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_BACK;
               }

          else if ( new_key == RIGHT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_FWD;
               }

          else if ( new_key != 0 )
               {
               do_bad_key_sound();
               }

          new_key = 0;


          // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
          //  This code watches for a signal that the current programming step is done.  When the current step
          //  IS done, this code examines the request in the "travel_code" variable, and decides what the next
          //  "prog_step" value must be in order to meet that request.
          if ( prog_substep == THIS_STEP_DONE )
               {
               //  Where do we go from here?
               if ( prog_travel_code == STEP_BACK )
                    {
                    //  STEP BACK...
                    //  If this step has multiple letters, and current letter > 0 (A, B, etc),
                    //  then stay on same "step" and simply decrement the letter.
                    if ( prog_step_letter > 0 )
                         {
                         prog_step_letter--;
                         }
                    else {
                         //  Else back up to the previous step
                         if ( prog_step > FIRST_CT_STEP )
                              prog_step--;
                         else prog_step = LAST_CT_STEP;
                         }
                    }

               else {
                    //  STEP_FWD...
                    //  Advance to next step
                    if ( prog_step < LAST_CT_STEP )
                         prog_step++;
                    else prog_step = FIRST_CT_STEP;
                    //  Always start on "prog step letter" 0 (no letter) of new step
                    prog_step_letter = 0;
                    }

               //  Always reset substep to 0
               prog_substep = 0;
               }

          //  ==========  PRESS *BOTH* ON/OFF BUTTONS TO EXIT E.A. MODE  ==========
          //  We normally say "ignore pwr switch" while in E.A. mode because its
          //  too easy to bump the on/off buttons while the board is on the test fixture
          //  and we want to avoid accidental exits.  However, if BOTH on/off buttons are
          //  pressed at the same time, we'll exit E.A. mode back to -OFF-.
          if ( key_is_pressed(LEFT_ON_OFF_KEY) && key_is_pressed(RIGHT_ON_OFF_KEY)
                                 && (prog_step != EA_BTN_TEST) )
               {
               start_song( general_exit_song );

               prog_mode_active = 0;
               prog_p_h_code = 0;
               left_vat.virtual_on_off_switch = 0;
               right_vat.virtual_on_off_switch = 0;
               reset_key_buf();
               }

     }
     // ================  M F G   F R Y E R   T E S T   &   P A N E L   T E S T  ================
     //  This section covers Fryer Test mode, where assembled fryers are tested in the test booth.
     //  This mode is also used Panel Test mode, for testing assembled controllers (CPU, I/O board,
     //  Amps sensors) in the appropriate test fixture.
     else if ( prog_mfg_mode_type == MFG_FRYER_TEST )
     {
          static uint8_t prev_world_zone;

#define FT 0
          //  Note: the "Select EA, FT" step resets prog_step to 1 when either mode is selected.
          prog_id_num = prog_step - FT;

          //  Mfg Mode is navigated using LEFT ARROW and RIGHT ARROW keys.
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
               }

          //  The only error we report in MFG MODE is an "eeprom write error" -- ie init or write to
          //  eeprom did not work.  Error flag is reset (& we resume normal) when user presses any key.
          if (( ee_eeprom_write_error_yna == YN_YES ) || (ee_eeprom_card_error_yna == YN_YES))
				{
               signal_eeprom_write_error();
          	}
          else switch ( prog_step )
               {
               /* - - - Software ID - - - */
               case FT+1:
                    show_software_id();
                    break;

               /* - - - Ctrl Posn  - - - */  //Should be # 2
               case FT+2:
                    //  Set control position within the fryer.

						  //  MAJOR KLUDGE HERE:
						  //  This routine is designed for UpDown navigation, but in Mfg Mode
						  //  we use horizontal navigation.  We'll handle this by converting keys.
						  //  Up key --> Left,  Down key --> Right (select value)
						  //  Left key --> Up, Right key --> Down (navigate back, next)
						  if ( new_key == UP_ARROW_KEY )          new_key = LEFT_ARROW_KEY;
						  else if ( new_key == DOWN_ARROW_KEY )   new_key = RIGHT_ARROW_KEY;
						  else if ( new_key == LEFT_ARROW_KEY )   new_key = UP_ARROW_KEY;
						  else if ( new_key == RIGHT_ARROW_KEY )  new_key = DOWN_ARROW_KEY;

						  prog_sys_ctrl_position_id();
                    break;

               /* - - - Fryer Type - - - */
               case FT+3:
                    //  Select Split Vat or Full
                    mfg_do_split_full_select_step();
                    break;

               case FT+4:
                    //  Select Gas or Electric
                    mfg_do_gas_elec_select_step();
                    break;

               /* - - - Pushbuttons Test - - - */
               case FT+5:
                    //  Override: by setting the "ignore" flag, we will be able to turn
                    //  the power buttons on and off on this step -- to test them --
                    //  without the controller to do the normal power off, power on stuff.
                    req_pwr_sw_on_off_ignore = TRUE;

                    do_pushbutton_test( LEFT_RIGHT_NAV_MODE );
                    break;

               /* - - - Display Tests - - - */
               case FT+6:
                    do_disp_test( 0 );    /*  "All On" Test  */
                    break;

               // - - - Probe Calibrations - - -
               case FT+7:
                    do_rtd_i_ofs_cal( LEFT_TMP );

                    if ( !(sys1.fryer_type & ft_SPLIT_VAT) && (prog_substep == 1) )
                         {
                         put_ptr = &main_disp.digit[8];
                         put_text( "SKIP..." );
                         }
                    break;

               case FT+8:
                    do_rtd_i_ofs_cal( RIGHT_TMP );
                    break;

               case FT+9:    //  CPU Temperature Calibration
                    do_tmp_inp_cal_ofs_high( tech_cpu_tmp_coh_msg, &cpu_tmp,
                                               &sys1.cpu_tmp_user_offset, &sys1.cpu_tmp_user_offset_yn,
                                               &stats1.highest_cpu_tmp_f );
                    break;

               /* - - - Local inputs  - - - */
               case FT+10:
                    //  View digital input bits...
                    show_io_board_inps_info( LEFT_RIGHT_NAV_MODE,     //  Show Left?  Show Gas?
                                             (sys1.fryer_type & ft_SPLIT_VAT), (sys1.fryer_type & ft_GAS) );
                    break;

               /* - - - Local Output Tests - - - */
               case FT+11:
                    if ( sys1.fryer_type & ft_GAS )
                         show_gas_heat_outps_info( 'M', (sys1.fryer_type & ft_SPLIT_VAT) );
                    else show_elec_heat_outps_info( 'M', (sys1.fryer_type & ft_SPLIT_VAT) );
                                             //  'M' ==> ALWAYS in manual control for Mfg mode
                    break;

  				  // - - - Board-to-Board Communications Check ---
				  case FT+12:
				  	  	  show_mov_com_info(LEFT_RIGHT_NAV_MODE);
						  break;

               // - - - Fryer functional test -- HEATED TESTING - - -
               case FT+13:
                    //  Can test both vats simultaneously
                    mfg_do_heat_tests();
                    break;

               //  - - -  S e t   D a t e   A n d   T i m e  - - -
               //  Set Date before Time, since date can activate/deactivate Daylight Saving Time
               case FT+14:
                    prog_tod_date_var( 'M' );     //  Month
                    break;

               case FT+15:
                    prog_tod_date_var( 'D' );     //  Day
                    break;

               case FT+16:
                    prog_tod_date_var( 'Y' );     //  Year
                    break;

               case FT+17:
                    prog_tod_time_var( 'H' );     //  Hours
                    break;

               case FT+18:
                    prog_tod_time_var( 'M' );     //  Minutes
                    break;

               case FT+19:
                    prog_fryer_serial_num();
                    break;

               case FT+20:
                    if ( prog_substep == 0 )
                         prev_world_zone = sys3.world_zone;

                    //  MAJOR KLUDGE HERE:
                    //  This routine is designed for UpDown navigation, but in Mfg Mode
                    //  we use horizontal navigation.  We'll handle this by converting keys.
                    //  Up key --> Left,  Down key --> Right (select value)
                    //  Left key --> Up, Right key --> Down (navigate back, next)

                    if ( new_key == UP_ARROW_KEY )          new_key = LEFT_ARROW_KEY;
                    else if ( new_key == DOWN_ARROW_KEY )   new_key = RIGHT_ARROW_KEY;
                    else if ( new_key == LEFT_ARROW_KEY )   new_key = UP_ARROW_KEY;
                    else if ( new_key == RIGHT_ARROW_KEY )  new_key = DOWN_ARROW_KEY;

                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

                    prog_sys_list_var( &sys3.world_zone, LIST_WORLD_ZONES,
                                        wz_US, wz_MAX_VALUE, setup_world_zone_msg );

                    //  Navigation is handled by putting "STEP_BACK", "STEP_FWD", etc
                    //  into the prog_travel_code, so no conversion necessary here.

                    //  If user changes zones, re-init all products to new zone's settings
                    if ( sys3.world_zone != prev_world_zone )
                         {
                         sys_record_vat_config_item_changed = TRUE;

                         //  Automatically set �F/C, 12/24-hr clock, MM-DD-YY or DD-MM-YY, etc.
                         if ( sys3.world_zone == wz_US )
                              sys_set_USA_defaults_and_save();
                         // Handles Europe and Other zones.
                         else sys_set_NON_USA_defaults_and_save();

                         //  Have separate setpoints for various zones Gas and Elec.
                         init_all_prods_and_save();

                         prev_world_zone = sys3.world_zone;
                         }

                    break;

               /* - - - Total Initialize (Init all settings AND reset stats) - - - */
               case FT+21:
                    //  If good temp probes on both Left and Right sides, will init as
                    //  a SplitVat fryer (incl SV products), else will init as a Full Vat.
                    do_sys_or_total_init_step( 'T' );       /*  'T' = Total init...  */
                    break;


               //   - - - - - - - - -  A f t e r   i n i t i a l i z e   - - - - - - - - -

               //  F / C ,   L a n g u a g e   S e l e c t
               case FT+22:
                    mfg_do_deg_f_c_select_step();
                    break;

               case FT+23:
                    mfg_do_language_select_step();
                    break;

               case FT+24:
						  do_comm_intf();
						  put_ptr = &main_disp.digit[8];
						  put_text( "SKIP..." );
                    break;

               case FT+25:
                    //  L o n W o r k s   o r   M M C   s t a t u s
                    //  Show operating info for LonWorks or MMC -- whichever is selected
                    //  (Note: this routines is ALREADY designed for horizontal navigation)
                    show_lonworks_info( );
                    break;


               //  Q u i c k   C o n f i g
               case FT+26:
                    //  SAME AS ABOVE: Convert navigation to Henny Penny "horizontal" style
                    if ( new_key == UP_ARROW_KEY )          new_key = LEFT_ARROW_KEY;
                    else if ( new_key == DOWN_ARROW_KEY )   new_key = RIGHT_ARROW_KEY;
                    else if ( new_key == LEFT_ARROW_KEY )   new_key = UP_ARROW_KEY;
                    else if ( new_key == RIGHT_ARROW_KEY )  new_key = DOWN_ARROW_KEY;

                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

                    do_quick_config_step();

                    if ( new_key == UP_ARROW_KEY )
                         {
                         prog_substep = THIS_STEP_DONE;
                         prog_travel_code = STEP_BACK;
                         new_key = 0;
                         }

                    else if ( new_key == DOWN_ARROW_KEY )
                         {
                         prog_substep = THIS_STEP_DONE;
                         prog_travel_code = STEP_FWD;
                         new_key = 0;
                         }
                    break;

#define FIRST_FT_STEP (FT+1)
#define LAST_FT_STEP (FT+26)

               default:
                    /* Invalid? Reset to "init" step */
                    prog_step = 0;
                    break;

               } /* end of switch */

          //  - - -  U n h a n d l e d   K e y s  - - -
          //  MFG MODE retains the traditional Henny Penny Left/Right arrow navigation.
          if ( new_key == LEFT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_BACK;
               }

          else if ( new_key == RIGHT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_FWD;
               }

          else if ( new_key != 0 )
               {
               do_bad_key_sound();
               }

          new_key = 0;


          // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
          //  This code watches for a signal that the current programming step is done.  When the current step
          //  IS done, this code examines the request in the "travel_code" variable, and decides what the next
          //  "prog_step" value must be in order to meet that request.
          if ( prog_substep == THIS_STEP_DONE )
               {
               //  Where do we go from here?
               if ( prog_travel_code == STEP_BACK )
                    {
                    //  STEP BACK...
                    //  Else back up to the previous step
                    if ( prog_step > FIRST_FT_STEP )
                         prog_step--;
                    else prog_step = LAST_FT_STEP;

                    prog_step_letter = 0;
                    }

               else {
                    //  STEP_FWD...
                    //  Advance to next step
                    if ( prog_step < LAST_FT_STEP )
                         prog_step++;
                    else prog_step = FIRST_FT_STEP;
                    //  Always start on "prog step letter" 0 (no letter) of new step
                    prog_step_letter = 0;
                    }

               //  Always reset substep to 0
               prog_substep = 0;
               }
     }

     // ================  M F G   P A N E L   T E S T  ================
     //  This section covers Panel Test mode, for testing assembled
     //  controllers (CPU, I/O board, etc.) in the appropriate test fixture.
     else if ( prog_mfg_mode_type == MFG_PANEL_TEST )
     {
          static uint8_t prev_world_zone;

#define PT 0
          //  Note: the "Select EA, FT, PT" step resets prog_step to 1 when either mode is selected.
          prog_id_num = prog_step - PT;

          //  Mfg Mode is navigated using LEFT ARROW and RIGHT ARROW keys.
          if ( need_disp_update )
               {
               BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
               }

          //  The only error we report in MFG MODE is an "eeprom write error" -- ie init or write to
          //  eeprom did not work.  Error flag is reset (& we resume normal) when user presses any key.
          if (( ee_eeprom_write_error_yna == YN_YES ) || (ee_eeprom_card_error_yna == YN_YES))
               {
               signal_eeprom_write_error();
               }
          else switch ( prog_step )
               {
               /* - - - Software ID - - - */
               case PT+1:
                    show_software_id();
                    break;


               /* - - - Pushbuttons Test - - - */
               case PT+2:
                    //  Override: by setting the "ignore" flag, we will be able to turn
                    //  the power buttons on and off on this step -- to test them --
                    //  without the controller to do the normal power off, power on stuff.
                    req_pwr_sw_on_off_ignore = TRUE;

                    do_pushbutton_test( LEFT_RIGHT_NAV_MODE );
                    break;

               /* - - - Display Tests - - - */
               case PT+3:
                    do_disp_test( 0 );    //  "All On" Test
                    break;

               // - - - Probe Calibrations - - -
               case PT+4:
                    do_rtd_i_ofs_cal( LEFT_TMP );
                    break;

               case PT+5:
                    do_rtd_i_ofs_cal( RIGHT_TMP );
                    break;

               case PT+6:    //  CPU Temperature Calibration
                    do_tmp_inp_cal_ofs_high( tech_cpu_tmp_coh_msg, &cpu_tmp,
                                               &sys1.cpu_tmp_user_offset, &sys1.cpu_tmp_user_offset_yn,
                                               &stats1.highest_cpu_tmp_f );
                    break;

               /* - - - Local inputs  - - - */
               case PT+7:
                    //  View digital input bits...
                    //  For Panel Test we'll always show left inputs and always show
                    //  "gas" inputs (since gas has more inputs than electric)
                    show_io_board_inps_info( LEFT_RIGHT_NAV_MODE, TRUE, TRUE );  //  Show Left? Show Gas?
                    break;

               /* - - - Local Output Tests - - - */
               case PT+8:
                    //  For Panel Test, show "gas" outputs (tests all outputs)
                    show_gas_heat_outps_info( 'M', TRUE );       //  TRUE ==> always show Left outputs
                                             //  'M' ==> ALWAYS in manual control for Mfg mode
                    break;

				  // - - - Board-to-Board Communications Check ---
				  case PT+9:
						  show_mov_com_info(LEFT_RIGHT_NAV_MODE);
						  break;

               //  - - -  S e t   D a t e   A n d   T i m e  - - -
               //  Set Date before Time, since date can activate/deactivate Daylight Saving Time
               case PT+10:
                    prog_tod_date_var( 'M' );     //  Month
                    break;

               case PT+11:
                    prog_tod_date_var( 'D' );     //  Day
                    break;

               case PT+12:
                    prog_tod_date_var( 'Y' );     //  Year
                    break;

               case PT+13:
                    prog_tod_time_var( 'H' );     //  Hours
                    break;

               case PT+14:
                    prog_tod_time_var( 'M' );     //  Minutes
                    break;

               case PT+15:
                    if ( prog_substep == 0 )
                         prev_world_zone = sys3.world_zone;

                    //  MAJOR KLUDGE HERE:
                    //  This routine is designed for UpDown navigation, but in Mfg Mode
                    //  we use horizontal navigation.  We'll handle this by converting keys.
                    //  Up key --> Left,  Down key --> Right (select value)
                    //  Left key --> Up, Right key --> Down (navigate back, next)

                    if ( new_key == UP_ARROW_KEY )          new_key = LEFT_ARROW_KEY;
                    else if ( new_key == DOWN_ARROW_KEY )   new_key = RIGHT_ARROW_KEY;
                    else if ( new_key == LEFT_ARROW_KEY )   new_key = UP_ARROW_KEY;
                    else if ( new_key == RIGHT_ARROW_KEY )  new_key = DOWN_ARROW_KEY;

                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

                    prog_sys_list_var( &sys3.world_zone, LIST_WORLD_ZONES,
                                        wz_US, wz_MAX_VALUE, setup_world_zone_msg );

                    //  Navigation is handled by putting "STEP_BACK", "STEP_FWD", etc
                    //  into the prog_travel_code, so no conversion necessary here.

                    //  If user changes zones, re-init all products to new zone's settings
                    if ( sys3.world_zone != prev_world_zone )
                         {
                         sys_record_vat_config_item_changed = TRUE;

                         //  Automatically set �F/C, 12/24-hr clock, MM-DD-YY or DD-MM-YY, etc.
                         if ( sys3.world_zone == wz_US )
                              sys_set_USA_defaults_and_save();
                         // Handles Europe and other zones.
                         else sys_set_NON_USA_defaults_and_save();

                         //  Have separate setpoints for various zones Gas and Elec.
                         init_all_prods_and_save();

                         prev_world_zone = sys3.world_zone;
                         }
                    break;

               /* - - - Total Initialize (Init all settings AND reset stats) - - - */
               case PT+16:
                    //  If good temp probes on both Left and Right sides, will init as
                    //  a SplitVat fryer (incl SV products), else will init as a Full Vat.
                    do_sys_or_total_init_step( 'T' );       /*  'T' = Total init...  */
                    break;


               //   - - - - - - - - -  A f t e r   i n i t i a l i z e   - - - - - - - - -

               //  F / C ,   L a n g u a g e   S e l e c t
               case PT+17:
                    mfg_do_deg_f_c_select_step();
                    break;

               case PT+18:
                    mfg_do_language_select_step();
                    break;

               // C O M M  I N T E R F A C E
               case PT+19:
					     do_comm_intf();
					     put_ptr = &main_disp.digit[8];
  					     put_text( "SKIP..." );
						  break;

               case PT+20:
                    //  L o n W o r k s   o r   M M C   s t a t u s
                    //  Show operating info for LonWorks or MMC -- whichever is selected
                    //  (Note: this routines is ALREADY designed for horizontal navigation)
                    show_lonworks_info( );
                    break;


               //  Q u i c k   C o n f i g
               case PT+21:
                    //  SAME AS ABOVE: Convert navigation to Henny Penny "horizontal" style
                    if ( new_key == UP_ARROW_KEY )          new_key = LEFT_ARROW_KEY;
                    else if ( new_key == DOWN_ARROW_KEY )   new_key = RIGHT_ARROW_KEY;
                    else if ( new_key == LEFT_ARROW_KEY )   new_key = UP_ARROW_KEY;
                    else if ( new_key == RIGHT_ARROW_KEY )  new_key = DOWN_ARROW_KEY;

                    BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

                    do_quick_config_step();

                    if ( new_key == UP_ARROW_KEY )
                         {
                         prog_substep = THIS_STEP_DONE;
                         prog_travel_code = STEP_BACK;
                         new_key = 0;
                         }

                    else if ( new_key == DOWN_ARROW_KEY )
                         {
                         prog_substep = THIS_STEP_DONE;
                         prog_travel_code = STEP_FWD;
                         new_key = 0;
                         }
                    break;

#define FIRST_PT_STEP (PT+1)
#define LAST_PT_STEP (PT+21)

               default:
                    /* Invalid? Reset to "init" step */
                    prog_step = 0;
                    break;

               } /* end of switch */

          //  - - -  U n h a n d l e d   K e y s  - - -
          //  MFG MODE retains the traditional Henny Penny Left/Right arrow navigation.
          if ( new_key == LEFT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_BACK;
               }

          else if ( new_key == RIGHT_ARROW_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_FWD;
               }

          else if ( new_key != 0 )
               {
               do_bad_key_sound();
               }

          new_key = 0;


          // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
          //  This code watches for a signal that the current programming step is done.  When the current step
          //  IS done, this code examines the request in the "travel_code" variable, and decides what the next
          //  "prog_step" value must be in order to meet that request.
          if ( prog_substep == THIS_STEP_DONE )
               {
               //  Where do we go from here?
               if ( prog_travel_code == STEP_BACK )
                    {
                    //  STEP BACK...
                    //  Else back up to the previous step
                    if ( prog_step > FIRST_PT_STEP )
                         prog_step--;
                    else prog_step = LAST_PT_STEP;

                    prog_step_letter = 0;
                    }

               else {
                    //  STEP_FWD...
                    //  Advance to next step
                    if ( prog_step < LAST_PT_STEP )
                         prog_step++;
                    else prog_step = FIRST_PT_STEP;
                    //  Always start on "prog step letter" 0 (no letter) of new step
                    prog_step_letter = 0;
                    }

               //  Always reset substep to 0
               prog_substep = 0;
               }
          }
     else {
          //  Invalid???  Reset to 0
          prog_step = 0;
          }

     // ===========================  M F G   C O M M O N   C O D E . . .  ============================

     //  O u t p u t s   C o n t r o l ?
     //  We will always keep the outputs under MANUAL CONTROL while in Mfg Mode.
     //  If nobody above (i.e. the current Mfg Mode routine) has specifically taken over
     //  control of the outputs, then we will now take manual control and will keep the
     //  outputs turned off.
     if ( oc_heat_req_direct_io_ctrl == FALSE )
          {
          oc_heat_req_direct_io_ctrl = TRUE;
          BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_OUTPS );
          BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_OUTPS );
          }

     //  E x i t ?
     //  Normally, no exit from Mfg Mode -- Only way out is to power down and back up again.
     //  However, if user enters an invalid password right at the start, we will essentially
     //  cancel manufacturing mode by exiting here and then proceding with normal operation.
     if ( prog_step == EXIT_PROG_MODE )
          {
          //  Time to exit tech mode
          prog_mode_active = FALSE;
          start_song( general_exit_song );
          }

}    //  end of do_mfg_mode_user_io

/*  Release the defines we were using for case statements  */
#undef EA
#undef FT

char testbuf[ sizeof(filebuf)];
long wc;

uint8_t FileOpenError;

int result;
void TestUSBPort( void )
{
	//  I n i t ?
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		FileOpenError = 0;
		//  Advance past the "init" step
		prog_substep++;
	}

	if (prog_substep == 1)
	{
		if ( need_disp_update )
		{
			// Light up leds for USB Test choices (Power port, write/read file, remove USB stick).
			BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED+N3_BTN_LED );

			//  Display the ID message sequence in first 8 digits
			disp_prog_step_id( USB_test_msg, 8 );
		}
	}
	else if (prog_substep == 2) // Toggle USB power on/off.
	{
		toggleUSBPower();
	}
	else if (prog_substep == 3) // Write and verify file to/from USB. Delete file when done.
	{
		testUSBDrive();
	}
	else // Remove USB drive.
	{
		removeUSBStick();
	}


/*

	//  D i s p l a y s
	if ( need_disp_update )
	{




		//  Navigation button leds are handled by caller.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );
		BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED );

		//  Display the ID message sequence in first 8 digits
		disp_prog_step_id( USB_port_msg, 8 );

		// >>> Put file name once written???
		if (FileOpenError)
		{
			put_ptr = &main_disp.digit[8];
			put_text( "FO Error");
		}

		//  Display VBUS (USB power) status.

//		if (USBPowerStatus == 0) put_text( "OFF" );
//		else put_text( "ON" );

	}
*/


	//  K E Y   H A N D L E R
	//  Now see what new key (if any) was pressed.
	if ( new_key == 0 )
	{
		//  No new key pressed
	}
	else if (new_key == NUMBER_1_KEY)
	{
		prog_substep = 2;
		new_key = 0;
	}
	else if (new_key == NUMBER_2_KEY)
	{
		prog_substep = 3;
		testUSBStep = 0;
		new_key = 0;
	}
	else if (new_key == NUMBER_3_KEY)
	{
		prog_substep = 4;
		new_key = 0;
	}

}



/*-----------------------------------------------------------------------------------------------------------
 *  d o _ c o m m _ i n t f
 *
 *  This routine lets the user calibrate the indicated rtd temperature input.
 *----------------------------------------------------------------------------------------------------------- */

static void do_comm_intf(void )
{
     //  I n i t i a l i z e
     if ( prog_substep == 0 )
          {
          prog_id_msg_step = 0;
          prog_id_msg_tmr = 20;      //  brief "FT-24" display if split vat
          prog_substep = 1;
          }

     //  Brief intro display (only needed for split vat)
     if ( need_disp_update )
     {
        prog_id_msg_step = 1;

        //  Navigation button leds are handled by caller.
   	  BIT_CLEAR( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED );

   	  //  Display the ID message sequence in first 8 digits
   	  disp_prog_step_id( commInterface_msg, 8 );

   	  //  Display the language setting  (typ "1=ENGL", "2=FREN", etc.)
   	  put_ptr = &main_disp.digit[8];
   	  put_text( "SKIP,,,");
     }

     //  K E Y   H A N D L E R
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
     {
   	  //  No new key pressed
     }
}

/*  end of file  */


