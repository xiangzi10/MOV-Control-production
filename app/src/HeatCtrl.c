/* *********************************************************************** */
/*                                                                         */
/*                          H e a t C t r l . C                            */
/*                                                                         */
/*  This file provides the routines and variables used to control the      */
/*  heat outputs, including the various heat control algorithms.           */
/* *********************************************************************** */

#define  FILE_HeatCtrl_C


#include "MyDefs.h"
#include "FryrMode.h"
#include "Products.h"    /*  Product's definitions needed for Stats...  */
#include "SysParms.h"
#include "Analog.h"      /*  Current temperatures  */
#include "Display.h"     /*  Routine below takes care of the heat led  */
#include "Stats.h"       /*  Stats values, hours log, etc  */
#include "Defxxxxx.h"    /*  Max operating temperatures, default settings, etc. */
                         /*     -- could be model or gas/electric specific      */
#include "OutpCtrl.h"    /*  Output Control definitions... */
#include "CookMode.h"    /*  Output Control definitions... */
#include "Misc.h"        /*  temporary variables  */
#include "HeatCtrl.h"



/*   E X T E R N A L   V A R I A B L E S   */



/*   V A R I A B L E   D E C L A R A T I O N S    */

uint8_t  hc_pc_factor;           	//  Proportional Control factor -- deg spread from 100% to 0% pulsing  
uint8_t  hc_not_cooking_rise_adj;   //  Degrees of tmp that we'll credit for 1�F/sec rate of rise.    
                                    //  ie if credit setting = 20, rate of rise = 1�F/sec,            
                                    //   and pot tmp = 340, we'll use working tmp of 340+20 = 360...  
uint8_t  hc_at_setpt_pcnt;          //  Degrees offset of the proportional range.  
                                    //  Equiv to number of deg below setpoint that we stabilize at when  
                                    //  applying heat pulses with debit setting = 0. (PID "error" term)  
uint8_t  hc_cooking_rise_adj;       //  Degrees of tmp that we'll credit for 1�F/sec rate of rise.    
                                    //  ie if credit setting = 20, rate of rise = 1�F/sec,            
                                    //   and pot tmp = 340, we'll use working tmp of 340+20 = 360...  
uint16_t  hc_pulse_cycle_10ths;     //  10ths of a second total on/off cycle time  

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( HeatCtrl_Code )

// #pragma function=banked


/*-----------------------------------------------------------------------------
*  p u _ i n i t _ h e a t _ c t r l _ s y s 
*
*  This routine takes care of initializing the outputs driver system and all 
*  related variables.  Since the driver is accessed via the SPI system,
*  all initialization of the driver chip select output data direction and 
*  status is performed in the SPI initialization.
*-----------------------------------------------------------------------------*/

void pu_init0_heat_ctrl_sys( void )
{
	//  Start out with all outputs off
	BIT_CLEAR( left_vat.outp_ctrl_data, fm_HEAT_ON );
	BIT_CLEAR( right_vat.outp_ctrl_data, fm_HEAT_ON );

	//  Reset the status monitoring variables

	//  Re-initialize the heat control state at each power up
	left_vat.heat_ctrl_state = 0;
	left_vat.heat_ctrl_substate = 0;

	right_vat.heat_ctrl_state = 0;
	right_vat.heat_ctrl_substate = 0;

	//  Reset the "rate-of-rise" stuff...
	left_vat.hc_rate_of_rise_adj_active = FALSE;
	right_vat.hc_rate_of_rise_adj_active = FALSE;
}




/*-----------------------------------------------------------------------------
*  w a n t _ h e a t _ o u t p _ o f f
*
*  This routine takes care of setting the heat output bit OFF.
*
*  This routine implements the minimum on/off times for the heat output.
*  If the heat is currently ON, and this routine is called because the
*  current algorithm now wants the heat OFF, then this routine won't actually
*  change the heat output to OFF until the minimum ON time -- indicated by
*  the "heat_on_clk" -- has been satisfied.  These minimum on/off times
*  are designed to prevent rapid cycling of the heat contactor or gas valve.
*-----------------------------------------------------------------------------*/
void want_heat_outp_off( vat_data_type *this_vat )
{
	//  If the heat is currently ON:
	if ( (*this_vat).outp_ctrl_data & fm_HEAT_ON ) 
	{
		//  Can't turn OFF until the minimum ON time is satisfied...
		//  If Min ON time satisfied, okay to toggle heat OFF now 
		if ( (*this_vat).heat_on_clk_10hz >= MIN_HEAT_CONTACTOR_ON_10THS )
			BIT_CLEAR( (*this_vat).outp_ctrl_data, fm_HEAT_ON );
	}
	//  Else the heat output is already OFF...
}



/*-----------------------------------------------------------------------------
*  w a n t _ h e a t _ o u t p _ o n
*
*  This routine takes care of setting the heat output bit ON.
*
*  This routine implements the minimum on/off times for the heat output.
*  If the heat is currently OFF, and this routine is called because the
*  current algorithm now wants the heat ON, then this routine won't actually
*  change the heat output to ON until the minimum OFF time -- indicated by
*  the "heat_off_clk" -- has been satisfied.  These minimum on/off times
*  are designed to prevent rapid cycling of the heat contactor or gas valve.
*-----------------------------------------------------------------------------*/
void want_heat_outp_on( vat_data_type *this_vat )
{
	//  If heat is presently OFF, turn it on...
	if ( ((*this_vat).outp_ctrl_data & fm_HEAT_ON) == 0 ) 
	{
		//  Can't turn ON until the minimum OFF time is satisfied.
		//  Can't turn ON until off-to-on "stagger" delay satisfied.
		//  If both conditions satisfied...
		if ( ((*this_vat).heat_off_clk_10hz >= MIN_HEAT_CONTACTOR_OFF_10THS)
				&& (oc_heat_outp_stagger_clk_10hz >= oc_HEAT_OUTP_STAGGER_10THS) )
		{
			//  ...okay to toggle heat ON now 
			BIT_SET( (*this_vat).outp_ctrl_data, fm_HEAT_ON );
			oc_heat_outp_stagger_clk_10hz = 0;
		}
	}
	//  Else the heat output is already ON... leave it on
}



/*---------------------------------------------------------------------------------------------------------------
*  c a l c _ h c _ w o r k i n g _ t m p
*
*  This routine calculates the "heat control working temperature", using the current actual measured 
*  temperature and the current rate-of-rise, etc.
*----------------------------------------------------------------------------------------------------------------*/

void calc_hc_working_tmp( vat_data_type *this_vat )
{
	int16_t tempInt;

	/*  s y s . p c _ x x x   - - - >   p c _ x x x   w o r k i n g   v a r s 
	*  Copy the hc_rate_of_rise_credit values from the system parameters "sys" record into the
	*  normal working variables.  If the values we get from the sys record are invalid, then work with 
	*  the default values... (If invalid, we'll just use OFG defaults as a backup -- don't bother trying
	*  to determine whether we need OFG or OFE default values.  This should be very rare event...  )  */
	hc_not_cooking_rise_adj = sys2.hc_not_cooking_rise_adj;
	if ( hc_not_cooking_rise_adj > HC_MAX_RATE_OF_RISE_CREDIT )
		hc_not_cooking_rise_adj = default_elec_hc_not_cooking_rise_adj;

	/*  Calculate our hc_working_tmp_f.  This temperature value is compiled from  */
	/*  our current pot temperature, plus information about current rate-of-rise. */

	//  2004.07.22: Rate-of-Rise Adjust for POSITIVE rate of rise ONLY!
	/*  First of all, see if the rate of rise adjustment is currently active or not.      */
	/*  When rate of rise is very low, we deactivate it altogether and regulate straight  */
	/*  from the measured temperature value -- to avoid the quirky +/- 1-2 degree jumps   */
	/*  that can result from very minor changes in actual temperature.                    */
	/*  When rate-of-rise is significant, however, we re-activate the adjustment.         */
	/*  The activate/deactivate decision uses two thresholds with a little hysteresis.    */

	if ( (*this_vat).cooking_right_now )
	{
		//  While cooking, we don't do any rate-of-rise adjustments
		(*this_vat).hc_rate_of_rise_adj_active = FALSE;
	}
	else if ( (*this_vat).hc_rate_of_rise_adj_active )
	{
		//  Currently active -- time to deactivate?
		if ( (*this_vat).oil_tmp_deg_f_per_sec_8f < HC_RISE_ADJ_DEACTIVATE )
			(*this_vat).hc_rate_of_rise_adj_active = FALSE;
	}
	else 
	{
		//  Currently NOT active -- time to activate it again?
		if ( (*this_vat).oil_tmp_deg_f_per_sec_8f > HC_RISE_ADJ_ACTIVATE )
			(*this_vat).hc_rate_of_rise_adj_active = TRUE;
	}

	/*  If rate-of-rise adjustment is active, calculate the adjustment to apply for rate-of-rise. 
	*  "deg_per_sec" value is [8i:8f] signed integer format, which we will clip to +/- 1.00 deg/second.
	*  The "rate_of_rise_credit" setting is a [16i:0f] (unsigned) integer, value limited to 100.
	*  Consequently, we can multiply the two values and retain a 16-bit [8i:8f] result, and not have
	*  to worry about overflow.  Also, the adjustment value will be limited to +/- the "credit" setting.  
	*  If the adjustment feature is NOT active, simply set the adjustment amount to 0.  */

	if ( (*this_vat).hc_rate_of_rise_adj_active )
	{
		/*  Clip to +/- 1 degree per second  */
		if ( (*this_vat).oil_tmp_deg_f_per_sec_8f > 0x0100 )
			tempInt = 0x0100;                 /*  If deg/sec > +1, use +1 deg/sec ...  */
		else if ( (*this_vat).oil_tmp_deg_f_per_sec_8f < -0x0100 )
			tempInt = -0x0100;                /*  Else if deg/sec < -1, use -1 deg/sec ...  */
		else tempInt = (*this_vat).oil_tmp_deg_f_per_sec_8f;  /*  Else we can used the actual rate-of-rise value  */
		
		/*  Multiply clipped rate_of_rise [8i:8f] by the rise_credit setting [16i:0f] (producing [8i:8f] result),
		*  then shift right 4 times to convert "rise_adj" factor into [12i:4f] format -- same as working tmp.  */
		(*this_vat).hc_rate_of_rise_adj_f = ( (tempInt * hc_not_cooking_rise_adj) + 0x0008 ) >> 4;  
	}

	else (*this_vat).hc_rate_of_rise_adj_f = 0;         /*  signed [12i:4f] format...  */
	

	//  Add the rate-of-rise adjustment to the measured tmp value. (both are [12i:4f] values).
	tempInt = (*this_vat).oil_tmp_f_4f + (*this_vat).hc_rate_of_rise_adj_f;

	//  Convert the new rate-of-rise corrected tmp from [12i:4f] format to [16i:0f]
	(*this_vat).hc_working_tmp_f  = (tempInt + 0x0008) >> 4;  //  Convert to [16i:0f] format

	/*  Now have our "working temp" value as a simple [16i:0f] integer!  */
}



/*-----------------------------------------------------------------------------
*  c a l c _ h c _ o n _ a n d _ o f f _ t i m e s
*
*  This routine examines the current pot temperature and calculates the 
*  appropriate proportional control Pulse On and Pulse Off times.
*  
*-----------------------------------------------------------------------------*/

void calc_hc_on_and_off_times( vat_data_type *this_vat )

     {
     //  s y s . p c _ x x x   - - - >   p c _ x x x   w o r k i n g   v a r s 
     //  Copy the pc_factor and hc_pulse_cycle_time values from the system parameters
     //  "sys" record into the normal working variables.  If the values we get from the
     //  sys record are invalid, then work with the default values...
     hc_pc_factor = (*this_vat).req_pc_factor;   // Depends on cooking or not...
     hc_at_setpt_pcnt = sys2.hc_at_setpt_pcnt;
     if ( (*this_vat).cooking_right_now )
          hc_pulse_cycle_10ths = sys2.hc_cooking_pulse_cycle_secs * 10;
     else hc_pulse_cycle_10ths = sys2.hc_not_cooking_pulse_cycle_secs * 10;

     /*  Validate the proportional control settings -- If invalid, use defaults  */
     if ( hc_pc_factor > HC_MAX_PC_FACTOR ) 
          hc_pc_factor = default_elec_hc_not_cooking_pc_factor;

     if ( hc_at_setpt_pcnt > HC_MAX_AT_SETPT_PCNT )
          hc_at_setpt_pcnt = default_elec_hc_at_setpt_pcnt;

     if ( (hc_pulse_cycle_10ths < HC_MIN_CYCLE_10THS)
             || (hc_pulse_cycle_10ths > HC_MAX_CYCLE_10THS) )
          hc_pulse_cycle_10ths = default_elec_hc_not_cooking_pulse_cycle_secs * 10;

     //  Now calculate the on time:
     //   100% ON at working_tmp <= setpt-pcfactor
     //     0% ON at working_tmp > setpt
     //  Proportional % ON in between...

     //  S P E C I A L   T E S T I N G    
     //  If "PC FACTOR" setting > 50, use the fixed duty cycle value (0..XX%)
     //  for any temperature at or below the requested setpoint temperature.
     if ( hc_pc_factor > 50 )
          {
          //  First of all, if OVER setpoint, keep the heat OFF 
          if ( (*this_vat).oil_tmp_f > (*this_vat).req_oil_tmp_setpt_f )
               {
               (*this_vat).hc_heat_duty_pcnt = 0;
               (*this_vat).hc_pulse_on_10ths = 0;
               (*this_vat).hc_pulse_off_10ths = hc_pulse_cycle_10ths;
               }
          //  Else if below setpoint, use fixed "at setpt" duty
          else {
               (*this_vat).hc_heat_duty_pcnt = hc_at_setpt_pcnt;
               //  Now calculate heat "On" time, "Off" time (based on programmed cycle time)
               (*this_vat).hc_pulse_on_10ths = ( (int32_t )hc_pulse_cycle_10ths * (*this_vat).hc_heat_duty_pcnt) / 100;
               (*this_vat).hc_pulse_off_10ths = hc_pulse_cycle_10ths - (*this_vat).hc_pulse_on_10ths;
               }
          }
     else {
          //  PC factor >= 1...
          //  Tmp > setpoint -->   NO HEAT (0% on time)
          //  Tmp <= (setpt-PC) -->  FULL HEAT (100% on time)   
          //  Tmp exactly on setpt -->  Setpt Heat duty
          //  Tmp = (setpt-1) -->  1/PC % heat   
          //  Tmp = (setpt-2) -->  2/PC % heat   
          //  Tmp = (setpt-N) -->  N/PC % heat   

          //  NOTE: By design, if pc_factor == 0, one of the first two cases will hit...
          if ( (*this_vat).hc_working_tmp_f > (*this_vat).req_oil_tmp_setpt_f )
               {
               //  NO heat if ABOVE the setpoint
               (*this_vat).hc_heat_duty_pcnt = 0;
               }
               
          else if ( (*this_vat).hc_working_tmp_f <= ((*this_vat).req_oil_tmp_setpt_f - hc_pc_factor) )
               {
               //  FULL heat if AT or BELOW (setpt-PC)
               (*this_vat).hc_heat_duty_pcnt = 100;
               }
               
          else if ( (*this_vat).hc_working_tmp_f == (*this_vat).req_oil_tmp_setpt_f )
               {
               //  EXACTLY ON SETPT:
               //  If NOT cooking, use programmed AtSetptDuty while exactly ON the setpoint
               //  Else if cooking, use same percent as at Setpt-1: "1/CookingPC" percent 
               //       (we don't have a programmable AtSetptDuty to use while cooking)
               if ( (*this_vat).cooking_cnt == 0 )
                    (*this_vat).hc_heat_duty_pcnt = hc_at_setpt_pcnt;     // Not cooking: use AtSetptDuty
               else (*this_vat).hc_heat_duty_pcnt = (uint8_t)(100.0 / hc_pc_factor); // Cooking: use "1/PC" percent.  typecasted for IAR compiler. cjv.
               }
               
          else if ( (*this_vat).hc_working_tmp_f > ((*this_vat).req_oil_tmp_setpt_f - hc_pc_factor) )
               {
               //  If tmp < setpt, but tmp > (setpt-PC), use proportional pulse "N/PC"
               (*this_vat).hc_heat_duty_pcnt = (uint8_t)((((*this_vat).req_oil_tmp_setpt_f - (*this_vat).hc_working_tmp_f) * 100.0) // typecasted for IAR compiler. cjv.
                                                    / hc_pc_factor);
                                   //  ( note: we know at this point that pc_factor > 0, 
                                   //     and that (setpt - work_tmp) < pc_factor) )
          
               //  If NOT cooking: if N/PC is less than AtSetptDuty, use AtSetptDuty.
               //  For example, PC = 10, AtSetptDuty = 15%.  
               //  At Setpt-1, would get 10% by PC calc.  But 10% < 15%, so use 15%.
               //  At Setpt-2, would get 20% by PC calc.  20% > 15%, so use 20%.
               if ( (*this_vat).cooking_cnt == 0 )
                    {
                    if ( (*this_vat).hc_heat_duty_pcnt < hc_at_setpt_pcnt )
                         (*this_vat).hc_heat_duty_pcnt = hc_at_setpt_pcnt;
                    }     
               }

          //  Finally, calculate heat ON and OFF times
          if ( (*this_vat).hc_heat_duty_pcnt >= 100 )
               {
               //  100% duty -- off time = 0.
               (*this_vat).hc_pulse_on_10ths = hc_pulse_cycle_10ths;
               (*this_vat).hc_pulse_off_10ths = 0;
               }
          else if ( (*this_vat).hc_heat_duty_pcnt == 0 )
               {
               //  0% duty -- on time = 0.
               (*this_vat).hc_pulse_on_10ths = 0;
               (*this_vat).hc_pulse_off_10ths = hc_pulse_cycle_10ths;
               }
          else {
               //  Calculate % On time.  Off time = Cycle time - On time.
               (*this_vat).hc_pulse_on_10ths = ( (int32_t )hc_pulse_cycle_10ths * (*this_vat).hc_heat_duty_pcnt) / 100;
               (*this_vat).hc_pulse_off_10ths = hc_pulse_cycle_10ths - (*this_vat).hc_pulse_on_10ths;
               }
               
          }
     }



/*-----------------------------------------------------------------------------
*  d o _ m e l t _ h e a t _ c o n t r o l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) to perform melt mode heat control.  This routine
*  will request the "heat system" to be enabled (ie req to turn gas pilot on), 
*  and will wait for a "ready to use" indication before trying to turn 
*  the heat output on here.
*
*  NOTE:  This routine DOES NOT check for or respond to error conditions --
*  that responsibility assumed by the "do_normal_outp_ctrl()" routine, which 
*  will stop calling this heat control routine and will instead call the 
*  "do_safety_override_heat_ctrl()" when errors do arise.
*
*-----------------------------------------------------------------------------*/


/*  M E L T :   h e a t _ c t r l _ s t a t e s  */
#define  MELT_WAIT_HEAT_SYSTEM_READY  1
#define  MELT_ON_PULSE                2
#define  MELT_OFF_PULSE               3

void do_melt_heat_ctrl( vat_data_type *this_vat )
     {
	  uint16_t temp_word;

	  /*  Init?  Did we just switch to "melt pulsing" control mode  */
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          /*  Initialize the pulse control stuff.  Start in the OFF    */
          /*  phase with the timer = 0.  If everything is okay, we'll  */
          /*  immediately reload the tmr and start the first ON pulse. */
          (*this_vat).heat_ctrl_state = MELT_WAIT_HEAT_SYSTEM_READY;
          (*this_vat).heat_ctrl_substate = 0;
          }


     /*  While we're in MELT mode, we'd like continuous pilot flame  */
     (*this_vat).req_heat_system_enable = TRUE;

     /*  Zero-out the "PC Control" stuff -- so data logging value shows "0"...  */
     (*this_vat).hc_rate_of_rise_adj_active = FALSE;
     (*this_vat).hc_working_tmp_f = 0;

     /*  Now process the current heat state within Melt mode control  */
     switch ( (*this_vat).heat_ctrl_state )
          {
          /* ----------  W A I T   H E A T   S Y S T E M   R E A D Y  ----------- */
          case MELT_WAIT_HEAT_SYSTEM_READY:
               /*  Do we need to init the "wait until ready" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  Until the heat system is ready (pilot ignited),      */
               /*  there really isn't much we can do... Keep heat off.  */
               if ( (*this_vat).heat_ready_to_use == TRUE )
                    {
                    /*  Start out with an "ON" pulse...  */
                    (*this_vat).heat_ctrl_state = MELT_ON_PULSE;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               else {
                    /*  Staying here --- keep the heat output off.  */
                    want_heat_outp_off( this_vat );
                    }
               break;
               
          /* -----------------------  O N   P U L S E  ----------------------- */
          case MELT_ON_PULSE:
               /*  Do we need to init the "On Pulse" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  (NOTE: If changing states, the substate variable will be reset below...)  */
               
               /*  If we've lost the "ready to use" indication -- go back to "waiting" state.  */
               if ( (*this_vat).heat_ready_to_use == FALSE )
                    {
                    /*  Heat control system (ie pilot flame, etc) not ready...  */
                    (*this_vat).heat_ctrl_state = MELT_WAIT_HEAT_SYSTEM_READY;
                    }
               /*  Special exit conditions:  If pot temp is over exit temperature+2 (or over  */
               /*  safety limit) or user-io is specifically requesting OFF -- go to OFF mode. */
               else if ( ((*this_vat).oil_tmp_f > (*this_vat).req_oil_tmp_setpt_f+2) 
                           || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
                           || ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
                    {
                    /*  Special Circumstances: immediate transition to Off pulse...  */
                    (*this_vat).heat_ctrl_state = MELT_OFF_PULSE;
                    }
               /*  Normal exit condition:  when we have achieved designated heat "on" time.   */  
               else if ( (*this_vat).outp_ctrl_data & fm_HEAT_ON )
                    {
                    //  Heat is currently ON -- have we acheived our ON time yet?  
                    //  NOTE: "solid" melt parameters used for any option != LIQUID...  at least up to
                    //  175�F, where we presume solid shortening has liquified and we switch to liquid pulses.
                    if  ( (sys2.melt_cycle_option == MCO_LIQUID) || ((*this_vat).oil_tmp_f > 175) )
                         temp_word = melt_liquid_on_pulse_10ths;
                    else if ( sys1.fryer_type & ft_GAS )
                         temp_word = melt_gas_solid_on_pulse_10ths;
                    else temp_word = melt_elec_solid_on_pulse_10ths;
     
                    //  If we've completed the planned ON time -- switch over to OFF pulse
                    if  ( (*this_vat).heat_on_clk_10hz >= temp_word )   
                         {
                         //  Normal "On Pulse Complete":  transition to Off pulse... 
                         (*this_vat).heat_ctrl_state = MELT_OFF_PULSE;
                         }
                    }

               /* ----- O N :   S t a y i n g   o r   L e a v i n g ? ----- */
               if ( (*this_vat).heat_ctrl_state != MELT_ON_PULSE )
                    {
                    /*  Going to a different heat_ctrl_state --  */
                    /*  make sure we reset the substate to 0...  */
                    (*this_vat).heat_ctrl_substate = 0;
                    }                    
               else {
                    /*  Else looks like we'll be staying here in "ON PULSE" state...  */
                    /*  -- keep requesting the heat on here. */
                    want_heat_outp_on( this_vat );
                    }
               break;
     
          /* ----------------------  O F F   P U L S E  ---------------------- */
          case MELT_OFF_PULSE:
               /*  Do we need to init the "Off Pulse" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  (NOTE: If changing states, the substate variable will be reset below...)  */

               /*  If we've lost the "ready to use" indication -- go back to "waiting" state.  */
               if ( (*this_vat).heat_ready_to_use == FALSE )
                    {
                    /*  Heat control system (ie pilot flame, etc) not ready...  */
                    (*this_vat).heat_ctrl_state = MELT_WAIT_HEAT_SYSTEM_READY;
                    }
               /*  Special "stay here" conditions:  If pot temp is over exit temperature+2 (or  */
               /*  safety limit) or user-io is specifically requesting OFF -- stay in OFF mode. */
               else if ( ((*this_vat).oil_tmp_f > (*this_vat).req_oil_tmp_setpt_f+2) 
                           || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
                           || ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
                    {
                    /*  Special Circumstances: STAY in Off pulse... (ie stay in this state) */
                    }
               /*  Normal exit condition:  when we have achieved designated heat "off" time.   */  
               else if ( ((*this_vat).outp_ctrl_data & fm_HEAT_ON) == 0 )
                    {
                    //  Heat is currently OFF -- have we acheived our OFF time yet?  
                    //  NOTE: "solid" melt parameters used for any option != LIQUID...  at least up to
                    //  175�F, where we presume solid shortening has liquified and we switch to liquid pulses.
                    if  ( (sys2.melt_cycle_option == MCO_LIQUID) || ((*this_vat).oil_tmp_f > 175) )
                         temp_word = melt_liquid_off_pulse_10ths;
                    else if ( sys1.fryer_type & ft_GAS )
                         temp_word = melt_gas_solid_off_pulse_10ths;
                    else temp_word = melt_elec_solid_off_pulse_10ths;


                    //  If we've completed the planned OFF time -- switch over to ON pulse
                    if  ( (*this_vat).heat_off_clk_10hz >= temp_word )   
                         {
                         //  Normal "Off Pulse Complete":  transition to Off pulse...
                         (*this_vat).heat_ctrl_state = MELT_ON_PULSE;
                         }
                    }
                    
               /* ----- O F F :   S t a y i n g   o r   L e a v i n g ? ----- */
               if ( (*this_vat).heat_ctrl_state != MELT_OFF_PULSE )
                    {
                    /*  Going to a different heat_ctrl_state --  */
                    /*  make sure we reset the substate to 0...  */
                    (*this_vat).heat_ctrl_substate = 0;
                    }                    
               else {
                    /*  Else looks like we'll be staying here in "OFF PULSE" state...  */
                    /*  -- keep requesting the heat off here. */
                    want_heat_outp_off( this_vat );
                    }

               break;
     
          default:
               /*  Invalid???  Reset to "init" state...  */
               (*this_vat).heat_ctrl_state = 0;

          }   /*  end of switch  */



     }   /*  end of do_melt_heat_ctrl()  */





/*-----------------------------------------------------------------------------
*  d o _ c o o k _ h e a t _ c o n t r o l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) to perform cook mode heat control.  This routine
*  will request the "heat system" to be enabled (ie req to turn gas pilot on), 
*  and will wait for a "ready to use" indication before trying to turn 
*  the heat output on here.
*
*  NOTE:  This routine DOES NOT check for or respond to error conditions --
*  that responsibility assumed by the "do_normal_outp_ctrl()" routine, which 
*  will stop calling this heat control routine and will instead call the 
*  "do_safety_override_heat_ctrl()" when errors do arise.
*
*-----------------------------------------------------------------------------*/


/*  C O O K :   h e a t _ c t r l _ s t a t e s  */
#define  COOK_KEEP_HEAT_OFF           1      /*  Special state to keep heat off for abnormal tmp, etc.  */

#define  COOK_WAIT_HEAT_SYSTEM_READY  2      /*  Waiting for pilot flame ready, etc.  */

#define  COOK_LOAD_ANTICIP_HEATING    3      /*  Load anticipation heating required  */

#define  COOK_TSTAT_BEGIN             4      /*  Just entered thermostatic mode  */
#define  COOK_TSTAT_ON                5      /*  Thermostatic ON part  */
#define  COOK_TSTAT_OFF               6      /*  Thermostatic OFF part */

#define  COOK_PID_BEGIN               7      /*  Just entered PID "Proportional" mode  */
#define  COOK_PID_HEAT_ON             8      /*  PID -- heat on mode  */
#define  COOK_PID_HEAT_OFF            9      /*  PID -- heat off mode */



/*  This constant determines how frequently we recalculate the ON/OFF times  */
#define  ON_OFF_RECALC_16THS  16   /*  recalulate once per second...  */


#define  ELEC_LOAD_ANTICIP_OVER_LIMIT_F  5   /*  Apply load anticipation heat even when we are up to 5 deg F over setpoint. */
#define  GAS_LOAD_ANTICIP_OVER_LIMIT_F  15   /*  Apply load anticipation heat even when we are up to 15 deg F over setpoint. */

#define  QUIT_TSTAT_SECS  30       //  If T-Stat cooking, quit T-Stat, resume PC at 30 secs rem

void do_cook_heat_ctrl( vat_data_type *this_vat )

     {
     uint8_t heat_was_on;

     //  Init?  Did we just switch to "cook mode" heat control
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          (*this_vat).heat_ctrl_state = COOK_WAIT_HEAT_SYSTEM_READY;
          (*this_vat).heat_ctrl_substate = 0;

          (*this_vat).hc_off_max_oil_tmp_f = (*this_vat).oil_tmp_f;

          //  We'll use the heat_ctrl_tmr to time the on/off time calculations 
          (*this_vat).heat_ctrl_tmr = 0;
          }

     //  While we're in COOK mode, we'd like continuous pilot flame / heat system enable
     (*this_vat).req_heat_system_enable = TRUE;


     //  T r a c k   P e a k   T m p   B e t w e e n   H e a t   P u l s e s
     //  We monitor the peak temperature in between heat pulses, to see if we overshoot
     if ( (*this_vat).outp_ctrl_data & fm_HEAT_ON ) 
          {
          heat_was_on = TRUE;
          }
     else {
          heat_was_on = FALSE;
          if ( (*this_vat).oil_tmp_f > (*this_vat).hc_off_max_oil_tmp_f )
               (*this_vat).hc_off_max_oil_tmp_f = (*this_vat).oil_tmp_f;
          }
     
     //  L o a d   A n t i c i p a t i o n   R e q u i r e d ?
     //  Each product has a programmable "load anticipation" heat duration setting.
     //  For the first X seconds of any cycle, the heat will be on unless the temperature
     //  is more than LOAD_ANTICIP_OVER_LIMIT_F degrees over the regulating setpoint.
     //  Cook Mode / Fryer Mode routines take care of examining each current cook cycle
     //  and indicating whether or not we should presently be doing Load Anticip heating.


     //  W o r k i n g   T m p ,  O n / O f f   T i m e s
     //  Always calculate the proportional control ON and OFF times, whether or not we are
     //  currently doing pulsed heating.  At this point, recalculate once each second...
     if ( (*this_vat).heat_ctrl_tmr == 0 )
          {
          /*  Calculate our current "working" temperature.  */
          calc_hc_working_tmp( this_vat );
          /*  Re-calculate ON and OFF times again...  */
          calc_hc_on_and_off_times( this_vat );
          /*  Restart the timer for the next period  */
          (*this_vat).heat_ctrl_tmr = ON_OFF_RECALC_16THS;
          }


     /*  Now process the current heat state within Cook Mode control...  */
     
     /*  O V E R R I D E   S T A T E S 
      *  Two different conditions completely override the normal heat controlling strategies here:
      *
      *   1. If (the current pot temperature is > heat_on_tmp_limit_f)   {ie hardcoded tmp limit}
      *        OR  (the currently requested "setpt" value is set to the special "Keep Heat Off" code)
      *      then we will immediately transition into or stay in a special "OFF" state.
      *        
      *   2. Else if the "heat system" (ie gas pilot flame) is not "ready to use", 
      *        then we will immediately transition into or stay in a special "WAIT UNTIL READY" state.
      *
      *  These two states are implemented as special OVERRIDE conditions here in order to save code
      *  and to simplify the code for the regular states below.  Otherwise, we would have to implement
      *  these same two checks (above) in EACH of the state machine states below.   */
                    
     /*  OVERRIDE 1: First, check for "tmp limit or requested off" override conditions  */
     if ( ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f) 
                    || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) )
          {
          /*  Special Circumstances: immediate transition to Off pulse... if not there already  */
          if ( (*this_vat).heat_ctrl_state != COOK_KEEP_HEAT_OFF )
               {
               (*this_vat).heat_ctrl_state = COOK_KEEP_HEAT_OFF;
               (*this_vat).heat_ctrl_substate = 0;
               }
          }
     /*  OVERRIDE 2: Else if our gas pilot flame isn't ready -- wait for it...  */
     else if ( (*this_vat).heat_ready_to_use == FALSE )
          {
          /*  If heat system not ready, there's not much we can do  */
          if ( (*this_vat).heat_ctrl_state != COOK_WAIT_HEAT_SYSTEM_READY )
               {
               (*this_vat).heat_ctrl_state = COOK_WAIT_HEAT_SYSTEM_READY;
               (*this_vat).heat_ctrl_substate = 0;
               }
          }

     /*  Note: this "do ( switch(current_state) ) while (substate==0)" is designed to go back and immediately 
      *  execute this switch again anytime we transition to a new state (ie set substate = 0).  Normally, this 
      *  block executes ONLY ONCE per call to this routine.  However, when the CURRENT state elects to change 
      *  to a NEW state, and sets substate = 0, we will immediately loop back to process the new state -- 
      *  which should immediately set substate = 1 to indicate that the new state has been initialized.  
      *  Consequently, the "do xxxx while (substate==0)" should either execute once or execute twice in 
      *  any single call here -- generally not more than that.  EXCEPTIONS: If we switch between control
      *  modes -- ie TSTAT to PID, for example -- we'll execute 3 passes here, since we transition from
      *  TSTAT to PID_BEGIN, which in turn immediately transitions to PID_HEAT_ON or PID_HEAT_OFF.
      *  Also, if we are in the OFF state, then are cleared for heating again, we go to the WAIT_READY state.
      *  If the gas pilot IS ready, we will then go on to LOAD_ANT, TSTAT_BEGIN, or PID_BEGIN.  If TSTAT_BEGIN
      *  or PID_BEGIN, we immediately go to TSTAT ON or OFF, or PID ON or OFF.  In this (rare) case, we would 
      *  go through the switch statement 4 times in one call here.  In all cases, however, the time we spend
      *  in the switch below -- even in multiple transitions -- is very brief and not a concern.  */
     do switch ( (*this_vat).heat_ctrl_state )
          {
          /* ----------  K E E P _ H E A T _ O F F  ----------- */
          /*  NOTE: This is one of the Override states that can be forced by the checks above.  */
          case COOK_KEEP_HEAT_OFF:
               /*  Do we need to init the "keep heat off" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?
                *  Stay here as long as pot tmp too high or req_setpt = "off".
                *  Else we're free to transition back to normal operating stuff...  */
               if ( ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f) 
                              || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) )
                    {
                    /*  Staying here -- keep the heat off  */
                    want_heat_outp_off( this_vat );
                    }
               else {
                    /*  Else go to "wait ready" state to resume normal operation (might already be ready...)
                     *  This simply saves code here -- we'll let the "wait ready" state confirm that gas pilot
                     *  is ready, then let it decide where to go: LOAD_ANT, TSTAT_BEGIN, or PID_BEGIN. 
                     *  Otherwise, we would have to duplicate all the checks here that we normally 
                     *  perform in the "wait ready" state...  */
                    (*this_vat).heat_ctrl_state = COOK_WAIT_HEAT_SYSTEM_READY;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               break;
              
          /* ----------  W A I T   H E A T   S Y S T E M   R E A D Y  ----------- */
          /*  NOTE: This is one of the Override states that can be forced by the checks above.  */
          case COOK_WAIT_HEAT_SYSTEM_READY:
               /*  Do we need to init the "wait until ready" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ? 
                *  (*NOTE*: We don't have to check for Overheat or ReqOff here -- handled as overrides above.)
                *  Until the heat system is ready (pilot ignited), there isn't much we can do... Keep heat off.
                *  Once the heating system is ready, however, there are several states we might need to go to.  */
               if ( (*this_vat).heat_ready_to_use == TRUE )
                    {
                    /*  Ready to go!  Load anticipation?  Thermostatic heating?  Pulsed heating?  */
                    if ( (*this_vat).hc_load_anticip_heat_required )   /*  load_anticip flag re-evaluated each time this rtn called  */
                         (*this_vat).heat_ctrl_state = COOK_LOAD_ANTICIP_HEATING;
                    else (*this_vat).heat_ctrl_state = COOK_PID_BEGIN;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               else {
                    /*  Staying here in "Wait until Ready" -- keep the heat output off. */
                    want_heat_outp_off( this_vat );
                    }
               break;

          /* ----------   L O A D _ A N T I C I P _ H E A T I N G  ----------- */
          case COOK_LOAD_ANTICIP_HEATING:
               /*  Do we need to init the "Load Anticipation" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ? 
                *  (*NOTE*: We don't have to check for Overheat/ReqOff or NotReady here -- handled as overrides above.)
                *  The "load_ant_active" flag is re-evaluated (above) each time this heat control routine is called.
                *  If we are in the first N seconds of cook cycle and tmp is not too high, load anticipation is activated.
                *  If load_anticipation is still required, stay here and keep the heat on.
                *  Else once the load anticipation period has expired, proceed to normal control methods.  */
               if ( (*this_vat).hc_load_anticip_heat_required )
                    {
                    /*  Staying here in "load anticipation" heat mode:  keep the heat ON  */
                    if ( sys1.fryer_type & ft_GAS )
                         {
                         if ( (*this_vat).oil_tmp_f < 
                                  ((*this_vat).req_oil_tmp_setpt_f+GAS_LOAD_ANTICIP_OVER_LIMIT_F) )
                              want_heat_outp_on( this_vat );
                         else want_heat_outp_off( this_vat );
                         }
                    else {
                         if ( (*this_vat).oil_tmp_f < 
                                  ((*this_vat).req_oil_tmp_setpt_f+ELEC_LOAD_ANTICIP_OVER_LIMIT_F) )
                              want_heat_outp_on( this_vat );
                         else want_heat_outp_off( this_vat );
                         }
                    }
               else {
                    //  Load Anticipation has EXPIRED:  Begin regular PID pulsed heating
                    (*this_vat).heat_ctrl_state = COOK_PID_BEGIN;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               break;
               
          /* ----------  P I D _ B E G I N  ----------- */
          case COOK_PID_BEGIN:
               //  Don't bother with "init" substate -- we're leaving immediately!

               //  This is a transient state which is used when we leave either the
               //  WaitReady or TSTAT modes, and need to begin proportional operation.
               //  We simply decide here which proportional ctrl state to begin in.

               //  Examine current tmp and current heat output to determine
               //  which of the PID pulse states we should start out in.
               if ( (*this_vat).outp_ctrl_data & fm_HEAT_ON )
                    (*this_vat).heat_ctrl_state = COOK_PID_HEAT_ON;
               else (*this_vat).heat_ctrl_state = COOK_PID_HEAT_OFF;

               //  Substate should already be 0, but just to be certain...
               (*this_vat).heat_ctrl_substate = 0;
               break;
               
          /* -----------------  P I D   H E A T   O N  ------------------ */
          case COOK_PID_HEAT_ON:
               //  Do we need to init the "On" state?
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    //  If heat has been off for a long time, *and* we hit setpt+2 or
                    //  higher during that time, then add extra heat to this first pulse.
                    //  (If off >= 2 pulse periods, approx double the heat of this 1st pulse)
                    if ( ((*this_vat).hc_off_max_oil_tmp_f >= (*this_vat).req_oil_tmp_setpt_f+2)
                           && ((*this_vat).heat_off_clk_10hz >= (2*hc_pulse_cycle_10ths)) )
                         {
                         (*this_vat).hc_extra_on_10ths = ( (int32_t )hc_pulse_cycle_10ths * hc_at_setpt_pcnt ) / 100;
                         }
                    else {
                         (*this_vat).hc_extra_on_10ths = 0;
                         }

                    (*this_vat).heat_ctrl_substate = 1;
                    }

               //  Extra Heat for 1st pulse after overshoot?  We add extra heat to
               //  this pulse (above) if heat has been off for a long time (i.e. if
               //  we are just coming back down after overshooting setpoint, etc.)
               //  However, we'll cancel extra heat if we drop below setpt-1...
               if ( (*this_vat).oil_tmp_f < ((*this_vat).req_oil_tmp_setpt_f-1) )
                    (*this_vat).hc_extra_on_10ths = 0;

               /*  S t a t e   T r a n s i t i o n ? 
                *  (*NOTE*: We don't have to check for Overheat/ReqOff or NotReady here -- handled as overrides above.)
                *  If we see "load anticipation" activate, go there immediately.  
                *  Else if we are suddenly cooking food right now, switch over to THERMOSTATIC control.
                *  Else see if time to go to PID-off state, or simply stay here in PID-on state.  */

               /*  Load Anticipation heating required?  */
               if ( (*this_vat).hc_load_anticip_heat_required )
                    {
                    (*this_vat).heat_ctrl_state = COOK_LOAD_ANTICIP_HEATING;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               /*  Normal algorithm transition?:  ON pulse expired, time to go to OFF pulse?
                *  Note: if algorithm wants full heat on -- ie not pulsed -- we will have a calculated OFF time == 0.
                *  If OFF time == 0, we stay here in HEAT ON mode.  Also: for pulsed control, we'll implement
                *  minimum PID pulse ON and OFF times.  */
               else if ( ((*this_vat).outp_ctrl_data & fm_HEAT_ON) 
                         && ((*this_vat).heat_on_clk_10hz >= ((*this_vat).hc_pulse_on_10ths+(*this_vat).hc_extra_on_10ths)) 
                         && ((*this_vat).hc_pulse_off_10ths > 0) 
                         && ((*this_vat).heat_on_clk_10hz >= MIN_PID_HEAT_ON_10THS)  )
                    {
                    /*  Normal advancement from "Heat On" to "Heat Off" state...  */
                    (*this_vat).heat_ctrl_state = COOK_PID_HEAT_OFF;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               else {
                    /*  Else looks like we'll be staying here in "PID ON" state...  */
                    want_heat_outp_on( this_vat );
                    }
               break;


          /* -----------------  P I D   H E A T   O F F  ------------------ */
          case COOK_PID_HEAT_OFF:
               /*  Do we need to init the "Off" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ? 
                *  (*NOTE*: We don't have to check for Overheat/ReqOff or NotReady here -- handled as overrides above.)
                *  If we see "load anticipation" activate, go there immediately.  
                *  Else if we are suddenly cooking food right now, switch over to THERMOSTATIC control.
                *  Else see if time to go to PID-on state, or simply stay here in PID-off state.  */

               /*  Load Anticipation heating required?  */
               if ( (*this_vat).hc_load_anticip_heat_required )
                    {
                    (*this_vat).heat_ctrl_state = COOK_LOAD_ANTICIP_HEATING;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               /*  Normal algorithm transition?:  OFF pulse expired, time to go to ON pulse? 
                *  Note: if algorithm wants full heat off -- ie not pulsed -- we will have a calculated ON time == 0.
                *  If ON time == 0, we stay here in HEAT OFF mode.  Also: for pulsed control, we'll implement
                *  minimum PID pulse ON and OFF times.  */
               else if ( (((*this_vat).outp_ctrl_data & fm_HEAT_ON) == 0) 
                          && ((*this_vat).heat_off_clk_10hz >= (*this_vat).hc_pulse_off_10ths) 
                          && ((*this_vat).hc_pulse_on_10ths > 0) 
                          && ((*this_vat).heat_off_clk_10hz >= MIN_PID_HEAT_OFF_10THS)  )
                    {
                    /*  Normal advancement from "Heat Off" to "Heat On" state...  */
                    (*this_vat).heat_ctrl_state = COOK_PID_HEAT_ON;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               else {
                    /*  Else looks like we'll be staying here in "PID OFF" state...  */
                    want_heat_outp_off( this_vat );
                    }
               break;


     
          default:
               /*  Invalid???  Reset to "init" state...  */
               (*this_vat).heat_ctrl_state = 0;
               (*this_vat).heat_ctrl_substate = 0;

          }   /*  end of switch  */
          
       while ( (*this_vat).heat_ctrl_substate == 0 );

     //  J u s t   s t a r t i n g   a   n e w   O f f   p h a s e ?
     //  We monitor the peak temperature in between heat pulses, to see if we overshoot.
     //  If we just now went from ON to OFF, reset the max tmp tracking variable.
     if ( (heat_was_on) && !((*this_vat).outp_ctrl_data & fm_HEAT_ON) ) 
          {
          (*this_vat).hc_off_max_oil_tmp_f = (*this_vat).oil_tmp_f;
          }

     }
     
/*-----------------------------------------------------------------------------
*  d o _ s t a n d b y _ h e a t _ c o n t r o l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) to perform standby idle mode heat control.  
*  This mode emphasizes power savings by turning the gas pilot and blower
*  off, where possible, and increased component life by reduced contactor 
*  or gas valve cycling, but at the expense of looser temperature control --
*  bigger overshoots and undershoots than we normally see with cook mode ctrl.
*
*  This routine will request the "heat system" to be enabled (ie req to turn 
*  gas pilot on) when it needs to apply heat to the oil, but will then request
*  the heat system to be disabled (pilot and blower off) when heat requirements 
*  are satisfied.
*
*  NOTE:  This routine DOES NOT check for or respond to error conditions --
*  that responsibility assumed by the "do_normal_outp_ctrl()" routine, which 
*  will stop calling this heat control routine and will instead call the 
*  "do_safety_override_heat_ctrl()" when errors do arise.
*
*-----------------------------------------------------------------------------*/


//  Thermostat Control Parameters:
//  NOTE: Since the comparisons are >='s, one or the other of these MUST be non-zero.

#define STANDBY_OVER_SETPT_F   1             /*  Heat stays on until tmp >= (setpt+1)  */
#define STANDBY_UNDER_SETPT_F  1             /*  Heat back off until tmp <= (setpt-1)  */


//  S T A N D B Y / I D L E :   h e a t _ c t r l _ s t a t e s
#define  STANDBY_TSTAT_ON_WAIT_READY     1   /*  Need heat -- enabling gas system, wait for ready  */
#define  STANDBY_TSTAT_ON_HEAT_ON        2   /*  Ready to use -- turn the heat output on.  */
#define  STANDBY_TSTAT_OFF_HEAT_SHUTDOWN 3   /*  Turn gas pilot, etc., off during idle periods  */


void do_standby_heat_ctrl( vat_data_type *this_vat )
{
	//  Init?  Did we just switch to "cook mode" heat control
	if ( (*this_vat).heat_ctrl_state == 0 )
	{
		//  Normally start out in the "off" phase, unless already below (tmp-N) limit
		if (  ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
				|| ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f) 
				|| ((*this_vat).oil_tmp_f > ((*this_vat).req_oil_tmp_setpt_f-STANDBY_UNDER_SETPT_F))  )
		{
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_OFF_HEAT_SHUTDOWN;
		}
		else (*this_vat).heat_ctrl_state = STANDBY_TSTAT_ON_WAIT_READY;

		(*this_vat).heat_ctrl_substate = 0;
	}

	//  Zero-out the "PC Control" stuff -- so data logging value shows "0"... 
	(*this_vat).hc_rate_of_rise_adj_active = FALSE;
	(*this_vat).hc_working_tmp_f = 0;


	//  Now process the current heat state within Standby/Idle mode control 
	switch ( (*this_vat).heat_ctrl_state )
	{
		// ----------  W A I T   H E A T   S Y S T E M   R E A D Y  -----------
	case STANDBY_TSTAT_ON_WAIT_READY:
		//  Do we need to init the "wait until ready" state?
		if ( (*this_vat).heat_ctrl_substate == 0 )
		{
			(*this_vat).heat_ctrl_substate = 1;
		}

		//  We need to heat the oil (we're below our tmp limit.)
		//  Keep calling for the heat system to be "enabled"

		//  S t a t e   T r a n s i t i o n ?
		//  Special exit conditions:  If pot temp is over safety limit
		//  or user-io is specifically requesting OFF -- go to OFF mode.
		if (  ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
				|| ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
		{
			//  Special Circumstances: immediate transition to Off pulse...
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_OFF_HEAT_SHUTDOWN;
			(*this_vat).heat_ctrl_substate = 0;
		}

		else if ( (*this_vat).oil_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f+STANDBY_OVER_SETPT_F) )
		{
			//  If tmp >= (setpoint tmp + X), go to OFF/SHUTDOWN state
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_OFF_HEAT_SHUTDOWN;
			(*this_vat).heat_ctrl_substate = 0;
		}

		else if ( (*this_vat).heat_ready_to_use == TRUE )
		{
			//  Pilot is lit -- Go to the "heat on" state
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_ON_HEAT_ON;
			(*this_vat).heat_ctrl_substate = 0;
		}

		else 
		{
			//  Staying here --- Keep asking for pilot flame (enable),
			//  but keep the heat output off until pilot established.
			(*this_vat).req_heat_system_enable = TRUE;
			want_heat_outp_off( this_vat );
		}
		break;
		
		// ------------------  T H E R M O S T A T I C   O N  ------------------
	case STANDBY_TSTAT_ON_HEAT_ON:
		//  Do we need to init the "On" state?
		if ( (*this_vat).heat_ctrl_substate == 0 )
		{
			(*this_vat).heat_ctrl_substate = 1;
		}


		//  S t a t e   T r a n s i t i o n
		//  Special exit conditions:  If pot temp is over safety limit
		//  or user-io is specifically requesting OFF -- go to OFF mode.
		if (  ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
				|| ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
		{
			//  Special Circumstances: immediate transition to Off pulse...
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_OFF_HEAT_SHUTDOWN;
			(*this_vat).heat_ctrl_substate = 0;
		}

		//  Else if we've hit our upper tmp limit -- done heating.
		//     go back to the "heat off / pilot shutdown" state.
		else if ( (*this_vat).oil_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f+STANDBY_OVER_SETPT_F) )
		{
			//  Normal "On Pulse Complete":  transition to Off pulse...
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_OFF_HEAT_SHUTDOWN;
			(*this_vat).heat_ctrl_substate = 0;
		}

		//  Else still need heat, but if we've lost the "ready to use"
		//  indication -- go back to "wait for heat system ready" state.
		else if ( (*this_vat).heat_ready_to_use == FALSE )
		{
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_ON_WAIT_READY;
			(*this_vat).heat_ctrl_substate = 0;
		}

		//  Else looks like we'll be staying here in "ON" state...
		else 
		{
			//  Staying here --- Keep asking for pilot flame (enable),
			//  and keep the heat output on (main burners on).
			(*this_vat).req_heat_system_enable = TRUE;
			want_heat_outp_on( this_vat );
		}
		break;


		// -----------------  T H E R M O S T A T I C   O F F  ------------------ 
	case STANDBY_TSTAT_OFF_HEAT_SHUTDOWN:
		//  Do we need to init the "Off" state?
		if ( (*this_vat).heat_ctrl_substate == 0 )
		{
			(*this_vat).heat_ctrl_substate = 1;
		}


		//  S t a t e   T r a n s i t i o n
		//  Special STAY conditions:  If pot temp is over safety limit or
		//  user-io is specifically requesting OFF -- stay here in OFF mode.
		if (  ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
				|| ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)  )
		{
			//  stay here in "off/shutdown"
		}

		//  Normal exit condition:  temperature drops below setpt,
		//  and "minimum off time" has been satisfied.
		else if ( (*this_vat).oil_tmp_f <= ((*this_vat).req_oil_tmp_setpt_f-STANDBY_UNDER_SETPT_F) )
		{
			//  Tmp has dropped:  time to wake up and heat again...
			(*this_vat).heat_ctrl_state = STANDBY_TSTAT_ON_WAIT_READY;
			(*this_vat).heat_ctrl_substate = 0;
		}

		//  U p d a t e   O u t p u t s ?
		//  If we're staying here in the "OFF/SHUTDOWN" state...
		if ( (*this_vat).heat_ctrl_state == STANDBY_TSTAT_OFF_HEAT_SHUTDOWN )
		{
			//  Gas: Request heat system shutdown (pilot flame off)
			//  and keep the heat output (main burners) turned off
			if ( sys1.fryer_type & ft_GAS )
			{
				(*this_vat).req_heat_system_enable = FALSE;
			}
			//  Electric:  Safety contactor on (heat system enabled); but, heat output off.
			else (*this_vat).req_heat_system_enable = TRUE;
			
			want_heat_outp_off( this_vat );
		}

		break;
		
		
	default:
		//  Invalid???  Reset to "init" state...
		(*this_vat).heat_ctrl_state = 0;

	}   //  end of switch

}   /*  end of do_standby_heat_ctrl()  */


/*-----------------------------------------------------------------------------
*  d o _ e n e r g y _ s a v e _ h e a t _ c o n t r o l
*
*-----------------------------------------------------------------------------*/

//  H e a t _ c t r l _ s t a t e s 
#define  ESAVE_HEAT_ON        1    //  Apply a pulse of heat
#define  ESAVE_90_SEC_OFF     2    //  Off for 90 seconds -- wait to see effect of heat
#define  ESAVE_HEAT_OFF       3    //  At or above setpt -- keep heat off

void do_energy_save_heat_ctrl( vat_data_type *this_vat )

     {
     //  While we're in Energy Save mode, we'll turn the pilot flame and blower on and 
     //  off as needed.  Turning the blower off when we don't have the main burners on
     //  is where we save energy -- by not blowing cold air through the heat exchangers,
     //  which cools the oil in the frypot.

     //  BASIC HEAT CONTROL STRATEGY
     //  - Use the "rate-of-rise adjusted" working temperature.  When temp is stable,
     //    this value is essentially the same as measured rtd tmp.  When we have a
     //    significant rate-of-rise, this temperature is a "projected" temperature.
     //
     //  Heat On:    25 seconds if tmp from (Setpt-2) to (Setpt)
     //              40 seconds if tmp from (Setpt-5) to (Setpt-3)
     //              Stays on if tmp below (Setpt-5)
     //
     //  90 Sec Off: Waiting to see effect of heat pulse.
     //              if tmp < Setpt-6, return to Heat Pulse state
     //              else wait 90 seconds, transition to Heat Off
     //
     //  Heat Off:   Keep heat off until tmp drops < Setpt -- go to Heat On state

     //  NOTE: In cook mode, this routine will be enabled only when cook idle clk > N.
     //  Cook idle clk is held at 0 (in FryrMode.C) anytime we drop out of ready range.
     //  If somebody stirs the oil, we resume calling the normal cook mode heat control.

     //  Calculate the "working" temperature: measured tmp, adjusted by rate-of-rise
     calc_hc_working_tmp( this_vat );

     //  Init?  Did we just switch to "energy save mode" heat control?
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          //  Normally start out in the "off" phase, unless already below setpt
          if ( (*this_vat).hc_working_tmp_f < (*this_vat).req_oil_tmp_setpt_f )
               (*this_vat).heat_ctrl_state = ESAVE_HEAT_ON;
          else (*this_vat).heat_ctrl_state = ESAVE_HEAT_OFF;
          }

     //  OVERRIDE: Check for "tmp limit or requested off" override conditions
     if ( ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f) 
                    || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) )
          {
          if ( (*this_vat).heat_ctrl_state != ESAVE_HEAT_OFF )
               {
               (*this_vat).heat_ctrl_state = ESAVE_HEAT_OFF;
               (*this_vat).heat_ctrl_substate = 0;
               }
          }

     //  Now process the current heat state within Energy Save control mode
     //  (We don't use the "heat_ctrl_substate" variable in this heat control routine)
     switch ( (*this_vat).heat_ctrl_state )
          {
          // --------------------------  H E A T   O N  --------------------------
          case ESAVE_HEAT_ON:
               //  If we're now over setpoint, go to the 90-second off state
               if ( (*this_vat).hc_working_tmp_f > (*this_vat).req_oil_tmp_setpt_f )
                    {
                    (*this_vat).heat_ctrl_state = ESAVE_90_SEC_OFF;
                    }

               //  Else if we've completed prescribed heat pulse, go to 90-sec Off state,
               //  even if the temperature is still below setpoint.  (It takes about 90
               //  seconds until we actually see the effect of the heat pulse.)
               //  (See HEAT PULSE INFO below for details about heat pulses...)
               else if ( ( ((*this_vat).hc_working_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f))
                                   && ((*this_vat).heat_on_clk_10hz >= 15*10) )
                         || ( ((*this_vat).hc_working_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f-1))
                                   && ((*this_vat).heat_on_clk_10hz >= 20*10) )
                         || ( ((*this_vat).hc_working_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f-2))
                                   && ((*this_vat).heat_on_clk_10hz >= 25*10) )
                         || ( ((*this_vat).hc_working_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f-5))
                                   && ((*this_vat).heat_on_clk_10hz >= 40*10) )   )
                    {
                    //  Max "On Pulse" time:  transition to 90-sec-Off phase...
                    (*this_vat).heat_ctrl_state = ESAVE_90_SEC_OFF;
                    }

               //  Else looks like we'll be staying here in "ON" state... 
               else {
                    //  Staying here --- Keep asking for pilot flame (enable),
                    //  and keep the heat output on (main burners on).
                    (*this_vat).req_heat_system_enable = TRUE;
                    if ( (*this_vat).heat_ready_to_use )
                         want_heat_outp_on( this_vat );     //  Heat on when pilot flame ready
                    else want_heat_outp_off( this_vat );
                    }

               //  **  H E A T   P U L S E   I N F O  **
               //  Normally, after waiting at least 90 seconds, when the oil tmp drops to
               //  setpt-1 we come back here and generate a 25 second pulse of heat.
               //  If the oil temp is below setpt-2, we'll give it a 40 second pulse of heat.
               //  On split vat fryers, however, we can come back here *before* the temp
               //  drops to setpt-1 if the *other* vat has hit setpt-1 and is now starting
               //  a heat pulse.  We want to coordinate heat pulses to minimize fan run time,
               //  so if other vat is doing a heat pulse and we have only dropped to setpt+1
               //  or setpt, then we'll come back here "early" and generate a 15-second
               //  pulse of heat.  We could also get a 15-second pulse -- even on a full vat 
               //  -- if we dropped to setpt-1 and started a 25-second pulse, but then the
               //  temperature rose back to setpt (or higher).  If heat on for 15 seconds & 
               //  tmp >= setpt, we'll stop the pulse at 15 seconds and move on to the
               //  "90 sec off" state. (So we would get a truncated 15 second pulse ONLY if
               //  the temp dropped to setpt-1 and we started the 25-second pulse, then 15
               //  seconds later we were back up at setpt or higher.  Normally, if tmp is
               //  toggling between two values -- i.e. setpt and setpt-1 -- it only lasts 
               //  a few seconds before settling in on the lower value.)

               break;


          // ---------------------  9 0 - S E C O N D S   O F F  ------------------------
          //  Keep heat off for 90 seconds -- even if still < setpt -- so we can wait and
          //  see the effect of the heat pulse we just applied.  (If tmp drops to setpt-7
          //  or lower, we will return to the Heat ON state immediately.)
          case ESAVE_90_SEC_OFF:
               //  If we're now way under setpoint, go back to the Heat On state
               if ( (*this_vat).hc_working_tmp_f <= ((*this_vat).req_oil_tmp_setpt_f-7) )
                    {
                    (*this_vat).heat_ctrl_state = ESAVE_HEAT_ON;
                    }

               //  Else if we've finished our 90-second delay, go to heat off or on...
               else if ( (*this_vat).heat_off_clk_10hz >= 90*10 )
                    {
                    if ( (*this_vat).hc_working_tmp_f < (*this_vat).req_oil_tmp_setpt_f )
                         (*this_vat).heat_ctrl_state = ESAVE_HEAT_ON;
                    else (*this_vat).heat_ctrl_state = ESAVE_HEAT_OFF;
                    }

               //  Else looks like we'll be staying here in "90 Sec OFF" state... 
               else {
                    //  Staying here --- Asking for pilot flame & blower OFF.
                    //  (Gas ctrl routines will turn blower off 30 sec after burner off)
                    (*this_vat).req_heat_system_enable = FALSE;
                    want_heat_outp_off( this_vat );
                    }

               break;
     
          // --------------------------  H E A T   O F F  -----------------------------
          //  Keep heat and fan/pilot flame off until tmp drops below setpoint again.
          case ESAVE_HEAT_OFF:
               //  Override conditions for staying in Heat Off:
               if ( ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
                         || ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f) )
                    {
                    //  stay in OFF state if tmp too hot, or user io req no heat
                    }

               //  If we're now under setpoint, go back to the Heat On state
               else if ( (*this_vat).hc_working_tmp_f <= (*this_vat).req_oil_tmp_setpt_f-1 )
                    {
                    (*this_vat).heat_ctrl_state = ESAVE_HEAT_ON;
                    }

               //  SPLIT VAT ONLY:  Try to coordinate heat pulses / minimize fan run time.
               //  Normally, we don't start a heat pulse until we drop to setpt-1,
               //  but if *other* vat is currently giving a heat pulse, we'll go ahead
               //  and give one now too -- even if we are on setpt or on setpt+1.
               else if ( sys1.fryer_type & ft_SPLIT_VAT )
                    {
                    vat_data_type *other_vat;
                    
                    if ( this_vat == &left_vat )
                         other_vat = &right_vat;
                    else other_vat = &left_vat;
                    
                    if ( ((*other_vat).heat_ctrl_method == hcm_ENERGY_SAVE_HEAT_CTRL)
                             && ((*other_vat).heat_ctrl_state == ESAVE_HEAT_ON)
                             && ((*this_vat).hc_working_tmp_f <= (*this_vat).req_oil_tmp_setpt_f+1) )
                         {
                         (*this_vat).heat_ctrl_state = ESAVE_HEAT_ON;
                         }
                    }

               //  Else looks like we'll be staying here in "OFF" state... 
               if ( (*this_vat).heat_ctrl_state == ESAVE_HEAT_OFF)
                    {
                    //  Staying here --- Asking for pilot flame & blower OFF.
                    (*this_vat).req_heat_system_enable = FALSE;
                    want_heat_outp_off( this_vat );
                    }
               break;
     
          default:
               /*  Invalid???  Reset to "init" state...  */
               (*this_vat).heat_ctrl_state = 0;

          }   //  end of switch

     }   //  end of do_energy_save_heat_ctrl()
     
     


/*--------------------------------------------------------------------------------------------------------------
 *  d o _ c l e a n _ o u t _ h e a t _ c o n t r o l
 *
 *  This routine takes care of controlling the heat output (ie the bit in the oc_outp_ctrl_data byte) to perform 
 *  boil-out mode heat control.  
 *
 *
 *  NOTE:  This routine DOES NOT check for or respond to error conditions -- that responsibility assumed by 
 *  the "do_normal_outp_ctrl()" routine, which will stop calling this heat control routine and will instead 
 *  call the "do_safety_override_heat_ctrl()" when errors do arise.
 *
 *--------------------------------------------------------------------------------------------------------------*/

/*  C l e a n - o u t :   h e a t _ c t r l _ s t a t e s  */
#define  CLEAN_OUT_WAIT_HEAT_SYSTEM_READY  1
#define  CLEAN_OUT_ON_PULSE                2
#define  CLEAN_OUT_OFF_PULSE               3

#define  CLEAN_OUT_ON_PULSE_10THS  (10*10)        //  10 sec on, 10 sec off
#define  CLEAN_OUT_OFF_PULSE_10THS  (10*10)

void do_clean_out_heat_ctrl( vat_data_type *this_vat )

     {
     /*  Init?  Did we just switch to "clean out" control mode  */
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          /*  Initialize the pulse control stuff.  Start in the OFF    */
          /*  phase with the timer = 0.  If everything is okay, we'll  */
          /*  immediately reload the tmr and start the first ON pulse. */
          (*this_vat).heat_ctrl_state = CLEAN_OUT_WAIT_HEAT_SYSTEM_READY;
          (*this_vat).heat_ctrl_substate = 0;
          }


     //  Continuous pilot flame.
     (*this_vat).req_heat_system_enable = TRUE;

     /*  Zero-out the "PC Control" stuff -- so data logging value shows "0"...  */
     (*this_vat).hc_rate_of_rise_adj_active = FALSE;
     (*this_vat).hc_working_tmp_f = 0;

     /*  Now process the current heat state within clean out mode control  */
     switch ( (*this_vat).heat_ctrl_state )
          {
          /* ----------  W A I T   H E A T   S Y S T E M   R E A D Y  ----------- */
          case CLEAN_OUT_WAIT_HEAT_SYSTEM_READY:
               /*  Do we need to init the "wait until ready" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  Until the heat system is ready (pilot ignited),      */
               /*  there really isn't much we can do... Keep heat off.  */
               if ( (*this_vat).heat_ready_to_use == TRUE )
                    {
                    /*  Start out with an "ON" pulse...  */
                    (*this_vat).heat_ctrl_state = CLEAN_OUT_ON_PULSE;
                    (*this_vat).heat_ctrl_substate = 0;
                    }
               else {
                    /*  Staying here --- keep the heat output off.  */
                    want_heat_outp_off( this_vat );
                    }
               break;
               
          /* -----------------------  O N   P U L S E  ----------------------- */
          case CLEAN_OUT_ON_PULSE:
               /*  Do we need to init the "On Pulse" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  (NOTE: If changing states, the substate variable will be reset below...)  */
               
               /*  If we've lost the "ready to use" indication -- go back to "waiting" state.  */
               if ( (*this_vat).heat_ready_to_use == FALSE )
                    {
                    /*  Heat control system (ie pilot flame, etc) not ready...  */
                    (*this_vat).heat_ctrl_state = CLEAN_OUT_WAIT_HEAT_SYSTEM_READY;
                    }
               /*  Special exit conditions:  If pot temp is over exit temperature (or over    */
               /*  safety limit) or user-io is specifically requesting OFF -- go to OFF mode. */
               else if ( ((*this_vat).oil_tmp_f > (*this_vat).req_oil_tmp_setpt_f) 
                           || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
                           || ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
                    {
                    /*  Special Circumstances: immediate transition to Off pulse...  */
                    (*this_vat).heat_ctrl_state = CLEAN_OUT_OFF_PULSE;
                    }
               /*  Normal exit condition:  when we have achieved designated heat "on" time.   */  
               else if ( (*this_vat).outp_ctrl_data & fm_HEAT_ON )
                    {
                    /*  Heat is currently ON -- have we acheived our ON time yet?       */
                    if  ( ((*this_vat).oil_tmp_f >= ((*this_vat).req_oil_tmp_setpt_f-2)) 
                               && ((*this_vat).heat_on_clk_10hz >= CLEAN_OUT_ON_PULSE_10THS) )
                         {
                         /*  Normal "On Pulse Complete":  transition to Off pulse...  */
                         (*this_vat).heat_ctrl_state = CLEAN_OUT_OFF_PULSE;
                         }
                    }

               /* ----- O N :   S t a y i n g   o r   L e a v i n g ? ----- */
               if ( (*this_vat).heat_ctrl_state != CLEAN_OUT_ON_PULSE )
                    {
                    /*  Going to a different heat_ctrl_state --  */
                    /*  make sure we reset the substate to 0...  */
                    (*this_vat).heat_ctrl_substate = 0;
                    }                    
               else {
                    /*  Else looks like we'll be staying here in "ON PULSE" state...  */
                    /*  -- keep requesting the heat on here. */
                    want_heat_outp_on( this_vat );
                    }
               break;
     
          /* ----------------------  O F F   P U L S E  ---------------------- */
          case CLEAN_OUT_OFF_PULSE:
               /*  Do we need to init the "Off Pulse" state?  */
               if ( (*this_vat).heat_ctrl_substate == 0 )
                    {
                    (*this_vat).heat_ctrl_substate = 1;
                    }

               /*  S t a t e   T r a n s i t i o n ?   */
               /*  (NOTE: If changing states, the substate variable will be reset below...)  */

               /*  If we've lost the "ready to use" indication -- go back to "waiting" state.  */
               if ( (*this_vat).heat_ready_to_use == FALSE )
                    {
                    /*  Heat control system (ie pilot flame, etc) not ready...  */
                    (*this_vat).heat_ctrl_state = CLEAN_OUT_WAIT_HEAT_SYSTEM_READY;
                    }
               /*  Special "stay here" conditions:  If pot temp is over exit temperature (or    */
               /*  safety limit) or user-io is specifically requesting OFF -- stay in OFF mode. */
               else if ( ((*this_vat).oil_tmp_f >= (*this_vat).req_oil_tmp_setpt_f) 
                           || ((*this_vat).req_oil_tmp_setpt_f == REQ_OIL_TMP_HEAT_OFF) 
                           || ((*this_vat).oil_tmp_f > heat_on_tmp_limit_f)   )
                    {
                    /*  Special Circumstances: STAY in Off pulse... (ie stay in this state) */
                    }
               /*  Normal exit condition:  when we have achieved designated heat "off" time.   */  
               else if ( ((*this_vat).outp_ctrl_data & fm_HEAT_ON) == 0 )
                    {
                    /*  Heat is currently OFF -- have we acheived our OFF time yet?     */
                    if  ( ((*this_vat).oil_tmp_f <= ((*this_vat).req_oil_tmp_setpt_f-4)) 
                              || ((*this_vat).heat_off_clk_10hz >= CLEAN_OUT_OFF_PULSE_10THS) )
                         {
                         /*  Normal "Off Pulse Complete": transition to On pulse...  */
                         (*this_vat).heat_ctrl_state = CLEAN_OUT_ON_PULSE;
                         }
                    }
                    
               /* ----- O F F :   S t a y i n g   o r   L e a v i n g ? ----- */
               if ( (*this_vat).heat_ctrl_state != CLEAN_OUT_OFF_PULSE )
                    {
                    /*  Going to a different heat_ctrl_state --  */
                    /*  make sure we reset the substate to 0...  */
                    (*this_vat).heat_ctrl_substate = 0;
                    }                    
               else {
                    /*  Else looks like we'll be staying here in "OFF PULSE" state...  */
                    /*  -- keep requesting the heat off here. */
                    want_heat_outp_off( this_vat );
                    }


               break;
     
          default:
               /*  Invalid???  Reset to "init" state...  */
               (*this_vat).heat_ctrl_state = 0;

          }   /*  end of switch  */



     }   /*  end of do_clean_out_heat_ctrl()  */



/*-----------------------------------------------------------------------------
*  d o _ k e e p _ h e a t _ t o t a l l y _ o f f _ h e a t _ c t r l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) to keep the heat output OFF.  
*
*  This routine will request the "heat system" to be disabled (ie req to 
*  turn gas pilot off), and will keep the main heat output OFF while here.
*
*-----------------------------------------------------------------------------*/

void do_keep_heat_totally_off_heat_ctrl( vat_data_type *this_vat )

     {
     //  Init?  Did we just switch to "override" heat control
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          //  Dummy states...
          (*this_vat).heat_ctrl_state = 1;
          (*this_vat).heat_ctrl_substate = 0;
          }

     //  While we're in OVERRIDE mode, we'd like to keep the pilot flame
     //  and entire heat system OFF -- regardless of what the cook or
     //  melt mode application might be requesting right now...
     (*this_vat).req_heat_system_enable = FALSE;

     //  Zero-out the "PC Control" stuff -- so data logging value shows "0"...
     (*this_vat).hc_rate_of_rise_adj_active = FALSE;
     (*this_vat).hc_working_tmp_f = 0;

     //  Nothing else to do here -- just keep the heat output off.
     want_heat_outp_off( this_vat );


     }
     
     

/*---------------------------------------------------------------------------------------
*  d o _ k e e p _ m a i n _ h e a t _ o f f _ b u t _ e n a b l e d _ h e a t _ c t r l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) to keep the heat output OFF.  
*
*  This routine will keep the "heat system" ENABLED (ie req to keep gas pilot on),
*  but will keep the main heat output OFF while here.
*
*--------------------------------------------------------------------------------------*/

void do_keep_main_heat_off_but_enabled_heat_ctrl( vat_data_type *this_vat )
     {
     //  Init?  Did we just switch to "override" heat control
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          //  Dummy states...
          (*this_vat).heat_ctrl_state = 1;
          (*this_vat).heat_ctrl_substate = 0;
          }

     //  On Gas fryers, keep the fan and pilot flame on     
     (*this_vat).req_heat_system_enable = TRUE;

     //  Zero-out the "PC Control" stuff -- so data logging value shows "0"...
     (*this_vat).hc_rate_of_rise_adj_active = FALSE;
     (*this_vat).hc_working_tmp_f = 0;

     //  Nothing else to do here -- just keep the main heat output off.
     want_heat_outp_off( this_vat );

     }
     

#if 0		// >>> NOT USED BY MOV -- CAN DELETE
/*---------------------------------------------------------------------------------------
*  d o _ v e r y _ l o w _ m a i n _ h e a t _ e n a b l e d _ h e a t _ c t r l
*
*  This routine takes care of controlling the heat output (ie the bit in
*  the oc_outp_ctrl_data byte) so as to keep the main heat on at a very low rate.
*
*  This heating is performed while refilling the vat after filtering, before we 
*  even detect that the oil has reached the main temperature probe.  
*
*  This routine will keep the "heat system" ENABLED (ie req to keep gas pilot on),
*  but will keep the main heat output OFF while here.
*
*--------------------------------------------------------------------------------------*/

void do_very_low_main_heat_enabled_heat_ctrl( vat_data_type *this_vat )
     {
     //  Init?  Did we just switch to "override" heat control
     if ( (*this_vat).heat_ctrl_state == 0 )
          {
          //  Dummy states...
          (*this_vat).heat_ctrl_state = 1;
          (*this_vat).heat_ctrl_substate = 0;
          }

     //  On Gas fryers, keep the fan and pilot flame on 
     //  (on Elec, make sure the primary contactor is on)
     (*this_vat).req_heat_system_enable = TRUE;

     //  Zero-out the "PC Control" stuff -- so data logging value shows "0"...
     (*this_vat).hc_rate_of_rise_adj_active = FALSE;
     (*this_vat).hc_working_tmp_f = 0;

     //  If oil_tmp reading above some hardcoded limit (or not ready to use), 
     //  keep the heat output off...
     if ( ((*this_vat).oil_tmp_f > 300) || ((*this_vat).heat_ready_to_use == FALSE) )
          {
          want_heat_outp_off( this_vat );
          }

     //  Else if heat is currently on, turn it off when we hit pulse On-time limit
     else if ( ((*this_vat).outp_ctrl_data & fm_HEAT_ON) 
               && ((*this_vat).heat_on_clk_10hz >= (10*sys2.low_heat_on_secs)) )
          {
          want_heat_outp_off( this_vat );
          }

     //  Else if heat is currently off, turn it on when we hit pulse Off-time limit
     //  (Unless programmed On-time is == 0 -- then we never turn on)
     else if ( !((*this_vat).outp_ctrl_data & fm_HEAT_ON) 
               && ((*this_vat).heat_off_clk_10hz >= (10*sys2.low_heat_off_secs))
               && (sys2.low_heat_on_secs > 0) )
          {
          want_heat_outp_on( this_vat );
          }
     //  Otherwise, leave heat on or off -- whatever it presently is...
     //  (Eventually we will hit programmed On/Off time and toggle again)

     }
     
#endif




/*  end of file  */


