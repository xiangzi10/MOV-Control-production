/* *********************************************************************** */
/*                                                                         */
/*                      S e t u p P r o g . c                              */
/*                                                                         */
/*  This file provides "Special Program" (configuration) mode.             */
/* *********************************************************************** */

#define  FILE_SetupProg_c



#include "MyDefs.h"
#include "FryrMode.h"

#include "SysParms.h"    /*  System settings  */

#include "Products.h"    /*  Product record definitions -- for total init  */

#include "Stats.h"       /*  user init count  */


#include "KeyInp.h"
#include "SpkrCtrl.h"
#include "OutpCtrl.h"    /*  We call the "update_heat_led" routine  */
#include "HeatCtrl.h"    /*  Need definitions for MIN, MAX limits on PC settings  */

#include "Put.h"
#include "Display_public.h"
#include "Display.h"
#include "Msgs.h"

#include "Misc.h"
#include "DataEntr.h"    /*  Data entry routines...  */
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "CookMode.h"

#include "Prog.h"        /*  "prog_mode_active" variable & definitions;  prog_step vars, etc.  */
#include "ProgMenu.h"    //  Push-and-hold to exit, etc.

#include "Filter.h"

#include "pw_Passwords.h"

#include "tk_TimeKeeper.h"

#include "Analog.h"

//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "Errors.h"

/*  E X T E R N A L   V A R I A B L E S  */



/*  E X T E R N A L   R O U T I N E S   */

extern void do_second_language_step( void );

extern void do_second_spkr_vol_step( void );

extern void do_quick_config_step( void );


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
extern const song_type  user_defined_tone_vol_sample_song[];
extern const song_type  medium_beep_song[];
extern const song_type  good_event_song[];

/*   T e x t   */
extern const char lcoded_12hr_text6[MAX_LCODE+1][7];
extern const char lcoded_24hr_text6[MAX_LCODE+1][7];

extern const char lcoded_mmddyy_text8[MAX_LCODE+1][9];
extern const char lcoded_ddmmyy_text8[MAX_LCODE+1][9];

extern const char lcoded_elec_text7[MAX_LCODE+1][8];
extern const char lcoded_gas_text3[MAX_LCODE+1][4];

extern const char lcoded_full_text6[MAX_LCODE+1][7];
extern const char lcoded_split_text8[MAX_LCODE+1][9];

extern const char lcoded_jib_text8[MAX_LCODE+1][9];
extern const char lcoded_bulk_text8[MAX_LCODE+1][9];

extern const char lcoded_yes_text4[MAX_LCODE+1][5];
extern const char lcoded_no_text4[MAX_LCODE+1][5];


/*   M e s s a g e s   */

extern const char setup_mode_intro_msg[];

extern const char setup_pwd_msg[];

extern const char setup_misc_24hr_clock_msg[];
extern const char setup_misc_ddmmyy_date_msg[];

extern const char setup_deg_f_c_msg[];
extern const char setup_language_msg[];
extern const char setup_world_zone_msg[];

extern const char setup_fryer_split_full_msg[];

extern const char setup_fryer_gas_elec_msg[];

// extern const char setup_fryer_bulk_jib_msg[];
extern const char setup_fryer_bulk_supply_msg[];
extern const char setup_fryer_bulk_dispose_msg[];

extern const char setup_global_filter_cycles_msg[];

extern const char sp_melt_cycle_option_msg[];

extern const char sp_polish_secs_msg[];

extern const char setup_complete_msg[];

extern const char yes_no_then_blanks_short_msg[];
extern const char canceled_msg[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */








/*   V A R I A B L E   D E C L A R A T I O N S    */





/* -------------------  " L o c a l "   V a r i a b l e s  -------------------- */
/* These variablesa are declared static to hide them from other routines,    */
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



// Need a byte value to reassemble and program bulk dispose bits from sys1.fryer_type.
// byte bulk_dispose_choice;




/* ============  P R O G   K E Y   &   L E D   A S S I G N M E N T S  ============== */

/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
 *  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
 *  the user might have more changes coming.  This avoids writing to eeprom for every single increment
 *  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
 *  we have saved an unnecessary write to our limited-write-cycles eeprom chip.  */
#define SP_SYS_SAVE_DELAY_16THS  (3*16)



#define SP_PROG_STEP_KEY_REPEAT  MEDIUM_KEY_REPEAT






/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( SetupProg_Code )

// #pragma function=banked



//---------------------------------------------------------------------------------------
//  d o _ s e t u p _ m o d e _ u s e r _ i o
//
//  This routine provides Setup and Configuration options when installing a brand new 
//  fryer (or a brand new replacement controls).  Actions performed in this version of
//  the Setup routine may be different from how things are handled in the Menu-activated
//  Setup routine.
//---------------------------------------------------------------------------------------

void do_setup_mode_user_io( void )
{
	uint8_t allAccessMode;		// Do we have access to ALL parameters? or just a subset?

	static uint8_t prev_language_code;
	static uint8_t prev_world_zone;
	static uint8_t prev_fryer_type;
	static uint8_t prev_deg_c_pref;
	static uint8_t need_serial_num_step;

	//  N O T E :  This routine is specifically designed for setting up a brand new
	//  fryer or a brand new replacement control.  Some settings will automatically
	//  initialize other settings.  For example, if language is set to something other
	//  than English, we might automatically set temperature units to Celsius, then
	//  off the user the change to manually change to Fahrenheit, if necessary.

	//  I n i t ?
	if ( prog_step == 0 )
	{
		//  If SetUp has never been completed, we'll set some default values here.
		//  NOTE: This only occurs when activating Setup mode on a new fryer or control.
		if ( sys2.misc_options & misc_NEED_TO_DO_SETUP )
		{
			uint8_t orig_fryer_type;

			orig_fryer_type = sys1.fryer_type;

			//  Auto-Detect Split vs Full, Bulk vs JIB.
			//  NOTE: We DO NOT currently auto-detect Gas vs Elec.

			//  If set for FULL vat and we see left tmp probe, switch to SPLIT vat
			if ( (rtd[LEFT_TMP].status < AINP_FAILED)
					&& !(sys1.fryer_type & ft_SPLIT_VAT) )
			{
				BIT_SET( sys1.fryer_type, ft_SPLIT_VAT );
				init_split_vat_settings();
				finish_sys2_edit_and_save( 0 );   // 0 ==> immediate save
				finish_sys3_edit_and_save( 0 );   // 0 ==> immediate save
				sys_record_vat_config_item_changed = TRUE;
			}
			//  Else if set for Split and we don't see left tmp probe, change to FULL vat
			else if ( (rtd[LEFT_TMP].status >= AINP_FAILED)
					&& (sys1.fryer_type & ft_SPLIT_VAT) )
			{
				BIT_CLEAR( sys1.fryer_type, ft_SPLIT_VAT );
				init_full_vat_settings();
				finish_sys2_edit_and_save( 0 );   // 0 ==> immediate save
				finish_sys3_edit_and_save( 0 );   // 0 ==> immediate save
				sys_record_vat_config_item_changed = TRUE;
			}

			//  If we changed anything, update the sys checkvalue and save
			if ( sys1.fryer_type != orig_fryer_type )
			{
				finish_sys1_edit_and_save( 0 );
				sys_record_vat_config_item_changed = TRUE;
			}
		}

		//  Also, we include the Fryer Serial Number programming only if the serial
		//  number has never been programmed yet (ie this is a replacement control)
		//  or if we are operating in advanced mode (hold Checkmark at pwr up)
		//  Serial num initialized to all '0's in EA mode.  See if still '0'.
		if (sys1.fryer_serial_num[0] == '0')
			need_serial_num_step = TRUE;
		else need_serial_num_step = FALSE;

		prog_step = 1;
		prog_substep = 0;
		prog_step_letter = 0;
	}


	//  A u t o - E x i t ?
	//  No auto-exit.  User can press power switch to exit, if necessary, back to OFF mode.

	// ALL ACCESS?
#ifdef  McDONALDS_MOV
	// McD breaks prod programming into two separate groups: Prod Prog (Level1) and Prod Comp (Level2).
	// But we have a hidden mode (hold Checkmark during turn on) that gives us all access in Level1.
	allAccessMode = prog_advanced_features_active;
#else
	// Others (non-McD) always get access to ALL parameters all within the same programming mode.
	allAccessMode = TRUE;
#endif


	//  N a v i g a t i o n   L E D ' s
	if ( need_disp_update && (prog_step >= 3) )
	{
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
	}


	//  Now call the user-io handler for the current step...
	switch ( prog_step )
	{

	//  - - -  I n t r o   M e s s a g e  - - -
#define INTRO_DISPLAY_STEP (1)
	case 1:
		do_prog_mode_intro( setup_mode_intro_msg );
		break;

#define PASSWORD_STEP (2)
	case 2:
		//  Need to init the password entry stuff?
		if ( prog_substep == 0 )
		{
			pw_pwd_entry_step = PWD_INIT;
			prog_substep = 1;
		}

		//  We'll allow the "X" key to cancel out
		if ( need_disp_update )
			BIT_SET( misc_leds, PROG_EXIT_LED );

		//  Set up parameters for Tech/Mfg Programming password
		pw_pwd_id_msg_ptr = &setup_pwd_msg[0];
		pw_pwd_target_ptr = &sys3.setup_password4[0];

		//  Call the password entry routine.
		pw_do_pwd_entry16( 4 );

		//  When password entry complete or terminated, pwd_entry_step = PWD_ACCEPTED,
		//  PWD_REJECTED, or PWD_TIMEOUT.  (Can test for " >= PWD_DONE" to catch any of these)
		if ( pw_pwd_entry_step >= PWD_DONE )
		{
			//  Either advance, or exit.
			prog_substep = THIS_STEP_DONE;
			if ( pw_pwd_entry_step == PWD_ACCEPTED )
				prog_travel_code = STEP_FWD;
			else prog_travel_code = EXIT_THIS_MODE;   //  Else Rejected or Time-out...
		}
		else if ( new_key == RIGHT_X_KEY )
		{
			//  "X" key ==> immediate toggle back to OFF/OFF mode
			prog_step = EXIT_PROG_MODE;
		}

		//  Don't allow step fwd, back, etc. to be handled below
		new_key = 0;

		break;

#define FIRST_SETUP_STEP (3)
		//  - - -  L a n g u a g e  - - -
	case 3:
		if ( prog_substep == 0 )
			prev_language_code = sys3.language_code;

		prog_sys_list_var( &sys3.language_code, LIST_LANGUAGES,
				default_language_code, MAX_LCODE, setup_language_msg );

		//  If user changes languages, rename all products to new language
		if ( sys3.language_code != prev_language_code )
		{
			sys_record_vat_config_item_changed = TRUE;
			set_all_prods_lcoded_name_and_abbrev_and_save();
			prev_language_code = sys3.language_code;

			//  If this is INITIAL SETUP, and new primary language != English,
			//   then we'll default the *secondary* language to English...
			if ( sys2.misc_options & misc_NEED_TO_DO_SETUP )
			{
				if ( sys3.language_code != LCODE_ENGLISH )
				{
					sys3.second_language_code = LCODE_ENGLISH;
					finish_sys3_edit_and_save( 3*16 );   //  3 sec save delay
				}
			}

		}
		break;

#define ZONE_STEP (4)
	case 4:
		// >>> NOTE: FOR NOW, I AM MAKING THE ZONE STEP ALWAYS APPEAR
		//     (Official McD spec DOES NOT include this setting)
		//     I am concerned that without making this available to the user,
		//     that they may end up getting the wrong setpoints with no
		//     obvious reason why, and no obvious way to fix the problem.
		if ( prog_substep == 0 )
		{
			prev_world_zone = sys3.world_zone;
		}

		prog_sys_list_var( &sys3.world_zone, LIST_WORLD_ZONES,
				wz_US, wz_MAX_VALUE, setup_world_zone_msg );

		//  If user changes zone, re-init all products (US vs Non-USA setpts)
		if ( sys3.world_zone != prev_world_zone )
		{
			sys_record_vat_config_item_changed = TRUE;

			//  Automatically set �F/C, 12/24-hr clock, MM-DD-YY or DD-MM-YY, etc.
			if ( sys3.world_zone == wz_US )
				sys_set_USA_defaults_and_save();
			// Handles Europe and other zones.
			else sys_set_NON_USA_defaults_and_save();

			//  Have separate setpoints for various zones Gas and Elec.
			//  This routine only re-inits prods that have default settings to install.
			init_only_default_prods_and_save();

			prev_world_zone = sys3.world_zone;
		}

		break;

	case 5:
		if ( prog_substep == 0 )
			prev_deg_c_pref = sys3.deg_c_pref;

		//  Select Fahrenheit (0) or Celsius (1)
		prog_sys_list_var( &sys3.deg_c_pref, LIST_F_C,
				default_deg_c_pref, 1, setup_deg_f_c_msg );

		if ( sys3.deg_c_pref != prev_deg_c_pref )
		{
			sys_record_vat_config_item_changed = TRUE;
			prev_deg_c_pref = sys3.deg_c_pref;
		}
		break;


		//  - - -  T i m e   F o r m a t ,   T i m e  - - -
		//  The clock is always managed internally as a 24-hour clock (0:00..23:59 hours)
		//  but the user has the option of displaying (and programming) in AM/PM or in 24-hour mode.
	case 6:
		prog_sys_misc_option_opt0_or_opt1( misc_24HR_CLOCK,
				&lcoded_12hr_text6[language_code][0],
				&lcoded_24hr_text6[language_code][0],
				setup_misc_24hr_clock_msg );
		break;

	case 7:
		if ( sys2.misc_options & misc_24HR_CLOCK )
			tk_prog_tod_24hr_time_value();
		else tk_prog_tod_am_pm_time_value();
		break;

		//  - - -  D a t e   F o r m a t ,   D a t e  - - -
		//  US uses MM-DD-YY format.  Rest of the world uses DD-MM-YY
	case 8:
		//  If set for English, we'll do "US" or "International" as defined by McD spec
		if ( language_code == LCODE_ENGLISH )
			prog_sys_misc_option_opt0_or_opt1( misc_DDMMYY_DATE, "US", "INTERNTL",
					setup_misc_ddmmyy_date_msg );
		//  Else for everybody else we'll offer "MM-DD-YY" or "DD-MM-YY" options
		//  (with those options encoded into language specific abbreviations)
		else prog_sys_misc_option_opt0_or_opt1( misc_DDMMYY_DATE,
				&lcoded_mmddyy_text8[language_code][0],
				&lcoded_ddmmyy_text8[language_code][0],
				setup_misc_ddmmyy_date_msg );
		break;

	case 9:
		tk_prog_tod_date_value();     //  Month-Day-Year (MM-DD-YY or DD-MM-YY)
		break;


		//  E l e c t r i c / G a s
	case 10:
		if ( prog_substep == 0 )
		{
			prev_fryer_type = sys1.fryer_type;	// prog_sys_fryer_type will incr substate.
		}

		//  Select Gas or Elec
		prog_sys_fryer_type_bit_opt0_or_opt1( ft_GAS,
				&lcoded_elec_text7[language_code][0],
				&lcoded_gas_text3[language_code][0],
				setup_fryer_gas_elec_msg );

		//  If we actually changed from one type to the other,
		//  we need to re-init the sys and product settings...
		if ( sys1.fryer_type != prev_fryer_type )
		{
			//  Inform LonWorks that we've made a change
			sys_record_vat_config_item_changed = TRUE;

			//  Heat Ctrl settings, etc., different for gas vs elec
			if ( sys1.fryer_type & ft_GAS )
				init_gas_fryer_settings();
			else init_elec_fryer_settings();

			finish_sys2_edit_and_save( 3*16 );
			finish_sys3_edit_and_save( 3*16 );

			//  Have separate setpoints for Gas and Elec.  This routine
			//  only re-inits prods that have default settings to install.
			init_only_default_prods_and_save();
			prev_fryer_type = sys1.fryer_type;
		}
		break;

		//  S p l i t / F u l l
	case 11:
		if ( prog_substep == 0 )
		{
			prev_fryer_type = sys1.fryer_type;	// prog_sys_fryer_type will incr substep.
		}

		//  Select Split Vat of Full  (SPLIT VAT? YES/NO)
		prog_sys_fryer_type_bit_opt0_or_opt1( ft_SPLIT_VAT,
				&lcoded_full_text6[language_code][0],
				&lcoded_split_text8[language_code][0],
				setup_fryer_split_full_msg );

		//  Should we call "init split" or "init full" here if changed?
		if ( sys1.fryer_type != prev_fryer_type )
		{
			//  Inform LonWorks that we've made a change
			sys_record_vat_config_item_changed = TRUE;

			//  These routines set the proper drain, wash, rinse, fill times, etc.
			if ( sys1.fryer_type & ft_SPLIT_VAT )
				init_split_vat_settings();
			else init_full_vat_settings();

			finish_sys2_edit_and_save( 3*16 );
			finish_sys3_edit_and_save( 3*16 );

			prev_fryer_type = sys1.fryer_type;
		}

		break;


		//   ^ ^ ^ ^  Items above this line are STD McDONALD'S SPEC items (except Zone)
		//  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
		//   v v v v  Below this line are Henny Penny items.
		//  But... we'll do Ctrl Posn & DST even for McD versions of software.

		//  C o n t r o l   I D   P o s i t i o n
		//  The control id position must be manually configured here because there is
		//  no AIF board (on the MOV) to automatically set the value.
	case 12:
		// The legitimate control values of 1-4 will communicate with LONWorks.
		// The value of 5 is used as a default value out of EA initialization.
		// Better to set default to a non communicating port then say a common
		// value of 1 and then have conflicts if a couple controls have the same value.
		// The user would then need to set the ctrl posn to a valid value either
		// here or the line could do the same in MFG mode.
		// If set to 5 the control will not communicate with LONWorks.
		prog_sys_ctrl_position_id();
		break;

		//  D a y l i g h t   S a v i n g s   A d j u s t
		//  Select what Automatic DST adjust function is used (or auto adj turned off...)
	case 13:
		tk_prog_sys_auto_dst_adj();
		break;

#define MCD_LAST_STEP (13)

		//  S e r i a l   N u m b e r
		//  We will have the user enter the fryer serial number ONLY if the serial
		//  number still has a '0' at the start (default init value is all 0's).
		//  This should already be taken care of in Mfg Mode Fryer Test, so this
		//  Serial Number step should really show up only on replacement controls.
		//  BUT... we decide on entry to this routine whether or not we are going
		//  to include the Serial Number step, so if user enters a new one and
		//  circles around, it doesn't disappear the second time through, etc...
#define SERIAL_NUM_STEP 14
	case 14:
		prog_fryer_serial_num();
		break;

#define MCD_WITH_SER_NUM_LAST_STEP (14)

	// These items offered to all Non-McD builds, or McD if you held in Checkmark button at power on:
	case 15:				// MELT MODE SELECT
		prog_sys_list_var( &sys2.melt_cycle_option, LIST_MELT_OPTIONS,
				default_melt_cycle_option, MCO_MAX_VALUE, sp_melt_cycle_option_msg );
		break;

	case 16:				// POLISH TIME
		prog_sys_time_xx_xx_var( &sys3.polish_secs, MIN_POLISH_TIME, MAX_POLISH_TIME,
				default_polish_secs, sp_polish_secs_msg );

		if ( de_data_entry_step != de_REJECTING )
		{
			put_ptr = &main_disp.digit[13];
			put_text( "MSS" );
			BIT_SET( main_disp.dec_pts, DIG13_COLON );
		}
		break;

	case 17:				// QUICK CONFIG
		do_quick_config_step();
		break;

#define ALL_ACCESS_LAST_STEP (17)

	// SETUP COMPLETE (Exit): show "SETUP COMPLETE", then drop back to OFF/OFF mode.
	// On a brand new fryer, Setup Mode is activated automatically at first power up.
	// In this case, go one time through Setup Mode then exit automatically.
#define SETUP_COMPLETE_STEP (18)
	case 18:
		//  Need to init this step?
		if ( prog_substep == 0 )
		{
			reset_all_msg_disp();
			prog_substep = 1;
			prog_tmr = 4;						// Short delay before beep sounds.
		}

		// Display the "Setup Complete" message.
		if ( need_disp_update )
		{
			if ( (prog_substep == 1) && (prog_tmr == 0) )
			{
				start_song( medium_beep_song );
				prog_substep = 2;
			}

			disp_msg( setup_complete_msg, &main_disp.digit[0], 16 );
			if ( msg_is_done() )
			{
				//  User has completed setup.  Clear the "need to do setup" bit.
				BIT_CLEAR( sys2.misc_options, misc_NEED_TO_DO_SETUP );
				finish_sys2_edit_and_save( 0 );

				// Reset errors.  If this control had "need to do setup" bit set, it must be new control
				// or just reflashed, etc.  Error displays are suppressed until we complete Setup Mode
				// the first time.  Reset errors now in order to kill latched E-41's, etc., that might
				// be due to reflash.
				tot_reset_err_checking_sys();

				// All Done -- Exit from Setup Mode now.
				prog_substep = THIS_STEP_DONE;
				prog_travel_code = EXIT_THIS_MODE;
			}
		}
		//  Ignore/Discard any keys pressed during this message
		new_key = 0;
		break;

	default:
		//  Else if not "EXIT" code, step is Invalid!
		if ( prog_step != EXIT_PROG_MODE )
			prog_step = 0;
		break;

	} /* end of switch */



	//  - - -  U n h a n d l e d   K e y s  - - -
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



	// -----  DISPATCHER: CURRENT STEP DONE? -----
	// This code watches for a signal that the current programming step is done.  When the current
	// step IS done, this code examines the request in the "travel_code" variable (Step Fwd, Step Back)
	// and decides what the next "prog_step" value must be in order to meet that request.
	//
	// We basically have three possible loops:
	// 	1. McD Builds: Loop through only the original, core McD parameters.
	//		2. McD, bad ser num: Loop through original McD parameters plus serial number.
	//		3. Non-McD builds: Loop through ALL parameters (i.e. "All Access mode").
	if ( prog_substep == THIS_STEP_DONE )
	{
		uint8_t	lastStep;

		// Which step is the last step we should be doing?
		if (allAccessMode)					// Non-McD builds always get "All Access": all steps.
		{
			lastStep = ALL_ACCESS_LAST_STEP;
		}
		else if (need_serial_num_step)	// McD builds w/invalid Ser Num also offer Ser Num.
		{
			lastStep = MCD_WITH_SER_NUM_LAST_STEP;
		}
		else										// McD build w/valid Ser Num just does core McD settings.
		{
			lastStep = MCD_LAST_STEP;
		}

		// EXIT / STEP BACK / STEP FWD: Where do we go from here?
		if (prog_travel_code == EXIT_THIS_MODE)
		{
			// ALL DONE -- Exit from this programming mode.
			prog_step = EXIT_PROG_MODE;
		}
		else if (prog_travel_code == STEP_BACK)
		{
			// STEP BACK:
			// If *past* first step, simply step back to previous prog_step.
			if (prog_step > FIRST_SETUP_STEP)
			{
				prog_step--;
			}
			// Else we are *on* the first step:
			// If INSTALL Setup: DON'T allow circle around to the end.  Force step fwd through all steps.
			else if (sys2.misc_options & misc_NEED_TO_DO_SETUP)
			{
				do_bad_key_sound();
			}
			// Else circle around to the "last" step.  "Last Step" depends on McD-only, All Access, etc.
			else
			{
				prog_step = lastStep;
			}
		}
		else
		{
			// STEP FORWARD:
			if (prog_step == INTRO_DISPLAY_STEP)
			{
				// Just finished the "Intro" display.  If not activated from menu, need to do password
				// entry.  (ie for "initial install" setup mode that is activated by power on button)
				if (prog_menu_depth == 0)
				{
					prog_step = PASSWORD_STEP;		// do password entry step (auto-activated by power switch)
				}
				else
				{
					prog_step = FIRST_SETUP_STEP;	// else go right to 1st setup item (Prog Menu did password)
				}
			}
			else
			{
				if (prog_step == lastStep)
				{
					// Normally, for menu-activated Setup mode, we circle around from last step back to
					// first step.  If this is initial set-up mode, auto-activated by first power up,
					// we have special handling for a "one time through and then we exit" functionality.

					// "Need to do setup" flag set by factory init.  Clear it once we've been through all.
					if (sys2.misc_options & misc_NEED_TO_DO_SETUP)
					{
						//  User has completed setup: went all the way through.  Clear "need to do setup" bit.
						sys2.misc_options &= ~misc_NEED_TO_DO_SETUP;
						finish_sys2_edit_and_save( 0 );

						// Re-init error system.  Errors are postponed while "Need to do Setup" is true.
						// Maybe setup mode has given us more info about what errors should be ignored?
						// For example, no left probe, user just set us as a Full Vat: no left probe errors.
						tot_reset_err_checking_sys();

						if (prog_menu_depth == 0)				// If auto-activation at first power on...
						{
							prog_step = SETUP_COMPLETE_STEP;	// ...one time through, then exit.
						}
						else
						{												// Else user or tech manually activated Setup Mode:
							prog_step = FIRST_SETUP_STEP;		// circle around from last step to first.
						}
					}
					// Else NOT initial setup mode: always circle around from last step to first step.
					else
					{
						prog_step = FIRST_SETUP_STEP;			// Else circle around from last step to first.
					}
				}
				else
				{
					prog_step++;					// Else not on "last" step: simple advance to the next step.
				}
			}
		}

		//  In all cases -- FWD, BACK, changed step or just letter, we reset to substep 0.
		prog_substep = 0;

	}

	//  H e a t   L E D
	//  For all normal operating modes -- including menu activations --  we'll update the HEAT_ON_LED
	if (need_disp_update)
	{
		upd_outps_leds();
	}

	// --------------  E x i t   P r o g   M o d e ?  ----------------
	//  If prog_step == EXIT_PROG_MODE, its time to deactivate
	//  Setup mode, due to auto-exit, or via user request.
	if ( prog_step == EXIT_PROG_MODE )
	{
		if ( prog_menu_depth > 0 )
		{
			//  Got here via menu...
			return_to_previous_prog_mode();
			start_song( menu_exit_song );
		}
		else {
			//  Got here directly by pwr on/off button & "need to do setup"
			prog_mode_active = 0;
			start_song( general_exit_song );
		}

		//  Also -- make sure we de-activate the "press and hold PROG to Exit" stuff.
		//  If user pressed PROG before pressing INFO -- but then exited via INFO+PROG --
		//  then we need to cancel the "p&h to exit" function right now...
		prog_p_h_code = 0;
	}


}    // end of do_sp_prog_mode_user_io




/*  end of file  */


