/* *********************************************************************** */
/*                                                                         */
/*                          H e a t C t r l . H                            */
/*                                                                         */
/*  This file provides the routines and variables used to control the      */
/*  heat outputs, including the various heat control algorithms.           */
/* *********************************************************************** */

// #define  FILE_HeatCtrl_H
#ifndef HEATCTRL_H
#define HEATCTRL_H

/*  O u t p u t   C o n t r o l   R e q u e s t   V a r i a b l e s 
*
*  The fryer_mode state control routine makes its "output control needs"
*  known to us via these "req" (request) variables.  For example, it simply
*  informs us what pot temperature it wants, and what type of heat control
*  stategy (melt, standby, cooking, etc.) is desired.  All the actual 
*  details of the control algorithms (thermostatic, PID, etc) are packaged 
*  within this HeatCtrl.C module.
*
*  We normally turn all the outputs off when a system error occurs, etc.
*  This is a function of the OutpCtrl and HeatCtrl routines -- the cook state 
*  routines can continue to request the temperatures and operation that they
*  normally want, etc., and the OutpCtrl routines will override
*  those requests where appropriate.
*  */



/*  h e a t _ c t r l _ s t a t e ,   _ s u b s t a t e
*  These state variables are shared by all the heat control algorithms -- but only one
*  such routine is active at any time.  The "do_normal_outp_ctrl" routine takes care
*  of actually specifying which control method is in effect at any instant, and will
*  take care of resetting "heat_ctrl_state" to the init state ( = 0) each time the
*  control method is changed from one mode to another.
*
*  EXAMPLE:
*         if ( we have an error )
*              {
*              / *  If error, ignore request and force override!  * /
*              if ( heat_ctrl_method != HCM_SAFETY_OVERRIDE )
*                   {
*                   heat_ctrl_method = HCM_SAFETY_OVERRIDE;
*                   heat_ctrl_state = 0;     / * init the new ctrl method  * /
*                   }
*              }
*         else if ( heat_ctrl_method != req_heat_ctrl_method )
*              {
*              heat_ctrl_method = req_heat_ctrl_method;
*              heat_ctrl_state = 0;     / * init the new ctrl method  * /
*              }
*
*  */

//  fm_left.heat_ctrl_state, fm_left_heat_ctrl_substate, etc., declared in FryrMode.H


/*  h e a t _ c t r l _ s t a t e   d e f i n i t i o n s :
*  The "#defines" for the various heat_ctrl_state's are defined at each individual
*  control routine -- do_melt_mode_heat_ctrl, do_cook_mode_heat_ctrl, etc.
*
*  Example:    #define  MELT_WAIT_HEAT_SYS_READY  1    { waiting for gas pilot ignition...  }
*              #define  MELT_ON_PULSE             2    { turn heat ON for prescribed pulse time }
*              #define  MELT_OFF_PULSE            3    { keep heat OFF for prescibed "off" time }
*                       etc
*  */






/* ===========================  H E A T   S Y S T E M   E N A B L E  ============================== */
/*  Resources to control enabling and disabling the overal heat system -- ie gas pilot flame, etc.  */

/*  r e q _ h e a t _ s y s _ e n a b l e 
*  This variable is set TRUE by the currently active heat control routine
*  in order to request the heating system to be enabled and ready to use.
*  When this variable is FALSE, the heat control routine is requesting the
*  heating system to be totally shut down, where applicable.
*
*  For example, with a gas fryer the "req_heat_sys_enable" flag is basically
*  used to turn the pilot flame on or off.  When the request is made to
*  "enable the heat system", the sequence for igniting the pilot flame is
*  initiated and carried out by a heat-system-specific routine 
*  (ie ctrl_gas_pilot_system).  Once the ignition is actually achieved, 
*  the specific control routine sets the "heat_sys_ready_to_use" flag,
*  signalling to the actual heat contro routine that it may now turn
*  the heat output on and off at will.
*
*  With an electric fryer, this "req_heat_sys_enable" is trivial --
*  the heat system is ALWAYS ready to use, unless an interlock is not satisfied,
*  or a known contactor failure, etc., has occured.
*
*  */

//   fm_left, fm_right.req_heat_system_enable declared in FryrMode.H


//   fm_left, fm_right.heat_system_ready_to_use   //  Set TRUE or FALSE by the specific heat system
                                                  //  control routine.  For example, set TRUE by
                                                  //  gas control routine when pilot flame is ready.





/* =============================  H E A T   O U T P U T  ================================== */
/*  Resources to track the current (logical) on/off status of the actual heat output, etc.  */


/*  M i n i m u m   O N   a n d   O F F   t i m e s 
*  Minimum ON and OFF times for heat output.  These limits prevent short-cycling the
*  heat contactor or gas valve.  Anytime we turn the heat ON, for example, we will
*  leave it on for the minimum time (ie 4 seconds), even if two seconds later the
*  current pot temperature has reached setpoint.  Same deal for minimum OFF time.
*
*  For example, assume we are operating in thermostatic mode, and the pot temperature is
*  at setpoint, then drops below setpoint for 1/2 second and then goes back to setpoint.
*  Without any special protection, we would normally turn the heat on for 1/2 second, then
*  turn it back off.  With the minimum ON and OFF times, however, we would turn the heat on
*  when the temperature dropped below setpoint, and keep it on for the minimum allowed time
*  (4 seconds?) even though the temperature has reached or exceeded the setpoint.
*
*  Note: there will probably be "abnormal condition" exceptions to these minimum ON/OFF times:
*  if an error occurs, or the pot temperature exceeds a max limit, the heat will be turned
*  off immediately -- without regard to mimimum ON pulse times, etc.
*  */

/*  Other Algorithm specific minimum on/off times... */
#define MIN_TSTAT_HEAT_ON_10THS  (3*10)
#define MIN_TSTAT_HEAT_OFF_10THS (3*10)

#define MIN_PID_HEAT_ON_10THS    (2*10)
#define MIN_PID_HEAT_OFF_10THS   (2*10)


//  Also, we need to make sure that on a Split Vat we don't turn on all four contactors
//  (or gas valves?) at the same time -- the transformer cannot handle the combined
//  turn-on current of all four at once.  So the heat control routines will always wait
//  at least one second after the primary has turned on before we turn on the regulating
//  contactor.

#define MIN_PRIMARY_ON_FIRST_10THS (1*10)


/* ======================  P R O P O R T I O N A L   C O N T R O L  ======================= */
/*  Resources to perform proportional/pulsed control of heat output.                        */


/*  h c _ x x x   H e a t   C o n t r o l   W o r k i n g   V a r i a b l e s  
 *  The system parameters record holds the programmed settings for sys.hc_pc_factor and
 *  sys.hc_pulse_cycle_secs, etc.  However, these values are copied into "working" variables
 *  and subsequently validated (value-checked) each time the "calc_hc_on_and_off_times"
 *  routine is called.  If the the sys.hc_xxx values are determined to be invalid, the
 *  corresponding working variable hc_xxx will be set to the default value.  This lets
 *  us work with safe values even if the sys record has been trashed and not yet fixed.  */


//extern uint8_t  hc_pc_factor;              /*  Proportional Control factor -- deg spread from 100% to 0% pulsing  */

extern uint8_t  hc_not_cooking_rise_adj;   /*  Degrees of tmp that we'll credit for 1�F/sec rate of rise.    */
                                        /*  ie if credit setting = 20, rate of rise = 1�F/sec,            */
                                        /*   and pot tmp = 340, we'll use working tmp of 340+20 = 360...  */

extern uint8_t  hc_at_setpt_pcnt;          /*  Degrees offset of the proportional range.  */
                                        /*  Equiv to number of deg below setpoint that we stabilize at when  */
                                        /*  applying heat pulses with debit setting = 0. (PID "error" term)  */

//extern uint8_t  hc_cooking_rise_adj;       /*  Degrees of tmp that we'll credit for 1�F/sec rate of rise.    */
                                        /*  ie if credit setting = 20, rate of rise = 1�F/sec,            */
                                        /*   and pot tmp = 340, we'll use working tmp of 340+20 = 360...  */


//extern uint16_t  hc_pulse_cycle_10ths;      /*  10ths of a second total on/off cycle time  */




/*  Min / Max values...  */

/* >>>  #define HC_MAX_PC_FACTOR  50  <<< */
#define HC_MAX_PC_FACTOR  51
 /* <<< ALLOW PROG TO 51!  This is dummy value used to test fixed duty values...  <<< */
#define HC_MIN_PC_FACTOR   0

#define HC_MAX_RATE_OF_RISE_CREDIT  99
#define HC_MIN_RATE_OF_RISE_CREDIT   0

/*  Duty cycle percentage to apply when we are exactly ON setpt  */
#define HC_MAX_AT_SETPT_PCNT  100
#define HC_MIN_AT_SETPT_PCNT    0

/*  Overall Cycle times for heat on/off cycle  */
#define HC_MAX_CYCLE_SECS  90
#define HC_MIN_CYCLE_SECS  15

#define HC_MAX_CYCLE_10THS  (10*HC_MAX_CYCLE_SECS)
#define HC_MIN_CYCLE_10THS  (10*HC_MIN_CYCLE_SECS)




/*  Other proportional control variables  */


//  2004.07.22: Rate-of-Rise Adjust now for positive rate-of-rise only!
//  Previously, could activate for negative rates (i.e. tmp above setpt, but dropping)
//  fm_left.hc_rate_of_rise_adj_active; //  TRUE ==> current rate of rise is big enough to factor into working tmp
                                        //  FALSE ==> current rate of rise is low enough to ignore
//  Rate of rise "deg_per_second" value is [8i:8f]...
#define  HC_RISE_ADJ_ACTIVATE  (256*8/100)      /*  Activate if rate-of-rise magnitude > 0.08 deg/sec  */
#define  HC_RISE_ADJ_DEACTIVATE  (256*4/100)    /*  Activate if rate-of-rise magnitude < 0.04 deg/sec  */



/*  L o a d   A n t i c i p a t i o n
 *  The heat control code will monitor whether or not we are cooking, and if we ARE cooking, how long ago
 *  the cook cycle started.  Load Anticipation override heating will be applied during the first 10 to 30
 *  seconds of the heat cycle.  The flag below will be updated by the heat control routine, and will indicate
 *  whether or not the extra load anticipation heating should be applied.  */
 
//   fm_left.hc_load_anticip_heating_reqd;   //  TRUE ==> Load Anticipation heating is currently required.
                                             //  FALSE ==> Load Anticipation heating should NOT be applied --
                                             //     (ie not cooking, tmp too high, well past start of cook, etc.)





// #pragma function=banked

/*-----------------------------------------------------------------------------
*  h e a t   c o n t r o l   r o u t i n e s 
*
*  The following routines take control of the heat output bit (in outp_drvr_data),
*  turning the heat output on or off based on the current status of the heating 
*  system (ie gas control modules), the current temperature, current
*  controlling strategy (algorithm), current digital inputs, errors, etc.
*
*-----------------------------------------------------------------------------*/

void pu_init0_heat_ctrl_sys( void );


void do_keep_heat_totally_off_heat_ctrl( vat_data_type *this_side );

void do_keep_main_heat_off_but_enabled_heat_ctrl( vat_data_type *this_vat );

#if 0		// >>> NOT USED BY MOV -- CAN DELETE
void do_very_low_main_heat_enabled_heat_ctrl( vat_data_type *this_vat );
#endif

void do_melt_heat_ctrl( vat_data_type *this_side );

void do_cook_heat_ctrl( vat_data_type *this_side );

void do_standby_heat_ctrl( vat_data_type *this_vat );

void do_energy_save_heat_ctrl( vat_data_type *this_vat );

void do_clean_out_heat_ctrl( vat_data_type *this_side );

// #pragma function=default



#endif //HEATCTRL_H

/*  end of file  */


