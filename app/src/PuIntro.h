/* *********************************************************************** */
/*                                                                         */
/*                           P u I n t r o . H                             */
/*                                                                         */
/*  This file supplies the Power Up Introduction routines.                 */
/* *********************************************************************** */

#ifndef PUINTRO_H
#define PUINTRO_H

//  p w r _ u p _ i n t r o _ c o d e 
//  Essentially, the current step and substep of intro mode. 
//  HOWEVER, we use code = 1 to init, codes 2..N for display steps, and CODE = 0 to indicate "no longer active".
//  The Main Loop sets code to 1 at pwr up.  We set to 0 when pwr up intro mode is complete, or abandoned
//  (ie if user holds a button in at power up to activate Mfg mode or 2nd level prog mode, etc.

extern uint8_t  pwr_up_intro_code;         //  1 = "init";  2..n = display steps;  0 = "inactive" (intro done)


/*  p w r _ u p _ i n t r o _ s y s _ i n i t _ f l a g 
 *  If the startup initialization code had to initialize the system settings, due to a bad checkvalue or
 *  a controller-type mismatch, etc, then it sets a flag so the intro code here can display a message
 *  as part of the power-up display sequence.  */

extern uint8_t  pwr_up_intro_sys_init_flag;  /*  0 ==>  No init performed  */



/*  F U N C T I O N   P R O T O T Y P E S   */

/*-----------------------------------------------------------------------------
*  d o _ p w r _ u p _ i n t r o _ u s e r _ i o
*
*  This routine provides "power-up introduction" mode.
*-----------------------------------------------------------------------------*/
void do_pwr_up_intro_user_io( void );

#endif // PUINTRO_H

/*  end of file  */

