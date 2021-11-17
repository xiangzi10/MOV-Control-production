/* *********************************************************************** */
/*                                                                         */
/*                          O u t p C t r l . H                            */
/*                                                                         */
/*  This file provides the routines and variables used to control the      */
/*  outputs to the heaters, etc.                                           */
/* *********************************************************************** */


#ifndef OUTPCTRL_H
#define OUTPCTRL_H

//  N O T E :
//  The heat outputs, which are independent for the Left and Right sides,
//  are managed in the "fm_left" and "fm_right" data structures.
//  The only outputs declared here are "global" outputs, which relate to
//  the fryer as a whole, and not to just one side or the other.


//  Rather than mess with the outputs every single time through the main
//  loop, we'll do it 16 times per second, as signaled by this flag.
//  ("time to ctrl outps" will be set TRUE by the timer interrupt routine)
extern uint8_t oc_time_to_ctrl_outps;     //  Set TRUE every 1/16th of a second


//  H e a t   o u t p u t s   d i r e c t   I/O   c o n t r o l
//  Any routine needing to take direct control of any Heat output must take over
//  responsibility for ALL heat-related outputs. 

extern uint8_t oc_heat_req_direct_io_ctrl;


//  O i l   M g m t   d i r e c t   I/O   c o n t r o l
//  Any routine needing to take direct control of any oil mgmt output must take over
//  responsibility for ALL oil mgmt outputs.  These outputs include the drain and
//  return valves, in the (*this_side).outp_ctrl_data variables, as well as the
//  pumps and valves controlled by the AIF Filter Control Board (aif_outps_req).

extern uint8_t oc_oil_mgmt_req_direct_io_ctrl;


//  o c _ a i f _ c o m _ o u t p _ b i t
//
//  Communication to the AIF board is performed via a bit on the normal I/O board
//  output drivers, which are updated 300 timer per second.  The AIF com routine,
//  which is called 300 times per second, just *before* the outputs drivers update,
//  will place here the next bit to be sent to the AIF board.
//  NOTE: This particular outp data is NOT subject to direct io control of any kind.
extern uint8_t  oc_aif_comm_outp_data;

#define OUTP_DATA_TO_AIF   0x80


//  Each "vat" of the fryer has its own "this_vat.outp_ctrl_data".  Heat, valves, etc.,
//  are controlled by these left_vat.outp_ctrl_data and right_vat.outp_ctrl_data variables.


//  G a s   F r y e r s :   M o n i t o r i n g   t h e   D r a f t   F a n
//  Gas fryers have a draft fan with a pressure switch attached.  The switch must be 
//  proven open at power up, and then must close in order for the ignition module and
//  gas valve to operate.  Split vat fryers have a single fan but two, individual
//  pressure switch interlocks.  Since once vat can turn the fan on while the other
//  vat is still off, it is important to continually monitor the pressure switch inputs
//  all the time -- even if a vat is still in the off mode.

extern uint8_t  oc_left_fan_sw_status;
extern uint8_t  oc_left_fan_sw_unavailable_tmr_16hz;      //  (can't read because hi lmt or drain sw open)
                                                       
extern uint8_t  oc_right_fan_sw_status;
extern uint8_t  oc_right_fan_sw_unavailable_tmr_16hz;     //  (can't read because hi lmt or drain sw open)

//  To be "confirmed" the switch must follow a specific two-step sequence:
//   1. verify that the switch is open
//   2. verify that the fan output is on and the switch closes 
#define fss_UNCONFIRMED                 0         //  Can't read sw due to high limit, etc.
#define fss_SW_WAS_OPEN                 1         //  Saw the switch open...
#define fss_FAN_ON_SW_CLOSED_CONFIRMED  2         //  fan on, saw switch closed: fan operation confirmed
#define fss_UNREADABLE_BUT_WAS_CONFIRMED 3        //  Unreadable right now but was confirmed before that





//  o c _ h e a t _ o u t _ s t a g g e r _ c l k _ 1 0 h z
//  We need to avoid simultaneous off-to-on transitions on the heat contactor outputs,
//  and possibly on the gas valve outputs as well.  On split vat fryers the transformer
//  is heavily loaded and if we have slightly low voltage we can't handle the pull-in
//  load of more that one contactor at a time.  
//
//  For example, if we have two contactors already turned on, then change the other two
//  from off to on simultaneously, we can end up with a situation where one or more
//  contactors drops out or fails to pull in and gets stuck in a high current draw
//  situation.  The transformer -- under heavy current draw -- bogs down to only 
//  outputting perhaps 10-12 VAC (instead of 24 VAC), the contactor is unable to
//  pull in, and eventually the transformer burns up and fails (we think).
//
//  Anyway, our solution is simply to assure that we only do one off-to-on transition
//  at a time (at least in normal operation).  We'll implement this with a clock that
//  we reset each time we change any heat output (primary or secondary) from off to on.
//  And anytime we *want* to change an output from off to on, we first consult this 
//  clock and if necessary we wait for the stagger delay to expire before changing the
//  second output from off to on, etc.
//
//  Note that this delay clock only affects normal heat operation and DOES NOT have
//  any affect on "direct io ctrl" modes, like Tech Mode or Mfg Mode.

extern uint8_t oc_heat_outp_stagger_clk_10hz;

#define oc_HEAT_OUTP_STAGGER_10THS  5        //  Delay 1/2 sec (+/-) for each off-to-on

#ifdef DEMO_SOFTWARE
//  o c _ d r a f t _ f a n _ o n _ c l k _ 1 0 h z
//  Gas Fryers: There is only one draft per control even for split vat fryers.
//  In this case, the fan output is turned on if *either* vat wants it on.
//  This clock is managed by the output control routine, and times how long the
//  fan has been on.  It is specifically reset to 0 at power up, and is held at 0
//  for electric fryers, is held at 0 for gas fryers if the fan output is off, and
//  is allowed to count up (to max 0xFFFF) for gas fryers if the fan output is on.
extern uint16_t oc_draft_fan_on_clk_10hz;
#endif

//  o c _ h e a t _ o n _ c l k _ 1 0 h z ,   o c _ h e a t _ o f f _ c l k _ 1 0 h z
//  These clocks time the ON and OFF periods of the heat output.  These clocks are mainly
//  designed for timing heat pulses (melt mode, PID heat control, etc.) and for monitoring
//  and characterizing heating activity, and for ensuring minimum contactor ON and OFF 
//  times to prevent contactor chatter (rapid cycling).
//
//  The clocks are incremented by the "update_io_board_outp_drvrs_300hz()" routine, which 
//  sends the heat on/off data to the outputs driver chip.  (The increment occurs at the
//  time the on/off data is *sent* to the chip -- i.e. in advance of the physical on/off
//  -- so the clock can actually overstate the on-time by 1/50th second.)
//
//  The routine that maintains these clocks will always hold the opposite clock at 0.
//  IE if the heat is presently on, then the do_outp_drvr_SPI_xfer_50hz() will increment
//  the heat_on_clk_50hz and will set the heat_off_clk_50hz to 0.  This assures that a 
//  routine that checks the OUTP_MAIN_HEAT_ON bit of the oc_oc_outp_ctrl_data just after
//  it has been turned on -- but before the next do_outp_drvr_SPI_xfer_50hz() actually 
//  sends the new "on" status to the driver chip -- will see "heat has been on for 0 
//  seconds".  (At that very instant, however, the OFF clock would indicate the 
//  accumulated off time.  The OFF clock won't get reset to 0 until the next call to 
//  do_outp_drvr_SPI_xfer_50hz() occurs.)

//  fm_left.heat_on_clk_50hz & fm_left.heat_off_clk_50hz, etc., declared in FryrMode.H

//  These values are used to prevent short-cycling on the heat contactor
#define MIN_HEAT_CONTACTOR_ON_10THS  10   //  (Min 1-second on or off time)
#define MIN_HEAT_CONTACTOR_OFF_10THS 10


//  h e a t _ c t r l _ m e t h o d
//  This variable indicates the heat control mode currently in effect.  The "do_normal_outp_ctrl" routine
//  examines the current error status and operating mode (melt, cook, etc), as well as other specific 
//  conditions, and selects the appropriate heat control strategy/algorithm.
//
//  This arrangement frees the various application routines (cook mode, melt_mode, idle, etc) to be 
//  oblivious to such errors.  Cook mode can continue to request the normal temperature setpoint -- even 
//  when a probe error occurs -- with the full confidence that the "do_normal_outp_ctrl" routine assumes 
//  full responsibility for monitoring error conditions and taking appropriate control of the outputs 
//  when such errors occur.

//  fm_left.heat_ctrl_method and fm_right.heat_ctrl_method declared in fryrmode.h.

//  "hcm_" = "Heat Ctrl Method"
#define  hcm_INIT_HEAT_CTRL                  0	//	Init value
#define  hcm_KEEP_HEAT_TOTALLY_OFF           1	//	Error, Fryer is Off, Pwr up delay, etc.
#define  hcm_KEEP_MAIN_HEAT_OFF_BUT_ENABLED  2	//	Main heat kept off, but heat system (ie gas pilot) enabled

#if 0		// >>> NOT USED BY MOV -- CAN DELETE
#define  hcm_VERY_LOW_MAIN_HEAT_ENABLED      3	//	Very low heat allowed, but rate must be dry-fire safe.
#endif

#define  hcm_MELT_HEAT_CTRL                  4	//	Melt mode:  gentle, slow pulsing
#define  hcm_COOK_HEAT_CTRL                  5	//	Cook mode:  accurate temp, quick recovery
#define  hcm_STANDBY_HEAT_CTRL               6	//	Standby Idle: wide temp tol., reduce contactor wear.
#define  hcm_ENERGY_SAVE_HEAT_CTRL           7	//	Gas Fryers: shut down fan and pilot when possible
#define  hcm_CLEAN_OUT_HEAT_CTRL             8	//	Clean-out Mode: low-temperature regulation with water


/*  O u t p u t   C o n t r o l   R e q u e s t   V a r i a b l e s 
 *
 *  The fryer_mode state control routine makes its "output control needs" known to us via these "req" (request)
 *  variables.  For example, it simply informs us what pot temperature it wants, and what type of heat control 
 *  stategy (melt, standby, cooking, etc.) is desired.  All the actual details of the control algorithms 
 *  (thermostatic, PID, etc) are packaged within the OutpCtrl.C module (or HeatCtrl.C, etc).
 *
 *  We normally turn all the outputs off when a system error occurs, etc.  This is a function of the OutpCtrl 
 *  routines -- the cook state routines can continue to request the temperatures and operation that they
 *  normally want, etc., and the OutpCtrl routines will override those requests where appropriate.  */



/*  r e q _ o i l _ t m p _ s e t p t _ f
 *  The application-level routines request a pot temperature through this variable.
 *  The actual output control and heat control routines may override this request, however, if some
 *  safety concern or other detail (ie invalid / too high tmp request...) warrants doing so.  */

//  fm_left.req_oil_tmp_setpt_f and fm_right.req_oil_tmp_setpt_f declared in fryrmode.h.

#define  REQ_OIL_TMP_HEAT_OFF      0    /*  Special Tmp Code to request Pot Htr kept OFF  */
                                   

//  This flag is set when outp ctrl routine determines it'l be ok to actually perform the shutdown.
//  This flag is set true ONLY if "shutdown pending" and all teh various components below
//  reach a state where they say it is ok to shut down.

extern uint8_t	ocSystemShutdownRequested;                                   

//  This flag is set when outp ctrl routine determines it'l be ok to actually perform the shutdown.
//  This flag is set true ONLY if "shutdown pending" and all teh various components below
//  reach a state where they say it is ok to shut down.
extern uint8_t  ocOkToShutdownSystem;

//  These flags are set FALSE when a "shutdown" is first activated.  They are set TRUE by the
//  various read/write manager routines when they have reached an idle-like shutdown state.
//  When ALL such managers signal they are okay with the shutdown, the actual shutdown proceeds.

extern uint8_t	ocProdMgrShutdownOk;
extern uint8_t	ocSysMgrShutdownOk;
extern uint8_t	ocStatsMgrShutdownOk;
extern uint8_t	ocActivityLogMgrShutdownOk;
extern uint8_t ocDataLogShutdownOk;



/*   F U N C T I O N   P R O T O T Y P E S   */


/* -----------------------------------------------------------------------------------------------------------------
 *  u p d a t e _ o u t p u t s _ l e d s
 *
 *  This routine takes care of turning the "HEAT ON" LED on or off, based on the current status of the heating system.
 *  This routine is located here with the outputs control routines because the status of the heat LED is dependent 
 *  on what kind of heating system we have (gas or electric), and the LED might not be a simple mimic of the main 
 *  heat output.
 *
 *  For example, we might blink the heat LED during the gas pilot ignition phase.  Once we have established a pilot
 *  flame, then the LED could turn on and off just as the main heat valve turns on and off.
 *
 *  N O T E :  This routine only needs to be called when the "need_display_update" flag is TRUE.
 * ----------------------------------------------------------------------------------------------------------------- */

// #pragma function=banked

void ocActivateSystemShutdownRequest( void );

void ocContinueSystemShutdownRequest( void );

void ocCancelSystemShutdownRequest( void );

void pu_init0_outp_ctrl_sys( void );

void upd_outps_leds( void );

void oc_monitor_recovery_test( vat_data_type *this_vat );

void oc_reset_heat_failure_vars( vat_data_type *this_vat );

void oc_monitor_heat_failure_1hz( vat_data_type *this_vat );

void keep_all_outps_off( void );

void perform_outp_ctrl( void );

void update_io_board_outp_drvrs_300hz( void );


#endif // OUTPCTRL_H

/*  end of file  */


