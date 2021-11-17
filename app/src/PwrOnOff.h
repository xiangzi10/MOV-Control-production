/* *********************************************************************** */
/*                                                                         */
/*                          P w r O n O f f . h                            */
/*                                                                         */
/*  This file supplies the routines that take care of the controller still */
/*  being powered even when the power switch is in the OFF position, etc.  */
/* *********************************************************************** */

#ifndef PWRONOFF_H
#define PWRONOFF_H


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

//  Is the fryer currently ON or OFF?
//  fm_left.fryer_on_off_mode and fm_right.fryer_on_off_mode declared in FryrMode.H 


// enum for left/right vat virtual_on_off_switch:
enum
{
	VIRTUAL_SW_OFF,
	VIRTUAL_SW_ON
};	

//  r e q _ i g n o r e _ p w r _ o n _ o f f
//  This override flag is used to momentarily ignore transitions on the power switch.  This lets us test
//  the power switch inputs just like any other digital input in test modes like Tech Mode or Mfg Mode.
//  This flag will be cleared each pass through the main loop.  The requesting routine will need to
//  continuously request the override by continuously setting this flag TRUE again.
//  (When true, the Main Loop momentarily stops calling the "determine_pwr_on_or_off()" routine,
//  so the ON or OFF state will retain its previous value even while the switch is turned on and off.
extern uint8_t req_pwr_sw_on_off_ignore;


//  s o f t _ p w r _ u p _ y n
//  This flag will be used to indicate to the p_up_init_xxx routines, etc., whether we have just
//  experienced a hard or soft power up.  
//
//  NOTE: In addition to the YN_YES and YN_NO values this flag also has a third state -- 'S' -- which
//  is only used from the time the software prepares to force a reset to the time we begin executing 
//  the normal power up code.  Normally, the flag should hold only the YN_NO or YN_YES values.
//
//  When we are about to do a soft power up (in -OFF- mode, and Soft Pwr Switch just moved to On position),
//  we will put an 'S' ('S'oft) in the soft_pwr_up_yn flag and then call the force_system_reset() routine.
//  At the start of the pwr up code, we will check the soft_pwr_up_yn flag: if we have sys.soft_psw == TRUE 
//  and soft_pwr_up_yn == 'S', then we will set soft_pwr_up_yn to YES;  Otherwise, the flag will be set to NO.
//
//  The soft_pwr_up_yn flag can be consulted by any of the pwr up routines until the "pwr_up_delay" period
//  expires.  Once the pwr_up_delay period expires we will put "NO" into the soft_pwr_up_yn flag, so that 
//  if we subsequently lose power during operation we will pwr up with a NO already in the flag (instead of
//  an 'S'), indicating that it wasn't a soft pwr switch that triggered the reset.

// >>> This variable was referenced in a temp.c file that was never incorporated in the LOV/EEx project. 
// >>> So, looks like this was being developed but never used.  >>> cjv.

// extern uint8_t soft_pwr_up_yn;        // Only valid values are YN_YES and YN_NO, and 'S' during soft restart

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */




//  F u n c t i o n   P r o t o t y p e s

void pu_init0_pwr_on_off_mode_ctrl( void );

void determine_pwr_on_or_off( vat_data_type *this_side );

#endif //PWRONOFF_H

/*  end of file  */

