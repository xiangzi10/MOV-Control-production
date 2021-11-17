/* *********************************************************************** */
/*                                                                         */
/*                            E r r o r s . H                              */
/*                                                                         */
/*  This file defines the error codes and error detection criteria, etc.   */
/* *********************************************************************** */

#ifndef ERRORS_H
#define ERRORS_H


//  This flag is set (in a timer interrupt routine) at a predetermined rate
//  to indicate that we need to update the error status variables.

extern uint8_t  need_to_check_sys_errs_1hz;



/*  E R R O R   F L A G S :    */
/*  These flags should hold the value YES_FLAG or NO_FLAG -- any other value  */
/*  invalid.   This reduces the chances of signalling an error when in fact   */
/*  that error was not really detected, but came about by noise altering the  */
/*  value of the error flag itself.                                           */

//  Global Errors -- control error, applies to both sides

// extern uint8_t  voltage_24vac_error_yn;    //  No 24VAC at start of interlock chain -- fuse blown? 

extern uint8_t  cpu_too_hot_error_yn;      //  CPU controller temperature too high -- actively 
                                        //  set YES or NO at each call to error checking...


//  R i n g   C o m m   F a i l u r e
//  The "xxx_yna" flag has Yes, No, and "Ackd" values.  When activated (YES), an E-61
//  error is signaled: COMM FAILED.  When the user acknowledges the error code,
//  the xxx_yna flag gets set to "ACKD" (acknowledged).  Xxx_yna stays at ACKD until
//  we see good (ring network) communication again, which resets xxx_yna to NO. Since the error
//  cannot activate while the flag is set to ACKD, we effectively get (and log) only a
//  single E-61 error if the ring comm fails and stays failed.  We do reset this flag
//  to "No" at each power up, so we get a reminder message each time the fryer is
//  turned on.
extern uint8_t  err_comm_failed_yna;   //  Ring comm. network failure (display) handling.



//  Side-specific errors -- fm_left.xxx, fm_right.xxx declared in FryrMode.H
//
//   fm_left.oil_tmp_sensor_error_yn;   //  pot (oil) tmp sensor failed
//
//   fm_left.oil_tmp_too_hot_error_yn;  //  pot temperature too high
//
//   fm_left.high_limit_error_yn;       //  Mechanical high limit detection
//
//   fm_left.drain_open_error_yn;       //  Drain switch is open when it shouldn't be...
//
//   fm_left.pwr_sw_abnormal_error_yn;  //  Power switch interlock inputs not functioning correctly
                                                                            
//  These flags are used to force user actions or acknowledgement (after an error) 
//  before the controller will resume normal operation or heating, etc.  These flags
//  get set when various errors are detected (drain is open, ignition error, etc.), and
//  are cleared when the user responds to the prompt -- usually by pressing a key, etc.

//   fm_left.need_pot_filled_confirm_yn;     //  After drain open error, we stay locked out until
                                             //  the user specifically confirms the pot is filled.

//  (similar variables declared for fm_right...)




/*  s y s _ e r r _ r e q u i r e s _ h e a t _ s h u t d o w n
 *
 *  For "serious" system errors, we need to shutdown the heaters and discontinue normal operation.
 *  For "warning" level errors, however, we can leave the burners on, continue heating, etc.
 *  This variable is set TRUE or FALSE based on the status of the "system_error_code" above.
 *  When TRUE, the heat systems should be shutdown.  Otherwise, they may continue normal operation. 
 *
 *  This variable is managed by the "check_for_system_errors" routine.  */

//  fm_left.sys_err_requires_heat_shutdown, fm_right.sys_err_requires_heat_shutdown in FryrMode.H




/*  E r r o r   C o d e   D e f i n i t i o n s
 *  These defines indicate the current error, if any, using the Henny Penny standard error code list.
 *
 *  N O T E: the values of the e-codes here DO NOT indicate the way the errors are prioritized!
 *  When multiple simultaneous errors are reported, the error which is reported first is based on the
 *  "if-else-if" analysis of current errors in the "check_for_system_errors" routine.  */

/*  S i g n i f i c a n t   E r r o r s  -- generally cause heat to be shut down, etc.  */

#define  E47_A_TO_D_FAILURE             47   //  Can't read a-to-d

#define  E48_INPUTS_FAILURE             48   //  Can't read shift registers (buttons, opto's)

#define  E4_CPU_TOO_HOT                  4

#define  E10_MECH_HIGH_LIMIT            10

#define  E6_OIL_TMP_SENSOR_FAILED        6
#define     E6A_OPEN                    'A'
#define     E6B_SHORTED                 'B'
  
#define  E5_OIL_TMP_TOO_HOT              5

#define  E15_DRAIN_OPEN_ERR             15

                                             //  Filter, JIB, or Bulk pump on with valve stuck closed?
#define  E83_PRESSURE_TOO_HIGH          83   //  E83 = Oil Manifold pressure too high
                                             
#define     E83_RTI_JIB_FILL_USER        6   //  Dummy values for "filter user". 
#define     E83_RTI_GENERAL_USER         7   //   user 1 = ctrl 1; user 2 = ctrl 2; etc.

#define     E83J_RTI_JIB_FILL           'J'  //  Letter A..E = ctrl 1..5.  J = JIB FILL  R = RTI 
#define     E83R_RTI_GENERAL            'R'  //  Data = PSI reading

#define  E31_ELEMENTS_ARE_UP            31   //  ELEC ONLY: Elements not in fully down position and fryer is on


//  NOTE: E-20 subcodes (E-20 B, E-20 D) are designed to match OFG-320 subcodes.
//  (Currently we don't have an E-20C since we can't monitor the PV signal)
#define  E20_GAS_CTRL_FAILURE           20   //  GAS ONLY:  
#define     E20A_FAN_SW_STUCK_CLOSED    'A'  //  E-20A Fan sw stuck closed while fan still off
#define     E20B_FAN_FAILURE            'B'  //  E-20B No Fan Pressure: bad fan or pressure switch
#define     E20D_IGNITION_FAILURE       'D'  //  E-20D Did not ignite in the allotted time

#define  E22_HEAT_FAILURE               22   //  Heat does not appear to be working
                                             //  Pwr cord unplugged?  Main gas valve not working?

//#define  E82_ROTARY_VALVE_FAILED        82   //  Rotary valve failed, unuseable

//#define  E93_PWR_SUPPLY_FAILED          93   //  Pwr Supply has failed:
//#define     E93A_24VDC_FAILED           'A'  //  E-93A: 24 VDC supply on AIF board tripped out


// Check for missing vacuum sensor jumper wire 
#define  E70_WIRING_ERR                 70

#define     E70C_DRAIN_JUMPER           'C'  //  E-70C



//  W a r n i n g   l e v e l   e r r o r s  -- don't force shutdown...

#define  E21_SLOW_RECOVERY             21    //  Timed heat-up 250-300�F took longer than allowed

#define  E41_DATA_LOSS                 41 

//  E-41S ==> sys record.  E-41P ==> product record.
#define     E41S_SYS_DATA             'S'    //  Sys info is E-41S
#define     E41P_PROD_DATA            'P'    //  "Data" byte gives prod index 0..N
#define LOST_MULTIPLE_PRODUCTS 0xFF

#define  E46_EEPROM_ERROR       			46
#define		E46C_MEMORY_CARD_ERROR		'C'	// Micro-SD card missing or non-responsive
#define		E46W_WRITE_FAILED				'W'	// Attempt to write to uSD card failed


#define  E61_COMM_FAILED               61    //  Ring communications failed (between controls).
                                             //  3 bad or timed out messages.

#define  E0_NO_ERROR                    0


#define  MAX_E_CODE  99


/*  P-codes are Prompts associated with error handling.  P-codes are not recorded to the error log
 *  or counted in the error_cnt because they are always associated with some Error code which WILL be logged.
 *  For example, P201 is the prompt to the user to confirm that the frypot is filled before we proceed.
 *  This prompt results when an E-15 "drain is open" error is generated.  We don't log the P201 because
 *  we *do* already log the E-15 error.  */
#define  MIN_P_CODE  201
#define  MAX_P_CODE  255

  
#define  P202_RECOVERY_FAULT_REMINDER   202  //  After drain observed open, we continue lockout after closed


//#define  P203_PRESS_XXX_TO_RETRY      203    /*  After we have an ignition error and the user acknowledges it,  */
//                                             /*  we require the user to specifically press the TIMER button     */
//                                             /*  before we will try to reignite again.                          */ 


/*   F U N C T I O N   P R O T O T Y P E S   */

// #pragma function=banked


//---------------------------------------------------------------------------------------
//  e r r _ c o d e _ t e x t 8
//
//  This routine returns a pointer to an 8-character text string (with NUL in 9th char)
//  that briefly describes the nature of the error code passed here.
//---------------------------------------------------------------------------------------
const char *err_code_text8( uint8_t sys_err_code );


/*--------------------------------------------------------------------------------------------------------------
 *  p _ u p _ i n i t 0 _ e r r _ c h e c k i n g _ s y s 
 *
 *  This routine takes care of initializing the error monitoring system and all related variables.  
 *-------------------------------------------------------------------------------------------------------------- */
void pu_init0_err_checking_sys( void );


//---------------------------------------------------------------------------------------
//  t o t _ r e s e t _ e r r _ c h e c k i n g _ s y s
//
//  This routine resets all error monitoring variables for both vats, plus resets
//  all "latched" errors, etc., like the recovery faults, etc.  This routine should
//  be called when we do an initialize operation, to completely reset all error stuff.
//---------------------------------------------------------------------------------------
void tot_reset_err_checking_sys( void );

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

void ack_sys_err_code( vat_data_type *this_vat );


//---------------------------------------------------------------------------------------
//  c h e c k _ f o r _ s y s _ e r r s _ 1 h z
//
//  This routine takes care of updating the error monitoring system related variables,
//  including updating the individual error flags as well as assigning the highest
//  priority error to the "sys_err_code" variable.
//
//  This routine is typically called from the Main Loop 1 times per second.
//---------------------------------------------------------------------------------------
void check_for_sys_errs_1hz( vat_data_type *this_side );


//---------------------------------------------------------------------------------------
//  d i s a b l e _ l e f t _ s i d e _ s y s _ e r r s
//
//  When operating in Full Vat mode, this routine is called to keep all the
//  left-side errors disabled.
//
//---------------------------------------------------------------------------------------
void disable_left_side_sys_errs( void );



// #pragma function=default


#endif // ERRORS_H

/*  end of file  */


