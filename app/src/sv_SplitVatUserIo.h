/* *********************************************************************** */
/*                                                                         */
/*                  s v _ S p l i t V a t U s e r I o . H                  */
/*                                                                         */
/*                 1 2 - b u t t o n   C o n t r o l l e r                 */
/*                                                                         */
/*  This file supplies the normal operation mode user-io (cooking, etc).   */
/*  and error mode user io, which on the split vat fryer is independent    */
/*  on each side.  For example, one side of the fryer could have an error, */
/*  while the other side is doing a cook cycle.                            */
/* *********************************************************************** */

#ifndef SV_SPLITVATUSERIO_H
#define SV_SPLITVATUSERIO_H

//  F u n c t i o n   P r o t o t y p e s

void play_err_siren( void );       // Used by mfg mode

void disp_sys_err_code_and_msg( vat_data_type *this_vat );  //  Used by mfg mode

void prompt_user_to_open_manual_drain( vat_data_type *this_vat );

void prompt_user_to_close_manual_drain( vat_data_type *this_vat );

void do_filter_prompt_user_io( vat_data_type *this_vat );

void do_normal_user_io( void );

#endif // SV_SPLITVATUSERIO_H

/*  end of file  */


