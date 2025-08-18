
// ***********************************************************************
//
//                          P r o d P r o g . h
//
//  This file supplies the Product Programming routines.
// ***********************************************************************

#ifndef PRODPROG_H_
#define PRODPROG_H_

#include <stdint.h>

//  F u n c t i o n   P r o t o t y p e s

void do_prod_prog_user_io( void );
void save_prog_prod( void );
void sort_alarms_del_zeroed_alarms( void );

/* TT code */
void remote_assign_btn_step( uint8_t prod_idx, uint8_t btn_num );

#endif // PRODPROG_H_

/*  end of file  */