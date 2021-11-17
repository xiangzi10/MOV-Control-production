/* *********************************************************************** */
/*                                                                         */
/*                         F r y r M o d e . H                             */
/*                                                                         */
/* This file supplies the defines and externs for the cook states routine. */
/* *********************************************************************** */

//#define  FILE_FryrMode_H
#ifndef FRYRMODE_H
#define FRYRMODE_H

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   D a t a S e g   ++++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = dataseg( FryrMode_NVRam )
/*  Note: only some of these variables really need to be in NonVolatile RAM...  */


//  F r y e r   S t a t u s :  
//  Split Vat fryer has two vats: left and right.
//  Full Vat fryer uses only the right_vat inputs, outputs, and data structure.
extern vat_data_type left_vat;

extern vat_data_type right_vat;

//  We have four cook timers altogether, grouped in pair.  Whether or not the
//  fryer is a split vat, the left two timers are grouped together, and the
//  right two timers are grouped together.  For the most part, this logical
//  grouping only affects operation while in "dedicated" mode, where both timers
//  in a group are assigned the same pre-selected product.
extern cook_group_type left_side;

extern cook_group_type right_side;

// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */


//  At power up, resume previous Cook or Idle?  Or back to Melt Mode?
#define WARM_RESTART_TMP_F 180     //  Same as melt exit temperature...



/*   F U N C T I O N   P R O T O T Y P E S   */

// #pragma function=banked

void pu_init2_fryer_mode_ctrl( void );

void resume_or_reset_fryer_mode( vat_data_type *this_side );

void do_fryer_mode_ctrl( vat_data_type *this_side );

void fm_keep_left_vat_disabled( void );

// #pragma function=default

#endif //FRYRMODE_H

/*  end of file  */

