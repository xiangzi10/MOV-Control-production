/* *********************************************************************** */
/*                                                                         */
/*                          O u t p C t r l . C                            */
/*                                                                         */
/*  This file provides the routines and variables used to control the      */
/*  outputs to the air heaters, radiant heaters, rotor, and fan.           */
/* *********************************************************************** */

#define  FILE_OutpCtrl_C

#include "MyDefs.h"
#include "LegacyMain.h"
#include "FryrMode.h"    /*  Log Idle/Preheat/Cook/Hold times...  */
#include "Products.h"    /*  Product's definitions needed for Stats...  */
#include "SysParms.h"
#include "Analog.h"      /*  Current temperatures  */
#include "Display_public.h"
#include "Display.h"     /*  Routine below takes care of the heat led  */
#include "Stats.h"       /*  Stats values, hours log, etc  */
#include "Defxxxxx.h"    /*  Max operating temperatures -- could be unit specific  */
#include "Errors.h"      /*  Error status flags  */
#include "DigInp.h"      /*  Digital inputs -- interlock monitors, etc.  */
// #include "IDGasCtl.h"    /*  Induced Draft Gas control routines  */
#include "HeatCtrl.h"    /*  Heat output on/off control routines  */
#include "PwrOnOff.h"
#include "CookMode.h"
#include "om_OilMgmt.h"
//#include "aif_FilterCtrlBd.h"
#include "mvcMovCom.h"

#include "Prog.h"
#include "SpkrCtrl.h"
#include "Misc.h"
#include "ActivityLog.h"
#include "DeafSupport_public.h"
#include "SPI1_public.h"

#include "OutpCtrl.h"
#include "bbbitBangUart.h"

/* TT code: include header */
#include "GatewayDataCollector.h"

//  ======================= data type will hand over to gateway ============================================



//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 

// #pragma warnings=off 
//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)

extern const song_type  closing_drain_valve_song[];

// #pragma memory=default

//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================

/*   V A R I A B L E   D E C L A R A T I O N S    */
/*  These variables are used for the actual interrupt-driven  */
/*  transmission of data to the output driver chip.           */

uint8_t oc_time_to_ctrl_outps;     //  Set TRUE every 1/16th of a second
uint8_t oc_heat_req_direct_io_ctrl;
uint8_t oc_oil_mgmt_req_direct_io_ctrl;
uint8_t oc_aif_comm_outp_data;

uint8_t  oc_left_fan_sw_status;
uint8_t  oc_left_fan_sw_unavailable_tmr_16hz;      //  (can't read because hi lmt or drain sw open)
                                                       
uint8_t  oc_right_fan_sw_status;
uint8_t  oc_right_fan_sw_unavailable_tmr_16hz;     //  (can't read because hi lmt or drain sw open)

//  For the draft fan itself, we only care whether it is "on and confirmed" or not.
//  Fan is "on and confirmed" only if one of the pressure switches has confirmed the proper sequence.
//
//  Can be confirmed by *either* pressure switch -- even the opposite vat from the vat that is
//  actually on and heating.  For example, at power up the left vat could have had the drain
//  open, so we couldn't confirm  "left sw open".  The right vat was then turned on and went
//  through the proper sequence to confirm fan operation, so the fan status is "confirmed". 
//  Now the left vat drain is closed and the left vat is turned on.  In this case we can't confirm
//  the fan operation via the left switch because we couldn't read it before the fan was on, and by
//  the time the drain was closed and we could read it (the left sw), the fan was already on for the
//  right vat and so the left switch was already closed.  However, the "fan on and confirmed" status
//  provided by the right vat is reliable, so the left vat can depend on that since it uses the
//  same fan.  Even after the right vat is turned off the left vat can continue to depend on the
//  right vat's confirmed status.  However, if the right vat drain is opened, the right vat sw
//  now changes to "unconfirmed" (since we can no longer read the switch).  In this case, we suddenly
//  have the left vat on with an unconfirmed fan status, so the left vat will immediately reset its
//  ignition sequence and attempt to perform the whole thing (fan off, verify open, fan on, verify closed)
//  so that it can now depend on its own fan switch confirmation status.

uint8_t  oc_draft_fan_status;
#define dfs_FAN_OFF                     0         //  Fan is currently off
#define dfs_FAN_ON_UNCONFIRMED          1         //  Fan on but not "proven" by proper fan sw sequence
#define dfs_FAN_ON_CONFIRMED            2         //  Fan is on and has been "proven" by proper sequence

//  S e q u e n c e   T i m i n g
//  Based on data from the field, of a gas EEG fryer at Steak Escape that had been installed for
//  several months, it takes about 13 seconds from the time we turn the draft fan on until we
//  see the pressure switch close, and it takes about 5 seconds from the time we turn the
//  draft fan off until we see the pressure switch open up again.


//  Confirm fan sw open:
//  Before we start running the draft fan, we check to make sure the draft sensor is "open" -- as a check
//  that it isn't shorted on, indicating draft when there isn't any.  If the sensor IS indicating vacuum at
//  the start of the ignition sequence, it might be that the fan WAS just on and is still spinning for a 
//  while.  We'll give it a little time to stop moving air and open up the vacuum switch before we give the
//  error indication.

#define  GAS_CHK_FAN_SENSOR_OPEN_LIMIT_16THS  (30*16)

//  Fan on, wait for fan sw to clos:
//  Max time we'll wait for fan input before signaling error
#define  GAS_FAN_STARTUP_LIMIT_16THS  (60*16)

//  Fan good, ign on, wait for flame detect
//  How long we'll attemp ignition before we give up and signal an error
#define  GAS_IGN_FLAME_DETECT_LIMIT_16THS  (89*16)


uint8_t oc_heat_outp_stagger_clk_10hz;

//  o c _ d r a f t _ f a n _ o n _ c l k _ 1 0 h z
//  Gas Fryers: There is only one draft per control even for split vat fryers.
//  In this case, the fan output is turned on if *either* vat wants it on.
//  This clock is managed by the output control routine, and times how long the
//  fan has been on.  It is specifically reset to 0 at power up, and is held at 0
//  for electric fryers, is held at 0 for gas fryers if the fan output is off, and
//  is allowed to count up (to max 0xFFFF) for gas fryers if the fan output is on.
uint16_t oc_draft_fan_on_clk_10hz;

/* ===================================  H A R D W A R E   I N T E R F A C E  ====================================
 *  These definitions locate the various physical outputs for the actual fryer type / output board combination.
 *  The assignments below *ARE* dependent on which io board we are connected to, and also *ARE* dependent on
 *  what type of fryer we have (induced draft, electric, simple gas).  */



//  " 5 8 9 1 " :  We have three, series-connected 5891's on the I/O board
//  (actually, one is a 5841) which are used to drive all the other outputs,
//  like the drain valves and return valves.
//
//  Also, an output from this driver is used to send data to the AIF board.

//  NOTE: THESE ARE HARDWARE CONNECTION ORDER

//  The furthest 5891 is used only for motor drive connections
//  (one 5891 with only motor drive outputs, handled individually)
#define  OUTP_5891_LEFT_DRAIN_MOTOR_DIR      0x80
#define  OUTP_5891_LEFT_DRAIN_MOTOR_ON       0x40
#define  OUTP_5891_LEFT_DRAIN_MOTOR_BRAKE    0x04

#define  OUTP_5891_RIGHT_DRAIN_MOTOR_DIR     0x20
#define  OUTP_5891_RIGHT_DRAIN_MOTOR_ON      0x08
#define  OUTP_5891_RIGHT_DRAIN_MOTOR_BRAKE   0x10

//  The two nearest 5891's have normal process outputs 
//  (two 5891's together as a word-size variable)

//  This byte is actually a 5841
#define  OUTP_5891_LEFT_ELEC_HEAT_ON         0x8000
#define  OUTP_5891_LEFT_GAS_IGN_MOD_ON       0x8000    //  (Same as elec heat outp)

#define  OUTP_5891_LEFT_GAS_HEAT_ON          0x4000

#define  OUTP_5891_LEFT_HEAT_PRIMARY_ON      0x2000

#define  OUTP_5891_RIGHT_ELEC_HEAT_ON        0x1000
#define  OUTP_5891_RIGHT_GAS_IGN_MOD_ON      0x1000    //  (Same as elec heat outp)

#define  OUTP_5891_RIGHT_GAS_HEAT_ON         0x0800

#define  OUTP_5891_RIGHT_HEAT_PRIMARY_ON     0x0400

//  This last byte is a 5891
#define  OUTP_5891_LEFT_RETURN_VALVE_OPEN    0x0080
#define  OUTP_5891_RIGHT_RETURN_VALVE_OPEN   0x0020
// #define  OUTP_5891_LEFT_ADD_OIL_VALVE_OPEN   0x0040
// #define  OUTP_5891_RIGHT_ADD_OIL_VALVE_OPEN  0x0010
                                                       //  GAS: Even split vat only has ONE FAN!
#define  OUTP_5891_GAS_DRAFT_FAN_ON          0x0010    //  Same as RIGHT ADD OIL VALVE output

#define  OUTP_5891_DATA_TO_AIF               0x0002



/*  O u t p u t   D r i v e r   F a u l t   D e t e c t i o n 
 *  The TPIC2603 output driver chip can automatically detect several fault conditions
 *  for each of the 6 ouput pins:  Open Circuit (no connect), Pin shorted to ground,
 *  and Over-current/Pin shorted to +V (or load resistance too small).
 *
 *  The overcurrent condition can only be detected when the respective output pin has been requested ON:
 *  if we turn on output X, the drain will begin conducting current (from +V through the load and then
 *  into the drain pin on the outputs driver).  If too much current attempts to flow into the drain --
 *  ie load resistance is too low -- then the driver will indicate a fault for that pin, and will
 *  automatically pulse the output pin on and off (PWM) for as long as the output is requested ON,
 *  and the fault condition persists.
 *
 *  The open circuit (no connection) and the "pin shorted to ground" conditions can only be
 *  detected when we have the respective output turned off.  When the output is requested off, 
 *  circuitry inside the chip attempts to admit 40 uA of current through the load and into the drain.
 *  This amount of current is too low to actually activate a relay coil or Solid State Relay, etc., but
 *  is enough to confirm continuity.   If everything is normal, we would have 40 uA of current flowing
 *  from +V through the relay coil and into the driver pin.  The driver will look for the voltage
 *  on pin to be slightly elevated above ground, due to the current flowing through the FET.
 *  If the voltage is *not* above ground, the driver signals a fault condition for this output pin,
 *  assuming that the pin is either directly shorted to ground, or that nothing is connected to it
 *  (ie relay coil is burned open, so no current flows through it, so the 40 uA that the driver is 
 *  trying to admit never shows up).
 *
 *  The "fault status" data register is latched by the driver chip when the CS (chip select) pin
 *  is brought low, at the start of communication with it.  As we clock out new control data to
 *  the chip, we also clock in the fault status data, which is XOR'd with the *new* control data
 *  we are sending out.  In order to properly characterize the fault status however, we need to 
 *  remember what data we sent to the chip the *last* time we updated it.  The return data we get 
 *  back when sending update[i] is the fault status as it relates to the on/off commands from update[i-1].
 *  For example, if we get back a fault bit = 1 for some output, we need to see if we were previously
 *  asking for that output to be ON or asking for it to be OFF in order to ascertain whether that fault
 *  bit is indicating an overcurrent (fault = 1 when output requested ON) or is indicating an
 *  open circuit or short to ground (fault = 1 when output requested OFF).  
 *
 *  NOTE: In analyzing the fault data, we will update the "oc_outp_overcurrent_fault_status" and the
 *  "oc_outp_nc_gnd_fault_status" variables, which are maintained in *logical* output order -- not 
 *  chip connection order.  This greatly simplifies access to this information from all other areas
 *  of the program -- only the lowest level driver routine needs to know anything about the 
 *  actual hardware/chip connection order of the outputs.  */

uint8_t  outp_drvr_chip_return_data;


uint8_t  outp_300hz_cnt;


// o c S y s t e m S h u t d o w n R e q u e s t
// This flag signals to all interested routines that a system shutdown is pending or imminent.  When this
// flag is TRUE, routines should expect that we could stop running at almost any instant, due to power loss,
// reboot, low voltage, etc.
//
// Therefore, appropriate routines should monitor this flag and should avoid starting file reads or writes,
// memory block updates, etc., while this flag is TRUE.
//
// Likewise, the appropriate routines should call the "ocActivateSystemShutdownRequest()" function
// to activate the shutdown system.  Then the "ocContinueSystemShutdownRequest()" routine must be called
// repeatedly -- within half-a-second from one call to the next -- to keep the shutdown request alive.
// If the shutdown is known to be canceled, the caller should call "ocCancelSystemShutdownRequest()".
// Otherwise, if the caller does not specifically cancel it the warning will cease after 1/2 seconds.

uint8_t	 ocSystemShutdownRequested;	//  Not set by outside routines -- call proper access

uint8_t	 ocSystemShutdownTmr16Hz;		//  Used to make the warning expire after 1/2 second
#define  SYSTEM_SHUTDOWN_PENDING_16THS (8)



//  This flag is set when outp ctrl routine determines it'l ok to actually perform the shutdown.
//  This flag is set true ONLY if "shutdown pending" and all teh various components below
//  reach a state where they say it is ok to shut down.
uint8_t  ocOkToShutdownSystem;

//  These flags are set FALSE when a "shutdown" is first activated.  They are set TRUE by the
//  various read/write manager routines when they have reached an idle-like shutdown state.
//  When ALL such managers signal they are okay with the shutdown, the actual shutdown proceeds.

uint8_t	ocProdMgrShutdownOk;
uint8_t	ocSysMgrShutdownOk;
uint8_t	ocStatsMgrShutdownOk;
uint8_t	ocActivityLogMgrShutdownOk;
uint8_t  ocDataLogShutdownOk;


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */


// ----------------------------------------------------------------------------------------------------------
//  o c A c t i v a t e S y s t e m S h u t d o w n R e q u e s t
//
//  The ocSystemShutdownRequested signals to all interested routines that a system shutdown is pending or
//  imminent.  When this flag is TRUE, routines should expect that we could stop running at almost any
//  instant, due to power loss, reboot, low voltage, etc.
//
//  Therefore, appropriate routines should monitor this flag and should avoid starting file reads
//  or writes, memory block updates, etc., while this flag is TRUE.
//
//  Likewise, the appropriate routines should call the "ocActivateSystemShutdownPending()" function when
//  they know of a reason to activate the warning system.  For example, if we are about to jump to the
//  bootloader in order to reflash the software.
//
//  NOTE: The warning variables are maintained in the ocPerformOutpCtrl16hz() routine, which
//  is always called from the main loop 16 times per second, whether the fryer is on or off, etc.
// ------------------------------------------------------------------------------------------------
void ocActivateSystemShutdownRequest( void )
{
	//  Reset all the individual "ok to shutdown" flags.
	//  We'll then monitor these flags to see when each component is okay to shutdown.
	ocProdMgrShutdownOk = FALSE;
	ocSysMgrShutdownOk = FALSE;
	ocStatsMgrShutdownOk = FALSE;
	ocActivityLogMgrShutdownOk = FALSE;
	ocDataLogShutdownOk = FALSE;

	ocOkToShutdownSystem = FALSE;		//  Summary of all the individual components above

	// Activate the official "system shutdown requested" flag
	ocSystemShutdownRequested = TRUE;

	// This request will expire in X seconds (typ 1/2 seconds) unless it is renewed before then.
	ocSystemShutdownTmr16Hz = SYSTEM_SHUTDOWN_PENDING_16THS;
}

// ----------------------------------------------------------------------------------------------------------
//  o c C o n t i n u e S y s t e m S h u t d o w n R e q u e s t
//
//  Any routine wanting to shut down the system -- in order to jump to the bootloader, for example -- must
//  start by calling the "activate system shutdown" function, then must repeatedly call this "continue"
//  routine.  Otherwise, if the caller stops calling this routine, after a short time (perhaps a 1/2 second
//  or so) the shutdown process will be canceled.  This mechanism is designed to guard somewhat against
//  some module or errant code setting the shutdown request, but not following through with it.  In the
//  mean time, the shutdown request flag would still be set, and the various functions like the product
//  mgr, sys parms mgr, stats mgr, etc., would not initiate any writes to save settings -- for any
//  indeterminant time -- because the "shutdown pending" flag tells them to not start any new writes.
// ----------------------------------------------------------------------------------------------------------
void ocContinueSystemShutdownRequest( void )
{
	//  Keep the "system shutdown requested" flag set.
	ocSystemShutdownRequested = TRUE;

	//  Keep the expiration timer stuffed full.
	ocSystemShutdownTmr16Hz = SYSTEM_SHUTDOWN_PENDING_16THS;
}

// ------------------------------------------------------------------------------------------------
//  o c C a n c e l S y s t e m S h u t d o w n R e q u e s t
//
//  Immediately cancel the "shutdown request" flags.
// ------------------------------------------------------------------------------------------------
void ocCancelSystemShutdownRequest( void )
{
	//  Cancel the "system shutdown requested" flag
	ocSystemShutdownRequested = FALSE;

	ocOkToShutdownSystem = FALSE;

	ocSystemShutdownTmr16Hz = 0;
}

//---------------------------------------------------------------------------------------
//  p u _ i n i t 0 _ g a s _ o r _ e l e c _ h e a t _ s y s
//
//  This routine takes care of initializing all variables related to a simple gas or 
//  electric systems (but not including the heat output itself).
//---------------------------------------------------------------------------------------

static void pu_init0_gas_or_elec_heat_sys( void )
{
	//  Don't request "enable heat system" yet
	left_vat.req_heat_system_enable = FALSE;
	right_vat.req_heat_system_enable = FALSE;
	
	//  Reset the gas control items
	left_vat.gas_ctrl_state = gcs_INIT;
	right_vat.gas_ctrl_state = gcs_INIT;
	
	left_vat.gas_ctrl_err_yn = YN_NO;
	right_vat.gas_ctrl_err_yn = YN_NO;
	
	//  Heat system is NOT ready until we get a chance to check the interlocks... 
	left_vat.heat_ready_to_use = FALSE;
	right_vat.heat_ready_to_use = FALSE;
	
	//  Reset the draft fan monitor stuff
	oc_left_fan_sw_status = fss_UNCONFIRMED;
	oc_right_fan_sw_status = fss_UNCONFIRMED;
	oc_draft_fan_status = dfs_FAN_OFF;
}
                                                 
/*---------------------------------------------------------------------------------------
*  p u _ i n i t 0 _ o u t p _ c t r l _ s y s     (called BEFORE interrupts are enabled)
*
*  This routine takes care of initializing the outputs driver system and all 
*  related variables.  Since the driver is accessed via the SPI system,
*  all initialization of the driver chip select output data direction and 
*  status is performed in the SPI initialization.
*--------------------------------------------------------------------------------------*/

void pu_init0_outp_ctrl_sys( void )
{
	//  Reset the "System Shutdown Pending" flags
   ocSystemShutdownRequested = FALSE;
	ocSystemShutdownTmr16Hz = 0;
	
	//  Nothing has direct io control yet.
	oc_oil_mgmt_req_direct_io_ctrl = FALSE;
	oc_heat_req_direct_io_ctrl = FALSE;
	
	//  All outputs off at power up.  
	//  NOTE: We would like to keep the drain valve in its current position if it is
	//  open -- until we get the user's permission to close it.  If we are resuming a
	//  filter operation, the filter operation will immediately specify whether the 
	//  drain should be open or closed.  If we are NOT resuming a filter operation,
	//  and the drain happens to be open, then we want it closed but we will wait
	//  until the user gives us permission to close it.  The code below will take care
	//  of setting the "cant_close_code" to "ccd_DRN_OPEN_AT_PWR_UP" if the drain is
	//  not closed and if we are NOT resuming a filter operation.
	left_vat.outp_ctrl_data = 0;
	right_vat.outp_ctrl_data = 0;
	
	oc_aif_comm_outp_data = 0;
	
	//  Make sure first 300hz call will update the 15hz outputs
	//  (outp_300hz_cnt counts 1..20, then it fires the 15hz timebase)
	outp_300hz_cnt = 99;
	
	//  Clear the "heat failure" flags and variables at each startup
	left_vat.hf_accum_monitor_10ths = 0;
	left_vat.hf_accum_heat_on_10ths = 0;
	left_vat.hf_starting_oil_tmp_f = left_vat.oil_tmp_f;
	left_vat.hf_heat_failure_yn = YN_NO;
	
	right_vat.hf_accum_monitor_10ths = 0;
	right_vat.hf_accum_heat_on_10ths = 0;
	right_vat.hf_starting_oil_tmp_f = right_vat.oil_tmp_f;
	right_vat.hf_heat_failure_yn = YN_NO;
	
	//  Initialize the heat system/ignition control routines
	pu_init0_gas_or_elec_heat_sys();
	
	//  Initialize the actual heating algorithm routines
	pu_init0_heat_ctrl_sys();
	
	//  Re-initialize the heat control method at each power up
	left_vat.heat_ctrl_method = hcm_INIT_HEAT_CTRL;
	right_vat.heat_ctrl_method = hcm_INIT_HEAT_CTRL;
}


//---------------------------------------------------------------------------------------
//  k e e p _ l e f t _ v a t _ h e a t _ s y s _ d i s a b l e d
//
//  For full vat fryers, this routine assures that all left-vat heat-related outputs
//  are kept off and all heat-related variables are kept disabled.
//---------------------------------------------------------------------------------------

static void keep_left_vat_heat_sys_disabled( void )
{
	//  Don't request "enable heat system" yet
	left_vat.req_heat_system_enable = FALSE;
	left_vat.gas_ctrl_state = gcs_INIT;
	left_vat.gas_ctrl_err_yn = YN_NO;
	left_vat.heat_ready_to_use = FALSE;
	
	//  Keep all heat-related outputs off
	BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_OUTPS );
}
                                                 


//---------------------------------------------------------------------------------------
//  c o n t r o l _ e l e c _ h e a t _ s y s 
//
//  This routine controls the electric heat system, including the primary contactor
//  but not including the actual main burners heat output.
//
//  The application routines request primary contactor on by setting 
//  "vat.req_heat_sys_enable" = TRUE.  When the application routines set 
//  req_heat_sys_enable = FALSE, or when interlock problems are detected, this routine
//  will turn the primary contactor off.
//---------------------------------------------------------------------------------------

static void control_elec_heat_sys( vat_data_type *this_vat )
{
	//  NOTE ABOUT ERRORS, FRYER OFF, ETC:
	//  We *always* call this control routine -- even if vat off, or error condition, or
	//  power up delay -- unless user is doing direct_io_ctrl (manual output control in
	//  Tech or Mfg mode, etc.)
	//
	//  The "do_outp_ctrl()" routine which calls this routine takes care of monitoring
	//  error codes, on/off status, etc., and will take care of requesting the heat
	//  system to be off (i.e. not enabled) when appropriate.  We do not need to
	//  worry here about monitoring or responding to error conditions, vat off, etc.
	//
	//  We DO monitor the high limit and drain switches here directly because they are
	//  mechanical interlocks in series with the heating system components.  It is a
	//  little redundant to monitor the high limit here, but it seems proper to do so.
	
	
	//  H i g h   L i m i t ,   D r a i n ,   E l e m e n t   T i l t   O p e n ?
	//  (Or not even requesting elec heat to be enabled?)
	//  If any interlocks are open, heat system is not yet useable
	if ( ((*this_vat).req_heat_system_enable == FALSE) 
     || ((*this_vat).input_status & fm_HIGH_LIMIT_IS_OPEN)
     || ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN)
     || ((*this_vat).input_status & fm_ELEMENTS_UP) )
   {
   	//  Keep the primary output (contactor or redundant valve) turned off
   	BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_PRIMARY_ON );
	
   	(*this_vat).heat_ready_to_use = FALSE;
   }

	//  Else must be requesting enable, and all interlocks are good...
	else 
	{
   	//  Turn primary contactor on (subject to stagger delay)
   	//  If primary is currently off but the stagger delay is satisfied...
   	if ( (((*this_vat).outp_ctrl_data & fm_HEAT_PRIMARY_ON) == 0)
   	        && (oc_heat_outp_stagger_clk_10hz >= oc_HEAT_OUTP_STAGGER_10THS) )
   	{
   		//  ...then turn the output on, and reset the stagger clock
   		BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_PRIMARY_ON );
   		oc_heat_outp_stagger_clk_10hz = 0;
   	}
   	//  (else retain existing on/off state)
	
   	//  If primary contactor is on, we're ready to go
   	if ( (*this_vat).outp_ctrl_data & fm_HEAT_PRIMARY_ON )
   	     (*this_vat).heat_ready_to_use = TRUE;
   	else (*this_vat).heat_ready_to_use = FALSE;
	}
}


//---------------------------------------------------------------------------------------
//  m o n i t o r _ d r a f t _ f a n _ s t a t u s
//
//  Gas Fryers: Continually monitor the on/off status of the draft fan output and keep
//  the status of the fan pressure switches (proving switches) updated.
//---------------------------------------------------------------------------------------

static void monitor_draft_fan_status( void )
{
uint8_t  left_sw_is_readable;
uint8_t  right_sw_is_readable;

	//  FULL VAT: left switch will always be "unreadable" and sw status will be UNCONFIRMED.
	
	//  Can we read each pressure switch?
	
	//  If high limit or drain switch is currently open, keep a delay timer stuffed full.
	//  When high limit and drain are good again, we will get a 1.5 second stabilizing delay
	//  (allowing sw input to be debounced) before we declare the sw input to be "readable".
	if ( (left_vat.input_status & fm_HIGH_LIMIT_IS_OPEN) || (left_vat.input_status & fm_DRAIN_SW_IS_OPEN)
	 		|| !(sys1.fryer_type & ft_SPLIT_VAT) )
	{
		oc_left_fan_sw_unavailable_tmr_16hz = 24;
	}
	
	if ( (right_vat.input_status & fm_HIGH_LIMIT_IS_OPEN) || (right_vat.input_status & fm_DRAIN_SW_IS_OPEN) )
	{
		oc_right_fan_sw_unavailable_tmr_16hz = 24;
	}
	
	//  So... are either or both switches readable right now?
	if ( oc_left_fan_sw_unavailable_tmr_16hz == 0 )
	     left_sw_is_readable = TRUE;
	else left_sw_is_readable = FALSE;
	
	if ( oc_right_fan_sw_unavailable_tmr_16hz == 0 )
	     right_sw_is_readable = TRUE;
	else right_sw_is_readable = FALSE;
	
	
	//  Is the fan currently ON or OFF? (Fan output is ON if *either* vat wants it on)
	if ( (left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) ||
	     (right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) )
	{
		//  --- FAN ON ---
		//  Monitor Left vat Pressure Switch input (if Full Vat, left sw = unreadable)
		if ( left_sw_is_readable )
	   {
	   	if ( left_vat.input_status & fm_NO_DRAFT )
	      {
	      	//  Currently see the pressure switch OPEN... so "open" is confirmed
	      	//  (Might still be in first few seconds of fan startup)
	      	oc_left_fan_sw_status = fss_SW_WAS_OPEN;
	      }
	   	else 
			{
	        //  Pressure switch is now CLOSED:
	        //  If previously it was "open" and now it's "closed", sequence confirmed!
	        if ( oc_left_fan_sw_status == fss_SW_WAS_OPEN )
	             oc_left_fan_sw_status = fss_FAN_ON_SW_CLOSED_CONFIRMED;
	        //  Else if we were confirmed before, then we were momentarily unreadable,
	        //  and now readable/closed again, and fan was never turned off,
	        //  then resume the "confirmed" status.
	        else if (oc_left_fan_sw_status == fss_UNREADABLE_BUT_WAS_CONFIRMED )
	             oc_left_fan_sw_status = fss_FAN_ON_SW_CLOSED_CONFIRMED;
	   	}
	   }
		else 
		{
	   	//  Can't read switch right now (drain open or high limit tripped):
	   	//  If already confirmed and then we can't read, but fan has remained on
	   	//  continuously, we will remember the "confirmed" status.  When readable
	   	//  again, if fan sw is still closed we will resume the "confirmed" status.
	   	if ( oc_left_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED )
	   	{
	   		oc_left_fan_sw_status = fss_UNREADABLE_BUT_WAS_CONFIRMED;
	   	}
	   	//  Else while fan remains on continuously, the "unconfirmed", "was open", 
	   	//  and "unreadable but was confirmed" states will retain their values.
	   	//  If unreadable while fan turned off, however, we'll set to "unconfirmed".
	   }
	
		//  Monitor Right vat Pressure Switch input     
		if ( right_sw_is_readable )
	   {
	   	if ( right_vat.input_status & fm_NO_DRAFT )
	   	{
	   		//  Currently see the pressure switch OPEN... so "open" is confirmed
	   		//  (Might still be in first few seconds of fan startup)
	   		oc_right_fan_sw_status = fss_SW_WAS_OPEN;
	   	}
	   	else 
			{
	   		//  Pressure switch is now CLOSED:
	   		//  If previosly it was "open" and now it's "closed", sequence confirmed!
	   		if ( oc_right_fan_sw_status == fss_SW_WAS_OPEN )
	   		     oc_right_fan_sw_status = fss_FAN_ON_SW_CLOSED_CONFIRMED;
	   		//  Else if we were confirmed before, then we were momentarily unreadable,
	   		//  and now readable/closed again, and fan was never turned off,
	   		//  then resume the "confirmed" status.
	   		else if (oc_right_fan_sw_status == fss_UNREADABLE_BUT_WAS_CONFIRMED )
	   		     oc_right_fan_sw_status = fss_FAN_ON_SW_CLOSED_CONFIRMED;
			}
	   }
		else 
		{
	   	//  Can't read switch right now (drain open or high limit tripped):
	   	//  If already confirmed and then we can't read, but fan has remained on
	   	//  continuously, we will remember the "confirmed" status.  When readable
	   	//  again, if fan sw is still closed we will resume the "confirmed" status.
	   	if ( oc_right_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED )
	   	{
	   		oc_right_fan_sw_status = fss_UNREADABLE_BUT_WAS_CONFIRMED;
	   	}
	   	//  Else while fan remains on continuously, the "unconfirmed", "was open", 
	   	//  and "unreadable but was confirmed" states will retain their values.
	   	//  If unreadable while fan turned off, however, we'll set to "unconfirmed".
		}
	}
	
	else 
	{
		//  --- FAN OFF ---
		//  Else fan output is OFF if neither is asking for it to be on
		
		//  If sw is readable and it is now open, thats the first part of the sequence
		if ( (left_sw_is_readable) && (left_vat.input_status & fm_NO_DRAFT) )
		     oc_left_fan_sw_status = fss_SW_WAS_OPEN;
		//  Else not readable, or switch stuck closed, or switch simply hasn't dropped out yet
		else oc_left_fan_sw_status = fss_UNCONFIRMED;
		
		//  Same for the right switch
		if ( (right_sw_is_readable) && (right_vat.input_status & fm_NO_DRAFT) )
		     oc_right_fan_sw_status = fss_SW_WAS_OPEN;
		else oc_right_fan_sw_status = fss_UNCONFIRMED;
	}
	
	//  F i n a l l y ,   s u m m a r i z e   t h e   * f a n *   s t a t u s
	//  This is what the ignition state machines will consult
	if ( (left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) ||
	     (right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) )
	{
		//  Fan is ON
		if ( (oc_left_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED) ||
		     (oc_right_fan_sw_status == fss_FAN_ON_SW_CLOSED_CONFIRMED) )
		     oc_draft_fan_status = dfs_FAN_ON_CONFIRMED;          
		else oc_draft_fan_status = dfs_FAN_ON_UNCONFIRMED;          
	}
	else 
	{
		//  Fan is OFF
	   oc_draft_fan_status = dfs_FAN_OFF;
	}
}


//---------------------------------------------------------------------------------------
//  c o n t r o l _ g a s _ h e a t _ s y s 
//
//  This routine controls the gas ignition system, including the draft fan and the
//  ignition modules/pilot flame, but not including the actual main burners heat output.
//
//  The application routines request pilot flame ignition by setting 
//  "vat.req_heat_sys_enable" = TRUE.  In response, this routine will activate the
//  fan and ignition modules and will attempt to establish the pilot flame.  When the
//  application routines set req_heat_sys_enable = FALSE, this routine will extinguish
//  the pilot flame and will turn the draft fan off.
//
//  Split vats have a single draft fan shared by both vats, so in this case the fan will
//  be on if either vat wants it on, and will be off only if both vats want it off.
//---------------------------------------------------------------------------------------

static void control_gas_heat_sys( vat_data_type *this_vat )
     {
     uint8_t  high_limit_or_drain_sw_open;         //  convenience variable
	  uint16_t temp_word;

     //  NOTE ABOUT ERRORS, FRYER OFF, ETC:
     //  We *always* call this control routine -- even if vat off, or error condition, or
     //  power up delay -- unless user is doing direct_io_ctrl (manual output control in
     //  Tech or Mfg mode, etc.)
     //
     //  The "do_outp_ctrl()" routine which calls this routine takes care of monitoring
     //  error codes, on/off status, etc., and will take care of requesting the heat
     //  system to be off (i.e. not enabled) when appropriate.  We do not need to
     //  worry here about monitoring or responding to error conditions, vat off, etc.
     //
     //  We DO monitor the high limit and drain switches here directly because they are
     //  mechanical interlocks in series with the heating system components.  It is a
     //  little redundant to monitor the high limit here, but it seems proper to do so.

     
     //  High limit open or drain switch(jumper) open?
     //  If either of these two interlocks is open, we can't operate the ignition module
     //  or the gas valves, and we can't see the Fan Sw input.  Pilot is automatically extinguished.
     //  NOTE: "Drain sw open" refers to the drain *switch* or jumper wire!  If motorized valve, we
     //  could have the actual drain open but the jumper wire is in place and completes the interlock.
     if ( ((*this_vat).input_status & fm_HIGH_LIMIT_IS_OPEN)
               || ((*this_vat).input_status & fm_DRAIN_SW_IS_OPEN) )
          high_limit_or_drain_sw_open = TRUE;
     else high_limit_or_drain_sw_open = FALSE;



     do switch ( (*this_vat).gas_ctrl_state )
          {
          // -----  I N I T  ----- 
          case gcs_INIT:
               //  Reset the error flags
               (*this_vat).gas_ctrl_err_yn = YN_NO;
               (*this_vat).gas_ctrl_failure_id = 0;

               //  Start out in the "All Off" state 
               (*this_vat).gas_ctrl_state = gcs_ALL_OUTP_OFF;
               (*this_vat).gas_ctrl_substate = 0;

               //  Heat system is not yet ready to use
               (*this_vat).heat_ready_to_use = FALSE;
               break;


          //  -----  A L L _ O U T P _ O F F  ----- 
          //  Normal "All outputs off" state.  Watch for request for "heat system enable". 
          case gcs_ALL_OUTP_OFF:
               //  See if we just arrived at this state 
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    //  Reset the clock -- will time how long we're here
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    (*this_vat).gas_ctrl_substate++; 
                    }

               //  State transition: Anybody want us to start the ignition sequence?
               if ( ((*this_vat).req_heat_system_enable == TRUE) 
                         && (high_limit_or_drain_sw_open == FALSE) )
                    {
                    //  transition: Off --> begin the ignition sequence

                    //  SPECIAL HANDLING: If split vat & *other* vat already has fan on and confirmed,
                    //  then we'll skip ahead to the "confirm our fan sw closes" step.  If the fan is
                    //  already on then we can't expect our fan sw to still be open (if working correctly).
                    //  However, since both vats share the same fan, if either vat proves it is running
                    //  then that proof can be used by the other vat as well.
                    if ( (sys1.fryer_type & ft_SPLIT_VAT) && (oc_draft_fan_status == dfs_FAN_ON_CONFIRMED) )
                         {
                         //  We know the fan is confirmed on, but we still have to confirm
                         //  that our own fan sw closes to complete the interlocks for this vat
                         (*this_vat).gas_ctrl_state = gcs_FAN_ON_WAIT_FAN_SW_CLOSED;
                         }
                    else {
                         //  Else do the normal sequence: confirm our fan sw open,
                         //  then turn the fan on and confirm that our fan sw closes.
                         (*this_vat).gas_ctrl_state = gcs_FAN_OFF_WAIT_FAN_SW_OPEN;
                         }
                    (*this_vat).gas_ctrl_substate = 0;
                    }
               else {
                    //  Staying here in "All Off" state --  keep ign module (pilot flame) off.
                    BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON+fm_HEAT_PRIMARY_ON );

                    //  We normally would keep the fan OFF here...
                    if ( (*this_vat).sys_err_code == 0 )
                         {
                         BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         }
                    //  But if we currently have an overheating error (CPU too hot, oil too hot,
                    //  high limit tripped) we'll keep the fan on.  But... not on if other vat
                    //  is doing ign seq and doing the "fan off confirm fan sw open" step.
                    else {
                         uint8_t other_vat_gas_ctrl_state;

                         if ( this_vat == &right_vat )
                              other_vat_gas_ctrl_state = left_vat.gas_ctrl_state;
                         else other_vat_gas_ctrl_state = right_vat.gas_ctrl_state;
                         
                         if ( ((cpu_too_hot_error_yn == YN_YES) 
                                   || ((*this_vat).oil_tmp_too_hot_error_yn == YN_YES)
                                   || ((*this_vat).high_limit_error_yn == YN_YES))
                                 && (other_vat_gas_ctrl_state != gcs_FAN_OFF_WAIT_FAN_SW_OPEN) )
                              BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         else BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         }

                    //  Heat system is not yet ready to use
                    (*this_vat).heat_ready_to_use = FALSE;
                    }

               break;

          //  -----  F A N _ O F F _ W A I T _ F A N _ S W _  OP E N  ----- 
          //  Beginning the pilot ignition sequence: Before we turn the fan ON, make sure 
          //  the fan pressue sensor is currently OPEN.  This confirms that the fan sensor
          //  is working -- or at least that it isn't shorted closed.
          case gcs_FAN_OFF_WAIT_FAN_SW_OPEN:
               //  See if we just arrived at this state
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    //  Reset the clock -- will time how long we try before giving up on fan
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    (*this_vat).gas_ctrl_substate++; 
                    }

               //  SPECIAL HANDLING:
               //  If split vat, and other vat has the fan on (but not confirmed yet) then
               //  hold the clock at 0 so we don't time-out here...  Will stay here until
               //  *other* vat confirms the fan, or until other vat errors out and stops
               //  asking for the fan to be on.  Then we should be able to get our open sw.
               if ( (sys1.fryer_type & ft_SPLIT_VAT) && (oc_draft_fan_status == dfs_FAN_ON_UNCONFIRMED) )
                    (*this_vat).gas_ctrl_clk_16hz = 0;


               //  S t a t e   T r a n s i t i o n ? 
               //  If heat sys no longer requested or interlock problem, back to "All Off" state.
               //  Else if we now have fan switch OPEN confirmation, on to next step.
               //  Else if other vat confirms "fan on" operation, we can skip ahead.
               //  Else if still no fan OFF after expected time, something's wrong.
               if ( ((*this_vat).req_heat_system_enable == FALSE) 
                              || (high_limit_or_drain_sw_open == TRUE) )
                    {
                    //  No longer requesting heat enable?  Go back to "All Off" state.
                    (*this_vat).gas_ctrl_state = gcs_ALL_OUTP_OFF;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else is our fan sensor showing "open" yet?                
               else if ( (*this_vat).input_status & fm_NO_DRAFT )
                    {
                    //  Okay!  The fan sensor is confirmed "off".
                    //  Move on to the next step of the ignition sequence.
                    (*this_vat).gas_ctrl_state = gcs_FAN_ON_WAIT_FAN_SW_CLOSED;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  SPECIAL HANDLING: If split vat & *other* vat already has fan on and confirmed,
               //  then we'll skip ahead to the "confirm our fan sw closes" step.  If the fan is
               //  already on then we can't expect our fan sw to still be open (if working correctly).
               //  However, since both vats share the same fan, if either vat proves it is running
               //  then that proof can be used by the other vat as well.
               else if ( (sys1.fryer_type & ft_SPLIT_VAT) && (oc_draft_fan_status == dfs_FAN_ON_CONFIRMED) )
                    {
                    //  We know the fan is confirmed on, but we still have to confirm
                    //  that our own fan sw closes to complete the interlocks for this vat
                    (*this_vat).gas_ctrl_state = gcs_FAN_ON_WAIT_FAN_SW_CLOSED;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else is something wrong?  Have we waited too long?
               //  Maybe the fan sensor switch is stuck closed... 
               else if ( (*this_vat).gas_ctrl_clk_16hz > GAS_CHK_FAN_SENSOR_OPEN_LIMIT_16THS )
                    {
                    //  Give Up!  Something is wrong -- we should have sw open by now!
                    //  Go to "Failure" state, which will set the gas_ctrl_error_flag.
                    (*this_vat).gas_ctrl_failure_id = gcfi_FAN_SENSOR_STUCK_CLOSED;
                    (*this_vat).gas_ctrl_state = gcs_GAS_CTRL_ERR;
                    (*this_vat).gas_ctrl_substate = 0;
                    }
                    
               //  S t a y i n g   H e r e ? 
               //  If not transitioning out of current state, then take care of the outputs
               if ( (*this_vat).gas_ctrl_state == gcs_FAN_OFF_WAIT_FAN_SW_OPEN )
                    {
                    //  Staying here in "Check Fan Sensor Off" state --
                    //  Keep fan and ign module (pilot flame) off.
                    BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON
                                               +fm_GAS_IGN_MOD_ON+fm_HEAT_PRIMARY_ON );

                    //  Heat system is not yet ready to use
                    (*this_vat).heat_ready_to_use = FALSE;
                    }

               break;


          //  -----  F A N _ O N _ W A I T _ F A N _ S W _ C L O S E D  -----
          //  Beginning the pilot ignition sequence:  Turn the draft fan ON and wait for
          //  pressure switch confirmation, then proceed to next step to ignite pilot.
          case gcs_FAN_ON_WAIT_FAN_SW_CLOSED:
               //  See if we just arrived at this state
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    //  Reset the clock -- will time how long we try before giving up on fan
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    (*this_vat).gas_ctrl_substate = 1; 
                    }

               //  S t a t e   T r a n s i t i o n ? 
               //  If heat sys no longer requested or interlock problem, back to "All Off" state.
               //  Else if we now have fan switch CLOSED confirmation, on to next step.
               //  Else if still no fan OFF after expected time, something's wrong.
               if ( ((*this_vat).req_heat_system_enable == FALSE) 
                              || (high_limit_or_drain_sw_open == TRUE) )
                    {
                    //  No longer requesting heat enable?  Go back to "All Off" state.
                    (*this_vat).gas_ctrl_state = gcs_ALL_OUTP_OFF;
                    (*this_vat).gas_ctrl_substate = 0;
                    }
               //  Else is fan sensor showing "closed" yet?
               else if ( !((*this_vat).input_status & fm_NO_DRAFT) )       // (!NO_DRAFT ==> YES DRAFT)
                    {
                    //  Okay!  The fan sensor is currently "closed".
                    //  Move on to the next step of the ignition sequence.
                    (*this_vat).gas_ctrl_state = gcs_FAN_GOOD_WAIT_IGN;
                    (*this_vat).gas_ctrl_substate = 0;
                    }
               //  Else is something wrong?  Have we waited too long?
               //  Maybe the fan isn't working, or maybe the fan pressure sw has failed.
               else if ( (*this_vat).gas_ctrl_clk_16hz > GAS_FAN_STARTUP_LIMIT_16THS )
                    {
                    //  Give Up!  Something is wrong -- we should have fan sw by now!
                    //  Go to "Failure" state, which will set the gas_ctrl_error_flag.
                    (*this_vat).gas_ctrl_failure_id = gcfi_FAN_NO_RESPONSE;
                    (*this_vat).gas_ctrl_state = gcs_GAS_CTRL_ERR;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  N O T E :   In this phase we specifically need to see our *own* fan sw close.
               //  It doesn't matter if the other vat has proven the fan to be working,
               //  we need *our* fan sw to close in order to use our heat outputs...

               //  S t a y i n g   H e r e ? 
               //  If not transitioning out of current state, then take care of the outputs
               if ( (*this_vat).gas_ctrl_state == gcs_FAN_ON_WAIT_FAN_SW_CLOSED )
                    {
                    //  Staying here in "Fan on wait confirm" state --
                    //  Keep fan on, but redundant valve and ign module (pilot flame) off.
                    BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                    BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON+fm_HEAT_PRIMARY_ON );

                    //  Heat system is not yet ready to use
                    (*this_vat).heat_ready_to_use = FALSE;
                    }

               break;

          // -----  F A N _ G O O D _ W A I T _ I G N  ----- 
          //  Draft fan already ON and confirmed.  Turn the ignition module on and watch for the 
          //  MV output to turn on to signal that the module has ignited and detected a pilot flame.
          case gcs_FAN_GOOD_WAIT_IGN:
 
               //  See if we just arrived at this state
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    (*this_vat).gas_ctrl_substate = 1; 
                    
						  if (this_vat == &right_vat) rt_right_pilot_try_cnt++;
						  else rt_left_pilot_try_cnt++;
						  }

               //  S t a t e   T r a n s i t i o n ? 
               //  If heat sys no longer requested or interlock problem, back to "All Off" state.
               //  Else if we lose our draft, go back to "fan on wait fan sw closed".
               //  Else if we don't have *confirmed* fan operation, we'll need to start over.
               //  Else if we now have pilot flame detection, on to next step.
               //  Else if still no flame detect after expected time, something's wrong.
               if ( ((*this_vat).req_heat_system_enable == FALSE) 
                              || (high_limit_or_drain_sw_open == TRUE) )
                    {
                    //  No longer requesting heat enable?  Go back to "All Off" state.
                    (*this_vat).gas_ctrl_state = gcs_ALL_OUTP_OFF;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else if we lost draft go back to "wait fan" step
               else if ( (*this_vat).input_status & fm_NO_DRAFT )
                    {
                    (*this_vat).gas_ctrl_state = gcs_FAN_ON_WAIT_FAN_SW_CLOSED;
                    (*this_vat).gas_ctrl_substate = 0;
                    
						  
						  if (this_vat == &right_vat) rt_right_fan_dropout_cnt++;
						  else rt_left_fan_dropout_cnt++;
						  
						  }

               //  Else if our draft is good but we DON'T have a *CONFIRMED* fan sequence,
               //  we can't stay here.  We need to go back to the beginning, turn the fan
               //  off, verify that the fan sw opens up, and return here with a confirmed
               //  fan.  We could have gotten here based on the *other* vat proving the fan,
               //  and now the *other* fan switch (our proof) is no longer readable.
               //  (other vat could have high limit trip, or maybe drain switch open)
               else if ( oc_draft_fan_status != dfs_FAN_ON_CONFIRMED )
                    {
                    (*this_vat).gas_ctrl_state = gcs_FAN_OFF_WAIT_FAN_SW_OPEN;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else if we now see pilot flame detect, move on to "ready to use"
               else if ( (*this_vat).input_status & fm_GAS_IGN_MV_INP )
                    {
                    (*this_vat).gas_ctrl_state = gcs_IGN_GOOD_READY_TO_USE;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else is something wrong?  Have we waited too long?
               //  Maybe the gas is turned off or for some reason is unable to light
               else if ( (*this_vat).gas_ctrl_clk_16hz > GAS_IGN_FLAME_DETECT_LIMIT_16THS )
                    {
                    //  Give Up!  Something is wrong -- we should have flame detect by now!
                    //  Go to "Failure" state, which will set the gas_ctrl_error_flag.
                    (*this_vat).gas_ctrl_failure_id = gcfi_IGN_MOD_NO_FLAME_DETECT;
                    (*this_vat).gas_ctrl_state = gcs_GAS_CTRL_ERR;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  S t a y i n g   H e r e ? 
               //  If not transitioning out of current state, then take care of the outputs
               if ( (*this_vat).gas_ctrl_state == gcs_FAN_GOOD_WAIT_IGN )
                    {
                    //  Staying here in "ign on wait for pilot flame" state

                    //  Fan and redundant valve stay on...
                    BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );

                    //  If primary (redundant valve) is currently off but the stagger delay is satisfied...
                    if ( (((*this_vat).outp_ctrl_data & fm_HEAT_PRIMARY_ON) == 0)
                            && (oc_heat_outp_stagger_clk_10hz >= oc_HEAT_OUTP_STAGGER_10THS) )
                         {
                         //  ...then turn the output on, and reset the stagger clock
                         BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_PRIMARY_ON );
                         oc_heat_outp_stagger_clk_10hz = 0;
                         }

                    //  Ignition module is normally on continuously, except that we reset it
                    //  (by turning off for 1 sec) at 30 sec and at 60 sec just in case
                    //  the module itself has messed up and is locked up.
                    temp_word = (*this_vat).gas_ctrl_clk_16hz >> 4;

                    if ( (temp_word == 30) || (temp_word == 60) )
                         BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON );
                    else BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON );

                    //  Heat system is not yet ready to use
                    (*this_vat).heat_ready_to_use = FALSE;
                    }

               break;


          // -----  I G N _ G O O D _ R E A D Y _ T O _ U S E  ----- 
          //  Everything set -- flame sense detected.  Pilot flame good and gas ready to use.
          case gcs_IGN_GOOD_READY_TO_USE:
 
               //  See if we just arrived at this state
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    (*this_vat).gas_ctrl_substate = 1; 

						  if (this_vat == &right_vat) rt_right_pilot_success_cnt++;
						  else rt_left_pilot_success_cnt++;
                    }

               //  S t a t e   T r a n s i t i o n ? 
               //  If heat sys no longer requested or interlock problem, back to "All Off" state.
               //  Else if we lose "fan switch closed" status, back up to "fan on wait confirm" step
               //  Else if we were depending on *other* vats fan confirmation and we lose it, we
               //  need to completely reset to the fan off state so we can confirm it ourselves.
               //  Else if we lose pilot flame we need to go back and wait on pilot flame return.
               if ( ((*this_vat).req_heat_system_enable == FALSE) 
                              || (high_limit_or_drain_sw_open == TRUE) )
                    {
                    //  No longer requesting heat enable?  Go back to "All Off" state.
                    (*this_vat).gas_ctrl_state = gcs_ALL_OUTP_OFF;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else if we lost our draft go back to "wait fan" step.  If our fan sw is
               //  open now and then it closes, we'll come back here with a "proven" fan status.
               else if ( (*this_vat).input_status & fm_NO_DRAFT )
                    {
                    (*this_vat).gas_ctrl_state = gcs_FAN_ON_WAIT_FAN_SW_CLOSED;
                    (*this_vat).gas_ctrl_substate = 0;
                    
						  if (this_vat == &right_vat) rt_right_fan_dropout_cnt++;
						  else rt_left_fan_dropout_cnt++;
						  
						  }

               //  Else if our draft is good but we DON'T have a *CONFIRMED* fan sequence,
               //  we can't stay here.  We need to go back to the beginning, turn the fan
               //  off, verify that the fan sw opens up, and return here with a confirmed
               //  fan.  We could have gotten here based on the *other* vat proving the fan,
               //  and now the *other* fan switch (our proof) is no longer readable.
               //  (other vat could have high limit trip, or maybe drain switch open)
               else if ( oc_draft_fan_status != dfs_FAN_ON_CONFIRMED )
                    {
                    (*this_vat).gas_ctrl_state = gcs_FAN_OFF_WAIT_FAN_SW_OPEN;
                    (*this_vat).gas_ctrl_substate = 0;
                    }

               //  Else if we now lose pilot flame detect, go back to the ignition step
               else if ( !((*this_vat).input_status & fm_GAS_IGN_MV_INP) )
                    {
                    (*this_vat).gas_ctrl_state = gcs_FAN_GOOD_WAIT_IGN;
                    (*this_vat).gas_ctrl_substate = 0;
                    
						  if (this_vat == &right_vat) rt_right_ign_mod_dropout_cnt++;
						  else rt_left_ign_mod_dropout_cnt++;
						  }


               //  S t a y i n g   H e r e ? 
               //  If not transitioning out of current state, then take care of the outputs
               if ( (*this_vat).gas_ctrl_state == gcs_IGN_GOOD_READY_TO_USE )
                    {
                    //  Staying here in "ign on wait for pilot flame" state

                    //  Fan, ignition module, and redundant valve stay on...
                    BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON+fm_HEAT_PRIMARY_ON+fm_GAS_IGN_MOD_ON );

                    //  Heat system *IS* ready to use
                    (*this_vat).heat_ready_to_use = TRUE;
                    }

               break;


          //  -----  G A S _ C T R L _ E R R  ----- 
          //  We've had a failure -- set gas_ctrl_err_yn = "yes", then keep all outputs off.
          //  Stay in this state until gas_ctrl_err_yn is reset by the system error handler.  
          //
          //  The error handler will continually monitor the "gas_ctrl_err_yn" variable and
          //  will signal a system error when flag = "yes".  The error display will persist 
          //  until the user acknowledges it by pressing a button.  At that point, the system error 
          //  handler will reset the gas_error_yn to "no".  When this "FAILURE" state sees the
          //  gas_error_yn has been reset, it will re-initialize and retry as appopriate.
          case gcs_GAS_CTRL_ERR:
               //  See if we just arrived at this state
               if ( (*this_vat).gas_ctrl_substate == 0 )
                    {
                    //  SET THE FLAG that signals the error to the System Error handler. 
                    (*this_vat).gas_ctrl_err_yn = YN_YES;
                    //  Reset the clock -- will time how long we're here
                    (*this_vat).gas_ctrl_clk_16hz = 0;
                    //  Advance past the "init" substate
                    (*this_vat).gas_ctrl_substate++; 
                    }

               if ( (*this_vat).gas_ctrl_err_yn == YN_YES )
                    {
                    //  S t a y i n g   H e r e . . .
                    //  Gas_error_code still not cleared.  Staying here in the "Failure" state -- 
                    //  Keep pilot valve and main valve off.
                    BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_IGN_MOD_ON+fm_HEAT_PRIMARY_ON );

                    //  We normally would keep the fan OFF here...
                    if ( (*this_vat).sys_err_code == 0 )
                         {
                         BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         }
                    //  But if we currently have an overheating error (CPU too hot, oil too hot,
                    //  high limit tripped) we'll keep the fan on.  But... not on if other vat
                    //  is doing ign seq and doing the "fan off confirm fan sw open" step.
                    else {
                         uint8_t other_vat_gas_ctrl_state;

                         if ( this_vat == &right_vat )
                              other_vat_gas_ctrl_state = left_vat.gas_ctrl_state;
                         else other_vat_gas_ctrl_state = right_vat.gas_ctrl_state;
                         
                         if ( ((cpu_too_hot_error_yn == YN_YES) 
                                   || ((*this_vat).oil_tmp_too_hot_error_yn == YN_YES)
                                   || ((*this_vat).high_limit_error_yn == YN_YES))
                                 && (other_vat_gas_ctrl_state != gcs_FAN_OFF_WAIT_FAN_SW_OPEN) )
                              BIT_SET( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         else BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_GAS_DRAFT_FAN_ON );
                         }

                    //  Make sure we indicate that the "heat system" is NOT ready to use
                    (*this_vat).heat_ready_to_use = FALSE;
                    }
                 
               else {
                    //  Else "Gas Error Flag" has been reset to NO (or is invalid?) -- 
                    //  user has acknowledged error... we can attempt ignition again.

                    //  Re-init the gas ctrl sequence. --> Init (start over, try again)
                    (*this_vat).gas_ctrl_state = gcs_INIT;
                    (*this_vat).gas_ctrl_substate = 0;
                    }
               break;

          //  I N V A L I D ? ? ?
          default:
               {
               (*this_vat).gas_ctrl_state = gcs_INIT;
               (*this_vat).gas_ctrl_substate = 0;
               }

          }  // end of switch
          
       while ( (*this_vat).gas_ctrl_substate == 0 );
           
          // NOTE: "do switch {... } while (substate == 0)" will cause us
          //        to immediately go back and repeat the switch if we
          //        just transitioned to a new state and set substate = 0.


     }



// --------------------------------------------------------------------------------------
//  u p d _ o u t p s _ l e d s     (both sides)      (Update Outputs LED's)
//
//  This routine takes care of turning the "HEAT ON" LED on or off, based on the current
//  status of the heating system.
//
//  This routine is located here with the outputs control routines because the status of
//  the heat LED is dependent on what kind of heating system we have (gas or electric),
//  and the LED might not be a simple mimic of the main heat output.
//
//  For example, we *could* blink the heat LED during the gas pilot ignition phase.  
//  Once we have established a pilot flame, then the LED could turn on and off just as
//  the main heat valve turns on and off.
//
//  N O T E :  This routine only needs to be called when "need_disp_update" is TRUE.
// --------------------------------------------------------------------------------------

void upd_outps_leds( void )

     {
     //  The Main Loop turns off all LEDs, decimal points, and display digits each time
     //  it sets the "need_display_update" flag.  We only need to indicate which items
     //  should be turned ON, and can otherwise assume that the LED's and digits are OFF.

     //  R i g h t   H e a t   L e d
     //  Right-side heat led always controlled by right vat
     if ( sys1.fryer_type & ft_GAS )
          {
          if ( right_vat.gas_ctrl_state == gcs_FAN_OFF_WAIT_FAN_SW_OPEN )
               {
               //  Checking the fan switch: should be open since fan isn't on yet
               //     ==> BLINK the Heat Led  (irreg on/off: **------**------ )
               if ( (blink_tmr & BLINK_1HZ) && (blink_tmr & BLINK_2HZ) )
                    BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
               }
          else if ( right_vat.gas_ctrl_state == gcs_FAN_ON_WAIT_FAN_SW_CLOSED )
               {
               //  Fan is on, but no vacuum switch signal 
               //     ==> BLINK the Heat Led  (irreg on/off: *-*-----*-*----- )
               if ( (blink_tmr & BLINK_1HZ) && (blink_tmr & BLINK_4HZ) )
                    BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
               }
          else if ( right_vat.gas_ctrl_state == gcs_FAN_GOOD_WAIT_IGN )
               {
               //  Ign Mod is on, but no MV (flame detect) signal 
               //     ==> BLINK the Heat Led  (even on/off: *-*-*-*-*-*-*-*- )
               if ( blink_tmr & BLINK_4HZ )
                    BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
               }
          else if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
               {
               //  Else LED simply indicates heat on/off status
               BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
               }
          }
     else if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
          {
          //  Else LED simply indicates heat on/off status
          BIT_SET( misc_leds, RIGHT_HEAT_ON_LED );
          }

     //  L e f t   H e a t   L e d
     //  If Full Vat fryer: Left LED = same as Right LED
     if ( !(sys1.fryer_type & ft_SPLIT_VAT) )
          {
          if ( misc_leds & RIGHT_HEAT_ON_LED )
               BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
          }

     //  Else Left-side heat led controlled by left vat if split-vat fryer
     else if ( sys1.fryer_type & ft_GAS )
          {
          if ( left_vat.gas_ctrl_state == gcs_FAN_OFF_WAIT_FAN_SW_OPEN )
               {
               //  Checking the fan switch: should be open since fan isn't on yet
               //     ==> BLINK the Heat Led  (irreg on/off: **------**------ )
               if ( (blink_tmr & BLINK_1HZ) && (blink_tmr & BLINK_2HZ) )
                    BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
               }
          else if ( left_vat.gas_ctrl_state == gcs_FAN_ON_WAIT_FAN_SW_CLOSED )
               {
               //  Fan is on, but no vacuum switch signal 
               //     ==> BLINK the Heat Led  (irreg on/off: *-*-----*-*----- )
               if ( (blink_tmr & BLINK_1HZ) && (blink_tmr & BLINK_4HZ) )
                    BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
               }
          else if ( left_vat.gas_ctrl_state == gcs_FAN_GOOD_WAIT_IGN )
               {
               //  Ign Mod is on, but no MV (flame detect) signal 
               //     ==> BLINK the Heat Led  (even on/off: *-*-*-*-*-*-*-*- )
               if ( blink_tmr & BLINK_4HZ )
                    BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
               }
          else if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
               {
               //  Else LED simply indicates heat on/off status
               BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
               }
          }
     else if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
          {
          //  Else LED simply indicates heat on/off status
          BIT_SET( misc_leds, LEFT_HEAT_ON_LED );
          }

     }



//---------------------------------------------------------------------------------------
//  p e r f o r m _ h e a t _ s y s _ c t r l     (called from perform_outp_ctrl() below)
//
//  This routine selects the appropriate heat control method (which includes keeping
//  the heat off if the fryer is off, for example), then calls the appropriate
//  temperature regulating routine.
//---------------------------------------------------------------------------------------

static void perform_heat_sys_ctrl( vat_data_type *this_vat )

{
	uint8_t prev_heat_ctrl_method;

	//  P i l o t   I g n i t i o n   o r   P r i m a r y   C o n t a c t o r
	//  Ignite or extinguish the pilot flame (or primary contactor on/off) based on
	//  interlock conditions and "req heat sys enable" from the application code.
	//  (These routines DO NOT do anything with the main burners or main contactors)
	if ( sys1.fryer_type & ft_GAS ) control_gas_heat_sys( this_vat );
	else control_elec_heat_sys( this_vat );

	//  S e l e c t   t h e   h e a t   c o n t r o l   m e t h o d   ( a l g o r i t h m )
	// (Remember present method -- reset state to "init" when we change methods...)
	prev_heat_ctrl_method = (*this_vat).heat_ctrl_method;

	//  First of all, do we need to keep the heat TOTALLY OFF right now?
	//  Vat is off, or we have a serious error?
	if ( ((*this_vat).sys_err_requires_heat_shutdown) 
			|| ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF) 
			|| (pwr_up_delay)  )
	{
		(*this_vat).heat_ctrl_method = hcm_KEEP_HEAT_TOTALLY_OFF;
	}
	
	//  BoilOut: Handler here will give us heat only during actual "boiling" substate,
	//  because clean-out mode forces vat -OFF- (handled above) during other substates.
	else if ( (*this_vat).fryer_mode == fm_CLEAN_OUT_MODE )
	{
		(*this_vat).heat_ctrl_method = hcm_CLEAN_OUT_HEAT_CTRL;
	}

	//  Filter Menu activated, or actually doing filtering: keep the heat off the whole time,
	//  but on gas fryers would be okay to keep the pilot flame lighted.
	else if ( ((*this_vat).filter_menu_code > 0 ) ||
			(((*this_vat).oil_mgmt_mode != FILTER_IDLE ) ))
	{
		//  We've already determined the vat is ON...
		(*this_vat).heat_ctrl_method = hcm_KEEP_MAIN_HEAT_OFF_BUT_ENABLED;
	}

	//  Else if drain had been opened, don't allow main heat on again
	//  until user confirms the pot has been refilled.
	else if ( (*this_vat).is_pot_filled_code > 0 )
	{
		//  We've already determined the vat is ON...
		(*this_vat).heat_ctrl_method = hcm_KEEP_MAIN_HEAT_OFF_BUT_ENABLED;
	}
	
	//  Cook mode?
	else if ( (*this_vat).fryer_mode == fm_COOK_MODE )
	{
		if ( (sys1.fryer_type & ft_GAS)
				&& (sys2.misc_options & misc_ENERGY_SAVE_ENABLED)
				&& ((*this_vat).cook_idle_secs > 2*60) )
		{
			(*this_vat).heat_ctrl_method = hcm_ENERGY_SAVE_HEAT_CTRL;
		}
		else 
		{
			(*this_vat).heat_ctrl_method = hcm_COOK_HEAT_CTRL;
		}
	}
	
	//  Idle mode
	else if ( (*this_vat).fryer_mode == fm_IDLE_MODE )
	{
		if (sys1.fryer_type & ft_GAS)
		{
			(*this_vat).heat_ctrl_method = hcm_ENERGY_SAVE_HEAT_CTRL;
		}
		else // Electric.
		{
			//  Standby Idle heat control: sloppier regulation
			//  with a tradeoff of fewer contactor cycles
			(*this_vat).heat_ctrl_method = hcm_STANDBY_HEAT_CTRL;
		}
	}

	//  Melt Mode?
	else if ( (*this_vat).fryer_mode == fm_MELT_MODE )
	{
		(*this_vat).heat_ctrl_method = hcm_MELT_HEAT_CTRL;
	}
		
	//  Else keep it off
	else (*this_vat).heat_ctrl_method = hcm_KEEP_HEAT_TOTALLY_OFF;

	//  Did we just change to a different heat control method?
	//  If so, we need to start at the "init" state for the new heat method.
	if ( (*this_vat).heat_ctrl_method != prev_heat_ctrl_method )
	{
		//  Start at the "init" state of new method
		(*this_vat).heat_ctrl_state = 0;
		//  If entering or exiting Energy Save mode, log it
		if ( (*this_vat).heat_ctrl_method == hcm_ENERGY_SAVE_HEAT_CTRL )
			alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_ENTER_ESAVE_HEAT, 0 );
		else if ( prev_heat_ctrl_method == hcm_ENERGY_SAVE_HEAT_CTRL )
			alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_EXIT_ESAVE_HEAT, 0 );
	}


	//  C a l l   t h e   a c t i v e   c o n t r o l   r o u t i n e 
	//  Now keep the heat off or regulate the heat output as needed
	switch ( (*this_vat).heat_ctrl_method )
	{
	case hcm_MELT_HEAT_CTRL: 
		//  Heat sys enabled, regulating for gentle preheat of cold oil
		do_melt_heat_ctrl( this_vat );     //  Normal "fixed pulse" melt mode
		break;

	case hcm_COOK_HEAT_CTRL:                //  Normal cook mode control
		//  Heat sys enabled, regulating for cooking in oil
		do_cook_heat_ctrl( this_vat );     //  (Also for filter lockout mode)
		break;

	case hcm_ENERGY_SAVE_HEAT_CTRL:              //  Gas Fryers - Energy Save mode
		do_energy_save_heat_ctrl( this_vat );   //  Shut down fan & pilot when possible
		break;

	case hcm_STANDBY_HEAT_CTRL:             //  Trade off sloppier heat regulation
		do_standby_heat_ctrl( this_vat );  //  in exchange for fewer contactor cycles
		break;

	case hcm_CLEAN_OUT_HEAT_CTRL:
		//  Heat sys enabled, heat regulated for water
		do_clean_out_heat_ctrl( this_vat );
		break;

	case hcm_KEEP_MAIN_HEAT_OFF_BUT_ENABLED:
		//  Keeps heat sys enabled, but keeps main heat off.
		do_keep_main_heat_off_but_enabled_heat_ctrl( this_vat );
		break;

	default:
		//  Keeps heat sys disabled and keeps main heat off.
		do_keep_heat_totally_off_heat_ctrl( this_vat );
	}
}


// --------------------------------------------------------------------------------------
//  o c _ m o n i t o r _ r e c o v e r y _ t e s t      (called from main loop)
//
//  This routine is called every pass through the main loop, whether the vat is ON or
//  OFF.  The PwrOnOff routine resets the vat.recovery_test_state to rts_INIT each time
//  the status changes from OFF to ON.  All other state changes are handled here.
//
//  This routine handles the state machine for the automatic Recovery Test, which times
//  the heat-up from 250ï¿½F to 300ï¿½F for each cold start.
//
//  NOTE: The xxx_vat.recovery_test_secs value is retained at its previous value until
//  we reset it to begin a new test.  After a warm start, for example, or even the next
//  cold start, the recovery_test_secs value still indicates the results of the previous
//  test.  If the test was abandoned, for example, then the indicated value will show
//  how long the test ran before being abandoned.
//
//  The Timer ISR routine knows to increment the recovery_test_secs ONLY when the 
//  corresponding recovery_test_state is in the rts_TIMING state.
// --------------------------------------------------------------------------------------

//  In order to get consistent results timing from 250ï¿½F to 300ï¿½F, we need a consistent
//  "running start" between 200ï¿½F and the start of timing at 250ï¿½F.  Therefore, if we
//  are already above 200ï¿½F at power up, we'll skip this test. Otherwise, a fryer
//  turned on at 248ï¿½F would likely have a much slower 250ï¿½-to-300ï¿½ time than a fryer
//  that was turned on at 150ï¿½ and has already been heating for several minutes with
//  a high rate-of-rise by the time it hits 250ï¿½F and starts the timer.
//  (i.e. a static start compared to a running start...)

#define  RT_RUNNING_START_TMP_F    200       //  Must be <= 200 at pwr on so we can get a
                                             //  consistent running start between 200ï¿½F & 250ï¿½F

#define  RT_BEGIN_TIMING_TMP_F     250       //  Then we'll time the heat-up from 250ï¿½F to 300ï¿½F
#define  RT_END_TIMING_TMP_F       300 

#define  RT_MAX_POSSIBLE_SECS (5*60)         //  Give up/finish test after 5 minutes

void oc_monitor_recovery_test( vat_data_type *this_vat )
     {
     uint8_t  temp_byte;

     //  Run the recovery test state machine
     switch ( (*this_vat).recovery_test_state )
          {
          case rts_INIT:
               //  As soon as we have a good temperature reading:
               //      If not too hot already, start test; else skip due to "warm start".
               //  Otherwise, if probe unavailable, or error, stay in "init".
               (*this_vat).recovery_test_error_yna = YN_NO;
               
               if ( (*this_vat).oil_tmp_status == AINP_NORMAL )
                    {
                    if ( (*this_vat).oil_tmp_f <= RT_RUNNING_START_TMP_F )
                         (*this_vat).recovery_test_state = rts_WAIT_START_TMP;
                    else (*this_vat).recovery_test_state = rts_WARM_START;
                    }
               break;

          case rts_WAIT_START_TMP:
               //  Waiting until we heat up to Start Temperature, then start timing
               //  We could be in Melt Mode at this point, with heat cycling on and off.
               if ( ((*this_vat).oil_tmp_f >= RT_BEGIN_TIMING_TMP_F)
                         && ((*this_vat).oil_tmp_status == AINP_NORMAL) )
                    {
                    (*this_vat).recovery_test_state = rts_TIMING;
                    //  Reset recovery clock to 0 as we begin a new recovery test
                    (*this_vat).recovery_test_secs = 0;
                    (*this_vat).last_recovery_test_secs = 0;
                    alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_RECOVERY_TEST_START, 0 );
                    }

               //  Else if something messes up and keeps the heat off between 210 and 250,
               //  then we'll abandon this test -- we want a consistent "running start"
               //  for all timed recovery tests.  (See comments below.)
               else if ( ((*this_vat).heat_off_clk_10hz > (10*10))
                         && ((*this_vat).oil_tmp_f >= RT_RUNNING_START_TMP_F+10)
                         && ((*this_vat).oil_tmp_status == AINP_NORMAL) )     
                    {
                    (*this_vat).recovery_test_state = rts_QUIT;
                    (*this_vat).last_recovery_test_secs = 0x8000;     //  Quit, @ 0 seconds
                    if ( this_vat == &left_vat )
                         {
                         rt_left_vat_recovery_test_event_yn = YN_YES;
                         }
                    else {
                         rt_right_vat_recovery_test_event_yn = YN_YES;
                         }
                    }

               //  Abandoning recovery test during "Wait for Start Tmp":
               //  -----------------------------------------------------
               //  Don't test for "heat off" cancelation until we're well into the
               //  running start range: At initial power on heat has likely been off
               //  for > 10 seconds -- don't bail out. Also, during melt mode heat is
               //  routinely cycled off for > 10 seconds -- don't bail out.  However,
               //  by the time we reach 200ï¿½ & higher, we are out of Melt Mode and the
               //  heat should be on full blast... any interruption would mess up the test.
               //  Also, user could toggle into Idle mode between 200 & 250: we'll quit
               //  once we get close enough to Idle setpoint and heat cycles off.  But 
               //  if user toggles to Idle at low temp and heat never turns off and
               //  user toggles back to Cook mode, we can continue this recovery test.
               break;

          case rts_TIMING:
               //  Interrupt ISR increments recovery_test_secs once each second
               //  while we are in the "Timing" state.  Watch for end temperature.

               //  While timing, keep "last recovery secs" updated -- used for INFO button display
               (*this_vat).last_recovery_test_secs = (*this_vat).recovery_test_secs;

               //  D o n e   w i t h   t h i s   T e s t ?
               //  Test is finished when we hit End Temperature...
               if ( (((*this_vat).oil_tmp_f >= RT_END_TIMING_TMP_F) 
                                   && ((*this_vat).oil_tmp_status == AINP_NORMAL))
                          //  ...or if we've tried for max possible time...
                     || ((*this_vat).recovery_test_secs >= RT_MAX_POSSIBLE_SECS)
                          //  ...or QUIT if something has kept the heat off for 10 seconds or more
                          //    (for example, toggling into Idle mode, or error code...)
                     || ((*this_vat).heat_off_clk_10hz > (10*10) )     
                          //  ...or if vat turned off, or filter activated, etc.
                     || ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF)
                     || (((*this_vat).oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE)
                          && ((*this_vat).oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE)) )
                    {
                    //  Note as "Completed" ONLY if we actually hit ending temp.
                    //  Everything else will be noted as "quit".
                    if ( ((*this_vat).oil_tmp_f >= RT_END_TIMING_TMP_F) 
                                   && ((*this_vat).oil_tmp_status == AINP_NORMAL) )
                         {
                         (*this_vat).recovery_test_state = rts_COMPLETE;
                         if ( (*this_vat).recovery_test_secs <= 255 )
                              temp_byte = (*this_vat).recovery_test_secs;
                         else temp_byte = 255;
                         alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_RECOVERY_TEST_END, temp_byte );

						 /* TT code: capture recovery test result */
						 if ( this_vat == &left_vat )
						      {

						      recovery_test.left_complete_alarm = 1;
						      recovery_test.left_result = temp_byte;
                         }
						 else
						      {

					          recovery_test.right_complete_alarm = 1;
						      recovery_test.right_result = temp_byte;
						      }

                         }
                    else {
                         (*this_vat).recovery_test_state = rts_QUIT;
                         alog_add_to_activity_log( this_vat, log_MISC_EVENT, log_RECOVERY_TEST_QUIT, 0 );
                         }

                    //  If we exceeded allowed time, signal error -- even if test not complete
                    if ( (*this_vat).recovery_test_secs > sys3.recovery_test_limit_secs )
                         {
                         //  Activate "Recovery test error" if we exceeded allowed heat-up time.
                         (*this_vat).recovery_test_error_yna = YN_YES;
                         //  Increment number of consecutive recovery faults for this vat
                         (*this_vat).consec_recovery_faults_cnt++;
                         (*this_vat).recovery_fault_msg_delay_secs = RECOVERY_FAULT_REPEAT_SECS;

						 /* TT codeï¼š Get alarm */
						 if ( this_vat == &left_vat )
						      {
						      gd_alarms.recovery_alarm.left_alarm_sta = TRUE;
                         }
						 else
						      {
							  gd_alarms.recovery_alarm.right_alarm_sta = TRUE;
						      }

                         }
                    //  Else if good (& complete), reset the count of consecutive recovery faults
                    else {
                         if ( (*this_vat).recovery_test_state == rts_COMPLETE )
                              (*this_vat).consec_recovery_faults_cnt = 0;

						 /* TT codeï¼š Get alarm */
						 if ( this_vat == &left_vat )
						      {
							  gd_alarms.recovery_alarm.left_alarm_sta = FALSE;
                         }
						 else
						      {
							  gd_alarms.recovery_alarm.right_alarm_sta = FALSE;
						      }
                         }

                    //  S a v e   R e s u l t s  (for the daily totals)
                    //  Regular update stats routine will take care of this...
                    (*this_vat).last_recovery_test_secs = (*this_vat).recovery_test_secs;
                    //  If we QUIT this test (before hitting end temp) set MSB = 1.
                    if ( (*this_vat).recovery_test_state == rts_QUIT )
                         (*this_vat).last_recovery_test_secs |= 0x8000;

                    if ( this_vat == &left_vat )
                         {
                         rt_left_vat_recovery_test_event_yn = YN_YES;
                         }
                    else {
                         rt_right_vat_recovery_test_event_yn = YN_YES;
                         }

                    }

               break;

          //  else rts_COMPLETE, rts_QUIT, rts_WARM_START:  nothing to do...
          }
     
     }


 
// --------------------------------------------------------------------------------------
//  o c _ r e s e t _ h e a t _ f a i l u r e _ v a r s   (called from "ack sys err")
//
//  This routine clears the "failure" code and resets the monitoring variables for
//  the start of a new monitoring period.
// --------------------------------------------------------------------------------------

void oc_reset_heat_failure_vars( vat_data_type *this_vat )
     {
     //  Keep failure status = "No"
     (*this_vat).hf_heat_failure_yn = YN_NO;
          
     //  Keep monitoring variables reset, ready to begin a new monitoring period
     (*this_vat).hf_accum_monitor_10ths = 0;
     (*this_vat).hf_accum_heat_on_10ths = 0;
     (*this_vat).hf_starting_oil_tmp_f = (*this_vat).oil_tmp_f;
     }

//  Also a "local" (non-banked) copy of the same thing -- called quite a few times
//  from routine below, so using non-banked call is faster and more efficient.
static void _reset_heat_failure_vars( vat_data_type *this_vat )
     {
     //  Keep failure status = "No"
     (*this_vat).hf_heat_failure_yn = YN_NO;
          
     //  Keep monitoring variables reset, ready to begin a new monitoring period
     (*this_vat).hf_accum_monitor_10ths = 0;
     (*this_vat).hf_accum_heat_on_10ths = 0;
     (*this_vat).hf_starting_oil_tmp_f = (*this_vat).oil_tmp_f;
     }


// --------------------------------------------------------------------------------------
//  o c _ m o n i t o r _ h e a t _ f a i l u r e _ 1 h z     (called from Errors.C)
//
//  This routine is called once per second by the check_for_sys_errs_1hz() routine.
//  It tries to detect the situation where the vat *thinks* it is heating, but we
//  aren't seeing positive results that it actually is heating.  The primary situation
//  we are trying to catch is when the big power cord on an electric fryer is unplugged
//  or is not plugged in fully.  The control runs from a separate 120v power cord, and
//  is turning the heat contactors on and off, but the heaters themselves are not
//  getting any power, so no heating is being performed.
// --------------------------------------------------------------------------------------

#define hf_DEG_BELOW_SETPT (20)    //  Monitor only if 20ï¿½F or more below setpoint


#define hf_COLD_STARTING_TMP_F (120)    //  Below 120ï¿½ we could have thick, brand new oil,
                                        //  which doesn't flow well and could lead to false E-22's
//  C o l d   O i l
#define hf_COLD_MONITOR_10THS  ((7*60)*10)     //  Over at least a 7-minute monitoring period...
#define hf_COLD_HT_ON_10THS    (((3*60)+30)*10)     //  ...after 3.5 minutes or more accum heat on time

#define hf_COLD_EXPECTED_RISE_F  30          //  ...we should see at least a 30ï¿½F rise*

//  W a r m   o r   H o t   O i l
#define hf_WARM_MONITOR_10THS  ((5*60)*10)     //  Over at least a 5-minute monitoring period...
#define hf_WARM_HT_ON_10THS    (((2*60)+30)*10)     //  ...after 2.5 minutes or more accum heat on time

#define hf_WARM_EXPECTED_RISE_F  30          //  ...we should see at least a 30ï¿½F rise*

//   *Note: Even at Melt pulse rate (15 on, 15 off) we should see 20ï¿½ rise PER MINUTE.
//          That is, 30 seconds of heat on time should create a 20ï¿½ rise in temperature.
//          We are conservatively testing for only a 30ï¿½ rise from 150 seconds of heat on.

#define hf_STIR_DEG_F_PER_SEC_8F (-0.5*256)  //  Neg deg-per-sec ==> stirred oil, or added cold oil?**

//  **Note: If fryer not heating, we may see a slightly negative rate-of-rise -- hot
//          oil cooling off to ambient.  But if we see a BIG rate-of-fall, something else
//          is going on here: user stirred oil?  user added cold oil?  user dropped product?
//          In any event, we will reset our monitoring period due to the disruption.

void oc_monitor_heat_failure_1hz( vat_data_type *this_vat )
     {
     //  H e a t   F a i l   M o n i t o r i n g
     //  Monitor the heating system (heat on times) and try to detect problems
     //  where the control is turning the heat output on but we are not seeing a 
     //  corresponding rise in temperature.

     //  First of all, keep everything reset if we are off, or cooking, or already
     //  have an error condition, or are within 20ï¿½F of setpoint.  If the heat
     //  actually goes out (cord unplugged), we eventually will drop 20ï¿½ below
     //  setpoint again and the monitoring function will kick in again.
     //  Likewise, if we see our desired temp increase, reset the monitoring period.

     //  Heat Error feature disabled?
     if ( (sys2.misc_options & misc_HEAT_ERR_ENABLED) == 0 )
          {
          //  Feature DISABLED: Keep failure status = "No". 
          //  (also keeps monitoring variables reset for start of a new period)
          _reset_heat_failure_vars( this_vat );
          }

     //  Else if some reason we shouldn't be monitoring right now, keep monitor variables reset.
     //  (Don't monitor while Off, while cooking, while filtering, if error condition, etc.)
     else if ( (((*this_vat).oil_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f - hf_DEG_BELOW_SETPT)) 
                        && ((*this_vat).fryer_mode != fm_MELT_MODE))
               || ((*this_vat).cooking_right_now)
               || ((*this_vat).oil_mgmt_mode != FILTER_IDLE)
               || ((*this_vat).fryer_on_off_mode == fm_FRYER_OFF) 
               || ((*this_vat).sys_err_requires_heat_shutdown == TRUE)
               || ((*this_vat).oil_tmp_deg_f_per_sec_8f <= hf_STIR_DEG_F_PER_SEC_8F) // Stirred, or added cold oil?
               || ((*this_vat).heat_off_clk_10hz >= (60*10)) )   //  Something keeping heat off?
          {
          //  Keep failure status = No, keep monitoring variables reset.
          //  Ready to begin new monitoring period if normal heating resumes.
          _reset_heat_failure_vars( this_vat );
          }

     //  Else we are currently monitoring our heating performance.
     //  Note: We *could* already have a heat failure condition but we keep monitoring
     //  so that if we do see expected rise we will then cancel the heat failure.
     else {
          int16_t tmp_rise_f;
          
          //  M o n i t o r i n g :
          //  If no heat seen yet this period, keep the starting tmp updated
          //  (So when we do see the first heat pulse, we have starting tmp recorded)
          if ( (*this_vat).hf_accum_heat_on_10ths == 0 )
               (*this_vat).hf_starting_oil_tmp_f = (*this_vat).oil_tmp_f;
          
          //  Calculate tmp rise from start of monitoring period
          tmp_rise_f = (*this_vat).oil_tmp_f - (*this_vat).hf_starting_oil_tmp_f;
          
          //  If we've heated X seconds over last Y second period, and we haven't
          //  seen at least a Z degree rise in temperature, signal the error now.
          if ( (*this_vat).hf_starting_oil_tmp_f <= hf_COLD_STARTING_TMP_F )
               {
               //  V e r y   L o w   T e m p :
               //  Could be brand new oil -- give extra margin to avoid false E-22's.
               //  We've seen field data with brand new (thick) oil where first 5 minutes
               //  of heating only raises main probe temp by 7ï¿½, even though level probes
               //  increased by 100+ï¿½ during that same time.  Thick cold oil surrounds
               //  main probe even though rest of vat is heated up and flowing well.
               if ( tmp_rise_f >= hf_COLD_EXPECTED_RISE_F ) 
                    {
                    //  Reset the monitoring variables -- begin a new monitoring period.
                    //  (If we had activated "heat failure", this cancels it...)
                    _reset_heat_failure_vars( this_vat );
                    }
               else if ( ((*this_vat).hf_accum_monitor_10ths >= hf_COLD_MONITOR_10THS)
                      && ((*this_vat).hf_accum_heat_on_10ths >= hf_COLD_HT_ON_10THS) )
                    {
                    //  Else signal the error: Heat Failure
                    (*this_vat).hf_heat_failure_yn = YN_YES;
                    }
               }
          else {
               //  W a r m   o r   H o t   T e m p :
               //  Above a certain point we can expect oil to be flowing well and
               //  therefore can demand a more realistic temperature increase
               //  without as much concern for a false E-22 resulting from thick oil.
               if ( tmp_rise_f >= hf_WARM_EXPECTED_RISE_F ) 
                    {
                    //  Reset the monitoring variables -- begin a new monitoring period.
                    //  (If we had activated "heat failure", this cancels it...)
                    _reset_heat_failure_vars( this_vat );
                    }
               else if ( ((*this_vat).hf_accum_monitor_10ths >= hf_WARM_MONITOR_10THS)
                      && ((*this_vat).hf_accum_heat_on_10ths >= hf_WARM_HT_ON_10THS) )
                    {
                    //  Else signal the error: Heat Failure
                    (*this_vat).hf_heat_failure_yn = YN_YES;
                    }
               }
          }

     }


/*---------------------------------------------------------------------------------------
 *  p e r f o r m _ o u t p _ c t r l      (called from the main loop)
 *
 *  This routine takes care of controlling the outputs (ie the bits in the outp_drvr_data
 *  byte) based on current requests, the current system error status, etc.
 *
 *  Above all, however, this routine will not touch ANY related output when its 
 *  corresponding "oc_xxx_req_direct_io_ctrl" is set to TRUE (or any non-FALSE value).
 *  We will completely disown outputs in those situations -- reqardless of error conditions,
 *  drain open/closed status, etc. -- and allow the tech or mfg mode routine complete 
 *  on/off control of the outputs.
 *
 *  The "oc_xxx_req_direct_io_ctrl" is a fairly safe mechanism, however.  The entire byte
 *  is cleared each time through the Main Loop -- so a noise spike that might corrupt that
 *  byte will affect the output only for one main-loop pass.  (Any routine taking direct
 *  control of the output must repeatedly assert its control by repeatedly setting the 
 *  direct_io_ctrl bit.)  If we happened to get an outputs driver update (interrupt
 *  driven) before the oc_req_direct_io_ctrl flag got reset again, then the noise-corrupted
 *  output could be applied to the relays until the next 10Hz update.
 *
 *-----------------------------------------------------------------------------------------------------------*/

void perform_outp_ctrl( void )
{
   uint8_t temp_byte;

	// S h u t d o w n   P e n d i n g ?
	// See if we need to spread the word that a system shutdown is requested/pending.
	// Request starts by some routine calling the ocActivateSystemShutdownRequest() routine above.
	// Must then call "Continue Shutdown Request" repeatedly to keep request alive, else expires below.
	if (ocSystemShutdownRequested == TRUE)
	{
		if (ocSystemShutdownTmr16Hz > 0)
		{
			ocSystemShutdownTmr16Hz--;

			// If ALL related systems indicate it's ok to shutdown, set the global "ok" flag.
			// Flags are reset to FALSE at start of shutdown request.  Components set them TRUE
			// when they reach an "ok to shutdown" state -- done reading/writing, etc.
			if ( (ocProdMgrShutdownOk == TRUE) && (ocSysMgrShutdownOk == TRUE) && 
				  (ocStatsMgrShutdownOk == TRUE) && (ocActivityLogMgrShutdownOk == TRUE) && 
				  (ocDataLogShutdownOk == TRUE) )
			{
				ocOkToShutdownSystem = TRUE;			// Everybody ready to shut down.
			}
			else
			{
				ocOkToShutdownSystem = FALSE;			// Else shut down request still pending.
			}

		}
		else
		{
			ocSystemShutdownRequested = FALSE;		// Else we had request, but it has expired -- cancel it.
			ocOkToShutdownSystem = FALSE;				// (Caller stopped calling the "continue request" function.)
		}
   }


	//  H e a r i n g   I m p a i r e d   S t r o b e s
	//  We are using a digital output on the Expansion Connector to turn a strobe light
	//  on or off for hearing impaired employees.  We want the strobe light ON if we
	//  have error code and vat is on, or if we have a cook alarm, cook eoc, or quality
	//  timer eoc.  LOW output turns the strobe on, HIGH output turns the strobe off.
	temp_byte = FALSE;

	if ( sys1.fryer_type & ft_SPLIT_VAT )
	{
		if ( (left_vat.sys_err_code > 0) 
				&& ((left_vat.fryer_on_off_mode == fm_FRYER_ON)
					|| (left_vat.err_report_step < ERS_USER_ACKD)) )
		temp_byte = TRUE;
		else if ( (left_vat.fryer_mode == fm_COOK_MODE) 
				&& (left_side.any_alarm_or_eoc_right_now) )
		temp_byte = TRUE;
	}

	if ( (right_vat.sys_err_code > 0) 
			&& ((right_vat.fryer_on_off_mode == fm_FRYER_ON)
				|| (right_vat.err_report_step < ERS_USER_ACKD)) )
	{
		temp_byte = TRUE;
	}
	else if ( right_vat.fryer_mode == fm_COOK_MODE )
	{
		if ( right_side.any_alarm_or_eoc_right_now )
		temp_byte = TRUE;
		else if ( !(sys1.fryer_type & ft_SPLIT_VAT)  // (full vat)
				&& (left_side.any_alarm_or_eoc_right_now) )
		temp_byte = TRUE;
	}

	// Deaf Support:  Turn on light to mimic various alarms and errors noted above.
	if ( temp_byte == FALSE )	
	{
		ToggleStrobeLight(STROBE_LIGHT_OFF);	
	}
	else 
	{
		ToggleStrobeLight(STROBE_LIGHT_ON);		
	}	
	

	// ------------  H E A T   O U T P U T S  -------------
	//  Call routines to control the Heat outputs, unless someone else is taking direct
	//  control of the heat outputs.  NOTE: The HeatCtrl routines know to keep the heat
	//  OFF if vat is off, or if pwr up delay, or vat has serious error code.

	//  If gas fryer, monitor the fan operation always, even during direct io control
	//  (If fan stays on during control, we won't have to re-do the fan start sequence)
	if ( sys1.fryer_type & ft_GAS )
	{
		monitor_draft_fan_status();
	}
	else 
	{
		//  Else keep the draft fan monitor stuff reset
		oc_left_fan_sw_status = fss_UNCONFIRMED;
		oc_right_fan_sw_status = fss_UNCONFIRMED;
		oc_draft_fan_status = dfs_FAN_OFF;
	}

	if ( oc_heat_req_direct_io_ctrl )
	{
		//  Some other routine -- tech mode, etc --  is taking direct control of the
		//  heat output. Keep everything reset so we start fresh when direct io control
		//  is released and we resume normal operation.
		left_vat.req_heat_system_enable = FALSE;
		right_vat.req_heat_system_enable = FALSE;

		left_vat.gas_ctrl_state = gcs_INIT;
		right_vat.gas_ctrl_state = gcs_INIT;

		left_vat.gas_ctrl_err_yn = YN_NO;
		right_vat.gas_ctrl_err_yn = YN_NO;

		left_vat.heat_ready_to_use = FALSE;
		right_vat.heat_ready_to_use = FALSE;

		left_vat.heat_ctrl_method = hcm_INIT_HEAT_CTRL;
		right_vat.heat_ctrl_method = hcm_INIT_HEAT_CTRL;
	}
	else 
	{
		//  Okay to use heat if requested -- heat ctrl routines will check
		//  for vat = -OFF- state, and will check for "filter_keep_heat_off" flags.

		//  Left Vat (if split)
		if ( sys1.fryer_type & ft_SPLIT_VAT )
		{
			perform_heat_sys_ctrl( &left_vat );
		}
		else 
		{
			//  Else ALL outputs off for this non-existent left vat
			keep_left_vat_heat_sys_disabled();
		}
		
		//  Right Vat (or full vat)
		perform_heat_sys_ctrl( &right_vat );
	}
}



// --------------------------------------------------------------------------------------
//  u p d a t e _ d r a i n _ m o t o r _ s t a t e _ m a c h i n e _ 1 0 h z
//
//  Called from 300 hz "update_io_board_outp_drvrs_300hz()" routine below.
//
//  "CLOSED" and "OPEN" states are unpowered -- nothing is in motion.  Presumeably,
//  the drain is stopped in the fully closed or fully open position.
//
//  "CLOSING" and "OPENING" states are while actuator is powered and in motion.
//
//  Based on requested "drain open" status from this_vat.outp_ctrl_data:
// 
//    CLOSED  ==>   OPENING   ==>   OPEN   ==>  CLOSING  ==>  CLOSED ...
//                                                                      
//  If "drain open" request changes while opening or closing, we execute a short
//  "reversing" delay (motor off) before energizing in opposite direction:
//
//    OPENING  ==>  REVERSING  ==>  CLOSING
//
//    CLOSING  ==>  REVERSING  ==>  OPENING
//
// --------------------------------------------------------------------------------------

#define DRAIN_EXPECTED_TRAVEL_10THS (5*10)      // 5 seconds
#define DRAIN_MOTOR_ENERGIZE_10THS  (10*10)     // 10 Seconds
#define DRAIN_MOTOR_REVERSE_DELAY_10THS (5)     // 1/2 second


// --------------------------------------------------------------------------------------
//  u p d a t e _ i o _ b o a r d _ o u t p _ d r v r s _ 3 0 0 H z 
//
//  This routine updates the three 5891 outputs drivers on the I/O board.
//  This update must be performed 300 times per second -- after calling the 
//  "do_aif_comm_300hz()" routine -- in order to transmit data back to the AIF board.
// --------------------------------------------------------------------------------------

void update_io_board_outp_drvrs_300hz( void )
{
	static uint16_t drvr_5891_data;   //  We have three 5891's in series
   static uint8_t drvr_5891_motor_data;
     
	//  --------  1 0   H z   T i m e b a s e  --------
   //  We need to sample/update the outputs every 300 Hz in order to communicate
   //  with the AIF board, but we don't need to actually change the non-comm
   //  outputs nearly that fast, so we run the drain motor state machines
   //  and update the other outputs at 10 hz (an even division of 300 hz).
   outp_300hz_cnt++;

   if ( outp_300hz_cnt >= 30 )
   {
		//  --------  1 0   H z  --------
		outp_300hz_cnt = 0;
		
		//  Prepare data to clock out to the 5891's
		//  (Heat Outputs are actually on a 5841, not a 5891)
		drvr_5891_data = 0;
		
//.............................................................................

#ifdef DEMO_SOFTWARE		
		
      //  >>> DEMO:  KEEP ALL HEAT RELATED OUTPUTS OFF!  (In case connector plugged on)

      //  Since we don't really turn the fan *output* on in DEMO mode,
      //  we need to run draft fan "on time" based on the fan on *request* bits
      if ( (sys1.fryer_type & ft_GAS) && 
           ((left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) 
            || (right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON)) )
      {
         if ( oc_draft_fan_on_clk_10hz < 0xFFFF )
            oc_draft_fan_on_clk_10hz++;
      
				rt_fan_on_10ths_accum++;
		}
      else oc_draft_fan_on_clk_10hz = 0;

//.............................................................................
		
#else		

		//  P R I M A R Y   C O N T A C T O R   o r   G A S   V A L V E
		//  Primary contactor for electric fryers, optional redundant valve for gas.
		if ( left_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
		     BIT_SET( drvr_5891_data, OUTP_5891_LEFT_HEAT_PRIMARY_ON );
		
		if ( right_vat.outp_ctrl_data & fm_HEAT_PRIMARY_ON )
		     BIT_SET( drvr_5891_data, OUTP_5891_RIGHT_HEAT_PRIMARY_ON );
		
		//  G A S   F R Y E R S    (Or operating in EA or Panel Test mode)
		if ( (sys1.fryer_type & ft_GAS) ||
		     ((prog_mode_active == MFG_MODE) && ((prog_mfg_mode_type == MFG_ELEC_ASSY_TEST) || (prog_mfg_mode_type == MFG_PANEL_TEST))) )
		{
			if ( left_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_LEFT_GAS_IGN_MOD_ON );
			
			if ( right_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_RIGHT_GAS_IGN_MOD_ON );
			
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_LEFT_GAS_HEAT_ON );
			
			if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_RIGHT_GAS_HEAT_ON );
			
			if ( (left_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) 
			          || (right_vat.outp_ctrl_data & fm_GAS_DRAFT_FAN_ON) )
			     BIT_SET( drvr_5891_data, OUTP_5891_GAS_DRAFT_FAN_ON );
		}
		     
		//  E L E C T R I C   F R Y E R S
		else 
		{
			if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_LEFT_ELEC_HEAT_ON );
			
			if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
			     BIT_SET( drvr_5891_data, OUTP_5891_RIGHT_ELEC_HEAT_ON );
		}

#endif		
		
		
		     
		//  --------  1 0   H z   O n - T i m e   A c c u m u l a t o r s  --------
		//  Now update all the hours log 10th's accumulators.  These "un-protected"
		//  run-time values are periodically used to update the data in the 
		//  checksum-protected stats record.
		
		//  The "power live" accum logs running hours on the controller, including time
		//  the controller is running with the power switch in the "-OFF-" position.
		rt_pwr_live_10ths_accum++;
		
		//  Is Left side on right now?
		if ( left_vat.fryer_on_off_mode == fm_FRYER_ON )
		{
			rt_day_left_pwr_on_10ths_accum++;
			//  Log Melt/Cook/Idle/Filter times...
			if ( left_vat.fryer_mode == fm_COOK_MODE )
			   rt_left_cook_time_10ths_accum++;
			else if ( left_vat.fryer_mode == fm_MELT_MODE )
			   rt_left_melt_time_10ths_accum++;
			else if ( left_vat.fryer_mode == fm_IDLE_MODE )
				rt_left_idle_time_10ths_accum++;
		}
		 
		// Clean out mode and oil mgmt modes can be active with vat on or off.
/*		if ( left_vat.fryer_mode == fm_CLEAN_OUT_MODE )
		{
			rt_left_clean_out_time_10ths_accum++;
		} */

		if ( (left_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
			  (left_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
		{
			rt_left_filter_time_10ths_accum++;	
		}
		
		//  Is Right side on right now?
		if ( right_vat.fryer_on_off_mode == fm_FRYER_ON )
		{
			rt_day_right_pwr_on_10ths_accum++;
			//  Log Melt/Cook/Idle/Filter times...
			if ( right_vat.fryer_mode == fm_COOK_MODE )
				rt_right_cook_time_10ths_accum++;
			else if ( right_vat.fryer_mode == fm_MELT_MODE )
				rt_right_melt_time_10ths_accum++;
			else if ( right_vat.fryer_mode == fm_IDLE_MODE )
				rt_right_idle_time_10ths_accum++;
		}

		// Clean out mode and oil mgmt modes can be active with vat on or off.
/*		if ( right_vat.fryer_mode == fm_CLEAN_OUT_MODE )
		{	
			rt_right_clean_out_time_10ths_accum++;
		} */

		if ( (right_vat.oil_mgmt_mode >= FIRST_OIL_MGMT_ACTION_STATE) && 
			  (right_vat.oil_mgmt_mode <= LAST_OIL_MGMT_ACTION_STATE) )
		{
			rt_right_filter_time_10ths_accum++;	
		}
		
#ifndef DEMO_SOFTWARE // Normal path; otherwise, demo software handles above; but, with request not actual chip data value.

		//  GAS FRYERS: draft fan "on" clock.  Hold at 0 if off, or if Elec fryer.
		//  (NOTE: This output is same as "right add oil valve" output, so this
		//  function could be fooled if "add oil valve" is on. BUT... we should
		//  never have a gas fryer with "HAS ADD OIL PORT" set to TRUE.)
		if ( (sys1.fryer_type & ft_GAS) && (drvr_5891_data & OUTP_5891_GAS_DRAFT_FAN_ON) )
		{
			if ( oc_draft_fan_on_clk_10hz < 0xFFFF )
				  oc_draft_fan_on_clk_10hz++;

			rt_fan_on_10ths_accum++;
		}
		else oc_draft_fan_on_clk_10hz = 0;

#endif		
		
		if ( left_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
		{
			rt_left_ign_mod_on_10ths_accum++;	
		}	
			
		if ( right_vat.outp_ctrl_data & fm_GAS_IGN_MOD_ON )
		{
			rt_right_ign_mod_on_10ths_accum++;	
		}

		//  A v o i d   S i m u l t a n e o u s   O f f - t o - O n ' s
		//  Increment the 8-bit "outp off to on" clock.  Anytime we change either a
		//  primary or secondary heat output (contactor or valve) from off to on we
		//  reset this clock to 0.  We do not want multiple simultaneous off-to-on
		//  transitions because the transformer can't handle the pull-in loads, so
		//  heat control routines will consult this clock and will delay as needed
		//  to stagger them when changing an additional heat output from off to on.
		if ( oc_heat_outp_stagger_clk_10hz < 0xFF ) 
		     oc_heat_outp_stagger_clk_10hz++;
		
		//  Heat output "on time" accumulator  &  output control heat ON/OFF clocks
		if ( left_vat.outp_ctrl_data & fm_HEAT_ON )  
		     {
		     //  Increment the stats accumulated on time
		     rt_left_heat_10ths_accum++;
		     //  Increment the outp control "heat on" clock, keep "off" clock reset to 0.
		     if ( left_vat.heat_on_clk_10hz < 0xFFFF ) left_vat.heat_on_clk_10hz++;
		     left_vat.heat_off_clk_10hz = 0;
			  }
		else {
		     //  Increment the outp control "heat off" clock, keep "on" clock reset to 0.
		     if ( left_vat.heat_off_clk_10hz < 0xFFFF ) left_vat.heat_off_clk_10hz++;
		     left_vat.heat_on_clk_10hz = 0;
			  }
		
		if ( right_vat.outp_ctrl_data & fm_HEAT_ON )  
		     {
		     //  Increment the stats accumulated on time
		     rt_right_heat_10ths_accum++;
		     //  Increment the outp control "heat on" clock, keep "off" clock reset to 0.
		     if ( right_vat.heat_on_clk_10hz < 0xFFFF ) right_vat.heat_on_clk_10hz++;
		     right_vat.heat_off_clk_10hz = 0;
			  }
		else {
		     //  Increment the outp control "heat off" clock, keep "on" clock reset to 0.
		     if ( right_vat.heat_off_clk_10hz < 0xFFFF ) right_vat.heat_off_clk_10hz++;
		     right_vat.heat_on_clk_10hz = 0;
			  }
		
		//  H e a t   F a i l   M o n i t o r i n g
		//  Is the heat on?  Accumulate another 1/10th of a second of heat time
		//  (For efficiency, don't bother to check overflow at 0xFFFF = 109 minutes)
		if ( left_vat.outp_ctrl_data & fm_HEAT_ON )
		     left_vat.hf_accum_heat_on_10ths++;
		
		//  Also, accumulate another 1/10th of a second monitoring time
		//  (but don't start accumulating until we see some heat...  So if we 
		//  start monitoring during heat off time, we don't *really* start the
		//  monitoring period until the start of the next heat on pulse)
		if ( left_vat.hf_accum_heat_on_10ths > 0 ) 
		     left_vat.hf_accum_monitor_10ths++;
		
		//  Is the heat on?  Accumulate another 1/10th of a second of heat time
		//  (For efficiency, don't bother to check overflow at 0xFFFF = 109 minutes)
		if ( right_vat.outp_ctrl_data & fm_HEAT_ON )
		     right_vat.hf_accum_heat_on_10ths++;
		
		//  Also, accumulate another 1/10th of a second monitoring time
		//  (but don't start accumulating until we see some heat...  So if we 
		//  start monitoring during heat off time, we don't *really* start the
		//  monitoring period until the start of the next heat on pulse)
		if ( right_vat.hf_accum_heat_on_10ths > 0 ) 
		      right_vat.hf_accum_monitor_10ths++;
	}
     

   //  --------  3 0 0   H z  --------

   //  Communications output to ring comm -- Update at 300 Hz
   //  Control to next control communications (RING).
   if ( bb_ring_comm_outp_data & OUTP_DATA_TO_AIF )
        BIT_SET( drvr_5891_data, OUTP_5891_DATA_TO_AIF );
   else BIT_CLEAR( drvr_5891_data, OUTP_5891_DATA_TO_AIF );

	SPI1ClockDataToOutpDriverChips( drvr_5891_motor_data, (uint8_t)(drvr_5891_data >> 8 ), (uint8_t)(drvr_5891_data & 0xff ) );
}





/*  end of file  */


