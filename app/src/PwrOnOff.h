/* *********************************************************************** */
/*                                                                         */
/*                          P w r O n O f f . h                            */
/*                                                                         */
/*  This file supplies the routines that take care of the controller still */
/*  being powered even when the power switch is in the OFF position, etc.  */
/* *********************************************************************** */

#ifndef PWRONOFF_H
#define PWRONOFF_H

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


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */
//  F u n c t i o n   P r o t o t y p e s
void determine_pwr_on_or_off( vat_data_type *this_side );
void pu_init0_pwr_on_off_mode_ctrl( void );

#endif //PWRONOFF_H

/*  end of file  */