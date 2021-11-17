/* *************************************************************************/
/*                                                                         */
/*                             M i s c . H                                 */
/*                                                                         */
/*  This file supplies miscellaneous variables and routines which may be   */
/*  shared among various operating modes, etc.                             */
/* *********************************************************************** */

//#define  FILE_Misc_H
#ifndef MISC_H
#define MISC_H


/* ==============================  V A R I A B L E   D E C L A R A T I O N S  ============================== */


/*  t e m p o r a r y   v a r i a b l e s  --  
 *  May be used by ANY routine (except interrupts) for local execution only!   */

//extern uint8_t		temp_byte;  /*  single byte  */

//extern uint16_t 	temp_word;  /*  2-bytes -- 16-bits... unsigned */

//extern int16_t  	TempInt16;  /*  2-bytes -- 16-bits... signed   */

//extern int32_t  	TempInt32;	/*  4-bytes -- 32-bits... signed   */


//extern year_month_date_t temp_ymd;

//extern hour_min_sec_t    temp_hms;




/*  d e g _ c _ m o d e
 *  The user may select a preference for Centigrade or Fahrenheit operation via the system setting 
 *  "deg_c_pref".  However, that variable does NOT necessarily the control the actual runtime F/C mode 
 *  of operation -- this "deg_c_mode" flag does.
 *
 *  The main loop arbitrates and assigns a value to "deg_c_mode" at each pass through.  Generally, 
 *  this value *will* simply match the value of sys.deg_c_pref.  However, if a special testing mode 
 *  requests it, the main loop will override the user's preference and operate in Fahrenheit.
 * 
 *  This lets us perform factory mfg tests and diagnostics in Fahrenheit, for example,
 *  even though a customer's factory preset might be specify Centigrade operation.  */

extern uint8_t  deg_c_mode;          /*  TRUE ==> should operate in Centigrade units  */


/*  r e q _ d e g _ f _ o v e r r i d e 
 *  This variable must be actively and continually set to true by any special test or diagnostic routine
 *  that wishes to override the user's deg c/f preference and force operation in Fahrenheit mode.  
 *  (The "request" flag is cleared at the top of each pass through the main loop.)  */

extern uint8_t  req_deg_f_override;  /*  TRUE ==> some "qualified" routine is requesting   */
                                        /*  operation in deg F mode, even if that contradicts */
                                        /*  the current user's programmed preference.         */



//  l a n g u a g e _ c o d e
//  This is the active language code, set and validated each pass through the main loop based on the
//  programmed sys.language_code value and overridden to English when in any Mfg Mode.

extern uint8_t  language_code;

//  u s e _ s e c o n d _ l a n g u a g e
//  Run-time variable can be toggled to switch between primary and secondary language.
//  Always reset to FALSE on a hard power up.
extern uint8_t  use_second_language;


//  s p e a k e r _ v o l
//  Run-time selectable speaker volume, based on primary or secondary spkr vol setting

extern uint8_t  spkr_vol;

extern uint8_t  use_second_spkr_vol;




/*  t m p _ i n f o _ d i s p _ c o d e
 *  Most user-io routines let the user push or push-and-hold the temperature/information button 
 *  in order to view the current pot temperature or other real-time information, etc.
 *
 *  This general-use variable can be shared among the various user-io routines.  Typically, the 
 *  tmp_info_display_code == 0 when no tmp/info display override is active.  When the user first presses
 *  the Tmp/Info button, the local key handler should set tmp_info_display_code = 1 to initiate the display
 *  override.  While the tmp_info_display_code > 0, the special do_tmp_info_display_override() routine 
 *  should be called.  THAT routine will monitor the user's push-and-hold activity on the Tmp/Info button, etc, 
 *  and will reset the display_code to 0 when the display override should terminate.
 *
 *  Since it is the do_tmp_info_display_override() routine that actually de-activates the tmp info display, 
 *  it is possible that the tmp display could have a minimum hang time, etc, after the user releases the
 *  Tmp/Info button.  */

extern uint8_t  tmp_info_disp_code;

#define LONWORKS_WINK 99

extern uint16_t  tmp_info_disp_tmr;        /* 16 Hz countdown -- stops at 0  */

extern uint8_t  tmp_info_latched_on;      /*  TRUE: keep info display even after INFO button released  */

extern uint8_t  user_polish_confirm_timer;


//  C h e c k v a l u e   P l a c e h o l d e r :
//  This dummy value may be used as a placeholder in any checkvalue (sys record, product,
//  stats, etc.) to indicate that no real checkvalue is presently calculated for the
//  record -- that the record should be accepted as is.
//
//  This features helps reduce processor demands when receiving new settings from a 
//  PC download or network, etc.  Instead of recalculating the checkvalue with each new
//  piece of data -- when we expect many new pieces to follow in a short time -- we
//  instead install this "placeholder" value, and ask for an eeprom save after a time
//  delay (so that we also don't rewrite the eeprom with each piece of data received).
//  When the delay timer expires, we calculate a real checksum and write the record
//  to eeprom.
//
//  The various "validate checkvalue" routines know to accept this placehold as a
//  "valid" value -- to not object to it.  The various "save xx record" routines
//  know to test for this placeholder value before writing to eeprom, and to calculate
//  a "real" checkvalue, if necessary, before writing out to eeprom.

#define CHECKVALUE_PLACEHOLDER (0xABCD)      //  Did not want all 0's or all F's



// ====================  F U N C T I O N   P R O T O T Y P E S  =========================


// #pragma function=non_banked
  
// >>> NOTE: Calcd Checkvalue must be NON-BANKED due to assy language stack/return  

   
/*  G e n e r i c   " C h e c k V a l u e "   c a l c u l a t i o n   */

uint16_t calcd_checkvalue( void *start_ptr, uint16_t num_bytes );

uint16_t calcd_checkvalue2( void *start_ptr2, uint16_t num_bytes2);


/*   y = m * x + b   f o r m u l a   s u p p o r t   */

void calc_int_mx_b_parms( int_mx_b_type *mx_b_ptr );

int16_t int_mx_b_calc( int16_t input_x, int_mx_b_type *mx_b_ptr );



/*  G e n e r a l   U s e   */

int16_t degf_to_degc( int16_t tmpf );

int16_t degc_to_degf( int16_t tmpf );

int16_t ofs_degf_to_degc( int16_t ofs_f );

int16_t ofs_degc_to_degf( int16_t ofs_c );


// #pragma function=default


#endif // MISC_H

/*  end of file  */


