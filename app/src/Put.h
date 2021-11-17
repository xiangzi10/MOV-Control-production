// **********************************************************************************************************
//
//                                 P u t . H
//
//  This file contains the type definitions, constants, function prototypes, etc, for "print" operations,
//  which basically print data into character strings, which may correspond to display data variables, 
//  communications data buffers, etc.
//
// **********************************************************************************************************

// #define  FILE_Put_H

#ifndef PUT_H
#define PUT_H

//  p u t _ p t r
//  All "put_xxx" routines use the "put_ptr" as a destination pointer, and automatically update the pointer
//  so upon return the pointer is set to the character immediately following the last characters just 
//  "printed" by the routine.  Note that the "put" operation can be performed into ANY character array -- 
//  could be used for display info, external communications info, EEPROM event logs, etc.

//  This pointer indicates destination of the "put" data.
//  It is automatically advanced by each print routine.
extern char  * put_ptr;


//  b i n - t o - a s c i i   c o n v e r s i o n 
//  For efficiency, Bin-To-ASCII routines work directly with the following ascii_digits.  
//  Callers to "bin_to_ascii_xdig()" routines should retrieve the conversion results directly from this array.
//  In general, the first digit is in bta_ascii_digit[0]; the second in bta_ascii_digit[1]; etc.

// extern uint8_t  bta_sign_char;   //  Utility var for put_signed_xdig() routines...

//  input to the bin_to_ascii_ndigit() routine
extern uint16_t  bta_uns_int_value;   //  NOTE: Unsigned! actual bin_to_ascii() for UNSIGNED numbers only

//  output results from the bin_to_ascii_ndigit() routine
//  Note: we can accomodate up to 5 digits.
//  Extra digit at end allows insertion of a decimal point by the "fixed point" display routines.
extern uint8_t  bta_ascii_digit[6];  //  results: digit[0]..digit[n-1] used for bin_to_ascii_ndigit.

//  Z e r o - B l a n k i n g   a n d   S i g n   O p t i o n s
//  Option bit flags used by the bin_to_ascii_ndig() routines are the same used by the "put_ndig()" routines.
extern uint8_t  bta_zbs_options;

#define  ZBLANK_YES  0x80          //  Zero-blanking allowed on all characters up to final digit
#define  ZBLANK_NO   0x00          //  No zero-blanking allowed

//  S i g n e d   O p t i o n s :
//  When working with signed values, negative values will ALWAYS print with a '-'.
//  Positive values default to having NO sign, but the "USE_PLUS_FOR_POS" option bit instructs the
//  routines to put a '+' sign for positive numbers (including 0).
#define  USE_PLUS_SIGN  0x40       //  For SIGNED functions only: use '+' for positive nums (else ' ')


extern const char hex_char[16];
extern const char f4_dec_digits_text2[16][3];


//  F u n c t i o n   P r o t o t y p e s

// #pragma function=non_banked


void bin_to_ascii_2dig( void );
void bin_to_ascii_3dig( void );
void bin_to_ascii_4dig( void );
void bin_to_ascii_5dig( void );

void put_hex( uint8_t bin_value );

void put_1dig( uint8_t bin_value );
void put_2dig( uint8_t bin_value, uint8_t zbs_options );
void put_3dig( uint16_t bin_value, uint8_t zbs_options );
void put_4dig( uint16_t bin_value, uint8_t zbs_options );
void put_5dig( uint16_t bin_value, uint8_t zbs_options );
void put_xdig( uint16_t bin_value );

void put_signed_2dig( signed char bin_value, uint8_t zbs_options );
void put_signed_3dig( int16_t bin_value, uint8_t zbs_options );
void put_signed_4dig( int16_t bin_value, uint8_t zbs_options );
void put_signed_5dig( int16_t bin_value, uint8_t zbs_options );
void put_signed_xdig( int16_t bin_value );


void put_12i_xxx( int16_t int_12i_4f );

void put_4f_xx( int16_t int_12i_4f );


void put_time_xx_xx( uint16_t secs );

void put_tod_hh_mm_6dig( uint8_t hrs, uint8_t min );
void put_tod_hh_mm_ss_9dig( uint8_t hrs, uint8_t min, uint8_t sec );

void put_date_xx_xx_xx( uint16_t cdate );

void put_lj_tmp_ofs( int16_t tmp_ofs_value_degf );

void put_tmp_ofs( int16_t tmp_ofs_value_degf );

void put_tmp_value_xxxd( int16_t tmp_value );

void put_tmp_value( int16_t tmp_value_degf );

void put_tmp_value_ext( int16_t tmp_value_degf );

void put_tmp_reading( int16_t tmp_value_degf, uint8_t ainp_status );

void put_tmp_reading_ext( int16_t tmp_value_degf, uint8_t ainp_status );

void put_fill_char( char fill_char, uint16_t n );

void put_text( const char *text_ptr );

void right_justify_text( char *field_ptr, uint8_t field_width );

void center_justify_text( char *field_ptr, uint8_t field_width );

void put_xdig32( uint32_t uintNumber );

// #pragma function=default

#endif // PUT_H

/*  end of file  */


