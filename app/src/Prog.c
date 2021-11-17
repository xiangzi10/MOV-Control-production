/* *********************************************************************** */
/*                                                                         */
/*                              P r o g . C                                */
/*                                                                         */
/*  This file supplies the Common PROGRAMMING variables and routines,      */
/*  may be used by any of the "programming" routines.                      */
/* *********************************************************************** */

#define  FILE_Prog_c


#include "MyDefs.h"

#include "Display_public.h"

#include "ActivityLog.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "Analog.h"
#include "CookMode.h"    /*  Init cook state if initialized...  */
#include "DataEntr.h"     /*  Data entry routines  */
#include "Defxxxxx.h"    /*  Default cook product, etc.  */
#include "DigInp.h"
#include "Display.h"     /*  Display variables and routines  */
#include "eeFileIo.h"
#include "Errors.h"      /*  Need error information for Log record interpretation  */
#include "Filter.h"      // Reset filter use during initialization
#include "FryrMode.h"
#include "KeyInp.h"
#include "Misc.h"        /*  Temp variables, etc.  */
#include "Msgs.h"
#include "om_OilMgmt.h"
#include "OutpCtrl.h"
#include "Products.h"    /*  Product records, etc  */
#include "Prog.h"
#include "Put.h"         /*  Routines to put data into display variables  */
#include "SpkrCtrl.h"
#include "Stats.h"       /*  Show log records, etc, for Tech and Info modes  */
#include "SysParms.h"    /*  Multiple intervals enabled?  */
#include "tk_TimeKeeper.h"


// Variables:

uint8_t prog_advanced_features_active;
uint8_t prog_mode_active;
uint8_t prog_step;
uint8_t prog_substep;
uint8_t prog_step_letter;
uint8_t prog_mfg_mode_type;
uint8_t prog_id_msg_step;
uint8_t prog_id_msg_tmr;
uint8_t prog_id_num;
uint8_t prog_travel_code;
uint16_t prog_tmr;
uint8_t prog_hold_key;
uint8_t prog_index;
int16_t prog_tmp1_f;
int16_t prog_tmp2_f;
int16_t prog_tmp3_f;

/*  E X T E R N A L   V A R I A B L E S  */

extern const char melt_cycle_options_text8[MCO_MAX_VALUE+1][9];

extern const char sys_world_zone_text8[wz_MAX_VALUE+1][9];

extern const const char dc_my_ctrl_posn_id_msg[];

/*  E X T E R N A L   R O U T I N E S   */



/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

/*   S o n g s    */
extern const song_type  auto_exit_warning_song[];
extern const song_type  short_beep_song[];
extern const song_type  good_event_song[];
extern const song_type  data_entry_accept_song[];

/*   T e x t   */
extern const char lcode_key_text8[MAX_LCODE+1][9];     /*  "1=ENGL", "2=FREN", etc  */

extern const char lcoded_yes_text4[MAX_LCODE+1][5];    /*  "YES ", "OUI ", "YA  ", etc  */
extern const char lcoded_no_text4[MAX_LCODE+1][5];     /*  "NO  ", "NON ", "NEIN", etc  */

extern const char lcoded_off_text4[MAX_LCODE+1][5];    /*  " OFF", " xx ", " xx ", etc  */
extern const char lcoded_on_text4[MAX_LCODE+1][5];     /*  " ON ", " xx ", " xx ", etc  */
extern const char lcoded_edit_text4[MAX_LCODE+1][5];

/*   M e s s a g e s   */
extern const char prog_fryer_serial_num_msg[];

extern const char tech_total_init_id_msg[];

extern const char sp_sys_init_msg[];

extern const char sp_manual_drain_valve_msg[];

/*   O p t i o n s   M e n u   M e s s a g e s     */

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */



/*  Whenever we ask for update & save of sys settings record due to user edit of one of the parameters,
*  we'll ask for 3 second delay before the system is data is actually written to eeprom -- just because
*  the user might have more changes coming.  This avoids writing to eeprom for every single increment
*  or decrement of a value.  Ie if user increments or decrements again before the 3 seconds is up,
*  we have saved an unnecessary write to our limited-write-cycles eeprom chip.  */
// Moved to Prog.h
//#define PROG_SYS_SAVE_DELAY_16THS  (3*16)




/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( Prog_Code )

// #pragma function=banked




/*---------------------------------------------------------------------------------------------------------------------
*  c h e c k _ p r o g _ a u t o _ e x i t
*
*  This routine checks the key_inputs_idle_clk to see how long its been since we've seen a key being pressed. 
*  If we reach the "auto-exit" threshold, this routine will request an exit from the current programming mode
*  by setting "prog_step" = EXIT_PROG_MODE.  As the auto-exit condition nears, this routine will begin sounding
*  a series of warning beeps, to make the user aware that the auto-exit is close.
*----------------------------------------------------------------------------------------------------------------------*/

void check_prog_auto_exit( void )
{
	/*  Warning beeps stage yet?  */
	if ( (key_inputs_idle_secs >= AUTO_EXIT_WARNING_SECS) && (SongIsPlaying == FALSE)  )
	{
		start_song( auto_exit_warning_song );
	}

	/*  Time to auto-exit yet?  */
	if ( key_inputs_idle_secs >= AUTO_EXIT_SECS )
	{
		/*  No key activity for N seconds: Time to Auto-exit! */
		prog_step = EXIT_PROG_MODE;
		prog_substep = 0;
		/*  Note: code below will check for save...  */
	}
}



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ n u m e r i c _ b y t e _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx byte var...
*-----------------------------------------------------------------------------*/

void prog_sys_numeric_byte_var( uint8_t *sys_var_ptr,						/*  Pointer to the sys.xxx byte variable  */
										  const uint8_t sys_var_low_limit,    	/*  Lowest allowed value  */
										  const uint8_t sys_var_high_limit,    /*  Highest allowed value  */
										  const uint8_t sys_var_default_value, /*  UP+DOWN simultaneously ==> reset to default  */
										  const char *sys_var_id_msg_ptr, 	      /*  ID message pointer  */
										  const uint8_t disp_char_start_index,			/* main_disp.digit array index */
										  const uint8_t disp_width )						/* max. characters to display */
{
	//  I n i t ? 
	if ( prog_substep == 0 )
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y 
	de_low_limit = sys_var_low_limit;
	de_high_limit = sys_var_high_limit;
	de_default_value = sys_var_default_value;
   de_disp_ptr = &main_disp.digit[disp_char_start_index];	// Default was 9.
   de_disp_width = disp_width;										// Default was 3.
	do_numeric_data_entry( de_SIMPLE_NUMERIC );

	//  D i s p l a y s
	if (need_disp_update)
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
		disp_prog_step_id( sys_var_id_msg_ptr, 8 );
	}

	//  N e w   V a l u e ? 
	if ( de_got_new_value )
	{
		//  Update the byte value in system parameters record
		*sys_var_ptr = de_data_entry_value;
		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
	
}


/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ n u m e r i c _ w o r d _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx word var...
*-----------------------------------------------------------------------------*/

void prog_sys_numeric_word_var( uint16_t *sys_var_ptr,   //  Pointer to the sys.xxx byte variable
						const uint16_t sys_var_low_limit,      //  Lowest allowed value
						const uint16_t sys_var_high_limit,     //  Highest allowed value
						const uint16_t sys_var_default_value,  //  UP+DOWN simultaneously ==> reset to default
						const char *sys_var_id_msg_ptr)			//  ID message pointer
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y 
	de_low_limit = sys_var_low_limit;
	de_high_limit = sys_var_high_limit;
	de_default_value = sys_var_default_value;
	de_disp_ptr = &main_disp.digit[8];
	de_disp_width = 4;
	do_numeric_data_entry( de_SIMPLE_NUMERIC );

	//  D i s p l a y s
	if (need_disp_update)
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
		disp_prog_step_id( sys_var_id_msg_ptr, 8 );
	}

	//  N e w   V a l u e ? 
	if ( de_got_new_value )
	{
		//  Update the byte value in system parameters record
		*sys_var_ptr = de_data_entry_value;
		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
	
}



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ t i m e _ x x _ x x _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx time var...
*  The sys variable is either pure seconds or pure minutes.
*  The display and entry method is to show mm:ss or hh:mm.
*
*  NOTE: This is pure hh:mm or mm:ss variable.  It is NOT time-of-day!
*-----------------------------------------------------------------------------*/

void prog_sys_time_xx_xx_var( uint16_t *sys_var_ptr,               /*  Pointer to the sys.xxx word variable  */
										const uint16_t sys_var_low_limit,          /*  Lowest allowed value  */
										const uint16_t sys_var_high_limit,         /*  Highest allowed value  */
										const uint16_t sys_var_default_value,      /*  UP+DOWN simultaneously ==> reset to default  */
										const char *sys_var_id_msg_ptr )       /*  ID message pointer  */
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y 
	de_low_limit = sys_var_low_limit;
	de_high_limit = sys_var_high_limit;
	de_default_value = sys_var_default_value;
	de_disp_ptr = &main_disp.digit[8];
	de_disp_width = 4;
	do_numeric_data_entry( de_TIME_VALUE );

	//  D i s p l a y s
	if (need_disp_update)
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		disp_prog_step_id( sys_var_id_msg_ptr, 8 );
		
		if ( de_data_entry_step != de_REJECTING ) BIT_SET( main_disp.dec_pts, DIG9_COLON );
	}

	//  N e w   V a l u e ? 
	if ( de_got_new_value )
	{
		//  Update the byte value in system parameters record
		*sys_var_ptr = de_data_entry_value;
		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
	
}



/*-----------------------------------------------------------------------------------------------------------------
*  p r o g _ s y s _ t m p _ v a r 
*
*  This routine lets the user program a sys.xxx_tmp integer temperature variable.
*
*  N O T E :  Low/High/Default values *must* be passed here already set to CELSIUS mode if needed! 
*
*  This routine will handle F <--> C conversion of "sys_var" temperature variable, if needed,
*  but the caller *MUST* check for deg_c_mode and pass either the Fahrenheit or Celsius
*  low and high limits and default value into this routine.
*
*  This is done so we can have "nice" limits for Celsius settings, rather than simply working
*  with Fahrenheit limits converted to Celsius.  For example, Fahrenheit values might be 180�F-380�F, 
*  with a default value of 350�F.  If we simply converted these values for Celsius operation, we would
*  end up with a programming range 82�C-193�C, and a default value of 177�C.  If we have the caller
*  send us Celsius limits instead, we can specify 80�C-190�C limits, and a default of 175�C, which
*  basically just has a better appearance for someone programming in Celsius.
*
*----------------------------------------------------------------------------------------------------------------- */

void prog_sys_tmp_var( 	int16_t *sys_var_ptr,               /*  Pointer to the sys.xxx_tmp_f integer variable  */
								int16_t sys_var_low_limit,          /*  Lowest allowed value, already in CELSIUS if necessary!  */
								int16_t sys_var_high_limit,         /*  Highest allowed value, already in CELSIUS if necessary!  */
								int16_t sys_var_default_value,      /*  UP+DOWN simultaneously ==> reset to default  */
								const char *sys_var_id_msg_ptr )      /*  ID message pointer  */

//  N O T E :  Low/High/Default values *must* be passed here already in CELSIUS if needed!  (see above) 

{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  If CENTIGRADE -- convert from F to C for data entry 
		if ( deg_c_mode ) de_orig_data_value = degf_to_degc( de_orig_data_value );
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	//  NOTE: If Celsius mode, caller has passed us Celsius limits -- no need to convert
	de_low_limit = sys_var_low_limit;
	de_high_limit = sys_var_high_limit;
	de_default_value = sys_var_default_value;

	de_disp_ptr = &main_disp.digit[9];
	de_disp_width = 3;
	do_numeric_data_entry( de_SIMPLE_NUMERIC );

	//  D i s p l a y s
	if ( need_disp_update  )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		disp_prog_step_id( sys_var_id_msg_ptr, 8 );
		
		//  Display the current (data entry) temperature as "XXX �F" or "XXX �C".
		if ( de_data_entry_step != de_REJECTING )
		{
			main_disp.digit[13] = CHAR_DEGREE;
			if ( deg_c_mode ) main_disp.digit[14] = 'C';
			else main_disp.digit[14] = 'F';
		}
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Copy data entry value back into original sys variable
		if ( deg_c_mode ) *sys_var_ptr = degc_to_degf( de_data_entry_value );
		else *sys_var_ptr = de_data_entry_value;
		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     

}



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ p c n t _ v a r
*
*  This routine lets the user enter a new value for a sys.xxx "pcnt" variable.
*-----------------------------------------------------------------------------*/

void prog_sys_pcnt_var( uint8_t *sys_var_ptr,               /*  Pointer to the sys.xxx byte variable  */
								const uint8_t sys_var_low_limit,          /*  Lowest allowed value  */
								const uint8_t sys_var_high_limit,         /*  Highest allowed value  */
								const uint8_t sys_var_default_value,      /*  UP+DOWN simultaneously ==> reset to default  */
								const char *sys_var_id_msg_ptr )       /*  ID message pointer  */
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = sys_var_low_limit;
	de_high_limit = sys_var_high_limit;
	de_default_value = sys_var_default_value;

	de_disp_ptr = &main_disp.digit[9];
	de_disp_width = 3;
	do_numeric_data_entry( de_SIMPLE_NUMERIC );

	//  D i s p l a y s
	if ( need_disp_update  )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
		disp_prog_step_id( sys_var_id_msg_ptr, 8 );
		
		//  Display the current (data entry) temperature as "XXX %"
		if ( de_data_entry_step != de_REJECTING ) main_disp.digit[12] = '%';
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Copy data entry value back into original sys variable
		*sys_var_ptr = de_data_entry_value;
		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE; 
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
}



/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ l i s t _ v a r
*
*  This routine lets the user set the indicated "multiple choice" sys.xxx setting.
*  The user is allowed to step through an appropriate list of options, which are
*  tailored to the specific sys variable being programmed.  The checksum for the 
*  sys settings is recalculated as needed.
*
*  The "list code" passed here as a parameter indicates how the byte setting 
*  should be indicated --  0 = "NO",  1 = "YES",   or 0 = "OFF", 1 = "ON", etc.
*  The available list options are pretty much targetted to the various 
*  system parameter variables -- ie normal no/yes or off/on settings, plus
*  list of available language codes, and list allowing selection of �F/�C.
*-----------------------------------------------------------------------------*/

/*  NOTE: list_code values are defined in the PROG.H header file  */

void prog_sys_list_var( uint8_t  *sys_var_ptr,                  /*  Pointer to the sys.xxx byte variable  */
								const uint8_t  list_code,               /*  What type of parameter is this (see codes above)  */
								const uint8_t  default_value,           /*  Value used for "UP + DOWN simultaneously" reset...  */
								const uint8_t  max_value,               /*  highest allowed programming value...  */
								const char  *sys_var_id_msg_ptr )    /*  Parameter ID message  */

{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		de_orig_data_value = *sys_var_ptr;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = 0;
	de_high_limit = max_value;
	de_default_value = default_value;
	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
		disp_prog_step_id( sys_var_id_msg_ptr, 8 );

		//  Display the current "multiple choice" setting 
		put_ptr = &main_disp.digit[8];
		switch ( list_code )
		{
		case LIST_LANGUAGES:
			//  Display the language setting  (typ "1=ENGL", "2=FREN", etc.)
			put_text( lcode_key_text8[de_data_entry_value] );
			break;

		case LIST_MELT_OPTIONS:
			//  Display the "melt cycle option" setting  (typ "1=XXXXX", "2=YYYYY", etc.)
			put_text( melt_cycle_options_text8[de_data_entry_value] );
			break;

		case LIST_WORLD_ZONES:
			//  Display the language setting  (typ "1=US", "2=Europe","3=OTHER", etc.)
			put_text( sys_world_zone_text8[de_data_entry_value] );
			break;

		default:
			//  Display the ID message sequence in first 8 digits 
			if ( list_code == LIST_F_C )
			{
				//  "deg_c_pref" settings:  0 ==> " �F ",  1 ==> " �C "
				main_disp.digit[9] = CHAR_DEGREE;
				if ( de_data_entry_value == 0 ) main_disp.digit[10] = 'F';
				else main_disp.digit[10] = 'C';    								
			}
			/* ********************************************************
					else if ( list_code == LIST_OFF_ON )
						{   
						//  else typical "OFF" or "ON" setting...
						if ( de_data_entry_value == 0 )
							put_text( lcoded_off_text4[language_code] );
						else put_text( lcoded_on_text4[language_code] );
						}
					********************************************************* */
			else 
			{   
				//  else assume "YES" or "NO" setting...
				if ( de_data_entry_value == 0 ) put_text( lcoded_no_text4[language_code] );
				else put_text( lcoded_yes_text4[language_code] );
			}
		}

	}
	
	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Copy data entry value back into original sys variable
		*sys_var_ptr = de_data_entry_value;

		//  Now calculate new checkvalue; mark for ee save; etc
		if ( ((void*)sys_var_ptr >= (void*)&sys1) && ((void*)sys_var_ptr < (void*)((char*)&sys1+sizeof(sys1))) )
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else if ( ((void*)sys_var_ptr >= (void*)&sys2) && ((void*)sys_var_ptr < (void*)((char*)&sys2+sizeof(sys2))) )
			finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		else finish_sys3_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
		
		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;

		//  If we just edited the Data Log Trigger value, reset the trigger variables
		//        if ( list_code == LIST_DL_TRIGGERS )  dl_reset_datalog_triggers();
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
}



//-----------------------------------------------------------------------------------------------------------
//  p r o g _ s y s _ m i s c _ o p t i o n _ n o _ o r _ y e s
//
//  This routine lets the user select a NO or YES setting for the indicated sys.misc_options bit.
//-----------------------------------------------------------------------------------------------------------

void prog_sys_misc_option_no_or_yes( const uint16_t  option_mask,	//  Bit mask or bit in sys.misc_options variable
												 const char  *sys_var_id_msg_ptr )	//  Parameter ID message
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		if ( sys2.misc_options & option_mask ) de_orig_data_value = 1;
		else de_orig_data_value = 0;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = 0;
	de_high_limit = 1;

	if ( default_misc_options & option_mask ) de_default_value = 1;
	else de_default_value = 0;

	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update  )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		disp_prog_step_id( sys_var_id_msg_ptr, 8 );

		put_ptr = &main_disp.digit[8];
		if ( de_data_entry_value == 0 ) put_text( lcoded_no_text4[language_code] );
		else put_text( lcoded_yes_text4[language_code] );
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Update the bit flag in the misc_options variable
		if ( de_data_entry_value != 0 ) BIT_SET( sys2.misc_options, option_mask );
		else BIT_CLEAR( sys2.misc_options, option_mask );
		finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
}    //  end of do_intvl_tmp_step()



//-----------------------------------------------------------------------------------------------------------
//  p r o g _ s y s _ m i s c _ o p t i o n _ o p t 0 _ o r _ o p t 1
//
//  This routine lets the user select one of two text settings for the indicated sys.misc_options bit.
//  Instead of selecting between "NO" and "YES" as with the prog_sys_misc_option_no_or_yes, this routine
//  lets the caller specify two 7-character text strings for the selection options (7 displayable digits).
//
//  The "opt0" option is for the bit = 0 selection, and the "opt1" option is for the bit = 1 selection.
//  The user, however, should probably be presented with selections labeled '1' and '2' rather than '0' and '1'.
//
//  Example:  "CLOCK MODE"  opt0 = "1.AM/PM"   opt1 = "2.24-HR"
//-----------------------------------------------------------------------------------------------------------

void prog_sys_misc_option_opt0_or_opt1(	const uint16_t  option_mask,	//  Bit mask or bit in sys.misc_options variable
														const char  *opt0_text8_ptr,      //  Option text for bit = 0
														const char  *opt1_text8_ptr,      //  Option text for bit = 1
														const char  *sys_var_id_msg_ptr)  //  Parameter ID message
{

	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		if ( sys2.misc_options & option_mask ) de_orig_data_value = 1;
		else de_orig_data_value = 0;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = 0;
	de_high_limit = 1;

	if ( default_misc_options & option_mask ) de_default_value = 1;
	else de_default_value = 0;

	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		disp_prog_step_id( sys_var_id_msg_ptr, 8 );

		put_ptr = &main_disp.digit[8];
		if ( de_data_entry_value == 0 ) put_text( opt0_text8_ptr );
		else put_text( opt1_text8_ptr );
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Update the bit flag in the misc_options variable
		if ( de_data_entry_value != 0 ) BIT_SET( sys2.misc_options, option_mask );
		else BIT_CLEAR( sys2.misc_options, option_mask );
		finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     

} 


//-----------------------------------------------------------------------------------------------------------
//  p r o g _ s y s _ f r y e r _ t y p e _ b i t _ o p t 0 _ o r _ o p t 1
//
//  Lets user program one of the bits in the sys.fryer_type variable.
//
//  The "opt0" option is for the bit = 0 selection, and the "opt1" option is for the bit = 1 selection.
//  The user, however, should probably be presented with selections labeled '1' and '2' rather than '0' and '1'.
//
//  Example:  "ft_SPLIT_VAT"  opt0 = "FULL"   opt1 = "SPLIT"
//-----------------------------------------------------------------------------------------------------------

void prog_sys_fryer_type_bit_opt0_or_opt1(const uint8_t  option_mask,		//  Bit mask or bit in sys.fryer_type variable
														const char  *opt0_text8_ptr,     //  Option text for bit = 0
														const char  *opt1_text8_ptr,     //  Option text for bit = 1
														const char  *sys_var_id_msg_ptr) //  Parameter ID message
{

	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;
		if ( sys1.fryer_type & option_mask ) de_orig_data_value = 1;
		else de_orig_data_value = 0;
		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = 0;
	de_high_limit = 1;
	if ( default_fryer_type & option_mask ) de_default_value = 1;
	else de_default_value = 0;

	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		disp_prog_step_id( sys_var_id_msg_ptr, 8 );

		put_ptr = &main_disp.digit[8];
		if ( de_data_entry_value == 0 ) put_text( opt0_text8_ptr );
		else put_text( opt1_text8_ptr );
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Update the bit flag in the fryer_type variable
		if ( de_data_entry_value != 0 ) BIT_SET( sys1.fryer_type, option_mask );
		else BIT_CLEAR( sys1.fryer_type, option_mask );
		finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     
} 


//---------------------------------------------------------------------------------------
//  p r o g _ d r a i n _ v a l v e _ o p t i o n s
//
//  This routine lets the use select the split vat drain valve configuration bits
//  (sys1.fryer_type LEFT_MANUAL_DRAIN_VALVE and RIGHT_MANUAL_DRAIN_VALVE bits).
//
//  For a full vat fryer, the use can choose from "NORMAL" and "MANUAL". For a full vat
//  fryer, this routine affects only the ft_RIGHT_MANUAL_DRAIN_VALVE bit -- the LEFT bit
//  is unchanged by this routine.
//
//  For a split vat fryer, the user can choose from "NORMAL", "L-MANUAL", "R-MANUAL",
//  and "L+R MANL".  Both the LEFT and the RIGHT bits are set according to the choice.
//  "NORMAL" means both the left and right vats are motorized.
//  "L-MANUAL" means ONLY the left vat is manual -- the right vat is normal (motorized).
//  "R-MANUAL" means ONLY the right vat is manual -- the left vat is normal (motorized).
//  "L+R MANL" means BOTH the left vat and the right vat are manual.
//---------------------------------------------------------------------------------------
#if 0
// rlh
void prog_drain_valve_options( void )
{
	//  I n i t ? 
	if (prog_substep == 0)
	{
		prog_id_msg_step = 0;
		//  Set up for data entry / initialize 
		de_data_entry_step = de_INIT;

		//  Full Vat: 0 = NORMAL, 1 = MANUAL (options 2 and 3 not available)
		//  Split Vat: 0 = NORMAL, 1 = R-MANUAL, 2 = L-MANUAL, 3 = L+R MANL
		if ( sys1.fryer_type & ft_RIGHT_MANUAL_DRAIN_VALVE ) de_orig_data_value += 1;

		if ( (sys1.fryer_type & ft_SPLIT_VAT) 
				&& (sys1.fryer_type & ft_LEFT_MANUAL_DRAIN_VALVE) )
		{
			de_orig_data_value += 2;
		}
			
		//  Default value for programming
		de_default_value = 0;
		if ( default_fryer_type & ft_RIGHT_MANUAL_DRAIN_VALVE ) de_default_value += 1;
		if ( (sys1.fryer_type & ft_SPLIT_VAT)
				&& (default_fryer_type & ft_LEFT_MANUAL_DRAIN_VALVE) )
		{
			de_default_value += 2;
		}

		//  Advance past the "init" step
		prog_substep++;
	}

	//  D a t a   E n t r y
	de_low_limit = 0;
	if ( sys1.fryer_type & ft_SPLIT_VAT ) de_high_limit = 3;
	else de_high_limit = 1;
	
	do_option_select_data_entry();

	//  D i s p l a y s
	if ( need_disp_update )
	{
		//  Can step Up or Down, or press "X" to exit current prog mode.
		BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );

		if ( sys1.fryer_type & ft_SPLIT_VAT ) msg_sub_digit[0] = 'S';   //  DRAIN VALVES  (plural)
		else msg_sub_digit[0] = ' ';   //  DRAIN VALVE   (singular)
		
		disp_prog_step_id( sp_manual_drain_valve_msg, 8 );

		put_ptr = &main_disp.digit[8];
		if ( de_data_entry_value == 0 ) put_text( "NORMAL  " );
		else if ( de_data_entry_value == 1 )
		{
			if ( sys1.fryer_type & ft_SPLIT_VAT ) put_text( "R-MANUAL" );
			else put_text( "MANUAL" );    //  Full vat: right vat only, = Normal or Manual
		}
		//  Options 2 and 3 available only if Split Vat
		else if ( de_data_entry_value == 2 ) put_text( "L-MANUAL" );
		else put_text( "L+R MANL" );
	}

	//  N e w   V a l u e ?
	if ( de_got_new_value )
	{
		//  Update the bit flag in the misc_options variable
		if ( de_data_entry_value & 0x01 )
			BIT_SET( sys1.fryer_type, ft_RIGHT_MANUAL_DRAIN_VALVE );
		else BIT_CLEAR( sys1.fryer_type, ft_RIGHT_MANUAL_DRAIN_VALVE );

		if ( sys1.fryer_type & ft_SPLIT_VAT )
		{
			if ( de_data_entry_value & 0x02 )       //  (Only possible if split vat)
				BIT_SET( sys1.fryer_type, ft_LEFT_MANUAL_DRAIN_VALVE );
			else BIT_CLEAR( sys1.fryer_type, ft_LEFT_MANUAL_DRAIN_VALVE );
		}
		//  NOTE: if not split vat, left vat setting is left unchanged.

		finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );   //  new checkvalue; ee save; etc 

		//  Reset the data entry flag -- we got the new value...
		de_got_new_value = FALSE;
	}
	
	//  E x i t ?
	//  When data entry routine hits "Exit" state, its time to move on...
	if ( de_data_entry_step == de_EXIT )
	{
		prog_substep = THIS_STEP_DONE;
		if ( de_exit_key == UP_ARROW_KEY ) prog_travel_code = STEP_BACK;
		else if ( de_exit_key == RIGHT_X_KEY ) prog_travel_code = EXIT_THIS_MODE;
		else prog_travel_code = STEP_FWD;
	}     

} 
#endif


/*-----------------------------------------------------------------------------
*  p r o g _ f r y e r _ s e r i a l _ n u m
*
*  The sys.fryer_serial_num is a 9-character text array.  Standard Henny Penny
*  serial numbers follow a prescribed format: "BHyymmsss" for LOV Elec, and
*  "BUyymmsss" for LOV Gas, where "yymm" is the year and month of manufacture,
*  and "sss" is a three digit sequence number for the units built that month.
*  
*  This routine allows two methods of entering a serial number: STD and CUST.
*  When the STD format is selected, the "BH" or "BU" is already fixed, based
*  on whether the control is currently set for Gas or Elec operation.  The user
*  is then allowed to enter a four-digit "yymm" value (numeric digits only),
*  and subsequently allowed to enter a three-digit "sss" value.
*
*  If the CUST option is selected, the user is allowed to program any normal
*  alphanumeric digit into any of the nine character positions, using our
*  normal "cell-phone" text data entry.  This mode is somewhat cumbersome, as
*  it normally emphasizes text rather than numbers (have to press the "1/ABC" 
*  button four times to get the '1' digit).  But the advantage here is that
*  anything can be entered, so we should be able to enter "EXP" numbers, etc.
*-----------------------------------------------------------------------------*/

//  The yymm and seq variables are used to allow numeric entry
//  the these fields while entering a standard serial number.
static uint16_t yymm;
static uint16_t seq;

void extract_yymm_and_seq_from_serial_num( void )
{
	uint8_t i;
   uint8_t temp_byte;
	
	//  This routine initializes the yymm and seq numeric variables
	//  from the appropriate characters in the sys.fryer_serial_num.
	//  If non-numeric digits are encountered, they are treated as 0's.
	yymm = 0;
	
	for ( i = 2; i <= 5; i++ )
	{
		temp_byte = sys1.fryer_serial_num[i];
		
		if ( (temp_byte >= '0') && (temp_byte <= '9') ) temp_byte = temp_byte - '0';
		else temp_byte = 0;

		yymm = 10*yymm + temp_byte;
	}
	
	seq = 0;
	
	for ( i = 6; i <= 8; i++ )
	{
		temp_byte = sys1.fryer_serial_num[i];
		
		if ( (temp_byte >= '0') && (temp_byte <= '9') ) temp_byte = temp_byte - '0';
		else temp_byte = 0;

		seq = 10*seq + temp_byte;
	}

}

void prog_fryer_serial_num( void )
{
	//  I n i t ?
	if ( prog_substep == 0 )
	{
		prog_id_msg_step = 0;
		//  Advance past the "init" step
		prog_substep++;
	}


	//  Substates
	//  1: Edit? (show existing value, press Checkmark to edit)
	//  2: Select STD or CUST (Standard S/N or Custom)
	//  3: CUST: Cellphone-style Text entry
	//  4: STD: Enter yymm
	//  5: STD: enter seq
	//  6: STD: Save? Y/N     
	
	//  ----------  T e x t   E n t r y   M o d e  ----------
	if ( prog_substep == 1 )
	{
		//  D i s p l a y s 
		if ( need_disp_update )
		{

			//  Display the "Serial number / Edit?" prompt
			disp_prog_step_id( prog_fryer_serial_num_msg, 6 );

			main_disp.digit[5] = '*';
			memcpy( &main_disp.digit[6], sys1.fryer_serial_num, 9 );
			main_disp.digit[15] = '*';
			
			//  Blink the Checkmark button LED if serial number has never been set.
			//  (S/N after EA init is "0000000000".)  LED on steady if s/n has been set.
			if ( (blink_tmr & BLINK_2HZ) || (sys1.fryer_serial_num[0] != '0') )
				BIT_SET( misc_leds, PROG_SUBMIT_LED );
		}
		
		//  Keys not handled locally here are passed back to caller
		if ( new_key == 0 )
		{
			//  No new keys pressed
		}

		else if ( new_key == RIGHT_CHECKMARK_KEY )
		{
			//  Reset id step for when we return to legend display
			prog_id_msg_step = 0;
			start_song( good_event_song );
			prog_substep = 2;
			
			new_key = 0;
		}
		
		//  else all other keys passed back to caller for navigation, etc.
		
	}
	
	//  ----------  S e l e c t   S T D   o r   C U S T  ----------
	else if ( prog_substep == 2 )
	{
		//  D i s p l a y s 
		if ( need_disp_update )
		{
			misc_leds = 0;      //  Cancel the navigation leds from main block
			BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_TMR2_BTN_LED );
			if ( blink_tmr & BLINK_4HZ )
			{
				if ( blink_tmr & BLINK_1HZ ) BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED );
				else BIT_CLEAR( misc_leds, RIGHT_TMR2_BTN_LED );  
			}

			//  Display the "Serial number" prompt
			put_ptr = &main_disp.digit[0];
			put_text( "EDIT S/NSTD CUST" );
		}

		if ( new_key == RIGHT_CHECKMARK_KEY )
		{
			start_song( good_event_song );
			//  Init the entry stuff here...
			if ( (prog_mode_active == MFG_MODE) 
					&& (memcmp(&sys1.fryer_serial_num, "000000000", 9) == 0) )
			{
				//  If Mfg Mode & serial num never entered yet, 
				//  use current year and month as a starting point
				yymm = 100*tod_date.year + tod_date.month;
				seq = 0;
			}
			else extract_yymm_and_seq_from_serial_num();

			// STD: standard serial number
			prog_substep = 4;        
			de_data_entry_step = de_INIT;
		}
		else if ( new_key == RIGHT_X_KEY )
		{
			//  CUST: custom (alphanumeric) entry
			start_song( good_event_song );

			//  Set up for text data entry / initialize
			de_data_entry_step = de_INIT;
			//  Copy current name value into data entry variable
			memcpy( de_data_entry_text, sys1.fryer_serial_num, 9 );

			prog_substep = 3;
		}
		new_key = 0;
	}     

	//  ----------  T e x t   E n t r y   M o d e  ----------
	else if ( prog_substep == 3 )
	{
		if ( need_disp_update )
		misc_leds = 0;      //  Cancel the navigation leds from main block

		//  K e y   I n t e r c e p t e r
		//  We don't want UP or DOWN keys to work here -- just Checkmark and X
		if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
		{
			do_bad_key_sound();
			new_key = 0;
		}

		//  D a t a   E n t r y 
		de_disp_ptr = &main_disp.digit[6];
		de_disp_width = 9;
		do_text_data_entry();

		//  D i s p l a y s 
		if ( need_disp_update )
		{
			//  Display the "Serial number" prompt
			put_ptr = &main_disp.digit[0];
			put_text( lcoded_edit_text4[language_code] );
			main_disp.digit[5] = '"';
			main_disp.digit[15] = '"';
		}

		//  N e w   V a l u e ?
		if ( de_got_new_value )
		{
			//  Copy the data entry string into the serial number field
			memcpy( sys1.fryer_serial_num, de_data_entry_text, 9 );
			//  For LonWorks, inform gateway we've updated a "Vat Config" field               
			sys_record_vat_config_item_changed = TRUE;
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
			//  Reset the data entry flag -- we got the new value... 
			de_got_new_value = FALSE;
		}
		
		//  E x i t ?
		//  When data entry routine hits "Exit" state, its time to move on...
		if ( de_data_entry_step == de_EXIT )
		{
			prog_substep = 0;
		}
	}     

	//  ---------- S T D :  Y Y M M  ----------
	else if ( prog_substep == 4 )
	{
		//  I n i t ? 
		if ( de_data_entry_step == de_INIT ) de_orig_data_value = yymm;

		//  D i s p l a y s
		if ( need_disp_update )
		{
			misc_leds = 0;      //  Cancel the navigation leds from main block
			BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+PROG_SUBMIT_LED );

			//  Display the "Serial number" prompt
			put_ptr = &main_disp.digit[0];
			put_text( lcoded_edit_text4[language_code] );
			//  First 2 chars
			put_ptr = &main_disp.digit[6];
			/*
 			if ( sys1.fryer_type & ft_GAS )
				  put_text( "BU" );
			else put_text( "BH" );
			*/
			put_text( "LB" );		// "China MVE".  MVE/KVE/GVE are electric only.

			//  Last 3 chars
			put_ptr = &main_disp.digit[13];
			put_3dig( seq, ZBLANK_NO );
		}

		//  K e y   I n t e r c e p t e r
		//  The data entry routine wants UP or DOWN keys for step back / step fwd
		//  We want horizontal navigation here instead.  So we'll discard any
		//  UP/DOWN buttons that are pressed, and we'll convert Left/Right
		//  keys into the corresponding Up/Down keys that data entry expects
		if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
		{
			do_bad_key_sound();
			new_key = 0;
		}
		else if ( new_key == LEFT_ARROW_KEY ) new_key = UP_ARROW_KEY;
		else if ( new_key == RIGHT_ARROW_KEY ) new_key = DOWN_ARROW_KEY;

		//  D a t a   E n t r y
		de_low_limit = 0;
		de_high_limit = 9999;
		de_default_value = 0;
		de_disp_ptr = &main_disp.digit[8];
		de_disp_width = 4;
		do_numeric_data_entry( de_SIMPLE_NUMERIC );
		new_key = 0;   //  No keys allowed to return to outer blocks
		
		if ( need_disp_update && (de_data_entry_step <= de_UNCHANGED) )
		{
			//  We need the yymm part shown without zeroblanking
			put_ptr = &main_disp.digit[8];
			if ( blink_tmr & BLINK_2HZ ) put_4dig( yymm, ZBLANK_NO );
			else put_text( "    " );
		}

		//  N e w   V a l u e ?
		if ( de_got_new_value )
		{
			//  Save the new value in yymm and reset the flag
			yymm = de_data_entry_value;
			de_got_new_value = FALSE;
		}

		//  E x i t ?
		//  When data entry routine hits "Exit" state, its time to move on...
		if ( de_data_entry_step == de_EXIT )
		{
			if ( (de_exit_key == UP_ARROW_KEY) || (de_exit_key == RIGHT_X_KEY) )
			{    
				//  LeftArrow or X ==> go to SAVE? step
				prog_substep = 6;
			}
			else 
			{
				//  RightArrow or Checkmark ==> go to next entry step
				prog_substep = 5;
				de_data_entry_step = de_INIT;
			}
		}
	}     

	//  ---------- S T D :  S E Q  ----------
	else if ( prog_substep == 5 )
	{
		//  I n i t ? 
		if ( de_data_entry_step == de_INIT ) de_orig_data_value = seq;

		//  D i s p l a y s
		if ( need_disp_update )
		{
			misc_leds = 0;      //  Cancel the navigation leds from main block
			BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+PROG_SUBMIT_LED );

			//  Display the "Serial number" prompt
			put_ptr = &main_disp.digit[0];
			put_text( lcoded_edit_text4[language_code] );
			//  First 2 chars
			put_ptr = &main_disp.digit[6];
			/*
 			if ( sys1.fryer_type & ft_GAS )
				  put_text( "BU" );
			else put_text( "BH" );
			*/
			put_text( "LB" );		// "China MVE".  MVE/KVE/GVE are electric only.

			//  Middle 4 chars
			put_ptr = &main_disp.digit[8];
			put_4dig( yymm, ZBLANK_NO );
		}

		//  K e y   I n t e r c e p t e r
		//  The data entry routine wants UP or DOWN keys for step back / step fwd
		//  We want horizontal navigation here instead.  So we'll discard any
		//  UP/DOWN buttons that are pressed, and we'll convert Left/Right
		//  keys into the corresponding Up/Down keys that data entry expects
		if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY) )
		{
			do_bad_key_sound();
			new_key = 0;
		}
		else if ( new_key == LEFT_ARROW_KEY ) new_key = UP_ARROW_KEY;
		else if ( new_key == RIGHT_ARROW_KEY ) new_key = DOWN_ARROW_KEY;

		//  D a t a   E n t r y
		de_low_limit = 0;
		de_high_limit = 999;
		de_default_value = 0;
		de_disp_ptr = &main_disp.digit[13];
		de_disp_width = 3;
		do_numeric_data_entry( de_SIMPLE_NUMERIC );
		new_key = 0;   //  No keys allowed to return to outer blocks

		if ( need_disp_update && (de_data_entry_step <= de_UNCHANGED) )
		{
			//  We need the seq part shown without zeroblanking
			put_ptr = &main_disp.digit[13];
			if ( blink_tmr & BLINK_2HZ ) put_3dig( seq, ZBLANK_NO );
			else put_text( "   " );
		}

		//  N e w   V a l u e ?
		if ( de_got_new_value )
		{
			//  Save the new value in seq and reset the flag
			seq = de_data_entry_value;
			de_got_new_value = FALSE;
		}

		//  E x i t ?
		//  When data entry routine hits "Exit" state, its time to move on...
		if ( de_data_entry_step == de_EXIT )
		{
			if ( de_exit_key == UP_ARROW_KEY )
			{    
				//  LeftArrow ==> go to previous entry step
				prog_substep = 4;
				de_data_entry_step = de_INIT;
			}
			else 
			{
				//  RightArrow, Checkmark, or X ==> go to SAVE? step
				prog_substep = 6;
			}
		}
	}     

	//  ----------  S T D :  S a v e ?  Y e s / N o  ----------
	else if ( prog_substep == 6 )
	{
		//  D i s p l a y s 
		if (need_disp_update)
		{
			misc_leds = 0;      //  Cancel the navigation leds from main block
			BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );

			BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED+RIGHT_TMR2_BTN_LED );
			if ( blink_tmr & BLINK_4HZ )
			{
				if ( blink_tmr & BLINK_1HZ ) BIT_CLEAR( misc_leds, RIGHT_TMR1_BTN_LED );
				else BIT_CLEAR( misc_leds, RIGHT_TMR2_BTN_LED );  
			}

			//  Display the "Serial number" prompt
			put_ptr = &main_disp.digit[0];
			put_text( "SAVE ?   YES NO" );
		}

		if ( new_key == RIGHT_CHECKMARK_KEY )
		{
			start_song( good_event_song );
			// Save the new serial number into the real deal
			sys1.fryer_serial_num[0] = 'L';		// "China MVE" -- electric only.
			sys1.fryer_serial_num[1] = 'B';
			put_ptr = &sys1.fryer_serial_num[2];
			put_4dig( yymm, ZBLANK_NO );
			put_3dig( seq, ZBLANK_NO );
			//  For LonWorks, inform gateway we've updated a "Vat Config" field               
			sys_record_vat_config_item_changed = TRUE;
			finish_sys1_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );
			start_song( data_entry_accept_song );
			//KeyBeepSeq = 0; <- Should no longer be needed, start_song handles now.

			//  Exit back to initial step
			prog_substep = 0;
		}
		else if ( new_key == RIGHT_X_KEY )
		{
			//  Simply exit without saving BH/yymm/seq
			prog_substep = 0;
		}
		else if ( new_key == LEFT_ARROW_KEY )
		{
			//  Back up to the SEQ entry step
			prog_substep = 5;
			de_data_entry_step = de_INIT;
		}
		else if ( new_key == RIGHT_ARROW_KEY )
		{
			//  Circle around to the YYMM entry step
			prog_substep = 4;
			de_data_entry_step = de_INIT;
		}
		new_key = 0;
	}     

	//  -----------------------------------------------------

	//  else invalid?
	else {
		prog_substep = 0;
	}

}




/*----------------------------------------------------------------------------------------------------------------
*  d o _ s y s _ o r _ t o t a l _ i n i t _ s t e p
*
*  This rtn gives the user the option to perform a System init (Sp Prog mode) or Total init (Tech/Mfg).
*---------------------------------------------------------------------------------------------------------------- */

#define SYS_INIT_HOLD_16THS  47    /*  Sys init (user accessible) counts 3.. 2.. 1.. using real seconds  */
#define TOT_INIT_HOLD_16THS  23    /*  Total init (tech/mfg mode) counts 3.. 2.. 1.. faster (1/2 seconds)  */


uint8_t do_sys_or_total_init_step( const uint8_t init_type ) /*  'S' = System Init (retain stats information)  */
/*  'T' = Total Init (factory init -- reset stats)  */
{

	uint8_t didInitialization = FALSE;
   uint8_t temp_byte;
	
	/*  I n i t ?  */
	/* Set up the template, limits, data entry options, etc */
	if ( prog_substep == 0 )
	{
		/*  reset the id display stuff  */
		prog_id_msg_step = 0;
		prog_substep++;
	}

	/*  W h a t   S u b s t e p ?   */
	/*   1 -- waiting for user to press a number button.          */
	/*   2 -- user is holding a number button "init in 3..2..1"   */
	/*  3,4 -- actually in process of performing the init.        */
	/*  5,6 -- displaying the "done" message                      */
	
	switch ( prog_substep )
	{
		/* --------------------- S t e p   1 : -------------------- */
		/*  Normal legend display -- not really doing anything yet. */
	case 1:
		/*  W a i t i n g   f o r   b u t t o n   */
		if ( need_disp_update )
		{
			//  NOTE: Caller is responsible for lighting navigation leds (left/right, etc.)
			if ( blink_tmr & BLINK_2HZ )
			BIT_SET( misc_leds, MENU_SELECT_LED );

			/*  Display the id message  */          
			if ( init_type == 'T' )
			{
				disp_prog_step_id( tech_total_init_id_msg, 8 );
			}
			else 
			{  
				//  SP PROG init doesn't re-init prod records...
				disp_prog_step_id( sp_sys_init_msg, 8 );
			}

			put_ptr = &main_disp.digit[8];
			put_text( "INIT" );
		}
		
		//  Push-and-hold right checkmark button to do the init...
		if ( new_key == RIGHT_CHECKMARK_KEY )
		{
			//  Remember which key we are working with...
			//   the user must continue to hold it.
			prog_hold_key = new_key;
			//  Go to the "init in 3..2..1" substep
			prog_substep = 2;
			//  Reset id message so its fresh when we return
			prog_id_msg_step = 0;
			//  Start the "press and hold" delay timer
			if ( init_type == 'T' ) prog_tmr = TOT_INIT_HOLD_16THS;
			else prog_tmr = SYS_INIT_HOLD_16THS;
			new_key = 0;
		}
		//  Else all other keys (navigation keys) passed back to caller

		break;
		
		
		/* -------------------- S t e p   2 : ------------------- */
		/*  User is holding button -- counting down "3.. 2.. 1..  */
	case 2:
		/*  "I n i t   i n   3..2..1.. "  */
		/*  Reject any new key presses here... */
		if ( get_key() ) do_bad_key_sound();
		
		/*  See if the user is still holding the number button  */
		if ( key_is_pressed(prog_hold_key) == FALSE )
		{
			/*  User is NOT still holding the number button:     */
			/*   Cancel pending init, back to "waiting" substep  */
			prog_substep = 1;
		}
		
		/*  Else key IS still being held.  Time to do init yet?  */
		else if ( prog_tmr == 0 )
		{
			/*  YES!  Timer has counted down to 0.       */
			/*  Advance to the "initializing" substeps.  */
			prog_substep = 3;
		}
		/*  Else still holding the key -- do the "init in 3..2..1.." display  */
		else if ( need_disp_update )
		{
			//  Turn off any navigation key leds...
			BIT_CLEAR( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+DOWN_ARROW_LED+UP_ARROW_LED+PROG_EXIT_LED );

			if ( blink_tmr & BLINK_4HZ )
			{
				/*  "Pending" display -- Blink ON phase...  */
				/*      S Y S   I N I T       I N   3       */
				/*      _ _ _ _ _ _ _ _ _ _ _ _ _ _ _ _     */
				put_ptr = &main_disp.digit[0];
				put_text( "SYS INIT  IN x" );
				if ( init_type == 'T' )
				{
					put_ptr = &main_disp.digit[0];
					put_text( "TOT" );
				}
				
				/*  Tot Init counts down fast...      (16hz >> 3) = 2 hz  */
				/*  Sys Init counts down real time... (16hz >> 4) = 1 hz  */
				temp_byte = prog_tmr >> 3;
				if ( init_type != 'T' ) temp_byte = temp_byte >> 1;
				main_disp.digit[13] = '1' + temp_byte;
				/*  Sound the speaker in synch with display  */
				disp_io_req_spkr_tone = USER_DEF_TONE;
			}     
		}
		//  K e y   H a n d l e r 
		//  discard any keys pressed during this step
		new_key = 0;

		break;
		

		/* ----------------- S t e p   3 : ------------------- */
		/*  Performing the actual initializations.             */
	case 3:
		//  For TOTAL INIT in Mfg Mode (incl EA mode)...
		if ( prog_mode_active == MFG_MODE )
		{
			//  Reset the activity log, so when the USB stick is inserted we only copy over real
			//  activity log events that have been logged from this point on...
			al_reset_activity_log();

			//  Also, tell AIF board to clear the "oil in pan" flag
			//  (Otherwise new units arrive with "IS THERE OIL IN PAN" prompt)
			//aif_i_emptied_the_pan = 3;    //  Send info out in next 3 msgs to AIF
		}

		alog_add_to_activity_log (0, log_USER_INIT, prog_mode_active, 0);  // cjv.
		
		//  FOR McDONALDS: ALL inits will re-init the product records!
		//  (For my general market equipment, init in Sp Prog does *not* init prods)
		rt_user_init_cnt++;

		//  For TOTAL init -- we also reset the statistics! (ie only in Tech/Mfg mode).
		//  (Note: This will zero out the user_init_count we just incremented above.)
		if ( init_type == 'T' )
		{
			//  Reset the stats information 
			st_reset_all_stats_and_save();     // <-- This includes resetting Usage info
		}
		
		//  Initialize the system settings, begin the save operation
		//  Note: Init routine will take care of init for Split or Full vat, etc.
		init_sys_settings_and_save();      //  this inits, sets "need to save", etc.

		//  Initialize all product records also... (sets each record for "need to save", etc.)
		init_all_prods_and_save();

		//  Make sure brand new unit (init in Mfg mode) resets filter cycles
		reset_all_filter_vars();

		//  Reset filter states, filter menu, etc.
		om_reset_all_oil_mgmt_states();

		//  Totally reset the error checking system (both sides)
		//  Reset recovery faults, latched errors, etc.
		tot_reset_err_checking_sys();

		//  Also, we want a brand new fryer to start out asking "Is Pot Filled?"
		left_vat.is_pot_filled_code = ipf_NEED_CONFIRMATION;
		right_vat.is_pot_filled_code = ipf_NEED_CONFIRMATION;

		//  Advance to the next substep
		prog_substep++;

		/* >>> For now, execute a fixed delay for the init's,  */
		/*  ie waiting for saves to EEPROM, etc.               */
		prog_tmr = 32;    /*  2 seconds  */
		/*  <<<  */

		/*    V  V  V    Fall through to step 4 display stuff...  */
		

		/* ------------------ S t e p   4 : ------------------- */
		/*  Waiting for the EEPROM saves to be completed.       */
	case 4:
		/*  Display some "init -- working" indication while waiting  */
		if ( need_disp_update )
		{
			//  Turn off any navigation key leds...
			BIT_CLEAR( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+DOWN_ARROW_LED+UP_ARROW_LED+PROG_EXIT_LED );

			put_ptr = &main_disp.digit[9];
			if ( blink_tmr & BLINK_4HZ ) put_text( "-INIT-" );
			else put_text( "-    -" ); 
		}

		/*  Perform a fixed delay...  should be long enough to save to eeprom...  */
		if ( prog_tmr == 0 ) prog_substep++;

		//  K e y   H a n d l e r 
		//  discard any keys pressed during this step
		new_key = 0;

		break;
		

		/* ------------------ S t e p   5 : ------------------- */
		/*  Reset the "cook" state variables, etc.              */
	case 5:
		/*  Inits all done -- reset to default product record for cook,  */
		/*  indicate we need to update cook_product record from the      */
		/*  ram array, and reset the cook state to "init".  The cook     */
		/*  state ctrl rtns will update from ram array when appropriate. */
		left_side.cook_tmr[0].prod_num = 99;   /*  We'll assign invalid product numbers to each side here  */
		left_side.cook_tmr[1].prod_num = 99;   /*  to force the "reset_cook_state" to init to defaults...  */
		right_side.cook_tmr[0].prod_num = 99;
		right_side.cook_tmr[1].prod_num = 99;

		//  "init go melt" makes sure we don't start out in Filtering mode or menu
		left_vat.fryer_mode = fm_INIT_GO_MELT;
		right_vat.fryer_mode = fm_INIT_GO_MELT;
		reset_cook_state_ctrl( &left_side, RESET_Q_TMRS );
		reset_cook_state_ctrl( &right_side, RESET_Q_TMRS );

		/*  Advance to the next substep  */
		prog_tmr = 2*16;   /* Show "* done *" for 2 seconds */
		prog_substep++;

		/*    V  V  V    Fall through to step 6 display stuff...  */
		
		/* ------------------ S t e p   6 : ------------------- */
		/*  Display the "init is done" indication.              */
	case 6:
		/*  "DONE" Msg display...   */
		if ( need_disp_update )
		{
			//  Turn off any navigation key leds...
			BIT_CLEAR( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED+DOWN_ARROW_LED+UP_ARROW_LED+PROG_EXIT_LED );

			put_ptr = &main_disp.digit[2];
			put_text( "INIT   *DONE*" );
			disp_io_req_spkr_tone = USER_DEF_TONE;
		}

		/*  At end of "done" message, go back to 1st step...                */
		/*  (Product fetch will probably be completed before msg is done.)  */
		if ( prog_tmr == 0 )
		{	
			//  If internal memory card is missing or non-responsive, signal a fresh error message.
			if ( eeSdMemoryCardReady == FALSE )
			{
				ee_eeprom_card_error_yna = YN_YES;
			}          
			else didInitialization = TRUE;
			
			prog_substep = 1;
		}

		//  K e y   H a n d l e r 
		//  discard any keys pressed during this step
		new_key = 0;

		break;

	default:
		/*  Else invalid???  */
		prog_substep = 0;

	}  /* end of switch */

	return (didInitialization);

}

/*-----------------------------------------------------------------------------
*  p r o g _ s y s _ c t r l _ p o s i t i o n _ i d
*
*  This routine is based on prog_sys_numeric_byte_var but modified for the control
*  id position.
*-----------------------------------------------------------------------------*/

void prog_sys_ctrl_position_id( void )       /*  ID message pointer  */
{
  //  I n i t ?
  if ( prog_substep == 0 )
  {
    prog_id_msg_step = 0;
    //  Set up for data entry / initialize
    de_data_entry_step = de_INIT;
    de_orig_data_value = sys2.my_ctrl_posn_id;
    //  Advance past the "init" step
    prog_substep++;
  }

  //  D a t a   E n t r y
  de_low_limit = 1;
  de_high_limit = 5;
  de_default_value = 1;
  de_disp_ptr = &main_disp.digit[11];
  de_disp_width = 1;
  do_numeric_data_entry( de_SIMPLE_NUMERIC );

  //  D i s p l a y s
  if (need_disp_update)
  {
    // MFG mode uses a different navigation scheme than normal modes.
    // It handles the led lighting on its own.
    if ( prog_mode_active != MFG_MODE )
    {
      //  Can step Up or Down, or press "X" to exit current prog mode.
      BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
    }
    disp_prog_step_id( dc_my_ctrl_posn_id_msg, 8 );
  }

  //  N e w   V a l u e ?
  if ( de_got_new_value )
  {
    // Update control position id in sys record.
    sys2.my_ctrl_posn_id = de_data_entry_value;

    // Update alternated device id as well.
    if ( sys1.fryer_type & ft_SPLIT_VAT )
      sys2.my_alt_device_id = sys2.my_ctrl_posn_id + 20;      // Split.
    else sys2.my_alt_device_id = sys2.my_ctrl_posn_id + 10;   // Full.

    //  Now calculate new checkvalue; mark for ee save; etc
    finish_sys2_edit_and_save( PROG_SYS_SAVE_DELAY_16THS );

    //  Reset the data entry flag -- we got the new value...
    de_got_new_value = FALSE;
  }

  //  E x i t ?
  //  When data entry routine hits "Exit" state, its time to move on...
  if ( de_data_entry_step == de_EXIT )
  {
    prog_substep = THIS_STEP_DONE;
    if ( de_exit_key == UP_ARROW_KEY )
      prog_travel_code = STEP_BACK;
    else if ( de_exit_key == RIGHT_X_KEY )
      prog_travel_code = EXIT_THIS_MODE;
    else prog_travel_code = STEP_FWD;
  }
}




/*  end of file  */


