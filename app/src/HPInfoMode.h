/* *********************************************************************** */
/*                                                                         */
/*                       O l d I n f o M o d e . H                         */
/*                                                                         */
/*  This file supplies miscellaneous variables and routines which may be   */
/*  shared among various operating modes, etc.                             */
/* *********************************************************************** */

// #define  FILE_HPInfoMode_H
#ifndef HPINFOMODE_H
#define HPINFOMODE_H



//  F u n c t i o n   P r o t o t y p e s

//---------------------------------------------------------------------------------------
//  s h o w _ i o _ b o a r d _ i n p u t s _ i n f o
//
//---------------------------------------------------------------------------------------
void show_io_board_inps_info( const uint8_t nav_mode,
                              const uint8_t left_side_visible,
                              const uint8_t show_gas_inps );



//---------------------------------------------------------------------------------------
//  s h o w _ e l e c t _ h e a t _ o u t p u t s _ i n f o
//
//---------------------------------------------------------------------------------------
void show_elec_heat_outps_info( const uint8_t outp_info_ctrl_code,
                                const uint8_t left_side_visible );
                    //  'A' = Automatic mode ONLY!  (no manual ctrl allowed)
                    //  'M' = Manual mode ONLY! (always manual -- no auto)
                    //  'E' = Either mode: Start in Auto -- allow Manual

//---------------------------------------------------------------------------------------
//  s h o w _ g a s _ h e a t _ o u t p u t s _ i n f o
//
//---------------------------------------------------------------------------------------
void show_gas_heat_outps_info( const uint8_t outp_info_ctrl_code,
                               const uint8_t left_side_visible );
                    //  'A' = Automatic mode ONLY!  (no manual ctrl allowed)
                    //  'M' = Manual mode ONLY! (always manual -- no auto)
                    //  'E' = Either mode: Start in Auto -- allow Manual

//---------------------------------------------------------------------------------------
//  s h o w _ e r r _ l o g _ i n f o 
//
//---------------------------------------------------------------------------------------
void show_err_log_info( void );


/*-----------------------------------------------------------------------------
 *  s h o w _ l a s t _ l o a d _ i n f o
 *
 *  User can select which "last load" item to view by pressing one of the
 *  four Timer buttons.
 *-----------------------------------------------------------------------------*/
void show_last_load_info( uint8_t ll_mode );    //  'L' = last load on left side (split vat)
                                             //  'R' = last load on right side (split vat)
                                             //  'A' = last load overall (full vat)
                                             //  '*' = allow timer buttons to select any of the four


/*-----------------------------------------------------------------------------
 *  s h o w _ a i f _ f i l t e r _ c t r l _ b d _ i n f o 
 *
 *-----------------------------------------------------------------------------*/
void show_aif_filter_ctrl_bd_info( const uint8_t nav_mode  );


//---------------------------------------------------------------------------------------
//  s h o w _ a d _ c h _ x _ i n p u t _ i n f o
//
//---------------------------------------------------------------------------------------
void show_ad_ch_x_inp_info( const uint8_t nav_mode );
               // nav mode:  UP_DOWN_NAV_MODE or LEFT_RIGHT_NAV_MODE


/*-----------------------------------------------------------------------------
 *  s h o w _ l o n w o r k s _ i n f o 
 *
 *-----------------------------------------------------------------------------*/
//uint8_t showUSBInfo( uint8_t progSubStep );
void show_lonworks_info( void );


//---------------------------------------------------------------------------------------
//  d o _ t w o _ b t n _ i n f o _ m o d e _ u s e r _ i o (  )
//
//  This routine manages "info mode" display and key handling.
//
//  NOTE: This routine operates like an *OLD* Henny Peny style routine -- use Left/Right
//  buttons to step to next category, use Up/Down to step to items in current category.
//---------------------------------------------------------------------------------------
void do_two_btn_info_mode_user_io( void );


/*-----------------------------------------------------------------------------
 *  s h o w _ m o v _ c o m _ i n f o
 *
 *-----------------------------------------------------------------------------*/
void show_mov_com_info( const uint8_t nav_mode );


#endif // HPINFOMODE_H

//  end of file 


