/* *********************************************************************** */
/*                                                                         */
/*                                M a i n . C                              */
/*                                                                         */
/*  This is the MAIN module of the project.  This module includes the      */
/*  code that calls the power-up initialize routines, as well as the       */
/*  iterative main loop that runs the entire system.                       */
/* *********************************************************************** */

#define  FILE_Main_C

#include "MyDefs.h"

#include "Display_public.h"
#include "GPTimer2_public.h"
#include "GPTimer3_public.h"
#include "GPTimer5_public.h"
#include "mbModbusCom_public.h"
#include "Rs232_public.h"
#include "Watchdog_public.h"

#include "ActivityLog.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "Analog.h"
#include "CookMode.h"
#include "dataLog.h"
#include "DcProg.h"      //  Data Comm programming mode
#include "DefXxxxx.h"
#include "DigInp.h"
#include "Display.h"
#include "eeFileIo.h"
#include "Errors.h"
#include "Filter.h"
#include "FryrMode.h"
#include "HCProg.h"      //  Heat Control programming routine
#include "HeatCtrl.h"
#include "HPInfoMode.h" //  Info mode -- user accessible mode for error logs, etc.
#include "SetPoints.h"	// initSetPointMgr()
#include "KeyInp.h"
#include "LegacyMain.h"
#include "LovBoard.h"
#include "mbModbusPacketContent.h"
#include "McDInfoMode.h"    //  McDonald's Info mode
#include "Misc.h"
#include "Msgs.h"
#include "om_OilMgmt.h"
#include "OutpCtrl.h"
#include "ProdProg.h"    //  Product Programming routines
#include "Products.h"
#include "Prog.h"        /*  "prog_mode_active" flag and definitions...  */
#include "ProgMenu.h"    //  Programming mode entry
#include "PuIntro.h"     /*  Power-up Introduction mode  */
#include "Put.h"
#include "PwrOnOff.h"    /*  Fryer in Power On or OFF mode?  */
#include "repReport.h"
#include "SetupProg.h"
#include "SpkrCtrl.h"
#include "SpProg.h"      //  Special Programming mode
#include "Stats.h"
#include "SysParms.h"
#include "TechMfg.h"     //  Tech mode, Mfg mode
#include "StatMode.h"    //  Statistics reporting mode
#include "sv_SplitVatUserIo.h"    //  Normal user-io routines (ie not error, not programming)
#include "tk_TimeKeeper.h"
#include "usbReflashMode.h"
#include "bbBitBangUart.h"
#include "mvcMovCom.h"

extern uint8_t leftPromptUserPolish;
extern uint8_t rightPromptUserPolish;

extern const char controller_id_text8[9];


/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

/*   S o n g s    */
extern const song_type  good_entry_song[];
extern const song_type  long_beep_song[];
extern const song_type  cancel_song[];

extern const song_type  pwr_up_intro_song[];
extern const song_type  turn_off_song[];

/*   T e x t   */

/*   M e s s a g e s   */
extern const char posn_failed_home_ok_warning_msg[];


// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */





//  p w r _ u p _ d e l a y ,   t m r 
//  This flag and timer keep the outputs off, etc., during the first few seconds after power up,
//  giving the controller time to analyze current error status, whether we are resuming a cook
//  cycle through a power down, etc.  This timer is set to PWR_UP_DELAY_16THS before the Main loop
//  begins executing.  The normal output control routines will not be called until this
//  power up delay expires.

uint8_t  pwr_up_delay_tmr_16hz;       //  16 Hz countdown, stops a 0.  Used once at power up
#define PWR_UP_DELAY_16THS  (4*16)

uint8_t  pwr_up_delay;                //  TRUE ==>  Just now powering up -- hold off doing any
                                   //   output control until we've had time to evaluate things.
                                   //  FALSE ==>  Delay expired -- proceed with normal operation


//  Here is a little line of code that will put my kid's names inside fryers that will be shipped
//  all over the world.  Maybe another programmer will find this someday and delete it.  Or maybe
//  they'll add to it.  Hopefully these 20 bytes won't cause us to run out of memory anywhere...
//  Hi Chris, Beth, and Matt!  Daddy was thinking about you! (tal 2000.12.05)
const char graffiti[] = "Judy Hollie Jenna:-)";


//  m a i n _ l o o p _ c n t 
//  "main_loop_cnt" is incremented every pass through the main loop.  The main purpose of this variable
//  is simply to track the number of times we make it through the main loop in a given amount of time, 
//  as an indication of how heavily loaded our execution resources are.
uint16_t main_loop_cnt;           //  Incr by main loop; reset each second by timer interrupt
uint16_t main_loops_per_sec;      //  Updated by timer interrupt routine once each second

  
uint8_t	bothVatsAreOff;
uint8_t	prevBothVatsAreOff;

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */


void	prompt_user_polish(uint8_t	lr_side );
void blink_yes_no_btn_leds( vat_data_type *this_vat );

extern const char	 	menu_item_usr_polish_msg[];
extern  		 uint8_t	gSDCardEjected;


//-----------------------------------------------------------------------------------------------------------
//  c h e c k _ p w r _ u p _ a c t i v a t i o n s 
//
//  This routine handles special modes activated by holding keys in at power up.  Some activations may
//  end up canceling the normal "pwr up intro display", so the pwr_up_intro_code should be initialized 
//  *before* this routine is called.  
//
//  For example, if we hold UP or DOWN in at power up, we cancel the normal five-beep startup and display
//  and instead we activate Mfg Mode (or at least the password entry step for Mfg Mode).  In this case,
//  this routine will cancel pwr_up_intro_code by setting it to 0.
//
//  Other activations -- like selecting one or two baskets -- leave the pwr up intro code unchanged.
//-----------------------------------------------------------------------------------------------------------
void check_pwr_up_activations( void )
{
   uint8_t  temp_byte;

/* >>> DEBUG, cjv.
 	prog_mode_active = DATA_COM_PROG_MODE;
 	prog_step = 0;
 	pwr_up_intro_code = 0;
	prog_menu_depth = 1;
	prog_menu_stack[0].prog_mode = 12;
	prog_menu_stack[0].prog_step = 5;
	right_vat.virtual_on_off_switch = 1;
// >>> DEBUG, cjv. */
		
	//  M f g   M o d e ?
	//  If the appropriate buttons are held at power up, go right to mfg mode...
	//  NOTE: Mfg mode is activated if UP or DOWN is held in at power up (or BOTH)
	if ( key_is_pressed(UP_ARROW_KEY) || key_is_pressed(DOWN_ARROW_KEY) )
		 {
		 //  Activate Mfg Test Mode
		 prog_mode_active = MFG_MODE;
		 prog_step = 0;           //  Mfg mode uses "prog" step vars

		 //  Deactivate Pwr-Up Intro mode
		 pwr_up_intro_code = 0;

		 new_key = 0;
		 }

	//  A d v a n c e d   P r o g   F e a t u r e s ?
	//  If either checkmark button held in, enable "all access" (advanced features) mode.
	//  Prod Prog will allow access to ALL prod parms in the same programming mode.
	//  Fryer Setup will allow access to Zone setting and S/N setting.
	else if ( key_is_pressed(LEFT_TMR1_KEY) || key_is_pressed(RIGHT_TMR1_KEY) )
		 prog_advanced_features_active = TRUE;
		 

	//  Discard any keys in the key buffer...
	temp_byte = get_key();  temp_byte = get_key();  temp_byte = get_key();
	temp_byte = temp_byte;
}


/*********************************************************************************
* 
*                                M   A   I   N 
*
**********************************************************************************/

void legacyMain( void )
{
	//  Advanced Programming Features disabled at each hard power up.
	//  Can be enabled by holding either Checkmark button in at hard pwr up
	//  or at vat power up.
	prog_advanced_features_active = FALSE;
	
	//  Sys and Prod settings are NOT yet available.  We will need to do checksum
	//  calculations to see if what is in RAM is good.  If bad, we'll need to
	//  read from EEPROM.  If EEPROM bad we'll need to auto-init.  These flags
	//  will be set TRUE once we have good sys and prod settings available in RAM.
	sys_settings_available = FALSE;
	prod_settings_available = FALSE;
	
	//  Make sure programming modes, prog menu system, etc., start out inactive. 
	//  Do this right away, because some "init" routines might check to see what
	//  program mode we are in and may behave differently if we still (briefly)
	//  have a left-over prog_mode_active == MFG, for example, when we lost pwr.
	prog_mode_active = FALSE;
	prog_p_h_code = 0;       //  No "press-and-hold PROG button" operation in progress 
	
	//  H a r d   P w r   U p
	//  On HARD power ups, we'll do the full pwr up display sequence.
	//  (Soft power ups are just display modes -- don't actually reset the micro)
	pwr_up_intro_code = 1;
	//  Use Primary Language: always reset to primary language on a HARD power up
	use_second_language = FALSE;
	//  Same thing for Speaker Volume: always reset to primary volume on HARD power up
	use_second_spkr_vol = FALSE;
	//  For now, on hard power up, start with both sides OFF
	left_vat.virtual_on_off_switch = 0;
	left_vat.fryer_on_off_mode = fm_FRYER_OFF;
	right_vat.virtual_on_off_switch = 0;
	right_vat.fryer_on_off_mode = fm_FRYER_OFF;
	
	//  P w r   U p   D e l a y
	//  We always have an initial "settling time" delay at power up before we turn any outputs on.
	//  This gives us time for analog inputs to stabilize, so we can evaluate whether or not to
	//  resume a cook cycle through power down, etc.
	pwr_up_delay = TRUE;
	pwr_up_delay_tmr_16hz = PWR_UP_DELAY_16THS;

	//  For now, assume we have the "new" decal layout.  We'll decide for sure once we get to
	//  the main loop, but we need this in place to check for "Up or Down held at pwr up ==> Mfg".
	up_arrow_keycode = TMP_KEY;
	down_arrow_keycode = INFO_KEY;
	
	//  Now continue normal start up and initialization
	// init_ports_and_registers();   /*  data directions, initial values, etc  */
	
	//  -------------  p u _ i n i t 0   r o u t i n e s  --------------
	//  These routines are executed before interrupts have been enabled.
	
	wdogReloadWatchdogTimer();		//  Just to be safe, reset the watchdog.
	
	//  ASAP: Get time-of-day vars from RTC.
	tk_pu_init0_tod_and_timekeeper(); 
	
	//  Call ASAP after TimeKeeper -- to reset alog_wr_cache, if necessary, before
	//  routines below start logging.  This also logs "power lost" (from prev time running)
	//  and "power resume" if this is a hard pwr up.
	al_pu_init0_activity_log();      
	
	//  S t a t s
	//  Initialize the statistics monitoring and recording system.  Do this early in 
	//  power-up so we can tally "ram fades", etc, that are detected by "init cook", 
	//  "init prod mgr", etc.
	//
	//  This init rtn validates the ram-based stats record to see if it is still good
	//  (capacitor backup on RAM) or if it needs to be fetched from eeprom.  (If it is
	//  NOT good and needs to be fetched from eeprom, a flag is set to "need to fetch",
	//  and the records will be read from eeprom when the main loop begins executing.
	//  During this time, however, we can still accumulate run-time statistics.)
	//
	//  This routine also validates or resets the "run-time" stats accumulators, as
	//  appropriate.
	st_pu_init0_stats_manager();
	
	wdogReloadWatchdogTimer();			 //  Just to be safe, reset the watchdog.
	
	pu_init0_outp_ctrl_sys();     /*  Initialize output-ctrl related items (incl heat ctrl, etc)  */
	
// >>> All comm, memory card, 232, etc. removed for now.  cjv.

	//  These Pwr Up inits just reset state machines, cnts, etc.
	//  They *DO NOT* actually activate any communications systems.
	// pu_init0_comm();
	// mb_pu_init0_modbus_interface();
	// mc_pu_init0_memory_card_interface();  >>> Removed for now will be replaced with usb.  cjv.
	// rs_pu_init0_rs232_interface();

	rs232PowerUpInit();
	dlDataLogPowerUpInit();
	
	mbModbusPowerUpInit();
	mbInitModbusPacketProcessing();

	// rlh
	bbPwrUpInit0BitBangUarts();
	mvcPwrUpInit0MovCom();
	//pu_init0_aif_comm();  		// Commented out in the MOV HC11 code...

	// end rlh

	pu_init0_oil_mgmt_sys();
	
	pu_init0_spkr_sys();           /*  Initialize the speaker system  */
	
	pu_init0_key_input_sys();
	
	pu_init0_analog_sys();
	
	pu_init0_digital_inp_sys();
	
	pu_init0_pwr_on_off_mode_ctrl();
	
	pu_init0_msg_sys();
	
	pu_init0_err_checking_sys();
	
	pu_init0_disp_sys();           /*  Clear everything out, do first buffer update, reset overrun checks.  */
                              
	//  ----------------------- P U _ I N I T 1 ---------------------
	//  Ready to go -- Enable timer interrupts. (this enables display
	//  updates, key scans, eeprom access, a-to-d readings, etc.)
	
	//  16 Hz interrupt mainly timers, signal flags, etc.
	TIM5_Enable16HzTimerInterrupts();
	
	//  300 Hz timer interrupt updates displays, updates outputs, etc.
	TIM3_Enable300HzTimerInterrupts();

   wdogReloadWatchdogTimer();			 //  Just to be safe, reset the watchdog.

	//  -------------  p u _ i n i t 1   r o u t i n e s  --------------
	//  These routines are executed after interrupts have been enabled, 
	//  but before we know if the RAM sys and prod records are good.
	
	al_pu_init1_activity_log();  // (Must be after interrupts enabled so EEPROM is available
	
	
	//  Kill a little bit of time here (minimum of 25 key scans) to make sure that keys already 
	//  held in at pwr up will be debounced and recognized before beginning the main loop code. 
	//  ALSO:  this delay is half s second to give us a little more time between the point 
	//  were we come out of reset (ie 4.75 volts?) and the time we turn on all the displays
	//  and create a huge step change in the loading of the 5 volt power supply.
     
	wdogReloadWatchdogTimer();
	  
	key_scan_cnt = 0;
	while ( key_scan_cnt < 25 )   //  Key scans performed at 50 Hz.
	{
		 	new_key = get_key();     //  Discard key presses
	  	KeyBeepSeq = 0;        //  (keep the key beep off...)
	}
	new_key = 0;
     
	wdogReloadWatchdogTimer();	
	  
	//  Interrupts running ==> Displays are running.  Put something up in the displays
	//  so we can see how long the "loading" steps take (below).  If variables in RAM
	//  are still good, shouldn't take hardly any time at all. (On brand new board,
	//  first power up, Load Sys / Load Prods may take about 3 to 4 seconds.)   
	memset( &main_disp.digit[0], '8', 16 ); 
	misc_leds = 0xFFFF;
	number_btn_leds = 0xFFFF;
	
	UpdateDisplayDriverBuffers(&main_disp, TranslateLeds(number_btn_leds, misc_leds), TranslateMoreLeds(misc_leds));
     
	//  **NOTE**  When completely initializing both SYS and PRODS for a new board, the
	//  "load sys" and "load prods" routines below can take about 3 seconds to execute.
	//  (If eeprom uninitialized, we try to read each item 3 times before auto-init)
	
	//  L o a d   S y s t e m   S e t t i n g s :
	//  Call the routine that examines the current system settings and determines if we need to 
	//  read from EEPROM again, or auto-initialize, etc.  The routine we are calling here will
	//  busy-wait on the 300 hz ISR eeprom routines if we need to read settings from eeprom. 
	//  This routine *will* take care of keeping the watchdog timers satisfied!
	pu_init1_load_sys_settings();    //  Might take a while to read settings from eeprom.
	
	// Once sys settings are read in, then update aif info to match the sys setting for some variables.
	// For instance if the rotary valve was previously detected, assume it is still present.  If it is 
	// no longer present the messages from the AIF will update the aif info and the status will change.

	//  L o a d   P r o d u c t   S e t t i n g s :
	//  Validate all the product settings in RAM.  Init the "Dummy" product settings.
	//  For invalid products, read from eeprom.  If eeprom copy invalid, init to default.
	pu_init1_load_prod_settings();
     

	//  -------------  p u _ i n i t 2   r o u t i n e s  --------------
	//  These routines are executed after interrupts have been enabled, 
	//  and after we have validated/restored/initialized Sys and Prod data.
	
	// If McDonalds_MOV, disable the User Polish menu!  Also disable "skip skim" feature.
#ifdef McDONALDS_MOV
	if ( (sys2.misc_options & misc_USER_POLISH_ENABLED) || (sys2.misc_options & misc_OK_TO_SKIP_SKIM) )
	{
		sys2.misc_options &= ~misc_USER_POLISH_ENABLED;
		sys2.misc_options &= ~misc_OK_TO_SKIP_SKIM;
		finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc
	}
#endif
	
    // Versions before 1.21 did not have a programmable deep clean temp.
	// sys2.deep_clean_setpt_tmp_f was allocated from “spare” bytes previously initialized to 0.
    if ( sys2.deep_clean_setpt_tmp_f == 0 )
    {
    	sys2.deep_clean_setpt_tmp_f = default_deep_clean_setpt_tmp_f;
        finish_sys2_edit_and_save(PROG_SYS_SAVE_DELAY_16THS);   //  new checkvalue
    }


	//  M i s c .   V a t   C o n f i g u r a t i o n
	//  Make sure the cook temp setpts and timer modes are copied from
	//  sys record into the working data structures.
	left_vat.cook_tmp_setpt_f = sys3.left_vat_cook_tmp_setpt_f;
	right_vat.cook_tmp_setpt_f = sys3.right_vat_cook_tmp_setpt_f;
	
	left_side.tmr_mode = sys3.left_side_tmr_mode;
	right_side.tmr_mode = sys3.right_side_tmr_mode;
	
	left_side.dedicated_prod_btn_num = sys3.left_side_dedicated_prod_btn_num;
	right_side.dedicated_prod_btn_num = sys3.right_side_dedicated_prod_btn_num;
	
	
	//  I n i t   f r y e r   m o d e 
	//  Validate fryer mode variables.  If invalid, initialize as needed.
	//  Otherwise, try to retain previous mode -- we might resume it.
	pu_init2_fryer_mode_ctrl();    //  Takes care of both vats
	
	
	//  Init filter stuff.  Reset schedule monitor index if new day, etc.
	fl_pu_init2_filter_sys();


	//  F a s t   T m p   U p d a t e
	//  Force a quick update of the two main tmp inputs using the unfiltered a-to-d
	//  inputs.  This gets us to the current temperature values right now, instead
	//  of having to wait 1.5 seconds or so for the temperature to filter down
	//  from whatever value was held in RAM from the last time we were running.
	//  (This routine expects that we have run for at least 1/16th of a second
	//  by now, so that at least one a-to-d scan has been completed...)
	force_fast_tmp_updates();
	
	
	//  Make sure prog menu system, tmp display, etc., start out inactive.
	left_vat.user_io_step = 0;
	right_vat.user_io_step = 0;
	tmp_info_disp_code = 0;
	cm_prod_select_pending = FALSE;


     
	//  C o m m u n i c a t i o n s
	//  If set "on", communications will be enabled during first pass through main loop
	
	//  A n y   " H o l d   B t n - X   a t   P w r   U p "   A c t i v a t i o n s ?
	//  Check for pwr up activation of Mfg Mode, Prog Level 2, toggle 1- or 2-basket mode, etc.
	//  These activations are accomplished by holding in a certain button at power up.
	//  In some cases, activations may cancel the "pwr up intro" display by setting pwr_up_intro_code = 0.
	check_pwr_up_activations();
	
	/*  Make sure we force an immediate update of the high-level analog values -- ie oil_tmp,
	 *  cpu_tmp, aux_tmp, etc. -- on the very first through main loop.  The p_up_init_analog_sys()
	 *  routine read current values directly into the a-to-d bit values, discarding any old values
	 *  that may have been there from the last time we were running.   */
	need_to_recalc_left_analogs = TRUE;
	need_to_recalc_right_analogs = TRUE;
	     
	req_pwr_sw_on_off_ignore = FALSE;
	req_deg_f_override = FALSE;
	
	cm_summarize_cooking_status_each_side_each_vat();

	// S E T P O I N T   M A N A G E R
	// Initialize the setpoint manager that is responsible for importing and exporting XML Setpoints.
	// This code has been pulled from Evolution Elite and modified to work with MOV.

	initSetPointMgr();

// >>> TESTING xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
// This code makes the control go immediately to LonWorks Info Mode right at pwr up
// pwr_up_intro_code = 0;
// prog_mode_active = TWO_BTN_INFO_MODE;
// prog_step = 10;
// prog_substep = 2;
// xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx

	prevBothVatsAreOff = bothVatsAreOff = TRUE;

	/*   M A I N   L O O P   */
	
	main_loop_cnt = 0;



	while( TRUE )
	{
		
		main_loop_cnt++;

		/*  W a t c h d o g   M o n i t o r i n g   */
		/*  We will keep the watchdog systems satisfied here ONLY if we see  */
		/*  both TOC4 (300 Hz) and TOC5 (16 Hz) interrupts still running.    */
		/*  Any failure to execute Main Loop or TOC4 ISR or TOC5 ISR will    */
		/*  result in a watchdog timeout and reset (external wd reset chip,  */
		/*  or internal COP reset if enabled.)                               */
		if ( TIM5_16hz_alive && TIM3_300hz_alive )
		{
			wdogReloadWatchdogTimer();

			//  Reset the "alive" indicators.
			TIM5_16hz_alive = FALSE;
			TIM3_300hz_alive = FALSE;
		}

		//  M i s c .   V a t   C o n f i g u r a t i o n
		//  Make sure the cook temp setpts and timer modes are copied from
		//  sys record into the working data structures.
		left_vat.cook_tmp_setpt_f = sys3.left_vat_cook_tmp_setpt_f;
		right_vat.cook_tmp_setpt_f = sys3.right_vat_cook_tmp_setpt_f;
		
		left_side.tmr_mode = sys3.left_side_tmr_mode;
		right_side.tmr_mode = sys3.right_side_tmr_mode;
		
		left_side.dedicated_prod_btn_num = sys3.left_side_dedicated_prod_btn_num;
		right_side.dedicated_prod_btn_num = sys3.right_side_dedicated_prod_btn_num;
		

		//  U P / D O W N   K e y   C o n f i g u r a t i o n 
		//  Allow EA the ability to use the "standard" HP interface not the LOV interface.
		if ((prog_mode_active == MFG_MODE) && (prog_mfg_mode_type == MFG_ELEC_ASSY_TEST))
		{    //  Original layout, with DOWN on the left, UP on the right
			down_arrow_keycode = TMP_KEY;
			up_arrow_keycode = INFO_KEY;
		}
		else {    //  New layout, with UP on the left, DOWN on the right
			up_arrow_keycode = TMP_KEY;
			down_arrow_keycode = INFO_KEY;
		}

		//  K e y   &   B u t t o n   A s s i g n m e n t s
		//  Left side timers, Right side timers
		left_side.cook_tmr[0].tmr_btn = LEFT_TMR1_KEY;
		left_side.cook_tmr[0].tmr_btn_led = LEFT_TMR1_BTN_LED;
		left_side.cook_tmr[0].tmr_disp_ptr = &main_disp.digit[0];
		left_side.cook_tmr[0].tmr_colon_leds = DIG1_COLON;

		left_side.cook_tmr[1].tmr_btn = LEFT_TMR2_KEY;
		left_side.cook_tmr[1].tmr_btn_led = LEFT_TMR2_BTN_LED;
		left_side.cook_tmr[1].tmr_disp_ptr = &main_disp.digit[4];
		left_side.cook_tmr[1].tmr_colon_leds = DIG5_COLON;

		right_side.cook_tmr[0].tmr_btn = RIGHT_TMR1_KEY;
		right_side.cook_tmr[0].tmr_btn_led = RIGHT_TMR1_BTN_LED;
		right_side.cook_tmr[0].tmr_disp_ptr = &main_disp.digit[8];
		right_side.cook_tmr[0].tmr_colon_leds = DIG9_COLON;

		right_side.cook_tmr[1].tmr_btn = RIGHT_TMR2_KEY;
		right_side.cook_tmr[1].tmr_btn_led = RIGHT_TMR2_BTN_LED;
		right_side.cook_tmr[1].tmr_disp_ptr = &main_disp.digit[12];
		right_side.cook_tmr[1].tmr_colon_leds = DIG13_COLON;

		//  Left Vat, Right Vat
		left_vat.filter_btn = LEFT_FILTER_KEY;
		left_vat.filter_btn_led = LEFT_ARROW_LED;

		left_vat.yes_btn = LEFT_TMR1_KEY;
		left_vat.yes_btn_led = LEFT_CHECKMARK_LED+LEFT_TMR1_BTN_LED;

		left_vat.no_btn = LEFT_TMR2_KEY;
		left_vat.no_btn_led = LEFT_X_LED+LEFT_TMR2_BTN_LED;

		left_vat.tmr1_btn_led = LEFT_TMR1_BTN_LED;
		left_vat.tmr2_btn_led = LEFT_TMR2_BTN_LED;

		left_vat.disp8_ptr = &main_disp.digit[0];

		right_vat.filter_btn = RIGHT_FILTER_KEY;
		right_vat.filter_btn_led = RIGHT_ARROW_LED;

		right_vat.yes_btn = RIGHT_TMR1_KEY;
		right_vat.yes_btn_led = RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED;

		right_vat.no_btn = RIGHT_TMR2_KEY;
		right_vat.no_btn_led = RIGHT_X_LED+RIGHT_TMR2_BTN_LED;

		right_vat.tmr1_btn_led = RIGHT_TMR1_BTN_LED;
		right_vat.tmr2_btn_led = RIGHT_TMR2_BTN_LED;

		right_vat.disp8_ptr = &main_disp.digit[8];

		//  P o w e r   U p   D e l a y ?
		//  Are we still doing the power-up delay? (i.e. the first few seconds after power up?)
		//  If the delay flag is still set and the delay timer has expired, time to move on.
		//  NOTE: This is only for "real" power ups -- from microprocessor reset.
		//  Vat On/Off operations are just display routines and DO NOT trigger a power up delay.
		//  (But those operations DO call the "resume_or_reset_fryer_mode()" routine.)
		if ( pwr_up_delay && (pwr_up_delay_tmr_16hz == 0) )
		{
			//  Decide whether to resume cook mode, or start in Melt Mode, etc.
			//  If one side or the other is OFF at this point, then "resume_or_reset"
			//  will be called for that side when the pwr_on_off routine sees the switch
			//  go on, and activates the "fake pwr up" display sequence.
			if ( left_vat.fryer_on_off_mode == fm_FRYER_ON )
				resume_or_reset_fryer_mode( &left_vat );
			if ( right_vat.fryer_on_off_mode == fm_FRYER_ON )
				resume_or_reset_fryer_mode( &right_vat );

			//  C l e a r   F i l t e r   U s e ?
			//  If we have been powered off for a long time, go ahead and reset the filter counts.
			//  Our main motivation for this is to avoid a "Filter Lockout" on the first power up
			//  of a fryer that has been powered down long enough that the filter variables in
			//  capacitor-backed RAM have faded or are undefined.
			if ( (tod_cdate < stats1.last_upd_cdate)   //  If date < last time, Clk has died
					||  ((tod_cdate - stats1.last_upd_cdate) > 20) ) // Else 20 days since powered?
				reset_all_filter_vars();

			//  If we've been powered off for awhile, set the "heat off clock" to a high value.
			//  On OFG-320 Induced Draft fryers, this would stop the fan from running for 10 minutes
			//  on a brand new fryer with power switch -OFF-.  (Otherwise it runs until we accumulate
			//  10 minutes of "heat off" time -- since heat was last on in Mfg mode.)
			//  (NOTE: Stats record not updated during pwr up delay...)
			if ( tod_cdate > stats1.last_upd_cdate )
			{
				left_vat.heat_off_clk_10hz = 20*60*10;   //  Show "heat off for 20 minutes" (almost max value)
				right_vat.heat_off_clk_10hz = 20*60*10;  //  Show "heat off for 20 minutes" (almost max value)
			}
			//  Clear the "delay" flag -- code below will begin normal operation
			pwr_up_delay = FALSE;
		}

		//  " F a k e "   P w r   U p  (Soft power-ups)
		//  Set the "urgent" flag so the 8888's can interrupt Tmp Info mode or prog mode, etc.
		//  (though the on-off code currently skips setting fake_pwr_up flag if prog_mode_active > 0)
		if ( (left_vat.fake_pwr_up_intro_code > 0) && (left_vat.fryer_on_off_mode == fm_FRYER_ON)
				&& (left_vat.oil_mgmt_mode == FILTER_IDLE) )
			left_vat.fryer_mode_urgent_flag = TRUE;

		if ( (right_vat.fake_pwr_up_intro_code > 0) && (right_vat.fryer_on_off_mode == fm_FRYER_ON)
				&& (right_vat.oil_mgmt_mode == FILTER_IDLE) )
			right_vat.fryer_mode_urgent_flag = TRUE;
		
		//  D i s p l a y   U p d a t e ? 
		//  If our display update timer has incremented to a new value, take a snapshot of the new value
		//  (for blinking reference) and signal that everybody should update displays this time through 
		//  the main loop.  Then we'll update the display driver buffers when we get to the bottom of
		//  the Main Loop. (Note: disp_update_tmr runs continuously, counting down at whatever rate 
		//  we have established for buffer updates.) 
		if ( blink_tmr != disp_update_tmr )
		{
			need_disp_update = TRUE;
			blink_tmr = disp_update_tmr;
			
			//  Key auto-repeat timer: synchronized to display updates 
			if (key_auto_repeat_tmr != 0) key_auto_repeat_tmr--;
			
			//  We TURN OFF ALL leds/dec pts and BLANK ALL DIGITS here at the top of the main loop.
			//  The current user-io code only needs to turn on the digits, leds, and decimal pts
			//  it actively wants on;  otherwise, the user-io code can assume digits are blank,
			//  and leds & dec pts already off.
			misc_leds = 0;
			number_btn_leds = 0;
			main_disp.dec_pts = 0;
			//  Blank the entire display line
			memset( &main_disp.digit[0], ' ', 16 );
			
			//  Clear out the User-IO speaker request flag.  We'll check at the bottom 
			//  of loop (below) to see if any user-io routine requested the speaker to be on...
			//  Note: values assigned here by a user-io routine will remain "latched" in the req flag
			//  until they are reset again (here) at the next display update trigger.
			disp_io_req_spkr_tone = NO_TONE;
			disp_io_req_spkr_vol = spkr_vol;   //  Could be primary or alternate volume
		}
		
		//  O u t p u t   C o n t r o l 
		//  These True/False flags are used to let some routine -- like Tech mode -- take
		//  direct control of various outputs, for testing and diagnostic purposes.
		//  Any routine wanting control must continually re-assert it.
		oc_heat_req_direct_io_ctrl = FALSE;          //  Left and right heat outputs
		oc_oil_mgmt_req_direct_io_ctrl = FALSE;      //  Local valves and AIF pumps/valves
		
		//  D e g C / D e g F   O p e r a t i o n ?
		//  Check to see if anybody LAST time through requested an override of our normal degc/degf mode.
		//  Assign an appropriate value to the run-time "deg_c_mode" flag, and reset the override req flag.
		if ( req_deg_f_override ) deg_c_mode = FALSE;
		else deg_c_mode = sys3.deg_c_pref;
		
		req_deg_f_override = FALSE;     
		
		//  O p e r a t i n g   L a n g u a g e ?
		if ( (use_second_language == TRUE) && (sys3.second_language_code <= MAX_LCODE) )
			language_code = sys3.second_language_code;   //  Use alternate (second) language
		else language_code = sys3.language_code;          //  Else use primary language
		
		//  S p e a k e r   V o l u m e
		if ( (use_second_spkr_vol == TRUE) && (sys3.second_spkr_vol <= SPKR_MAX_VOL) )
			spkr_vol = sys3.second_spkr_vol;        //  Use alternate (second) volume
		else spkr_vol = sys3.user_defined_spkr_vol;  //  Else use primary volume
		
		//  If Canadian-French, convert to regular French
		if ( language_code == LCODE_CANADIAN_FRENCH )
			language_code = LCODE_FRENCH;
		
		//  But, if invalid code or if Mfg Mode: force English
		if ( (language_code > MAX_LCODE) || (prog_mode_active == MFG_MODE) )
			language_code = LCODE_ENGLISH;

		//  T i m e - o f - D a y   C l o c k     
		//  Keep the RAM tod_xxx variables updated from the TimeKeeper chip.  We do this twice per
		//  second (or more) so that we don't "miss" any seconds.  If done once per second, we could
		//  miss a second -- or get the same second twice -- if the clock increment time happens to be
		//  close to the times we are trying to read the TimeKeeper chip.
		if ( tod_time_to_upd_tod_vars )
		{
			//  If we have a pending "save" to perform then SEND tod_xxx data TO the TimeKeeper chip
			if ( tod_need_to_upd_timekeeper_yn == YN_YES )  
			{ 
				send_tod_to_timekeeper();
				tod_need_to_upd_timekeeper_yn = YN_NO;
			}
			//  Else GET the tod_xxx data FROM the TimeKeeper chip (even if currently trying to set it)
			else 
			{
				get_tod_from_timekeeper();
			}

			tod_time_to_upd_tod_vars = FALSE;
		}

		
		/*  N e e d   t o   U p d a t e   A n a l o g s ?
		 *  See if its time to update the temperature and current values.  A-to-D channels are read 
		 *  and averaged 16 times per second by timer interrupt routines.  We normally only calculate
		 *  new high-level values 4 times per second, since the calculations eat up a lot of time, and 
		 *  we generally don't really need to be updated any more frequently than every 1/4 second.
		 *
		 *  H o w e v e r . . .  a "fast analog override" flag may be set by the controlling routine
		 *  -- usually only in mfg test mode -- to force faster updates and faster response.  When
		 *  testing the cut-out value for the safety circuit, for example, we need faster temperature
		 *  response in order to let the user turn the simulator pot up and down at a reasonable rate.
		 *
		 *  Note: the "req_fast_analog_override" flag is reset 16 times per second by the 
		 *  "scan_analog_inputs()" routine (called from timer interrupt).  The controlling routine 
		 *  must continually set the flag to TRUE to request the fast analog updates.  It certainly
		 *  *is* possible that the interrupt routine could reset the flag, and then run the next few 
		 *  interrupts in "normal" mode (1-to-3 filtering, etc.) before the controlling routine gets
		 *  a chance to set it to TRUE again.  However, this mechanism works well enough for our
		 *  purposes, as the update is still *much* less filtered and much more responsive than normal.  */
		
		if ( need_to_recalc_left_analogs )
		{     
			//  Recalculate temperatures, line volts, etc.  
			//  Also, update trending, rate-of-rise, history values, as needed.
			upd_left_analog_user_values_4hz(); 
			
			//  We run an automatic Heat-up test from 250ï¿½F to 300ï¿½F at each cold start.
			if ( (sys1.fryer_type & ft_SPLIT_VAT) && (left_vat.recovery_test_state < rts_COMPLETE) )
				oc_monitor_recovery_test( &left_vat );

			need_to_recalc_left_analogs = FALSE;
		}

		if ( need_to_recalc_right_analogs )
		{     
			//  Recalculate temperatures, line volts, etc.  
			//  Also, update trending, rate-of-rise, history values, as needed.
			upd_right_analog_user_values_4hz(); 
			
			//  We run an automatic Heat-up test from 250ï¿½F to 300ï¿½F at each cold start.
			if ( right_vat.recovery_test_state < rts_COMPLETE )
				oc_monitor_recovery_test( &right_vat );

			need_to_recalc_right_analogs = FALSE;
		}


		//  M o n i t o r   F i l t e r   S t a t u s
		//  Whether fryer is ON or OFF, monitor drain switch, filter counts, schedule,
		//  etc., even if filter tracking mode is presently turned off.
		if ( fl_time_to_monitor_filter_1hz )
		{
			fl_monitor_filtering_status_1hz();
			fl_time_to_monitor_filter_1hz = FALSE;
		}
		

		/*  S y s t e m   V a l i d a t i o n ,   C h e c k   f o r   E r r o r s 
			*  Periodically, we need to check for system errors, such as failed sensors, temperatures 
			*  that are too hot, interlock problems, ignition problems, data corruption errors, etc.  */
		if ( need_to_check_sys_errs_1hz )
		{
			//  C h e c k   f o r   E r r o r s 
			//  Failed sensors, temperatures too high, interlock problems, data corruption, etc.
			if ( sys1.fryer_type & ft_SPLIT_VAT ) check_for_sys_errs_1hz( &left_vat );
			else disable_left_side_sys_errs();

			//  (Full vat fryer always uses right-side resources)
			check_for_sys_errs_1hz( &right_vat );
			
			need_to_check_sys_errs_1hz = FALSE;
		}
		
		
		//  E E P R O M   T a s k s   I n   P r o g r e s s ?
		//  EEPROM transfer routines run in the background, due to the 10ms delays needed for erasing
		//  and writing, and are managed by the corresponding database manager routines below.
		
		//  system settings -- validation, xfers between ram and EEPROM 
		call_sys_settings_manager();
		
		//  product manager -- validation, xfers between ram product array & serial EEPROM 
		call_prod_manager();
		
		//  stats record updating, saving to eeprom, etc.
		st_call_stats_manager();
		
		//  A c t i v i t y   L o g 
		//  Monitors and logs various normal and abnormal events, like open or close
		//  drain, pwr on or off, start/stop cook cycles, etc.
		alog_call_activity_log_manager();
		
		// rlh Placed here because it's here in the MOV HC11 stuff
		mvcRunMovComSystem();
		
		if ( eeFilesMonitor1HzFlag == TRUE )
		{
			eeFilesMonitor1Hz();
			eeFilesMonitor1HzFlag = FALSE;
		}

		//  --------  F R Y E R   S T A T E   M A C H I N E   H A N D L I N G  ---------
		
		//  As a safety, reset all the output "request" variables to "off".  The "perform_normal_outp_ctrl"
		//  routine -- called at the bottom of the main loop -- will examine the request values and turn 
		//  the outputs ON and OFF as appropriate.  Generally, the cook control state routines will set 
		//  the output "request" values.  As an extra margin of safety, however, we will request everything
		//  OFF here -- so if some irregularity occurs that blocks or disables cook ctrl, we will at least
		//  be setting the requests to known (safe) values each time we pass through the main loop.
		left_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
		right_vat.req_oil_tmp_setpt_f = REQ_OIL_TMP_HEAT_OFF;
		
		//  We wait until the pwr-up delay is complete before we start any cook state control.  
		//  This gives us a chance to fetch the cook product record, decide if we are resuming a cook
		//  cycle after a pwr loss, etc.  (ALSO: disable completely during MFG test mode...)
		if ( (prog_mode_active == MFG_MODE) || (pwr_up_delay) ) 
		{
			//  If Mfg Mode, or during pwr up delay, leave the state machines
			//  (Melt, Cook, etc.) frozen.  These state machines operate only
			//  during normal, fryer "on" times.
			// left_vat.filter_disp_active = FALSE;
			// right_vat.filter_disp_active = FALSE;
		}
		else 
		{
			if ( sys1.fryer_type & ft_SPLIT_VAT )
			{
				//  Heat ctrl routines know to keep Heat OFF if pwr is off.
				do_fryer_mode_ctrl( &left_vat );
			}
			else {
				//  Make sure non-existent left vat can't sound alarms,
				//  or look like it has cook EOC or alarms, etc., right now.
				fm_keep_left_vat_disabled();
			}
			
			//  Heat ctrl routines know to keep Heat OFF if pwr is off.
			do_fryer_mode_ctrl( &right_vat );

			//  Certain status variables we need updated even if NOT in cook mode.
			//  For example, each vat has a "cooking_right_now" flag, which must
			//  be kept false while not in cook mode, etc.  Also, this routine
			//  keeps tmr[x].cook_state reset to "NOT_COOKING" and keeps the
			//  cooking_cnts reset to 0 whenever the corresponding vat is not in 
			//  Cook mode (ie when that vat is in Melt, Idle, Filtering, etc.)
			cm_summarize_cooking_status_each_side_each_vat();
		}
		
		
		/*  -----------  U S E R   I / O   H A N D L I N G :  ----------- */
		
		//  K E Y   B E E P  sequence -- see SpkrCtrl.H for details.
		if ( KeyBeepSeq == kbs_WAIT_USER_IO_TOP )
		{		
			KeyBeepSeq = kbs_WAIT_USER_IO_BOTTOM;					
		}		

		//  G E T   N E X T   K E Y
		//  We have only one main key-fetch routine in the whole program.
		//  Each user-io routine should examine the value in "new_key" and determine 
		//  if that key belongs to the user-io routine.  If so, the user-io routine
		//  should perform the related action and then reset new_key = 0 to show that
		//  the key has been consumed.  Otherwise, the key code should be left in the
		//  new_key variable, for some other user-io routine to discover and use.
		//  (For example, if the "left side cook routine" sees a right-side timer key
		//  in the new_key variable, it will simply leave the key code there for the
		//  "right side cook routine" to discover and react to.)
		new_key = get_key();
		rpt_key = get_repeat_key();


		//  P o w e r   O n / O f f   P u s h b u t t o n   S w i t c h e s ?
		//  Check here, right away, to see if we just got a power On/Off button.
		//  These buttons are used to toggle an internal "virtual power switch" variable.
		//  The normal "determine_pwr_on_or_off()" routine (below) then monitors the
		//  virtual power switch, to see if a change from Off to On, or On to Off, is
		//  needed.  We don't *immediately* toggle states as soon as the pushbutton is
		//  pressed because we might be in the middle of an eeprom write, etc.
		//  (Note: While doing the Pushbutton test, we need to ignore pwr on/off btns here)

		if ( ((new_key == LEFT_ON_OFF_KEY) || (new_key == RIGHT_ON_OFF_KEY))
				&& (req_pwr_sw_on_off_ignore == FALSE) )
		{    
			vat_data_type *this_vat;

			//  Any On/Off functions will cancel the Temp/Info, Prod Select displays
			tmp_info_disp_code = 0;
			cm_prod_select_pending = FALSE;


			//  If LEFT on/off button on a split vat, we're dealing with left vat.
			//  Else RIGHT on/off on split, or either on/off on full ==> right vat.
			if ( (new_key == LEFT_ON_OFF_KEY) && (sys1.fryer_type & ft_SPLIT_VAT) )
				this_vat = &left_vat;
			else this_vat = &right_vat;

			alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_USER_PRESSED_PWR_BTN, 0 );

			//  ---  MFG MODE EXIT OR ACTIVATE  ---
			//  First of all, if Mfg Mode active, either key will toggle back out.
			//  (In Mfg Mode, both sides should be logically off already...)
			if ( prog_mode_active == MFG_MODE )
			{    //  NOTE: EA mode says "ignore pwr sw"...
				prog_mode_active = 0;
				left_vat.virtual_on_off_switch = 0;
				right_vat.virtual_on_off_switch = 0;
			}
			//  Secondly, if either the UP or DOWN button is pressed right now,
			//  we'll activate Mfg Mode, and keep both sides "OFF" internally.
			//  NOTE: if one or both sides was already "on", this overrides!
			//  both sides will be turned "off", and Mfg Mode (password) activates.
			else if ( key_is_pressed(UP_ARROW_KEY) || key_is_pressed(DOWN_ARROW_KEY) )
			{
				prog_step = 0;
				prog_menu_depth = 0;     //  (Not activated via a menu)
				prog_mode_active = MFG_MODE;
				left_vat.virtual_on_off_switch = 0;
				right_vat.virtual_on_off_switch = 0;
			}

			//  ---  INTERRUPT FILTER OPERATION  ---
			//  If user presses On/Off button while filtering, we'll handle it
			//  like a panic stop.  Also, force vat to OFF mode.
			else if ( ((*this_vat).oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE)
					&& ((*this_vat).oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
			{
				//  Stop the filter right now & ask "Continue?" or "Quit"
				(*this_vat).oil_mgmt_stop_code = sc_STOPPED;
				(*this_vat).oil_mgmt_stop_code_cause = scc_ON_OFF_BTN;
				alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_FILTER_STOPPED, 0 );

				//  Panic Stop: Close the drain valve (if it is open)
				BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_DRAIN_VALVE_OPEN );

				//  Force this vat to -OFF- mode while we're at it
				(*this_vat).virtual_on_off_switch = 0;
			}

			//  ---  ACKNOWLEDGE ERROR CODE? ---
			//  If user presses On/Off during unack'd error code, we'll acknowledge
			//  the error code (silence the alarm).  However, we'll also force this
			//  vat off.  If it was off already, no change.  If it was on, and user
			//  hit On/Off button in response to error, we should go to -OFF-.
			else if ( ((*this_vat).sys_err_code >= 1) && ((*this_vat).sys_err_code <= 99)
					&& ((*this_vat).err_report_step == ERS_NEW_ERROR)
					&& !(sys2.misc_options & misc_NEED_TO_DO_SETUP) )
			{
				//  Acknowledge the error code
				ack_sys_err_code( this_vat );
				//  Load up the disp_tmr so we immediately do -OFF- part of display
				(*this_vat).disp_tmr = (3*16);    // 3 seconds
				//  Force to -OFF- mode, as described above
				(*this_vat).virtual_on_off_switch = 0;
			}

			//  ---  EXIT FILTER MENU?  ---
			//  If user has filter menu activated, but is not doing filter operation,
			//  we'll let On/Off button exit filter menu, but always sets vat -OFF-.
			//  (Note: if actually doing filter operation, already handled above)
			else if ( (*this_vat).filter_menu_code > 0 )
			{
				(*this_vat).filter_menu_code = 0;
				(*this_vat).virtual_on_off_switch = 0;
				start_song( cancel_song );
			}
			
			//  ---  ON ==> OFF  ---
			//  Next: Must be regular operation.  Toggle OFF must always work.
			//  If virtual pwr switch is "on", toggle it "off".
			else if ((*this_vat).virtual_on_off_switch != 0 )
			{
				if ( ((new_key == LEFT_ON_OFF_KEY) && (left_side.any_alarm_or_eoc_right_now))
						|| ((new_key == RIGHT_ON_OFF_KEY) && (right_side.any_alarm_or_eoc_right_now)) )
				{
					//  If beeping "DONE" (or alarm) close to this On/Off switch, ignore it.
					//  User probably pressed the wrong button. 
					//  NOTE: EOC display always interrupts prog modes, errors, etc.
					do_bad_key_sound();
					alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_PWR_BTN_IGNORED, 0 );
				}
				else 
				{
					//  Else turn this vat off
					(*this_vat).virtual_on_off_switch = 0;
					start_song( turn_off_song );

					//  A d v a n c e d   P r o g   F e a t u r e s ?
					//  Normally hold Checkmark button while turning ON, but we'll
					//  catch this case here as well to activate advanced features.
					if ( key_is_pressed(LEFT_TMR1_KEY) || key_is_pressed(RIGHT_TMR1_KEY) )
						prog_advanced_features_active = TRUE;
				}
			}
			
			//  ---  SET-UP MODE ACTIVATE  ---
			//  Else corresponding vat is off.  If the NEED_TO_DO_SETUP bit
			//  is set, either on/off button activates the Setup Programming mode
			//  (rather than actually turning anything on or off)
			else if ( sys2.misc_options & misc_NEED_TO_DO_SETUP )
			{
				//  A d v a n c e d   P r o g   F e a t u r e s ?
				//  Normally hold Checkmark button while turning ON, but we'll
				//  catch this case here as well to activate advanced features.
				if ( key_is_pressed(LEFT_TMR1_KEY) || key_is_pressed(RIGHT_TMR1_KEY) )
					prog_advanced_features_active = TRUE;

				//  If not in Setup Mode already, activate it now.
				if ( prog_mode_active != SETUP_MODE )
				{
					prog_menu_depth = 0;     //  (Not activated via a menu)
					prog_mode_active = SETUP_MODE;
					prog_step = 0;
					start_song( good_entry_song );
				}
				// Else already doing Setup Mode -- On/Off ==> exit Setup
				else 
				{
					prog_substep = THIS_STEP_DONE;
					prog_travel_code = EXIT_THIS_MODE;
				}
			}

			//  ---  OFF ==> ON  ---                    
			//  Else only remaining function is to toggle from Off to On
			else {
				//  A d v a n c e d   P r o g   F e a t u r e s ?
				//  Normally hold Checkmark button while turning ON, but we'll
				//  catch this case here as well to activate advanced features.
				if ( key_is_pressed(LEFT_TMR1_KEY) || key_is_pressed(RIGHT_TMR1_KEY) )
					prog_advanced_features_active = TRUE;

				(*this_vat).virtual_on_off_switch = 1;
				//  Sound the 5-beep startup song
				start_song( pwr_up_intro_song );
			}


			new_key = 0;
		}
		req_pwr_sw_on_off_ignore = FALSE;
		
		//  P o w e r   O n   /   O f f   S t a t u s ? 
		//  On/Off buttons above toggle the state of internal "virtual" power switches.
		//  These routines monitor those virtual power switches and react accordingly.
		if ( sys1.fryer_type & ft_SPLIT_VAT ) determine_pwr_on_or_off( &left_vat );
		else left_vat.fryer_on_off_mode = fm_FRYER_OFF;

		determine_pwr_on_or_off( &right_vat );

		// Several places in the code look for both vats being off; so, keep track of this info here:
		if ( (left_vat.fryer_on_off_mode == fm_FRYER_OFF) && (right_vat.fryer_on_off_mode == fm_FRYER_OFF) )
		{
			bothVatsAreOff = TRUE;
		}				 
		else bothVatsAreOff = FALSE;
		
		//  Push-and-hold PROG button to activate programming menu?  Or if already in prog mode,
		//  do we have a push-and-hold PROG to exit?  To save code, we'll call the "monitor" routine
		//  here if any of these operations are in progress.  Otherwise, the code below would be
		//  duplicated in about eight (or more) different places... 
		if ( prog_p_h_code != 0 )          //  Press-and-hold PROG button:
		monitor_prog_p_h_function();  //  <-- Handles both p&h to activate, and p&h to exit

		/*  U s e r   I / O   A r b i t r a t o r :                           */
		/*  Now figure out who gets control of the displays and pushbuttons.  */
		
		//  M f g   M o d e ?   This is a very special mode, which overrides all normal operation, etc.
		//  Because Mfg mode must assume control of ALL outputs, we need to make sure that it
		//  is HIGHEST PRIORITY here -- so that an accidental error flag or urgent flag from some other
		//  mode couldn't somehow cause the normal cook mode or error mode routines to displace us.
		if ( prog_mode_active == MFG_MODE )
		{
			//  Takes over entire display
			do_mfg_test_mode_user_io();
		}

		//  Else "Pwr-Up Introduction" is top priority -- above error modes, etc.  
		//  Intro mode checks for special mode keys held at pwr-up -- i.e. to activate Mfg Test Mode, 
		//  or go to Level 2 right from power up, etc.  If no special mode activated, intro mode does 
		//  5-beep startup, "all 8's" display, software & product id's, etc.,
		else if ( pwr_up_intro_code > 0 )
		{
			//  Takes over entire display
			do_pwr_up_intro_user_io();
		}

		//  Else if we have an urgent Cook Alarm or Cook EOC, etc., on either side,
		//  interrupt anything else...  We want cook alarm/eoc to interrupt even
		//  program modes and error displays.
		else if ( ((left_vat.fryer_mode_urgent_flag) 
					&& (left_vat.fryer_on_off_mode == fm_FRYER_ON))
				|| ((right_vat.fryer_mode_urgent_flag) 
					&& (right_vat.fryer_on_off_mode == fm_FRYER_ON))  )
		{
			do_normal_user_io( );      // Takes care of both sides
		}

		//  Else any active Programming mode takes next priority
		else if ( prog_mode_active != 0 )
		{
			//  All programming modes take over entire display
			switch ( prog_mode_active )
			{
			case LEVEL_X_ACTIVATION:
				do_level_x_activation_user_io();
				break;

				// ------ LEVEL 1 ------
			case LEVEL_1_PROG_MENU:
				do_level_1_prog_menu_user_io();
				break;

			case PROD_PROG_MODE:
				do_prod_prog_user_io();
				break;

			case AIF_CLK_PROG_MODE:
				do_aif_clk_prog_user_io();
				break;
				
			case CLEAN_OUT_ACTIVATION_MODE:
				do_clean_out_activation_user_io();
				break;

			case SETUP_MODE:
				do_setup_mode_user_io();
				break;

				// ------ LEVEL 2 ------
			case LEVEL_2_PROG_MENU:
				do_level_2_prog_menu_user_io();
				break;

			case PROD_COMP_PROG_MODE:
				do_prod_prog_user_io();
				break;

			case E_LOG_INFO_MODE:
				do_err_log_info_mode_user_io();
				break;

			case PASSWORD_PROG_MODE:
				do_password_prog_mode_user_io();
				break;

			case ALERT_TONE_PROG_MODE:
				do_alert_tone_prog_mode_user_io();
				break;

				// ------ LEVEL 3 ------
			case LEVEL_3_PROG_MENU:
				do_level_3_prog_menu_user_io();
				break;

			case TECH_RESETS_MODE:
				do_tech_resets_mode_user_io();
				break;

			case SPECIAL_PROG_MODE:
				do_sp_prog_mode_user_io();
				break;

			case CLOCK_SET_MODE:
				tkDoClockSetModeUserIo();
				break;

			case DATA_COM_PROG_MODE:
				do_dc_prog_mode_user_io();
				break;

			case HEAT_CTRL_PROG_MODE:
				do_hc_prog_mode_user_io();
				break;

			case TECH_MODE:
				do_tech_mode_user_io();
				break;
				
			case STATS_MODE:
				do_stats_mode_user_io();
				break;
				
			case FLASH_SOFTWARE_MODE:
				usbDoReflashModeUserIo();
				break;

				// ------ McD INFO MENU ------
			case INFO_MODE_MENU:
				do_info_mode_menu_user_io();
				break;

			case FILTER_INFO_MODE:
				do_filter_info_mode_user_io();
				break;
				

// >>> Insert new "Energy stats" function call here.


			case USAGE_INFO_MODE:
				do_usage_info_mode_user_io();
				break;

			case LAST_LOAD_LEFT_INFO_MODE:
				show_last_load_info( 'L' );
				break;
			case LAST_LOAD_RIGHT_INFO_MODE:
				show_last_load_info( 'R' );
				break;
			case LAST_LOAD_OVERALL_INFO_MODE:
				show_last_load_info( 'A' );
				break;

				// ------ OTHER ------

			case TWO_BTN_INFO_MODE:
				do_two_btn_info_mode_user_io();
				break;

				
			default:
				/*  invalid prog mode?  */
				prog_mode_active = FALSE;
			}
		}
		//  E l s e   N o r m a l   U s e r   I / O
		else {               
			//  Else independent display on each side: could be OFF, cook, error, etc.
			do_normal_user_io( );      // Takes care of both sides
		}

		//  K E Y   B E E P  sequence -- see SpkrCtrl.H for details.
		//  User IO had a chance but didn't cancel the key beep: ask for beep now.
		if ( KeyBeepSeq == kbs_WAIT_USER_IO_BOTTOM )
		KeyBeepSeq = kbs_GENERATE_BEEP;
		
		
		
		
		//  ------------  B O T T O M   O F   M A I N   L O O P  ------------
		
		//  C o n t r o l   O u t p u t s
		//  We *always* call the "perform outputs control" routine -- even if we are in
		//  Mfg Mode.  However, routines in Mfg Mode (& Tech Mode, etc) will set the
		//  xxx_req_direct_io_ctrl flags, so the perform_outp_ctrl() routine will know
		//  to leave the outputs alone and to *not* try to control them.
		if ( oc_time_to_ctrl_outps )	// Currently running at 16 Hz.
		{
			perform_outp_ctrl();
			oc_time_to_ctrl_outps = FALSE;
		}

		//   A n y   D i s p l a y   I / O   S p k r   R e q u e s t s ?
		//  Now see if the user-io routine requested the speaker to be on.  If
		//  someone wants it on, we'll make the "official" request here. Otherwise,
		//  we'll request the speaker to be off.
		//
		//  NOTE: These latched "display io" request variables are reset (to "off")
		//  at the top of the main loop each time the "need_disp_update" trigger
		//  occurs.  If a request is made, it will remain in effect until the next
		//  "display update" (1/8 second?).  To keep the speaker on continuously,
		//  the user-io routine must keep making the request at each display update.
		MainReqSpeakerTone = disp_io_req_spkr_tone;
		MainReqSpeakerVolume = disp_io_req_spkr_vol;
		
		
		
		// ------------------  D a t a   C o m m u n i c a t i o n s  -----------------

		//  Our Comm "Device ID" should be the same as our AIF connection number if
		//  we have good messages from the AIF board.  If we are NOT currently getting
		//  good msgs from the AIF board, we'll just keep our last known device ID.
		/*
		rlh - 04-19-2017
		
		if ( (aif_info.aif_comm_good) && (pwr_up_delay == FALSE) )
		{
			if ( (sys2.my_ctrl_posn_id != aif_info.my_ctrl_posn)
					&& (aif_info.my_ctrl_posn != 0) )
			{
				//  Update the position ID
				sys2.my_ctrl_posn_id = aif_info.my_ctrl_posn;

				//  Update the Alt Device ID to correspond to the normal default
				//  values of 11, 12, 13 for full vats, 21, 22, 23 for split vats.
				sys2.my_alt_device_id = sys2.my_ctrl_posn_id;
				if ( sys1.fryer_type & ft_SPLIT_VAT )
				{
					sys2.my_alt_device_id += 20;     // Split Vat: 21, 22, 23, etc.
				}
				else sys2.my_alt_device_id += 10;     //  Full Vat: 11, 12, 13, etc.

				finish_sys2_edit_and_save( 3*16 );
			}
		}
		*/

		

		// ------------------  D a t a   C o m m u n i c a t i o n s  -----------------
		//  Call the datalogging state machine 10 times per second
		if (timeToCallDataLog10Hz == TRUE)
		{
			if (prevBothVatsAreOff && !bothVatsAreOff) dlRequestDataLogRestart();
			prevBothVatsAreOff = bothVatsAreOff;
				
			dlRunDataLogStateMachine10Hz();
			timeToCallDataLog10Hz = FALSE;
		}

		
		// Pass if modbus is enabled or disabled.
		mbRunModbusCommunications( (sys2.misc_options & misc_MODBUS_COM_ENABLED), sys2.my_ctrl_posn_id,
										  	sys2.my_alt_device_id );			 
		
		
		/* Commented out for now, will be replaced with software Tim is developing...  cjv.

			// ...................... C o m m   I n t e r f a c e s .......................

			//  W h a t   I n t e r f a c e   D o   W e   R e a l l y   W a n t ?
			//  We will accept special override requests from current user-io routines.
			//  Otherwise, if no request is made, we'll pick what sys settings indicate.

			//  If currently doing Modbus/LonWorks, and nothing received for X seconds,
			//  then momentarily spend a little time trying to see if an MMC is plugged on.
			//  If no luck with MMC, we'll go back to trying Modbus/LonWorks.
			//  Else if MMC detected, stick with MMC for as long as we continue to detect it.
			if ( (sys2.comm_interface == CI_MODBUS) && (co_active_comm_interface == CI_MODBUS) )
					{
					//  Currently doing LonWorks.  But if no char rcvd for > 60 seconds, and we
					//  are not in Mfg Mode, then switch over to trying MMC card for next 5 seconds.
					if ( (comm_secs_since_byte_rcvd > 60) && (prog_mode_active != MFG_MODE) )
						{
						//  Modbus but "No Activity" -- try seeing if MMC memory card present
						co_req_comm_interface = CI_MEMORY_CARD;
						co_try_memory_card_detect_secs = 5;
						}
					else {
						//  "Active" Modbus -- keep requesting it (or in Mfg mode -- stay on LonWorks)
						co_req_comm_interface = CI_MODBUS;
						co_try_memory_card_detect_secs = 0;
						}
					}
			//  Else if set for RS-232, start requesting immediately.  Without this special handling
			//  an MMC system with card installed will not switch over unless reset, or card removed.
			else if ( sys2.comm_interface == CI_RS232 )
					{
					co_req_comm_interface = CI_RS232;
					}

			//  Else if currently trying memory card and "autodetect" trial time
			//  still not expired, then keep doing memory card.
			else if ( co_try_memory_card_detect_secs > 0 )
					{
					co_req_comm_interface = CI_MEMORY_CARD;
					}
			//  Else if we are currently doing the memory card interface and we have a
			//  memory card detected, then keep doing memory card (even if set for Modbus).
			else if ( (co_active_comm_interface == CI_MEMORY_CARD)
								&& (mc_memory_card_present_yn == YN_YES) )
					{
					co_req_comm_interface = CI_MEMORY_CARD;
					}


			//  Else just request whatever the programmed interface is
			else {
					co_req_comm_interface = sys2.comm_interface;
					}
					
			//  R u n   * A c t i v e *   I n t e r f a c e
			//  Call whatever interface is presently active.  Each interface must monitor
			//  the "co_req_comm_interface" variable.  If req_intfc != active_intfc, the
			//  active interface must automatically begin a shutdown procedure and
			//  deactivate itself (back to active_intfc = OFF)
			if ( co_active_comm_interface == CI_RS232 )
					rs_run_rs232_interface();
			else if ( co_active_comm_interface == CI_MODBUS )
					mb_run_modbus_interface();

			else if ( co_active_comm_interface == CI_MEMORY_CARD )
					mc_run_memory_card_interface();

			else co_active_comm_interface = CI_OFF;

			//  A c t i v a t e   a   n e w   i n t e r f a c e ?
			//  If active interface is presently OFF, but co_req_comm_interface specifies
			//  some setting other than OFF, we need to activate the new comm interface.
			if ( (co_active_comm_interface == CI_OFF) && (co_req_comm_interface != CI_OFF) )
					{
					if ( co_req_comm_interface == CI_RS232 )
						rs_activate_rs232_interface();
					else if ( co_req_comm_interface == CI_MODBUS )
						mb_activate_modbus_interface();
					else if ( co_req_comm_interface == CI_MEMORY_CARD )
						mc_activate_memory_card_interface();
					Always reset *application* when starting new interface
					co_active_comm_application = CI_OFF;
					}

			// ..................... C o m m   A p p l i c a t i o n s ....................
			//  Applications are things like Datalog, Print a Report, Save/Load settings.
			//  If we have an active interface, see if we have an application to run.
			if ( co_active_comm_interface != CI_OFF )
					{
					//  A u t o - a c t i v a t e / d e a c t i v a t e   D a t a l o g g i n g ?
					//  If sys2.datalog_format_code specifies some datalogging function, and
					//  we currently have no active comm application, then start datalogging.
					if ( (co_active_comm_application == CAPP_OFF) 
						&& (sys2.datalog_format_code != DFC_OFF)
						&& ((co_active_comm_interface == CI_RS232)
								|| (co_active_comm_interface == CI_MEMORY_CARD)) )
						{
						dl_start_datalog_application();
						}
					else if ( (co_active_comm_application == CAPP_DATALOG) 
								&& ( (sys2.datalog_format_code == DFC_OFF) 
									|| ((co_active_comm_interface != CI_RS232)
											&& (co_active_comm_interface != CI_MEMORY_CARD)) ) )
						{
						dl_stop_datalog_application();
						}
					//  R u n   * A c t i v e *   A p p l i c a t i o n
					//  Application stays active until it deactivates itself, or until some
					//  other application is stored in the "active application" variable.  
					//  There is no "user io req" or "req application" feature for
					//  applications, and no "shutdown" process when changing applications.
					if ( co_active_comm_application == CAPP_DATALOG )
						dl_call_datalog_application();
					else if ( co_active_comm_application == CAPP_REPORT )
						rp_call_report_application();
					else co_active_comm_application = CAPP_OFF;
					}

			// ----------------------------------------------------------------------------
	
*/     

		/*   U p d a t e   D i s p l a y   B u f f e r s ?            */
		/* Periodically, we need to update the display driver buffers */
		if ( need_disp_update )
		{
			// Swap up and down arrow leds if in EA mode:
			if ((prog_mode_active == MFG_MODE) && (prog_mfg_mode_type == MFG_ELEC_ASSY_TEST))
			{
				if ((misc_leds & UP_ARROW_LED) && (misc_leds & DOWN_ARROW_LED))
				{
					// Nothing to do if both lit.	
				}	
				// Otherwise swap LED bits if either one is lit.
				else if (misc_leds & UP_ARROW_LED)
				{
					BIT_CLEAR( misc_leds, UP_ARROW_LED );
					BIT_SET( misc_leds, DOWN_ARROW_LED );		
				}
				else if (misc_leds & DOWN_ARROW_LED)
				{
					BIT_SET( misc_leds, UP_ARROW_LED );
					BIT_CLEAR( misc_leds, DOWN_ARROW_LED );		
				}
			}	

			//  This "UpdateDisplayDriverBuffers()" routine examines the current high-level display values 
			//  (ASCII codes, etc) and then updates the hardware-level segment and LED data that 
			//  will be sent to the display drivers.
			
			UpdateDisplayDriverBuffers(&main_disp, TranslateLeds(number_btn_leds, misc_leds), TranslateMoreLeds(misc_leds));  
			need_disp_update = 0;

		}

/*
 		void	testEEProm(void);
		if(eeTestTmr == 0)
		{
			eePromTstCnt++;
			testEEProm();
		   StartTimer(60000, &eeTestTmr);
		}
*/
	}
}
        



/*  End of File  */


