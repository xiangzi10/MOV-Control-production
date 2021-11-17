/* *********************************************************************** */
/*                                                                         */
/*                           E r r o r s . C                               */
/*                                                                         */
/*  This file provides the routines that perform periodic error checking   */
/*  operations -- both hardware errors and data errors, etc.               */
/* *********************************************************************** */

#define  FILE_Errors_C

#include <stdint.h>

#include "MyDefs.h"

#include "ActivityLog.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "DefXXXXX.h"
#include "DigInp.h"
#include "eeFileIo.h"
#include "Errors.h"
#include "FryrMode.h"
#include "KeyInp.h"
#include "LegacyMain.h"
#include "Misc.h"
#include "OutpCtrl.h"
#include "Products.h"
#include "Prog.h"        /*  Check for Mfg Mode error exemptions  */
#include "SpkrCtrl.h"
#include "Stats.h"
#include "SysParms.h"

/* TT code: include header */
#include "GatewayDataCollector.h"


//  This flag is set (in a timer interrupt routine) at a predetermined rate
//  to indicate that we need to update the error status variables.

uint8_t  need_to_check_sys_errs_1hz;


/*  E R R O R   F L A G S :    */
/*  These flags should hold the value YES_FLAG or NO_FLAG -- any other value  */
/*  invalid.   This reduces the chances of signalling an error when in fact   */
/*  that error was not really detected, but came about by noise altering the  */
/*  value of the error flag itself.                                           */

//  Global Errors -- control error, applies to both sides

// extern uint8_t  voltage_24vac_error_yn;    //  No 24VAC at start of interlock chain -- fuse blown? 

uint8_t  cpu_too_hot_error_yn;      //  CPU controller temperature too high -- actively 
                                    //  set YES or NO at each call to error checking...

//  Some errors messages are retracted once the user acknowledges them,
//  even if the error condition still exists.  For example, once the user
//  acknowledges a level sensor error, the message goes away.  However, we
//  do want the message to repeat every so often, if the error condition
//  still exists.  Otherwise, only the guy that turns the fryer on will
//  ever see the error.  And 24 hour stores might never see a second error msg.
//  These timers are reset when the indicated error is acknowledged by the user.


uint8_t  err_comm_failed_yna;   //  Ring comm. network failure (display) handling.
uint16_t secs_since_comm_err_ackd;      // Only one flag -- global error


//uint8_t  err_rotary_valve_failed_yna;     //  Rotary valve failed, not useable

/*  e x t e r n a l   v a r i a b l e s  */

/*  The high limits are defined in the DEFxxxxx.C (custom settings) file,  */
/*  so that the trip limits can be lowered for special "low temp" units.   */
/*  (ie units that can only be programmed to 250ï¿½F, for example, should    */
/*  have a comparably-lowered software high limit value.)                  */


/*  =========  S O N G S ,   T E X T ,   M E S S A G E S  ==========  */

/*  -------------- W a r n i n g s   D i s a b l e d ---------------  */
/*  Normally, each of these "xxxx_xxx[]" definitions generates a      */
/*  "Warning[27]: Size of extern object 'xxxx_xxx' unknown" message.  */
/*  We'll disable warnings momentarily -- just for the extern const   */
/*  song/text/message externs -- then enable warnings again below.    */
// #pragma warnings=off 

//  T e x t 

//  M e s s a g e s

//  S o u n d s   /   S o n g   p l a y i n g
extern const song_type error_siren_song[];

// #pragma warnings=default      
/*       Warnings back on (subject to "-w" command line option)       */
/*  ================================================================  */




/*   V A R I A B L E   D E C L A R A T I O N S    */



/*  p o t _ t m p _ t o o _ h o t _ c n t
 *  Without special handling, a temperature probe that is being connected or disconnected will generally 
 *  trip a false E-5 / pot tmp too hot error on the way going from a good reading to an open circuit,
 *  or going from open circuit to a good reading.  These errors are very transitional -- lasting perhaps
 *  a fraction of a second -- but the false error lasts long enough to show up in the error log,
 *  and sometimes to be visible on the display as well.
 *
 *  This error count will track the software high-limit (over-temperature) condition each time the
 *  "check_for_sys_errs()" routine is called.  Rather than signalling E-5 at the instant the
 *  temperature is seen over the limit, the error checking routine will delay the E-5 error long enough
 *  to see if it's really an E-6 error that we are witnessing.  If it really is an E-5 overheat condition,
 *  the error will be signalled within a second or so.  Otherwise, the E-6 error will be recognized and
 *  will be signalled before the E-5 ever activates.  Similar handling will occur when a known E-6 error
 *  transitions back to a good reading.  */

//  left_vat.oil_tmp_too_hot_cnt, right_vat.oil_tmp_too_hot_cnt declared in FryrMode.h
 


static  uint8_t i;


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( Errors_Code )

// #pragma function=banked


//---------------------------------------------------------------------------------------
//  e r r _ c o d e _ t e x t 8
//
//  This routine returns a pointer to an 8-character text string (with NUL in 9th char)
//  that briefly describes the nature of the error code passed here.
//---------------------------------------------------------------------------------------
const char *err_code_text8( uint8_t sys_err_code )
{
	char *char_ptr;

	switch ( sys_err_code )
	{
	case 0:   char_ptr = "        ";     break;       //  No error
	case 4:   char_ptr = "CPU HOT ";     break;
	case 5:   char_ptr = "OIL HOT ";     break;
	case 6:   char_ptr = "PROBE ER";     break;
	case 10:  char_ptr = "HI LIMIT";     break;
	case 15:  char_ptr = "DRN OPEN";     break;
	case 18:  char_ptr = "LVL SNSR";     break;
	case 20:  char_ptr = "IGN ERR ";     break;
	case 21:  char_ptr = "SLO HEAT";     break;
	case 22:  char_ptr = "NO HEAT ";     break;
	case 31:  char_ptr = "ELMTS UP";     break;
	case 41:  char_ptr = "MEMRY ER";     break;
	case 46:  char_ptr = "EEPRM ER";     break;
	case 47:  char_ptr = "A-TO-D  ";     break;
	case 48:  char_ptr = "INP SYS ";     break;
	//   case 54:  char_ptr = "TMP CRCT";     break;      //  Assume E-54b
	case 61:  char_ptr = "MOV COMM";     break;
	case 70:  char_ptr = "DRN JMPR";     break;      //  Assume E-70C
	case 81:  char_ptr = "E-STOP  ";     break;
	case 82:  char_ptr = "SEL-VALV";     break;
	case 83:  char_ptr = "PRESSURE";     break;
	case 93:  char_ptr = "24V TRIP";     break;      //  Assume E-93A
	default:  char_ptr = "ERROR   ";     break;
	}
	return( char_ptr );
}



//---------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ v a t _ e r r _ c h e c k i n g _ s y s
//                                                 (called BEFORE interrupts are enabled)
//
//  This routine handles normal "power up" initialization of the error system for
//  the indicated vat.  We generally count on the existing error code values being 
//  preserved by the capacitor backed-up RAM and we don't necessarily reset error
//  codes here.  If we had an existing E-99, doing this avoids logging a false "E-99 OK" 
//  at power up immediately followed by another E-99 (assuming the error condition
//  still exists).
//
//  If we have an existing error code (from when we powered down) acknowledge it,
//  just as if the user had pressed a button to acknowledge it.  Many users will
//  cycle the power if they see an error code, so we must handle this action (pwr off
//  and back on) just the same as an "acknowledge" of the error code.
//---------------------------------------------------------------------------------------
static void pu_init0_vat_err_checking_sys( vat_data_type *this_vat )
{
	//  If we have an existing error code (from when we powered down) acknowledge it.
	//  Many users will cycle the power in response to seeing an error code.
	//  Exception:  No E46C acknowledge by cycling power button.  E46C - missing micro SD card.
	if ((this_vat->sys_err_code == E46_EEPROM_ERROR) && (this_vat->sys_err_letter == 'C' ))
	{
		// Don't Ack.	
	}	
	else if ( this_vat->sys_err_code > 0 )
   {
      ack_sys_err_code( this_vat );
   }

	//  We will keep the "confirm pot filled" flag through a power down (unless invalid).
	//  If flag gets set during soft power off mode, the user will be prompted
	//  "is pot filled" at next power up.
	if ( this_vat->is_pot_filled_code != 0 )
	{
		this_vat->is_pot_filled_code = ipf_NEED_CONFIRMATION;
	}
	
	this_vat->drain_open_clk_1hz = 0;

	//  Reset the low-level tracking variables
	this_vat->oil_tmp_too_hot_cnt = 0;
}



//---------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ e r r _ c h e c k i n g _ s y s   
//                                                 (called BEFORE interrupts are enabled)
//
//  Takes care of initializing the error monitoring system and all related variables.  
//---------------------------------------------------------------------------------------
void pu_init0_err_checking_sys( void )
{
	//  Note: we DON'T reset most things -- count on backed-up RAM to hold "old"
	//  error status from last time we were running.  If error still exists, we
	//  will have continuous error and therefore will not log a new one.

	//  These routines "acknowledge" current error if appropriate.  Many users
	//  cycle power to the fryer if they see an error code, so if it is a "one-time"
	//  type error display -- like E-41, etc. -- we want the pwr off/pwr on to
	//  acknowledge that error and make it disappear.
	pu_init0_vat_err_checking_sys( &left_vat );
	pu_init0_vat_err_checking_sys( &right_vat );
}
     

//---------------------------------------------------------------------------------------
//  t o t _ r e s e t _ v a t _ e r r _ c h e c k i n g _ s y s
//
//  This routine resets all error flags and related variables local to the
//  indicated vat.  It DOES NOT reset global errors or errors for the "other" vat.
//---------------------------------------------------------------------------------------
static void tot_reset_vat_err_checking_sys( vat_data_type *this_vat )
{
	//  THIS VAT:
	//  Reset all the individual error flags
	this_vat->oil_tmp_sensor_error_yn = YN_NO;
	this_vat->oil_tmp_too_hot_error_yn = YN_NO;
	this_vat->high_limit_error_yn = YN_NO;
	this_vat->elements_are_up_error_yn = YN_NO;
	this_vat->drain_open_error_yn = YN_NO;
	this_vat->drain_jumper_missing_error_yn = YN_NO;
	this_vat->recovery_test_error_yna = YN_NO;
	this_vat->hf_heat_failure_yn = YN_NO;
	//  Reset the monitoring variables to begin a new monitoring period
	oc_reset_heat_failure_vars( this_vat );

	//this_vat->bulkDisposeError = FALSE;
	//this_vat->prev_bulkDisposeError = FALSE;

	//  Reset "latched" flags generated from other modules 
	this_vat->gas_ctrl_err_yn = YN_NO;

	//  We will keep the "confirm pot filled" flag through a power down (unless invalid).
	//  If flag gets set during soft power off mode, the user will be prompted
	//  "is pot filled" at next power up.
	if ( this_vat->is_pot_filled_code != 0 )
	{
		this_vat->is_pot_filled_code = ipf_NEED_CONFIRMATION;
	}
	//  Reset the low-level tracking variables
	this_vat->oil_tmp_too_hot_cnt = 0;

	//  Reset the overall system error codes
	this_vat->sys_err_code = E0_NO_ERROR;

	//  Make sure the real-time error event code for this vat is reset also
	if ( this_vat == &left_vat ) rt_left_err_event_yn = YN_NO;
	else rt_right_err_event_yn = YN_NO;

	//  Reset the Error Report Step also...
	this_vat->err_report_step = 0;
}


//---------------------------------------------------------------------------------------
//  t o t _ r e s e t _ e r r _ c h e c k i n g _ s y s
//
//  This routine resets all error monitoring variables for both vats, plus resets
//  all "latched" errors, etc., like the recovery faults, etc.  This routine should
//  be called when we do an initialize operation, to completely reset all error stuff.
//---------------------------------------------------------------------------------------
void tot_reset_err_checking_sys( void )
{
	//  GLOBAL: Reset the global error flags
	cpu_too_hot_error_yn = YN_NO;

   // Ring comm.
   err_comm_failed_yna = YN_NO;

	//  GLOBAL: Data Corruption errors...
	sys_data_total_loss_yn = YN_NO;
	for ( i = 0; i <= MAX_PROD_INDEX; i++ )
	{
		prod_data_total_loss_yn[i] = YN_NO;
	}

	//  Reset all error monitoring variables
	tot_reset_vat_err_checking_sys( &left_vat );
	tot_reset_vat_err_checking_sys( &right_vat );

	//  Force existing errors to be logged.
	left_vat.prev_sys_err_code = 0;
	right_vat.prev_sys_err_code = 0;

	//  Clear out all accumulated recovery faults
	left_vat.recovery_test_state = rts_INIT;
	right_vat.recovery_test_state = rts_INIT;
	left_vat.recovery_test_secs = 0;
	left_vat.last_recovery_test_secs = 0;
	left_vat.consec_recovery_faults_cnt = 0;
	right_vat.recovery_test_secs = 0;
	right_vat.last_recovery_test_secs = 0;
	right_vat.consec_recovery_faults_cnt = 0;
	
	// Clear uSD card errors.
	ee_eeprom_card_error_yna = YN_NO;
	ee_eeprom_write_error_yna = YN_NO;
}


//---------------------------------------------------------------------------------------
//  a c k _ s y s _ e r r _ c o d e
//
//  This routine acknowledges the current sys_err_code for the indicated vat.
//  The presumption is that an error code is presently being displayed, and that the
//  user has pressed a button or performed some other action that we take to be an
//  acknowledgement of the error code.
//
//  This routine will change the error reporting status to "ack'd", which will silence
//  the audible error siren.  In addition, some error codes (latched errors) are 
//  manually reset here when they are acknowledged. 
//---------------------------------------------------------------------------------------

void ack_sys_err_code( vat_data_type *this_vat )
{
	//  !!! NOTE !!!
	//  This routine can be called from "pu_init0_vat_err_checking_sys()" routine,
	//  so it can be called before interrupts have even been activated.
	//  Most of the time, however, it is called from a user-io error display routine.

	//  Note that this error has been acknowledged
	this_vat->err_report_step = ERS_USER_ACKD;

	//  Cut off the error siren immediately...
	if ( SongIsPlaying && (SongStartPtr == &error_siren_song[0]) )
	{
		SongIsPlaying = FALSE;
	}

	//  If xxxkey is UP or DOWN -- pass it back to error-io main block below for handling.
	//  (Press and hold UP+DOWN to activate programming modes.)
	//  Otherwise, if xxxkey pressed here has no other function in error mode, simply discard 
	//  the xxxkey now to keep from getting "bad_key_sound" from error-io main.
	if ( (new_key == DOWN_ARROW_KEY) || (new_key == UP_ARROW_KEY)    // Prog menus
			|| (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )   // Info mode
	{
		//  leave key code in new_key for return to main block...
	}
	else new_key = 0;

	//  Latched error flags are flags set by error detection routine, cleared by user
	//  acknowledge.  If we are dealing with such a latched error flag, reset it now.

	//  Gas control/ignition error?
	//  User must press a Start/Stop button to clear the error & retry ignition...
	if ( this_vat->sys_err_code == E20_GAS_CTRL_FAILURE )
	{
		//  Gas control routine will notice the gas_ctrl_error flag has been reset,
		//  and will automatically reset and retry as appropriate.
		this_vat->gas_ctrl_err_yn = YN_NO;
		this_vat->sys_err_code = E0_NO_ERROR; 
	}

	//  Heat Failure?  (heating, but not seeing expected temperature rise)
	else if ( this_vat->sys_err_code == E22_HEAT_FAILURE )
	{
		//  Reset the latched error code
		this_vat->hf_heat_failure_yn = YN_NO;
		this_vat->sys_err_code = E0_NO_ERROR; 

		//  Reset the monitoring variables to begin a new monitoring period
		oc_reset_heat_failure_vars( this_vat );
	}

   //  R I N G    C o m m   F a i l e d
   //  The Ring Comm error code is latched so that it can be "acknowledged", and
   //  then disabled (won't repeat) until next power up.  Set error code to "ACKD".
   else if ( (*this_vat).sys_err_code == E61_COMM_FAILED )
        {
        //  Set code = ACKD (acknowledged).  New error code can only be activated
        //  if code = NO.  Code is reset to NO only at power up, or if RING comm
        //  link is observed to be good again.
        err_comm_failed_yna = YN_ACKD;
        (*this_vat).sys_err_code = E0_NO_ERROR;
        secs_since_comm_err_ackd = 0;
        }

	//  Recovery Fault?
	else if ( this_vat->sys_err_code == E21_SLOW_RECOVERY )
	{
		this_vat->recovery_test_error_yna = YN_ACKD;    //  Acknowledged
		this_vat->sys_err_code = E0_NO_ERROR;
		//  Reset the repeat delay timer.  If 2 or more consecutive recovery faults,
		//  we'll repeat the message every hour until a Tech resets in Level 3.
		this_vat->recovery_fault_msg_delay_secs = RECOVERY_FAULT_REPEAT_SECS;
	}        

	//  EEPROM (FILE) ERROR
	else if ( this_vat->sys_err_code == E46_EEPROM_ERROR )
	{
		if ( this_vat->sys_err_letter == E46W_WRITE_FAILED )
		{
		  ee_eeprom_write_error_yna = YN_ACKD;
		}
		else
		{
		  ee_eeprom_card_error_yna = YN_ACKD;
		}
		this_vat->sys_err_code = E0_NO_ERROR;
	}	        

   //  Data corruption error?
   else if ( this_vat->sys_err_code == E41_DATA_LOSS )
   {
      if ( this_vat->sys_err_letter == E41S_SYS_DATA )
      {
         //  Reset the "sys data total loss" flag...  The sys record itself was already
         //  fixed (re-initialized) by the sys mgr routine as soon as it found the error.
         sys_data_total_loss_yn = YN_NO;
      }
      else if ( this_vat->sys_err_letter == E41P_PROD_DATA )
      {
			//  Note: product record itself gets re-initialized as soon as the product mgr
        	//  found the error.  We simply need to reset the error reporting "latched" flag...
		  	if ( this_vat->sys_err_data == LOST_MULTIPLE_PRODUCTS )  // More than 2 bad product records were found.
			{
				for ( i = 0; i <= MAX_PROD_INDEX; i++ )
				{	
					prod_data_total_loss_yn[i] = YN_NO;		//  Reset ALL the "data total loss" flags
				}	
			}
			else // 1 or 2 bad product records were found.
			{         
				//  Else must be product data loss (data byte indicates which product, 1..39)
         	if ( this_vat->sys_err_data <= MAX_PROD_INDEX )
         	{
            	prod_data_total_loss_yn[this_vat->sys_err_data] = YN_NO;
				}   
			}	
      }
      // Now clear the error code -- has been acknowledged
		// Since E41's are global errors, clear both sides if match.
		if ( left_vat.sys_err_code == E41_DATA_LOSS )
		{	
			left_vat.sys_err_code = E0_NO_ERROR;
		}
		if ( right_vat.sys_err_code == E41_DATA_LOSS )
		{	
			right_vat.sys_err_code = E0_NO_ERROR;
		}
   }
}


//---------------------------------------------------------------------------------------
//  c h e c k _ f o r _ s y s _ e r r s _ 1 h z
//
//  This routine takes care of updating the error monitoring system related variables,
//  including updating the individual error flags as well as assigning the highest
//  priority error to the "sys_err_code" variable.
//
//  This routine is typically called from the Main Loop 1 times per second.
//---------------------------------------------------------------------------------------

#define ACKD_ERR_REPEAT_SECS  (4*60*60)      //  Repeat msg every 4 hours if error persists

void check_for_sys_errs_1hz( vat_data_type *this_vat )

{

	//  NOTE: This routine is called once per second from the Main Loop

	//  A c k ' d   e r r o r s :   T i m e   t o   a l l o w   r e p e a t ?
	//  We have a few messages that go away once the message is acknowledged,
	//  even if the error condition persists.  We would like those errors to
	//  periodically repeat every few hours.

	//  Global errors -- incr when handling right vat
   //  Global errors -- incr when handling right vat
   if ( (secs_since_comm_err_ackd < 0xFFFF) && (this_vat == &right_vat) )
   {
        secs_since_comm_err_ackd++;
   }

	//  Heat Failure?  Detect problems where we are trying to heat but we
	//  don't see the temperature going up like it should.  This can happen
	//  on elec fryer if big power cord is unplugged or dislodged.
	//  (Rtn sets this_vat.hf_heat_failure_yn to YN_YES if problem detected)
	oc_monitor_heat_failure_1hz( this_vat );

	//  Note: "misc Heat Err Enabled" bit is checked by the monitor routine.
	//        We might disable the heat fail error if it turns out to
	//        generate nuisance errors (false errors), or we might also want
	//        to disable it on a demo box, for example.  


	//  Controller Temperature (w/ 1 deg hysteresis)
	if ( cpu_tmp.user_value > cpu_tmp_high_limit_f )
	{
		cpu_too_hot_error_yn = YN_YES;
	}	
	else if ( cpu_tmp.user_value < cpu_tmp_high_limit_f )
	{	
		cpu_too_hot_error_yn = YN_NO;
	}	

	//  Mechanical High Limit error...
	if ( this_vat->input_status & fm_HIGH_LIMIT_IS_OPEN )
	{
		//  If the high limit tripped just now, assess (and latch) a letter
		//  that describes the situation leading up to the trip:
		if ( this_vat->high_limit_error_yn != YN_YES )
		{
			//  E-10F if currently doing any kind of Filter operation
			if ( (this_vat->oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE)
					&& (this_vat->oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
			{	
				this_vat->high_limit_error_letter = 'F';
			}	
			//  E-10C if currently Cooking when high limit tripped
			else if ( this_vat->cooking_right_now )
			{	
				this_vat->high_limit_error_letter = 'C';
			}	
			//  E-10Y if user said "YES" to "Is Pot Filled?" less than 5 minutes ago
			//  E-10D if Autofilter finished by ctrl detecting oil filled, less than 5 minutes ago
			else if ( this_vat->possible_high_limit_cause_secs < phlc_MAX_SECS )
			{	
				this_vat->high_limit_error_letter = this_vat->possible_high_limit_cause_code;
			}	
			//  E-10M if vat was in Melt mode when high limit tripped
			else if ( this_vat->fryer_mode == fm_MELT_MODE )
			{	
				this_vat->high_limit_error_letter = 'M';
			}	
			//  E-10A if oil tmp is at or above 300ï¿½F when high limit tripped
			else if ( this_vat->oil_tmp_f > phlc_CODE_A_TMP )
			{	
				this_vat->high_limit_error_letter = 'A';
			}	
			//  E-10B if oil tmp is below 300ï¿½F when high limit tripped
			else
			{	
				this_vat->high_limit_error_letter = 'B';
			}	
		}
		
		//  High limit is currently tripped
		this_vat->high_limit_error_yn = YN_YES;

		//  Force vat to -OFF- mode anytime high limit is open.
		//  Also, set the flag that will prompt "Is Pot Filled?" before we resume heating.
		//  (Maybe high limit tripped because user was dry-firing?)
		if ( prog_mode_active != MFG_MODE )
		{
			this_vat->virtual_on_off_switch = 0;
			this_vat->is_pot_filled_code = ipf_NEED_CONFIRMATION;
		}
	}
	else this_vat->high_limit_error_yn = YN_NO;

   //  R I N G   C o m m u n i c a t i o n :
   //  Latched error code.  Only signal once, when we go from "good" to "failed".
   //  Once user ack's, we set code to "YN_ACKD", so message disappears and we
   //  don't keep repeating it.  We reset to "NO" at hard pwr up, so if Ring comm
   //  is failed, we'll get an error message at each hard pwr up.
   //  However, if condition persists, we'll repeat Err Msg every few hours.
	if ( mvcCommFailed )
	{
		//  If error == NO, --> YES.  If error == ACKD (err_comm_failed_yna = YN_ACKD),
		//  leave as is, except if ACKD for > some time period, repeat the error.
		if ( (err_comm_failed_yna == YN_NO) || (secs_since_comm_err_ackd > ACKD_ERR_REPEAT_SECS) )
		{
			err_comm_failed_yna = YN_YES;
		}
	}
	else 
	{    
		//  AIF Comm is good right now -- clear the error
		err_comm_failed_yna = YN_NO;
	}

   //  D r a i n   V a l v e
	//  Manual-drain vats have drain valve switches, and can have E-15 errors.
	//  If user leaves valve open when it shouldn't be, we'll signal error.

	//  Drain Open produces error ONLY if pwr switch is on.  We'll wait until end of
	//  power delay, in case user is closing drain at same time as power on again, or
	//  in case user accidentally turns pwr sw on during filter instead of pump sw, etc.
	//  Also, don't give error if we are doing some kind of filter operation.
	if ( (this_vat->input_status & fm_DRAIN_SW_IS_OPEN)
			&& (this_vat->fryer_on_off_mode == fm_FRYER_ON) && !(pwr_up_delay)
			&& !((this_vat->oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE)
				&& (this_vat->oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) )
	{
		this_vat->drain_open_error_yn = YN_YES;
		//  Warn everybody "there might be oil in the filter pan"
		//aif_i_put_oil_into_pan = 3;   //  Send info out in next 3 msgs to AIF
	}
	else
	{
		this_vat->drain_open_error_yn = YN_NO;
	}
	//  Manual drain valves cannot have E-70C "Drain Jumper Missing" errors
	this_vat->drain_jumper_missing_error_yn = YN_NO;

	//  E l e m e n t s   U p ?    o r   N o   D r a f t ?   I g n i t i o n ?
	//  (Electric) Elements Tilt Switch and (Gas) Vacuum Switch are same input
	if ( sys1.fryer_type & ft_GAS )
	{
		//  Gas Ignition errors are monitored and activated by the gas control
		//  routines in OutpCtrl.C.  State machine will set errors when appropriate.
		
		//  Gas fryer can't have "elements are up" error
		this_vat->elements_are_up_error_yn = YN_NO;
	}

	else 
	{
		//  ELEC: Elements are up: error if fryer is ON except in Filtering mode
		//  (i.e. filtering mode keeps heat off even if the vat is "ON")
		if ( (this_vat->input_status & fm_ELEMENTS_UP_OR_NO_DRAFT)
				&& (this_vat->fryer_on_off_mode == fm_FRYER_ON)
				&& (this_vat->oil_mgmt_mode <= FILTER_IDLE)			// <-- not filtering
				&& !(pwr_up_delay) )
		{
			this_vat->elements_are_up_error_yn = YN_YES;
		}
		else 
		{
			this_vat->elements_are_up_error_yn = YN_NO;          
		}
		//  Elect fryer can't have "gas ignition" errors
		this_vat->gas_ctrl_err_yn = YN_NO;
	}


	//  A n y t i m e   d r a i n   i s   o p e n . . .
	//  Also, set the latched "confirm filled" flag.  Anytime we see the drain is open,
	//  we will insist -- after it is closed -- that the user confirms the pot is filled
	//  with oil.  This confirm flag retains an error condition until user confirms.
	//  EXCEPT: Not in Mfg Test Mode -- Mfg mode has it's own error handling, etc.
	if ( prog_mode_active != MFG_MODE )
	{
		if ( this_vat->input_status & fm_DRAIN_SW_IS_OPEN )
		{
			//  Drain is OPEN right now
			this_vat->is_pot_filled_code = ipf_NEED_CONFIRMATION;
		}
	}


	//  F r y p o t   t e m p e r a t u r e
	if ( this_vat->oil_tmp_status >= AINP_FAILED )
	{
		//  S e n s o r   i s   f a i l e d
		this_vat->oil_tmp_sensor_error_yn = YN_YES;
		//  Since we know the sensor is failed, keep the "overheat" error inactive,
		//  and keep the overheat cnt variable held at 0 so it can help us avoid false
		//  E-5's when the sensor returns to a good reading.
		this_vat->oil_tmp_too_hot_error_yn = YN_NO;
		this_vat->oil_tmp_too_hot_cnt = 0;
	}
	else 
	{
		//  S e n s o r   o k a y  -- see if shortening is too hot
		this_vat->oil_tmp_sensor_error_yn = YN_NO;
		//  C h e c k   " T o o   H o t "
		//  We'll postpone activating overheat error until we've seen oil_tmp > limit
		//  for about two seconds.  This helps us avoid signaling (and logging) false
		//  E-5's when we are actually on the way to an E-6 error (ie probe unplugged),
		//  or when we had an E-6 and are now returning to a good probe reading again.
		if ( this_vat->oil_tmp_f >= oil_tmp_high_limit_f )
		{
			if ( this_vat->oil_tmp_too_hot_cnt < 5 )
			{
				this_vat->oil_tmp_too_hot_cnt++;
			}
		}
		else 
		{
			if ( this_vat->oil_tmp_too_hot_cnt > 0 ) 
			{	
				this_vat->oil_tmp_too_hot_cnt--;
			}	
		}
		//  This routine is called 1 time per second.  We'll allow the error detection
		//  cnt to increment to a maximum of 5 (ie 5 seconds).  We'll signal error when
		//  count reaches or exceeds 3 (3 seconds), and we'll the remove error when
		//  count drops below 2.  This will put a little bit of hysterisis into the error
		//  logging, so a temperature right at the limit won't oscillate back and forth
		//  between "error" and "no error".
		if ( this_vat->oil_tmp_too_hot_cnt >= 3 )
		{	
			this_vat->oil_tmp_too_hot_error_yn = YN_YES;
		}	
		else if ( this_vat->oil_tmp_too_hot_cnt <= 1 )
		{	
			this_vat->oil_tmp_too_hot_error_yn = YN_NO;
		}	
		//  Else for count = 2: leave error condition in current state -- on or off
	}


	//  ==========  S u m m a r i z e   s y s t e m _ e r r o r _ c o d e  ==========
	//  Now set the overall "system error code" to highest priority error, if any, and 
	//  decide if we need to request a system shutdown or not.  The priority of errors
	//  is based strictly on order we check them here.

	//  During power up delay, we'll let the code above analyze the current error
	//  conditions, but we'll wait until things stabilize (at end of pwr up delay)
	//  before we'll allow new errors to activate and be logged.
	if ( pwr_up_delay == FALSE )
	{
		//  H i g h e s t   P r i o r i t y   E r r o r ?
		//  To save code: Assume we'll have a "shutdown" error.  If we get through the
		//  "serious" error checks without any hits, we'll rescind that shutdown back to 
		//  "FALSE"... ie warning level error, or no error at all
		this_vat->sys_err_requires_heat_shutdown = TRUE;

		// >>> FIX THIS COMMENT.  cjv.			
		//  Save a copy of the "previous" error code for comparison next time we come back.
		//  (Need to do this here at end to avoid re-logging existing errors at pwr up.
		//   Otherwise, first pass through at end of pwr up delay will re-log errors.)
		this_vat->prev_sys_err_code = this_vat->sys_err_code;
		
		this_vat->sys_err_global = FALSE;
		this_vat->sys_err_code = E0_NO_ERROR;
		this_vat->sys_err_letter = ' ';
		this_vat->sys_err_data = 0;
		
		//  First of all, is a-to-d malfunctioning?
		if ( ad_abnormal_yn == YN_YES )    // This flag set/reset by scan_analog_inps_16hz routine
		{
			this_vat->sys_err_global = TRUE;
			//  If a-to-d & shift regs both malfunctioning, assume MISO input is messed up: "Inputs System Error"
			if ( shift_regs_abnormal_yn == YN_YES )
			{
				this_vat->sys_err_code = E48_INPUTS_FAILURE;      //  E-48 can also be set below...
			}   
			//  Else a-to-d malfunctioning but shift regs ok: must be a-to-d or 12v/5v supply to a-to-d
			else this_vat->sys_err_code = E47_A_TO_D_FAILURE;
		}

		//  Is CPU overheated?  (high priority because overheated CPU could lead to other false errors)
		else if ( cpu_too_hot_error_yn == YN_YES )
		{
			this_vat->sys_err_global = TRUE;
			this_vat->sys_err_code = E4_CPU_TOO_HOT;
			this_vat->sys_err_data = cpu_tmp.user_value;
		}

		//  Are we able to read the shift registers? (buttons and opto's)  (Note: E-48 can also be set above...)
		else if ( shift_regs_abnormal_yn == YN_YES ) //  Set/reset by SPI1ReadDigitalInputs.
		{                                            
			this_vat->sys_err_global = TRUE;             //  If *all* shift registers read in as 0x00, then we
			this_vat->sys_err_code = E48_INPUTS_FAILURE; //  assume that the MISO data line is grounded somehow.
		}

		else if ( this_vat->high_limit_error_yn == YN_YES )
		{
			this_vat->sys_err_code = E10_MECH_HIGH_LIMIT;
			//  The "letter" identifies the scenario surrounding the high limit trip:
			//  'F' = filtering,  'C' = cooking right now, 
			//  'Y' = YES to Is Pot filled < 5 minutes ago
			//  'D' = AutoFilter finished, ctrl detected oil was refilled, < 5 minutes ago
			//  'M' = Melt mode,  'A' = at/above 300ï¿½F,   'B' = below 300ï¿½F
			this_vat->sys_err_letter = this_vat->high_limit_error_letter;
			this_vat->sys_err_data = this_vat->oil_tmp_f;
		}

		else if ( this_vat->oil_tmp_sensor_error_yn == YN_YES )
		{
			this_vat->sys_err_code = E6_OIL_TMP_SENSOR_FAILED;
			if ( this_vat->oil_tmp_status == AINP_OPEN )
			{	
				this_vat->sys_err_letter = E6A_OPEN;     /*  "E-6 A" = Probe error, open circuit  */
			}
			else if ( this_vat->oil_tmp_status == AINP_SHORTED )
			{	
				this_vat->sys_err_letter = E6B_SHORTED;  /*  "E-6 B" = Probe error, short circuit  */
			}	
		}

		else if ( this_vat->drain_jumper_missing_error_yn == YN_YES )
		{    //  Normal, motorized valves only
			this_vat->sys_err_code = E70_WIRING_ERR;
			this_vat->sys_err_letter = E70C_DRAIN_JUMPER;
		}

		else if ( this_vat->drain_open_error_yn == YN_YES )
		{    //  Manual drain valves only
			this_vat->sys_err_code = E15_DRAIN_OPEN_ERR;
		}

		else if ( this_vat->elements_are_up_error_yn == YN_YES )
		{
			this_vat->sys_err_code = E31_ELEMENTS_ARE_UP;
		}

		else if ( this_vat->gas_ctrl_err_yn == YN_YES )
		{
			this_vat->sys_err_code = E20_GAS_CTRL_FAILURE;

			if ( this_vat->gas_ctrl_failure_id == gcfi_FAN_SENSOR_STUCK_CLOSED )
			{	
				this_vat->sys_err_letter = E20A_FAN_SW_STUCK_CLOSED;
			}	
			else if ( this_vat->gas_ctrl_failure_id == gcfi_FAN_NO_RESPONSE )
			{	
				this_vat->sys_err_letter = E20B_FAN_FAILURE;
			}	
			else if ( this_vat->gas_ctrl_failure_id == gcfi_IGN_MOD_NO_FLAME_DETECT )
			{	
				this_vat->sys_err_letter = E20D_IGNITION_FAILURE;
			}	
		}

		else if ( this_vat->oil_tmp_too_hot_error_yn == YN_YES )
		{
			this_vat->sys_err_code = E5_OIL_TMP_TOO_HOT;
			this_vat->sys_err_data = this_vat->oil_tmp_f;
		}

		else 
		{
			//  N o   s e r i o u s   e r r o r s . . .
			//  If we get to this block of code, we DON'T have any serious errors.  
			//  Take back that shutdown request.
			this_vat->sys_err_requires_heat_shutdown = FALSE;
			
			//  These codes are basically "warning" level errors -- we can keep the fryer
			//  operating.  In the case of data loss errors, the trashed product records or
			//  sys record have already been "fixed" (re-initialized) by their manager
			//  routines -- the routines which signalled the error to us.  We basically are
			// just reporting the errors after the fact, so shutting down would serve no purpose.

         // Ring comm. failure?
			if ( err_comm_failed_yna == YN_YES )
			{
				(*this_vat).sys_err_global = TRUE;
				(*this_vat).sys_err_code = E61_COMM_FAILED;
			}

			//  Heat Failure?  (heating, but not seeing expected temperature rise)
			else if ( this_vat->hf_heat_failure_yn == YN_YES )
			{
				this_vat->sys_err_code = E22_HEAT_FAILURE;
			}

			else if ( this_vat->recovery_test_error_yna == YN_YES )
			{
				this_vat->sys_err_code = E21_SLOW_RECOVERY;
			}

			//  Recovery test *reminder* message.  If two bad recoveries in a row,
			//  then we repeat the error message every hour until service guy resets.
			else if ( (this_vat->consec_recovery_faults_cnt >= 2)
					&& (this_vat->recovery_fault_msg_delay_secs == 0)
					&& (this_vat->fryer_on_off_mode == fm_FRYER_ON)
					&& (this_vat->cooking_right_now == FALSE) )
			{
				this_vat->sys_err_code = P202_RECOVERY_FAULT_REMINDER;
			}

			else if ( ee_eeprom_write_error_yna == YN_YES )
			{
				this_vat->sys_err_global = TRUE;
				this_vat->sys_err_code = E46_EEPROM_ERROR;
				this_vat->sys_err_letter = E46W_WRITE_FAILED;
			}

			else if ( ee_eeprom_card_error_yna == YN_YES )
			{
				this_vat->sys_err_global = TRUE;
				this_vat->sys_err_code = E46_EEPROM_ERROR;
				this_vat->sys_err_letter = E46C_MEMORY_CARD_ERROR;
			}			
			
			else if ( sys_data_total_loss_yn == YN_YES )
			{
				this_vat->sys_err_global = TRUE;
				this_vat->sys_err_code = E41_DATA_LOSS;
				this_vat->sys_err_letter = E41S_SYS_DATA;
			}
			else 
			{
				//  See if any of the "product data total loss" flags are set...
				uint8_t  prodsLostCount;
				prodsLostCount = prodGetProdTotalLossCount();

				if ( prodsLostCount > 2 )
				{
					//  More than 2 products lost -- probably after a reflash.  Note all in one message.
					this_vat->sys_err_global = TRUE;
					this_vat->sys_err_code = E41_DATA_LOSS;
					this_vat->sys_err_letter = E41P_PROD_DATA;
					this_vat->sys_err_data = LOST_MULTIPLE_PRODUCTS;
				}
				else if ( prodsLostCount > 0 )
				{            
					//  If only 1 or 2 products lost, identify individually.  Find the first one.
					i = first_prod_num;
					while ( (i <= MAX_PROD_INDEX) && (this_vat->sys_err_code == E0_NO_ERROR) )
					{
						if ( prod_data_total_loss_yn[i] == YN_YES )
						{
							//  Found a data loss error!
							this_vat->sys_err_global = TRUE;
							this_vat->sys_err_code = E41_DATA_LOSS;
							this_vat->sys_err_letter = E41P_PROD_DATA;
							//  Data identifies which product... index 0..39
							this_vat->sys_err_data = i;
						}
						i++;
					}
				}	
			}
		}	

		//  Manage the error reporting situation.   If no error now, keep error reporting
		//  step = 0.  If we have a "new" error code, reset error report step to 0, so
		//  we are sure to generate a beep and new message for the new error code.
		if ( this_vat->sys_err_code == E0_NO_ERROR )
		{
			this_vat->err_report_step = 0;      //  No error now -- reset the reporting step

			//  If we previously had an error code, log the fact that the error has vanished.
			if ( (this_vat->prev_sys_err_code > 0) && (this_vat->prev_sys_err_code <= MAX_E_CODE) )
			{
				alog_add_to_activity_log( this_vat, E0_NO_ERROR, this_vat->prev_sys_err_code, 0 );
			}
		}
		
		else if ( this_vat->sys_err_code != this_vat->prev_sys_err_code )
		{
			//  * N E W *  E r r o r   t o   r e p o r t !
			this_vat->err_report_step = 0;

			//  Log this error -- if it *is* an error.  (ie don't log "prompt" codes...)
			//  Also, don't log any errors while in Mfg Mode... Lots of "normal" errors...
			if ( (this_vat->sys_err_code <= MAX_E_CODE) && (prog_mode_active != MFG_MODE) )
			{
				//  Log the error event... Next update of stats record will record 
				//  timestamp, error code, and subcode into the error log.
				if ( this_vat == &left_vat )
				{
					rt_left_err_event_yn = YN_YES;
					rt_left_err_event_code = left_vat.sys_err_code;
					rt_left_err_event_letter = left_vat.sys_err_letter;
					rt_left_err_event_data = left_vat.sys_err_data;
					rt_left_err_event_global = left_vat.sys_err_global;
				}
				else 
				{
					rt_right_err_event_yn = YN_YES;
					rt_right_err_event_code = right_vat.sys_err_code;
					rt_right_err_event_letter = right_vat.sys_err_letter;
					rt_right_err_event_data = right_vat.sys_err_data;
					rt_right_err_event_global = right_vat.sys_err_global;
				}
				
				// Special handling for logging half scale adc bit value.
				if (this_vat->sys_err_code == E47_A_TO_D_FAILURE)
				{
					//  Log the ERROR code and subcode into the Activity Log
					alog_add_to_activity_log( this_vat, this_vat->sys_err_code, 
														this_vat->sys_err_letter, abnormalHalfScaleADCBits );
				}
				else // otherwise, normal error logging.
				{	
					/* TT code: add alarms */
					if(this_vat->sys_err_code == E5_OIL_TMP_TOO_HOT) {

						/* TT code： Get alarm */
						if ( this_vat == &left_vat )
						{
							gd_alarms.temp_high_alarm.left_alarm_sta = TRUE;
						}
						else
						{
							gd_alarms.temp_high_alarm.right_alarm_sta = TRUE;
						}
					}

					//  Log the ERROR code and subcode into the Activity Log
					alog_add_to_activity_log( this_vat, this_vat->sys_err_code, 
														this_vat->sys_err_letter, this_vat->sys_err_data );

				}
			}
		}

		//  Save a copy of the "previous" error code for comparison next time we come back.
		//  (Need to do this here at end to avoid re-logging existing errors at pwr up.
		//   Otherwise, first pass through at end of pwr up delay will re-log errors.)
		//          this_vat->prev_sys_err_code = this_vat->sys_err_code;

	}
}


//---------------------------------------------------------------------------------------
//  d i s a b l e _ l e f t _ s i d e _ s y s _ e r r s
//
//  When operating in Full Vat mode, this routine is called to keep all the
//  left-side errors disabled.
//
//---------------------------------------------------------------------------------------
void disable_left_side_sys_errs( void )
{
	//  Keep all left-vat error flags reset
	tot_reset_vat_err_checking_sys( &left_vat );
}


     

//  end of file


