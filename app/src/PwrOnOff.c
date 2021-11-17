/* *********************************************************************** */
/*                                                                         */
/*                          P w r O n O f f . C                            */
/*                                                                         */
/*  This file supplies the routines that take care of the controller still */
/*  being powered even when the power switch is in the OFF position, etc.  */
/* *********************************************************************** */

#define  FILE_PwrOnOff_C



#include "MyDefs.h"
#include "LegacyMain.h"
#include "FryrMode.h"
#include "Products.h"
#include "DigInp.h"
#include "OutpCtrl.h"    /*  Heat output control  */
#include "SpkrCtrl.h"    /*  Some modes generate sound on transitions  */
#include "DefXXXXX.h"    /*  Default and Customer-specific settings  */
#include "Prog.h"        /*  Clear Prog mode on pwr down, Ability to activate prod during pwr down.  */
#include "PuIntro.h"     /*  Activate/Deactivate pwr up intro mode  */
#include "Filter.h"      /*  Filter status and tracking variables...  */
#include "Errors.h"      /*  Error status variables...  */
#include "Display.h"
#include "KeyInp.h"
#include "Put.h"    
#include "Misc.h"
#include "ProgMenu.h"
#include "ActivityLog.h"
#include "PwrOnOff.h"


extern void check_pwr_up_activations( void );


/*  E X T E R N A L   R O U T I N E S   */

extern void  do_tmp_info_disp_override( void );
extern void  activate_next_tmp_info_step( void );



//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)


// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)


// #pragma memory=default

 
//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)


// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================
 





/*   V A R I A B L E   D E C L A R A T I O N S    */

uint8_t req_pwr_sw_on_off_ignore;

/*  These values define the minimun ON and OFF times before the state machine below will transition
 *  to the opposite state: ie ON-to-OFF, or OFF-to-ON.  These values help avoid multiple transitions
 *  that could otherwise occur due to switch bounce on the power switch, etc.  */
#define MIN_PWR_ON_16THS  (16)

#define MIN_PWR_OFF_16THS (16)



/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = dataseg( PwrOnOff_NVRam )



// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */





/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma function=banked

// #pragma codeseg( PwrOnOff_Code )



/*---------------------------------------------------------------------------------------
*  p u _ i n i t 0 _ p w r _ o n _ o f f _ m o d e _ c t r l 
*                                                  (called BEFORE interrupts are enabled)
*
*  This routine performs power-up initialization of the cooking states control
*  system.
*--------------------------------------------------------------------------------------*/
void pu_init0_pwr_on_off_mode_ctrl( void )

     {
     //  This "init" routine is called right at power-up, before interrupts 
     //  are enabled and before the Main Loop is running.

     //  DON'T INIT the timer here -- just validate it.  On the Off-to-On transition below, we start
     //  the timer with a minimum "on" time (min time to be in ON state before transition back to OFF).
     //  We would like the timer to keep running here through the power-up sequence.
     if ( left_vat.pwr_on_off_tmr_16hz > MIN_PWR_ON_16THS )
          left_vat.pwr_on_off_tmr_16hz = MIN_PWR_ON_16THS;

     if ( right_vat.pwr_on_off_tmr_16hz > MIN_PWR_ON_16THS )
          right_vat.pwr_on_off_tmr_16hz = MIN_PWR_ON_16THS;

     //  DON'T INIT the value of "fryer_on_off_mode" here! -- just validate it.
     //  Once we get past the "p_up_init_xxx" calls and make it to the Main Loop code, the
     //  on/off status will be evaluated each time through the main loop.  If the value is
     //  invalid here and we pick the wrong init value, we will transition to the correct
     //  value within a second or so.
     if ( (left_vat.fryer_on_off_mode != fm_FRYER_OFF) && (left_vat.fryer_on_off_mode != fm_FRYER_ON) )
          left_vat.fryer_on_off_mode = fm_FRYER_OFF;

     if ( (right_vat.fryer_on_off_mode != fm_FRYER_OFF) && (right_vat.fryer_on_off_mode != fm_FRYER_ON) )
          right_vat.fryer_on_off_mode = fm_FRYER_OFF;
      
     }




/*-----------------------------------------------------------------------------------------------------------
 *  d e t e r m i n e _ p w r _ o n _ o r _ o f f 
 *
 *  This switch monitors the sys.soft_psw setting and the input_status_flags.ISF_PWR_SW_IS_ON bit to 
 *  determine whether or not the fryer is currently in the ON or OFF stats.  Fryers which have a "hard"
 *  power switch are ALWAYS in the ON state.  Fryers with a "Soft" power switch will be ON or OFF based
 *  on the status of the power switch.
 *
 *  NOTE: When an OFF to ON transition is noted this routine will change the "pwr off mode" flag to NO
 *  and then will actually force a hardware reset by calling the "force_system_reset()" routine.
 *-----------------------------------------------------------------------------------------------------------*/

void determine_pwr_on_or_off( vat_data_type *this_vat )
{
	//  Note: the "pwr_on_off_tmr_16hz" is used to implement a minimum time in the ON or OFF
	//  state before flipping back to the other state.  Mainly, this reduces the chance of
	//  bounce on the power switch being logged as multiple power ups.

	// -----------------  T h i s   V a t   C u r r e n t l y   O F F  ----------------------
	if ( (*this_vat).fryer_on_off_mode == fm_FRYER_OFF )
	{
		//  Currently in OFF mode: Is switch now ON?  
		//  If so, generate a soft power on.  Since this is only a logic change,
		//  and we don't do any kind of hardware reset, we don't need to check
		//  eeprom or communications first -- this won't mess them up.
		if ( ((*this_vat).virtual_on_off_switch != 0) && ((*this_vat).pwr_on_off_tmr_16hz == 0) )
		{
			//  - - -  T u r n i n g   O n  - - -
			//  Switch to "ON" mode and start a "minimun ON state" timer
			//  (Need to do this *after* checking for Off/Off above)
			(*this_vat).fryer_on_off_mode = fm_FRYER_ON;
			(*this_vat).pwr_on_off_tmr_16hz = MIN_PWR_ON_16THS;
			alog_add_to_activity_log( this_vat, log_SOFT_PWR_ON, 0, 0 );

			//  These all need to be reset on a Soft power up...
			//(*this_vat).jib_auto_fill_timeout = FALSE;
			//(*this_vat).add_oil_pulse_cnt = 0;
			(*this_vat).err_report_step = 0;
			//  If we need "is pot filled" confirmation, 
			//  make sure we start out fresh on a new "is pot filled?" prompt.
			if ( (*this_vat).is_pot_filled_code > 0 ) 
				(*this_vat).is_pot_filled_code = ipf_NEED_CONFIRMATION;

			//  Reset the Recovery Test state.  Warm start? or Start new test?
			(*this_vat).recovery_test_state = rts_INIT;
			
			//  If currently executing a REAL (hard) power up, then the
			//  resume_or_reset_fryer_mode() routine will get called for both sides
			//  when pwr_up_delay expires. (Don't want to call before pwr up delay
			//  ends anyway.) Else this is just soft pwr up so we need to call 
			//  resume/reset manually here for this side.
			if ( pwr_up_delay == FALSE )
				resume_or_reset_fryer_mode( this_vat );      // also: cold start flag...

			//  Activate the "fake" pwr up display (all 8888's),
			//  unless we are in middle of clean-out mode (i.e. just started heating)
			if ( (*this_vat).oil_mgmt_mode != CLEAN_OUT )
				(*this_vat).fake_pwr_up_intro_code = 1;

		}
	}

	// -----------------  T h i s   V a t   C u r r e n t l y   O N  ----------------------
	else if ( (*this_vat).fryer_on_off_mode == fm_FRYER_ON )
	{
		//  Currently in ON mode: Is switch now OFF?
		if ( ((*this_vat).virtual_on_off_switch == 0) && ((*this_vat).pwr_on_off_tmr_16hz == 0) )
		{
			//  - - -  T u r n i n g   O f f  - - -
			(*this_vat).fryer_on_off_mode = fm_FRYER_OFF;
			//  Start a "minimun OFF state" timer
			(*this_vat).pwr_on_off_tmr_16hz = MIN_PWR_OFF_16THS;

			KeyBeepSeq = 0;
			
			alog_add_to_activity_log( this_vat, log_SOFT_PWR_OFF, 0, 0 );

			//  DeActivate the pwr up intro mode (in case it was on)
			//  Normally, we kill all these things when pwr switch goes off...
			pwr_up_intro_code = 0;
			(*this_vat).fake_pwr_up_intro_code = 0;
			
			//  Also, cancel any program mode that may have been active...
			//  (Except don't mess with flash control mode or Mfg Mode -- Mfg handled by Main loop.)
			if (( prog_mode_active != MFG_MODE ) && ( prog_mode_active != FLASH_SOFTWARE_MODE))
			{	
				prog_mode_active = 0;
			}	
			tmp_info_disp_code = 0;

		}
	}

	else 
	{
		//  Invalid???  Simply assign the "off" mode to assure a valid value.
		//  If pwr switch is actually on, we'll soon transition to ON again.
		(*this_vat).fryer_on_off_mode = fm_FRYER_OFF;
	}
}




/*  end of file  */


