/* *********************************************************************** */
/*                                                                         */
/*                                P u t . C                                */
/*                                                                         */
/*  This file supplies general-use "print" routines, which receive data    */
/*  in program form (binary numbers, etc) and convert that information     */
/*  into standard ASCII display values.  The data output is "put" into     */
/*  any character array -- such as characters for display, or characters   */
/*  to be sent to another computer, or printed on a printer, etc.          */
/*                                                                         */
/* *********************************************************************** */

#define  FILE_Put_C


#include "MyDefs.h"
#include "SysParms.h"    /*  System configuration settings  */
#include "Products.h"    /*  Product record settings  */

#include "Analog.h"

#include "Misc.h"
#include "tk_TimeKeeper.h"
#include "Put.h"         /*  Print routines, data structures, etc  */





//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------
// #pragma memory=constseg(Msgs_Const)


// #pragma memory=default


//  -------------------- S o n g s --------------------------
// #pragma memory=constseg(Songs_Const)


// #pragma memory=default

 
//  --------------------- T e x t ---------------------------
// #pragma memory=constseg(Text_Const)

extern const char ainp_status_text5[][6];

// #pragma memory=default

 
//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  =========================================================================================================
 
 


/*   V A R I A B L E   D E C L A R A T I O N S    */

char  * put_ptr;
uint8_t  bta_sign_char;   //  Utility var for put_signed_xdig() routines...
uint16_t bta_uns_int_value;   //  NOTE: Unsigned! actual bin_to_ascii() for UNSIGNED numbers only
uint8_t  bta_ascii_digit[6];  //  results: digit[0]..digit[n-1] used for bin_to_ascii_ndigit.
uint8_t  bta_zbs_options;


const char hex_char[16] = { '0', '1', '2', '3', '4', '5', '6', '7', 
                            '8', '9', 'A', 'B', 'C', 'D', 'E', 'F' };


/*  f 4 _ d e c _ d i g i t s _ t e x t 2
*
*  This array of 2-digit text strings is used to convert 4 fractional bits
*  into displayable decimal digits.  Basically, these digits are the .XX
*  equivalents of 0/16, 1/16, 2/16, 3/16, ... 15/16.  The array is indexed
*  by the 4-bit value right-justified -- ie by a value of 0, 1, ... 15.
*
*  Note: these strings are just the two digits -- does not include dec pt.
*
*  EXAMPLE:  To print a [12i:4f] temp value as "123.45":
*              put_4digit( tmp_value>>4, ZBLANK_YES );
*              put_text( "." );
*              put_text( f4_dec_digits_text2[tmp_value & 0x0F] );
*  */
const char f4_dec_digits_text2[16][3] = { "00", "06", "12", "19",
                                          "25", "31", "37", "44",
                                          "50", "56", "62", "69",
                                          "75", "81", "87", "94"  };
                               





/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma function=non_banked

// #pragma codeseg( Put_Code )


/*----------------------------------------------------------------------------------------------------------------
 *  b i n _ t o _ a s c i i _ 2 d i g  (Binary to Ascii 2 Digit) Function
 *
 *  This routine converts the value (0..99) passed here via "ba_bin_value" into the equivalent 
 *  two digit ASCII value, returned in the [0] and [1] bytes of the "ba_ascii_digit" array.
 *
 *  The leading zeroes will be blanked if "ba_want_zero_blanking" flag is != FALSE.
 *---------------------------------------------------------------------------------------------------------------- */

void bin_to_ascii_2dig( void  )

     {                                                            /* Example: BinValue = 12  */
     bta_ascii_digit[0] = '0' + (bta_uns_int_value / 10);         /*   12 / 10 = 1          */
     bta_ascii_digit[1] = '0' + (bta_uns_int_value % 10);         /*   12 % 10 = 2          */
     
     if ( bta_zbs_options & ZBLANK_YES )
          {
          if (bta_ascii_digit[0] == '0')
               bta_ascii_digit[0] = ' ';
          }     
     }


/*----------------------------------------------------------------------------------------------------------------
 *  b i n _ t o _ a s c i i _ 3 d i g  (Binary to Ascii 3 Digit) Function
 *
 *  This routine converts the value (0..999) passed here via "ba_bin_value" into the equivalent 
 *  three digit ASCII value, returned in the [0]...[2] bytes of the "ba_ascii_digit" array.
 *
 *  The leading zeroes will be blanked if "ba_want_zero_blanking" flag is != FALSE.
 *---------------------------------------------------------------------------------------------------------------- */
void bin_to_ascii_3dig( void )

     {                                                           /* Example: bin_value = 123       */
     bta_ascii_digit[0] = '0' + (bta_uns_int_value/100);          /*   123 / 100 = 1               */
     bta_ascii_digit[1] = '0' + (bta_uns_int_value/10) % 10;      /*   (123/10) = 12,  12%10 = 2   */
     bta_ascii_digit[2] = '0' + (bta_uns_int_value) % 10;         /*   123 % 10 = 3                */
     
     if ( bta_zbs_options & ZBLANK_YES ) 
          {
          if ( bta_ascii_digit[0] == '0' ) 
               {
               bta_ascii_digit[0] = ' ';     
               if ( bta_ascii_digit[1] == '0' )
                    bta_ascii_digit[1] = ' ';
               }
          }     
     
     
     }


/*----------------------------------------------------------------------------------------------------------------
 *  b i n _ t o _ a s c i i _ 4 d i g  (Binary to Ascii 4 Digit) Function
 *
 *  This routine converts the value (0..9999) passed here via "ba_bin_value" into the equivalent 
 *  four digit ASCII value, returned in the [0]...[3] bytes of the "ba_ascii_digit" array.
 *
 *  The leading zeroes will be blanked if "ba_want_zero_blanking" flag is != FALSE.
 *---------------------------------------------------------------------------------------------------------------- */
void bin_to_ascii_4dig( void )
     
     {                                                            /* Example: bin_value = 1234     */
     bta_ascii_digit[0] = '0' + (bta_uns_int_value/1000);         /*   1234 / 1000 = 1             */
     bta_ascii_digit[1] = '0' + (bta_uns_int_value/100) % 10;     /*   (1234/100) = 12,  12%10 = 2 */
     bta_ascii_digit[2] = '0' + (bta_uns_int_value/10) % 10;      /*   (1234/10) = 123. 123%10 = 3 */
     bta_ascii_digit[3] = '0' + (bta_uns_int_value) % 10;         /*   1234 % 10 = 4               */
     
     if ( bta_zbs_options & ZBLANK_YES ) 
          {
          if ( bta_ascii_digit[0] == '0' )  
               {
               bta_ascii_digit[0] = ' ';     
               if ( bta_ascii_digit[1] == '0' )  
                    {
                    bta_ascii_digit[1] = ' ';     
                    if ( bta_ascii_digit[2] == '0' )
                         bta_ascii_digit[2] = ' ';
                    }
               }
          }     
     
     }
     

/*----------------------------------------------------------------------------------------------------------------
 *  b i n _ t o _ a s c i i _ 5 d i g  (Binary to Ascii 5 Digit) Function
 *
 *  This routine converts the value (0..65535) passed here via "ba_bin_value" into the equivalent 
 *  five digit ASCII value, returned in the [0]...[4] bytes of the "ba_ascii_digit" array.
 *
 *  The leading zeroes will be blanked if "ba_want_zero_blanking" flag is != FALSE.
 *---------------------------------------------------------------------------------------------------------------- */
void bin_to_ascii_5dig( void )
     
     {                                                            /* Example: bin_value = 1234     */
     bta_ascii_digit[0] = '0' + (bta_uns_int_value/10000);        /*  12345/10000 = 1                */
     bta_ascii_digit[1] = '0' + (bta_uns_int_value/1000) % 10;    /*  (12345/1000) = 12,   12%10 = 2 */
     bta_ascii_digit[2] = '0' + (bta_uns_int_value/100) % 10;     /*  (12345/100) = 123,  123%10 = 3 */
     bta_ascii_digit[3] = '0' + (bta_uns_int_value/10) % 10;      /*  (12345/10) = 1234, 1234%10 = 4 */
     bta_ascii_digit[4] = '0' + (bta_uns_int_value) % 10;         /*  12345 % 10 = 5                 */

     if ( bta_zbs_options & ZBLANK_YES ) 
          {
          if ( bta_ascii_digit[0] == '0' ) 
               {
               bta_ascii_digit[0] = ' ';     
               if ( bta_ascii_digit[1] == '0' ) 
                    {
                    bta_ascii_digit[1] = ' ';     
                    if ( bta_ascii_digit[2] == '0' ) 
                         {
                         bta_ascii_digit[2] = ' ';     
                         if ( bta_ascii_digit[3] == '0' )
                              bta_ascii_digit[3] = ' ';
                         }
                    }
               }
          }     
     
     }
     




/*-----------------------------------------------------------------------------
*  p u t _ h e x  (Put Hex) Function
*
*  This routine converts the byte value passed here (0..0xFF) into the
*  equivalent two hex digit ASCII value -- '0'..'9', 'A'..'F', etc --
*  and then copies the characters into the display variables pointed to
*  by put_ptr and advances the print pointer.
*
*-----------------------------------------------------------------------------*/
void put_hex( uint8_t bin_value )
     
     {
     /* Now copy into the actual destination characters */
     *(put_ptr+0) = hex_char[ bin_value>>4 ];
     *(put_ptr+1) = hex_char[ bin_value & 0x0F ];

     put_ptr += 2;
     
     }



/*-----------------------------------------------------------------------------
*  p u t _ 1 d i g  (Put 1 Digit) Function
*
*  This routine converts the byte value passed here (0..9) into the
*  equivalent ASCII value and then copies the character into the
*  display variable pointed to by put_ptr.
*
*-----------------------------------------------------------------------------*/
void put_1dig( uint8_t bin_value )
     
     {
     /*  Convert directly into the actual destination characters  */
     *(put_ptr+0) = '0' + bin_value;;
     put_ptr += 1;
     
     }

/*-----------------------------------------------------------------------------
*  p u t _ 2 d i g  (Put 2 Digit) Function
*
*  This routine converts the byte value passed here (0..99) into the
*  equivalent two digit ASCII value -- with optional leading zero blanking --
*  and then copies the characters into the display variables pointed to
*  by put_ptr.
*
*-----------------------------------------------------------------------------*/
void put_2dig( uint8_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Convert to displayable ascii characters, returned in ba_ascii_digit[] array.
     bta_uns_int_value = bin_value;
     bin_to_ascii_2dig();

     //  Now copy into the actual destination characters
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];

     put_ptr += 2;
     
     }

/*-----------------------------------------------------------------------------
*  p u t _ 3 d i g  (Put 3 Digit) Function
*
*  This routine converts the word value passed here (0..999) into the
*  equivalent three digit ASCII value -- with optional leading zero blanking --
*  and then copies the characters into the display variables pointed to
*  by put_ptr.
*
*-----------------------------------------------------------------------------*/
void put_3dig( uint16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Convert to displayable ascii characters, returned in ba_ascii_digit[] array. 
     bta_uns_int_value = bin_value;
     bin_to_ascii_3dig();

     //  Now copy into the actual destination characters
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];

     put_ptr += 3;
     
     }

/*-----------------------------------------------------------------------------
*  p u t _ 4 d i g  (Put 4 Digit) Function
*
*  This routine converts the word value passed here (0..9999) into the
*  equivalent four digit ASCII value -- with optional leading zero blanking --
*  and then copies the characters into the display variables pointed to
*  by put_ptr.
*
*-----------------------------------------------------------------------------*/
void put_4dig( uint16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Convert to displayable ascii characters, returned in ba_ascii_digit[] array.
     bta_uns_int_value = bin_value;
     bin_to_ascii_4dig();

     //  Now copy into the actual destination characters
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];
     *(put_ptr+3) = bta_ascii_digit[3];

     put_ptr += 4;

     }


/*-----------------------------------------------------------------------------
*  p u t _ 5 d i g  (Put 5 Digit) Function
*
*  This routine converts the word value passed here (0..65535) into the
*  equivalent four digit ASCII value -- with optional leading zero blanking --
*  and then copies the characters into the display variables pointed to
*  by put_ptr.
*
*-----------------------------------------------------------------------------*/
void put_5dig( uint16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Convert to displayable ascii characters, returned in ba_ascii_digit[] array.
     bta_uns_int_value = bin_value;
     bin_to_ascii_5dig();

     //  Now copy into the actual destination characters
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];
     *(put_ptr+3) = bta_ascii_digit[3];
     *(put_ptr+4) = bta_ascii_digit[4];

     put_ptr += 5;

     }

/*-----------------------------------------------------------------------------
*  p u t _ x d i g  (Put x Digit) Function   (Up to 5 digits total)
*
*  This routine converts the word value passed here (0..65535) into the
*  equivalent X digit ASCII value -- using the minimun number of characters
*  required to represent the number -- and then copies the characters into the
*  display variables pointed to by put_ptr.
*
*  Example: 1 = "1", 428 = "428", 65535 = "65535", etc.
*-----------------------------------------------------------------------------*/
void put_xdig( uint16_t bin_value )
     
     {
     //  With this method there won't be any leading blanks.
     //  Specify "ZBLANK_NO" to save the extra processing time of checking.
     if ( bin_value <= 9 )
          *put_ptr++ = '0' + bin_value;
     else if ( bin_value <= 99 )
          put_2dig( bin_value, ZBLANK_NO );
     else if ( bin_value <= 999 )
          put_3dig( bin_value, ZBLANK_NO );
     else if ( bin_value <= 9999 )
          put_4dig( bin_value, ZBLANK_NO );
     else put_5dig( bin_value, ZBLANK_NO );

     }

/* ********* OLD VERSION ************
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = ZBLANK_YES;

     //  Convert to displayable ascii characters, returned in ba_ascii_digit[] array.
     bta_uns_int_value = bin_value;
     bin_to_ascii_5dig();

     //  Now copy into the actual destination characters
     if ( bta_ascii_digit[0] != ' ' )     *put_ptr++ = bta_ascii_digit[0];
     if ( bta_ascii_digit[1] != ' ' )     *put_ptr++ = bta_ascii_digit[1];
     if ( bta_ascii_digit[2] != ' ' )     *put_ptr++ = bta_ascii_digit[2];
     if ( bta_ascii_digit[3] != ' ' )     *put_ptr++ = bta_ascii_digit[3];
     *put_ptr++ = bta_ascii_digit[4];

     }
  ********************************** */

//-----------------------------------------------------------------------------------------------------------
//  p u t _ s i g n e d _ 2 d i g  (Put Signed 2-Digit)  
//
//  Always occupies 2 digits.  Handles numbers -9 to 99, or -9 to +9 if "USE_PLUS_SIGN" option specified.
//
//  Negative numbers always get '-' sign: " -9", etc.
//  Positive numbers by default have no sign: " 9",  "99"
//  If "USE_PLUS_SIGN" option specified, positive numbers (incl 0) get '+': "+9"
//-----------------------------------------------------------------------------------------------------------
void put_signed_2dig( signed char bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Get the sign of the bin_value.  Calculate unsigned value for bin_to_bcd conversion.
     if ( bin_value < 0 )  
          {    //  Negative number ( < 0 )
          bta_uns_int_value = -bin_value;
          bta_sign_char = '-';
          }
     else {    //  Positive number ( >= 0 )
          bta_uns_int_value = bin_value;
          if ( bta_zbs_options & USE_PLUS_SIGN )
               bta_sign_char = '+';
          else bta_sign_char = ' ';
          }

     //  Convert unsigned int value to ascii in digits[0] and [1].
     bin_to_ascii_2dig();
     
     //  SIGN?  If we have a '+' or '-' to print, we need to put the sign char in front of
     //  the first non-blank digit.  NOTE: If all digits used, sign will overwrite 1st digit!
     if ( bta_sign_char != ' ' )
          bta_ascii_digit[0] = bta_sign_char;

     //  Now copy into the actual destination characters 
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     
     put_ptr += 2;
     
     }


//-----------------------------------------------------------------------------------------------------------
//  p u t _ s i g n e d _ 3 d i g  (Put Signed 3-Digit)  
//
//  Always occupies 3 digits.  Handles numbers -99 to 999, or -99 to +99 if "USE_PLUS_SIGN" option specified.
//
//  Negative numbers always get '-' sign: " -9", "-99", etc.
//  Positive numbers by default have no sign: "  9",  " 99",  "999".
//  If "USE_PLUS_SIGN" option specified, positive numbers (incl 0) get '+': " +9", "+99".
//-----------------------------------------------------------------------------------------------------------
void put_signed_3dig( int16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Get the sign of the bin_value.  Calculate unsigned value for bin_to_bcd conversion.
     if ( bin_value < 0 )  
          {    //  Negative number ( < 0 )
          bta_uns_int_value = -bin_value;
          bta_sign_char = '-';
          }
     else {    //  Positive number ( >= 0 )
          bta_uns_int_value = bin_value;
          if ( bta_zbs_options & USE_PLUS_SIGN )
               bta_sign_char = '+';
          else bta_sign_char = ' ';
          }

     //  Convert unsigned int value to ascii in digits[0] to [2].
     bin_to_ascii_3dig();
     
     //  SIGN?  If we have a '+' or '-' to print, we need to put the sign char in front of
     //  the first non-blank digit.  NOTE: If all digits used, sign will overwrite 1st digit!
     if ( bta_sign_char != ' ' )  {
          //  Got a '+' or '-' to print...
          if ( bta_ascii_digit[1] == ' ' )
               bta_ascii_digit[1] = bta_sign_char;
          else bta_ascii_digit[0] = bta_sign_char;
          }
     //  Now copy into the actual destination characters 
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];
     
     put_ptr += 3;
     
     }

//-----------------------------------------------------------------------------------------------------------
//  p u t _ s i g n e d _ 4 d i g  (Put Signed 4-Digit)  
//
//  Always occupies 4 digits.  Handles numbers -999 to 9999, or -999 to +999 if "USE_PLUS_SIGN" option specified.
//
//  Negative numbers always get '-' sign: "  -9", " -99", "-999", etc.
//  Positive numbers by default have no sign: "   9",  "  99",  " 999", "9999".
//  If "USE_PLUS_SIGN" option specified, positive numbers (incl 0) get '+': "  +9", " +99", "+999".
//-----------------------------------------------------------------------------------------------------------
void put_signed_4dig( int16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Get the sign of the bin_value.  Calculate unsigned value for bin_to_bcd conversion.
     if ( bin_value < 0 )  
          {    //  Negative number ( < 0 )
          bta_uns_int_value = -bin_value;
          bta_sign_char = '-';
          }
     else {    //  Positive number ( >= 0 )
          bta_uns_int_value = bin_value;
          if ( bta_zbs_options & USE_PLUS_SIGN )
               bta_sign_char = '+';
          else bta_sign_char = ' ';
          }

     //  Convert unsigned int value to ascii in digits[0] to [3].
     bin_to_ascii_4dig();
     
     //  SIGN?  If we have a '+' or '-' to print, we need to put the sign char in front of
     //  the first non-blank digit.  NOTE: If all digits used, sign will overwrite 1st digit!
     if ( bta_sign_char != ' ' )  {
          //  Got a '+' or '-' to print...
          if ( bta_ascii_digit[2] == ' ' )
               bta_ascii_digit[2] = bta_sign_char;
          else if ( bta_ascii_digit[1] == ' ' )
               bta_ascii_digit[1] = bta_sign_char;
          else bta_ascii_digit[0] = bta_sign_char;
          }
     //  Now copy into the actual destination characters 
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];
     *(put_ptr+3) = bta_ascii_digit[3];
     
     put_ptr += 4;
     
     }

//-----------------------------------------------------------------------------------------------------------
//  p u t _ s i g n e d _ 5 d i g  (Put Signed 5-Digit)  
//
//  Always occupies 5 digits.  Handles numbers -9999 to 32767, or -9999 to +9999 if "USE_PLUS_SIGN" option specified.
//
//  Negative numbers always get '-' sign: "   -9", "  -99", " -999", etc.
//  Positive numbers by default have no sign: "    9",  "   99",  "  999", " 9999", "32767".
//  If "USE_PLUS_SIGN" option specified, positive numbers (incl 0) get '+': "   +9", "  +99", " +999", "+9999".
//-----------------------------------------------------------------------------------------------------------
void put_signed_5dig( int16_t bin_value, uint8_t zbs_options )
     
     {
     //  Grab a copy of the Zero-Blanking and Sign options
     bta_zbs_options = zbs_options;

     //  Get the sign of the bin_value.  Calculate unsigned value for bin_to_bcd conversion.
     if ( bin_value < 0 )  
          {    //  Negative number ( < 0 )
          bta_uns_int_value = -bin_value;
          bta_sign_char = '-';
          }
     else {    //  Positive number ( >= 0 )
          bta_uns_int_value = bin_value;
          if ( bta_zbs_options & USE_PLUS_SIGN )
               bta_sign_char = '+';
          else bta_sign_char = ' ';
          }

     //  Convert unsigned int value to ascii in digits[0] to [4].
     bin_to_ascii_5dig();
     
     //  SIGN?  If we have a '+' or '-' to print, we need to put the sign char in front of
     //  the first non-blank digit.  NOTE: If all digits used, sign will overwrite 1st digit!
     if ( bta_sign_char != ' ' )  {
          //  Got a '+' or '-' to print...
          if ( bta_ascii_digit[3] == ' ' )
               bta_ascii_digit[3] = bta_sign_char;
          else if ( bta_ascii_digit[2] == ' ' )
               bta_ascii_digit[2] = bta_sign_char;
          else if ( bta_ascii_digit[1] == ' ' )
               bta_ascii_digit[1] = bta_sign_char;
          else bta_ascii_digit[0] = bta_sign_char;
          }
     //  Now copy into the actual destination characters 
     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = bta_ascii_digit[2];
     *(put_ptr+3) = bta_ascii_digit[3];
     *(put_ptr+4) = bta_ascii_digit[4];
     
     put_ptr += 5;
     
     }

/*-----------------------------------------------------------------------------
*  p u t _ s i g n e d _ x d i g  (Put x Digit) Function   (Up to 6 digits total)
*
*  This routine converts the word value passed here (0..65535) into the
*  equivalent X digit ASCII value -- using the minimun number of characters
*  required to represent the number -- and then copies the characters into the
*  display variables pointed to by put_ptr.
*
*  Example: 1 = "1", 428 = "428", 65535 = "65535", etc.
*-----------------------------------------------------------------------------*/
void put_signed_xdig( int16_t bin_value )
     
     {
     //  If negative, print the "-" sign now, toggle bin value to positive
     if ( bin_value < 0 )  
          {    //  Negative number ( < 0 )
          *put_ptr++ = '-';
          bin_value = -bin_value;
          }

     put_xdig( bin_value );

     }

/*---------------------------------------------------------------------------------------------------------------
 *  p u t _ 1 2 i _ x x x          (valid range -99.xx to 999.xx)  
 *
 *  This routine will convert the integer portion of the [12i:4f] value passed here into displayable digits
 *  and copy those digits into the 3 characters pointed to by the put_ptr.  On return from this routine,
 *  the put_ptr will be left pointing to the next available digit after the 3 digits of the 12i value.
 *
 *  NOTE THAT ZERO-BLANKING IS IMPLICIT...
 *--------------------------------------------------------------------------------------------------------------- */
void put_12i_xxx( int16_t int_12i_4f )       //  Passed here as a [12i:4f] format number
     {
     //  Correctly displays from -99 to +999

     //  Get just the integer bits (this is a signed shift...)
     int_12i_4f = int_12i_4f >> 4;

     //  We only have 3 digits for the display value
     //  If negative, we can only do down to "-99" -- use 2-digit routine...
     if ( int_12i_4f < 0 )
          put_signed_2dig( int_12i_4f, ZBLANK_YES );    // 3-chars: sign + 2 digits
     //  Else if positive, we can do 3-digit routine.
     else put_3dig( int_12i_4f, ZBLANK_YES );

     }     

/*---------------------------------------------------------------------------------------------------------------
 *  p u t _ 4 f _ x x  
 *
 *  This routine will convert the fractional portion of the [12i:4f] value passed here into displayable digits
 *  and copy those digits into the 2 characters pointed to by the put_ptr.  On return from this routine,
 *  the put_ptr will be left pointing to the next available digit after the 2 digits of the 4f value.
 *
 *  This routine will handle negative numbers -- converting the value passed here before displaying.
 *--------------------------------------------------------------------------------------------------------------- */
void put_4f_xx( int16_t int_12i_4f )
     {
     /*  Get absolute value...  */
     if ( int_12i_4f < 0 ) 
          int_12i_4f = -int_12i_4f;

     /*  Display f4 value using look-up table...  */
     put_text( f4_dec_digits_text2[int_12i_4f & 0x0F]  );

     }     



/*-----------------------------------------------------------------------------
*  p u t _ t i m e _ x x _ x x  (Put Time) routine
*
*  This routine displays the HH:MM or MM:SS value passed here into the
*  characters pointed to by put_ptr.
*  This routine specifically prints 5 digits: "ab:cd"
*
*-----------------------------------------------------------------------------*/

void put_time_xx_xx( uint16_t secs )

     {
     /*  Format: "xX:XX", where "x" might be a blank.  */
     bta_uns_int_value = secs / 60;
     bta_zbs_options = ZBLANK_YES;
     bin_to_ascii_2dig( );

     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];

     *(put_ptr+2) = ':';
          
     bta_uns_int_value = secs % 60;
     bta_zbs_options = ZBLANK_NO;
     bin_to_ascii_2dig( );

     *(put_ptr+3) = bta_ascii_digit[0];
     *(put_ptr+4) = bta_ascii_digit[1];

     put_ptr += 5;

     }
     

//-----------------------------------------------------------------------------------------------------------
//  p u t _ t o d _ h h _ m m _ 6 d i g   (Put Time-of-Day Hours and Minutes) routine
//
//  This routine displays the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys2.misc_options misc_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "11:34P" in the 6 bytes pointed to by put_ptr.
//  For 24-hour format, this routine displays a time value as "23:34 " in the 6 bytes pointed to by put_ptr.
//
//-----------------------------------------------------------------------------------------------------------

void put_tod_hh_mm_6dig( uint8_t hrs, uint8_t min )
{
     uint8_t temp_byte;

     if ( sys2.misc_options & misc_24HR_CLOCK )  
          {
          bta_uns_int_value = hrs;
          temp_byte = ' ';
          }
     else {
          if ( hrs < 12 )
               temp_byte = 'A';
          else {
               temp_byte = 'P';
               hrs -= 12;     //  13->1, 22->10, etc.  Note: 12PM conv to 0 here
               }
          if ( hrs == 0 )
               bta_uns_int_value = 12;
          else bta_uns_int_value = hrs;
          }          
     *(put_ptr+5) = temp_byte;

     //  Now display the hours and minutes values.  'A', 'P', or blank (24-hr mode) already handled above.
     bta_zbs_options = ZBLANK_YES;
     bin_to_ascii_2dig();

     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = ':';
     
     bta_uns_int_value = min;
     bta_zbs_options = ZBLANK_NO;
     bin_to_ascii_2dig();

     *(put_ptr+3) = bta_ascii_digit[0];
     *(put_ptr+4) = bta_ascii_digit[1];
     
     put_ptr += 6;
}
     
//-----------------------------------------------------------------------------------------------------------
//  p u t _ t o d _ h h _ m m _ s s _ 9 d i g   (Put Time-of-Day Hours Minutes Seconds) routine
//
//  This routine displays the indicated time-of-day hours and minutes in 24-hour format or 12-hour AM/PM
//  format as selected by the current sys2.misc_options misc_24HR_CLOCK flag.
//
//  NOTE: The hours value passed here must be in 24-hour mode -- i.e. '13' for 1:00 PM.
//
//  For 12-hour format, this routine displays a time value as "11:34:56P" in the 9 bytes pointed to by put_ptr.
//  For 24-hour format, this routine displays a time value as "23:34:56 " in the 9 bytes pointed to by put_ptr.
//
//-----------------------------------------------------------------------------------------------------------

void put_tod_hh_mm_ss_9dig( uint8_t hrs, uint8_t min, uint8_t sec )
{
     uint8_t temp_byte;

  	  if ( sys2.misc_options & misc_24HR_CLOCK )
          {
          bta_uns_int_value = hrs;
          temp_byte = ' ';
          }
     else {
          if ( hrs < 12 )
               temp_byte = 'A';
          else {
               temp_byte = 'P';
               hrs -= 12;     //  13->1, 22->10, etc.  Note: 12PM conv to 0 here
               }
          if ( hrs == 0 )
               bta_uns_int_value = 12;
          else bta_uns_int_value = hrs;
          }          
     *(put_ptr+8) = temp_byte;

     //  Now display the hours and minutes values.  'A', 'P', or blank (24-hr mode) already handled above.
     bta_zbs_options = ZBLANK_YES;
     bin_to_ascii_2dig();

     *(put_ptr+0) = bta_ascii_digit[0];
     *(put_ptr+1) = bta_ascii_digit[1];
     *(put_ptr+2) = ':';
     
     bta_uns_int_value = min;
     bta_zbs_options = ZBLANK_NO;
     bin_to_ascii_2dig();

     *(put_ptr+3) = bta_ascii_digit[0];
     *(put_ptr+4) = bta_ascii_digit[1];
     *(put_ptr+5) = ':';
     
     bta_uns_int_value = sec;
     bta_zbs_options = ZBLANK_NO;
     bin_to_ascii_2dig();

     *(put_ptr+6) = bta_ascii_digit[0];
     *(put_ptr+7) = bta_ascii_digit[1];
     
     put_ptr += 9;
}
     

//---------------------------------------------------------------------------------------
//  p u t _ d a t e _ x x _ x x _ x x 
//
//  This routine will put the date into the 8 characters pointed to by the put_ptr.
//  The date will be put as DD-MM-YY if the sys2.misc_options misc_DDMMYY_DATE bit is 1.
//  Otherwise, the date will be put in normal US format MM-DD-YY.
//---------------------------------------------------------------------------------------
void put_date_xx_xx_xx( uint16_t cdate )         //  compressed date format -- days since 1-1-2000
     {
	  year_month_date_t temp_ymd;

     //  First, convert the date to year, month, and date
     conv_cdate_to_ymd( cdate, &temp_ymd );

     //  MM-DD-YY or DD-MM-YY
     if ( sys2.misc_options & misc_DDMMYY_DATE )
          put_2dig( temp_ymd.date, ZBLANK_NO );
     else put_2dig( temp_ymd.month, ZBLANK_NO );

     *put_ptr++ = '-';

     if ( sys2.misc_options & misc_DDMMYY_DATE )
          put_2dig( temp_ymd.month, ZBLANK_NO );
     else put_2dig( temp_ymd.date, ZBLANK_NO );

     *put_ptr++ = '-';

     put_2dig( temp_ymd.year, ZBLANK_NO );          

     }






//-----------------------------------------------------------------------------------------------------------
//  p u t _ t m p _ o f s    (Put Temperature Offset) routine
//
//  This routine displays the temperature value -- passed here as a Fahrenheit offset value -- in the
//  currently selected temperature units (Fahrenheit or Centigrade). 
//
//  Since the data passed here is an OFFSET value -- not an actual temperature reading -- the conversion
//  from F to C is simply ofs_c = 5/9 * ofs_f.
//
//  The print data always occupies six consecutive characters leading blanks, sign, 1 to 3 digits, degee, F or C.
//-----------------------------------------------------------------------------------------------------------

void put_tmp_ofs( int16_t tmp_ofs_value )   //  tmp value always passed here in deg f!

     {
     //  If currently in CENTIGRADE mode, convert.  Since this is an OFFSET, ofs_c = 5/9 * ofs_f.
     if ( deg_c_mode ) tmp_ofs_value = ofs_degf_to_degc( tmp_ofs_value );

     //  Display the signed offset -999 to +999 (occupies 4 characters)
     put_signed_4dig( tmp_ofs_value, ZBLANK_YES+USE_PLUS_SIGN );

     //  Temperature symbol in the 5th digit, units in 6th digit
     *(put_ptr+0) = CHAR_DEGREE;
     if ( deg_c_mode )
          *(put_ptr+1) = 'C';
     else *(put_ptr+1) = 'F';

     put_ptr += 2;

     }



//-----------------------------------------------------------------------------------------------------------
//  p u t _ t m p _ v a l u e _ x x x d   (Put Temperature Value) routine   (range: -99� to 999�)
//
//  This routine displays the temperature value -- passed here as a Fahrenheit value -- in the currently
//  selected temperature units (Fahrenheit or Centigrade).  
//  
//  No check is made here for "high" or "low" values, etc.
// 
//  The print data always occupies four consecutive characters: XXX�  NO "F" or "C" is displayed
//----------------------------------------------------------------------------------------------------------

void put_tmp_value_xxxd( int16_t tmp_value )   //  tmp value always passed here in deg f!

     {
     //  If currently in CENTIGRADE mode, convert
     if ( deg_c_mode ) tmp_value = degf_to_degc( tmp_value );

     //  We only have 3 digits for the temperature value (followed by deg and units)
     //  Printable range here is "-99" to "999" (not using "+" sign for positive)
     put_signed_3dig( tmp_value, ZBLANK_YES );

     //  Temperature degrees symbol in the 4th digit
     *put_ptr++ = CHAR_DEGREE;

     }


//-----------------------------------------------------------------------------------------------------------
//  p u t _ t m p _ v a l u e    (Put Temperature Value) routine   (range: -99�X to 999�X)
//
//  This routine displays the temperature value -- passed here as a Fahrenheit value -- in the currently
//  selected temperature units (Fahrenheit or Centigrade).  
//  
//  No check is made here for "high" or "low" values, etc.
// 
//  The print data always occupies five consecutive characters: XXX�F or XXX�C.
//----------------------------------------------------------------------------------------------------------

void put_tmp_value( int16_t tmp_value )   //  tmp value always passed here in deg f!

     {
     //  If currently in CENTIGRADE mode, convert
     if ( deg_c_mode ) tmp_value = degf_to_degc( tmp_value );

     //  We only have 3 digits for the temperature value (followed by deg and units)
     //  Printable range here is "-99" to "999" (not using "+" sign for positive)
     put_signed_3dig( tmp_value, ZBLANK_YES );

     //  Temperature symbol in the 4th digit, units in 5th digit
     *(put_ptr+0) = CHAR_DEGREE;
     if ( deg_c_mode )
          *(put_ptr+1) = 'C';
     else *(put_ptr+1) = 'F';

     put_ptr += 2;

     }


/*-----------------------------------------------------------------------------------------------------------
 *  p u t _ t m p _ v a l u e _ e x t   (Put Temperature Value EXTERNAL) routine
 *
 *  This routine is just like the normal "put_tmp_value" routine except that it replaces the normal
 *  CHAR_DEGREE symbol -- which only works on our controller display -- with an acceptable substitute
 *  for data that is communicated externally, to a PC or printer, etc.
 *
 *  The print data always occupies five consecutive characters.
 *---------------------------------------------------------------------------------------------------------*/

void put_tmp_value_ext( int16_t tmp_value )   /*  tmp value always passed here in deg f!  */

     {
     //  First, call the normal "put_tmp_value" routine
     put_tmp_value( tmp_value );
     
     //  Now back up and replace the CHAR_DEGREE value with the CHAR_DEGREE_EXT (external degree character)
     *(put_ptr-2) = CHAR_DEGREE_EXT;
     
     }



/*-----------------------------------------------------------------------------
*  p u t _ t m p _ r e a d i n g   (Put Temperature Reading) routine
*
*  This routine displays the temperature value (passed here as a Fahrenheit 
*  value) in the currently selected temperature units (Fahrenheit or Centigrade).
*  The status value passed with this routine is used to determine whether the
*  value is invalid (sensor failure), or valid but high or low, or valid and
*  displayable.
*
*  The print data always occupies five consecutive characters.
*-----------------------------------------------------------------------------*/

void put_tmp_reading( int16_t tmp_value_degf, uint8_t ainp_status )

     {
     //  If the analog input status indicates a normal, displayable value, then go ahead and display it.
     //  Otherwise, display message to indicate "hi", "lo", "open", "shrtd", etc  
     if ( ainp_status == AINP_NORMAL )
          put_tmp_value( tmp_value_degf );

     else {
          /*  Else display the 5-character status code ("OPEN", "SHRTD", etc)  */
          memcpy( put_ptr, &ainp_status_text5[ainp_status][0], 5 );
          put_ptr += 5;
          }

     }


/*-----------------------------------------------------------------------------------------------------------
 *  p u t _ t m p _ r e a d i n g _ e x t  (Put Temperature Reading EXTERNAL) routine
 *
 *  This routine is just like the normal "put_tmp_reading" routine except that it replaces the normal
 *  CHAR_DEGREE symbol -- which only works on our controller display -- with an acceptable substitute
 *  for data that is communicated externally, to a PC or printer, etc.
 *
 *  The print data always occupies five consecutive characters.
 *---------------------------------------------------------------------------------------------------------*/

void put_tmp_reading_ext( int16_t tmp_value_degf, uint8_t ainp_status )

     {
     //  If the analog input status indicates a normal, displayable value, then go ahead and print it
     //  using the degree symbol suitable for communication to a printer or PC.  
     if ( ainp_status == AINP_NORMAL )
          put_tmp_value_ext( tmp_value_degf );

     //  Otherwise, display message to indicate "hi", "lo", etc 
     else {
          /*  Else display the 5-character status code ("OPEN", "SHRTD", etc)  */
          memcpy( put_ptr, &ainp_status_text5[ainp_status][0], 5 );
          put_ptr += 5;
          }

     }



/*-----------------------------------------------------------------------------
*  p u t _ f i l l _ c h a r     (Put Fill Character)  Function
*
*  This routine puts the indicated "fill character" into N consecutive bytes
*  of the destination specified by "put_ptr", then advances put_ptr to the 
*  next byte after the last byte filled.
*
*  Example:    put_ptr = &main_disp[0];
*              put_fill_char( '8', 10 );
*
*  This example sets the destination pointer to the start of the main display
*  and then fills the first 10 characters with 8's.  The destination "put_ptr"
*  is then left pointing to main_disp[10] -- the 11'th character in main_disp.
*-----------------------------------------------------------------------------*/

void put_fill_char( char fill_char, uint16_t n )

     {
     /*  Call the standard library routine to perform the fill  */
     memset( put_ptr, fill_char, n );
     
     /*  Now advance our destination pointer  */
     put_ptr += n;
     
     }



/*-----------------------------------------------------------------------------
*  p u t _ t e x t    (Put Text)  Function
*
*  This routine simply "prints" the requested text, beginning at the digit
*  pointed to by dest_ptr, until the null-terminator character is found
*  (which is NOT copied to the destination characters).
*
*-----------------------------------------------------------------------------*/

void put_text( const char *text_ptr )
{
	while ( *text_ptr != 0 )
	{
		*put_ptr++ = *text_ptr++;
	}
}


/*-----------------------------------------------------------------------------
*  r i g h t _ j u s t i f y _ t e x t    Function
*
*  This function accepts a pointer to the start of a text field, and a field
*  width (number of characters).  This routine will check the number of 
*  trailing blanks (at the right end of the field), shift the contents to
*  to the right appropriately, and fill blanks in at the left.  The desired
*  text must already be in the field -- this routine simply moves it.
*
*
*  S A M P L E   C O D E :
*    put_ptr = main_disp.digit[0];
*    put_text( left_product_name );
*
*    put_ptr = main_disp.digit[8];
*    put_text( right_product_name );
*
*         - - - - - - - -.- - - - - - - -
*         F I S H         F R I E S
*         - - - - - - - -.- - - - - - - -
*
*    right_justify_text( &main_disp.digit[8], 8 );
*
*         - - - - - - - -.- - - - - - - -
*         F I S H               F R I E S
*         - - - - - - - -.- - - - - - - -
*
*
*-----------------------------------------------------------------------------*/

static uint8_t i;
static char *ptr;

void right_justify_text( char *field_ptr, uint8_t field_width )

     {

     /*  "i" will accumulate the number of trailing blanks  */
     i = 0;
     /*  Start the pointer at the last character in the field  */
     ptr = field_ptr + field_width - 1;

     /*  How many trailing blanks?  */
     while ( (*ptr == ' ') && (i < field_width) )
          {
          /*  If current character is blank, increment    */
          /*  the counter, then back up to previous char. */
          i++;
          ptr--;
          }

     /*  At this point, "i" = number of trailing blanks, "ptr" on last non-blank char. */
     /*  (Note: If no trailing blanks, or entire field blank, nothing more to do...)   */
     if ( (i > 0) && (i < field_width) )   
          {
          /*  From end of text to beginning, move chars "i" spaces to the right  */
          while ( ptr >= field_ptr )
               {
               *(ptr+i) = *ptr;
               ptr--;
               }
          /*  Now fill in "i" blanks at the beginning of the field  */
          ptr = field_ptr;
          do   {
               *(ptr++) = ' ';
               i--;
               } while ( i > 0 );
   
          }



     }



/*-----------------------------------------------------------------------------
*  c e n t e r _ j u s t i f y _ t e x t    Function
*
*  This function accepts a pointer to the start of a text field, and a field
*  width (number of characters).  This routine will check the number of 
*  trailing blanks (at the right end of the field), shift the contents to
*  to the right half that amount, and fill blanks in at the left.  The desired
*  text must already be in the field -- this routine simply moves it.
*
*
*  S A M P L E   C O D E :
*    put_ptr = main_disp.digit[0];
*    put_text( left_product_name );
*
*    put_ptr = main_disp.digit[8];
*    put_text( right_product_name );
*
*         - - - - - - - -      - - - - - - - -
*         F I S H              F R I E S
*         - - - - - - - -      - - - - - - - -
*
*    center_justify_text( &main_disp.digit[0], 8 );
*    center_justify_text( &main_disp.digit[8], 8 );
*
*         - - - - - - - -      - - - - - - - -
*             F I S H            F R I E S
*         - - - - - - - -      - - - - - - - -
*
*
*-----------------------------------------------------------------------------*/

void center_justify_text( char *field_ptr, uint8_t field_width )

     {

     //  "i" will accumulate the number of trailing blanks
     i = 0;
     //  Start the pointer at the last character in the field
     ptr = field_ptr + field_width - 1;

     //  How many trailing blanks?
     while ( (*ptr == ' ') && (i < field_width) )
          {
          //  If current character is blank, increment
          //  the counter, then back up to previous char.
          i++;
          ptr--;
          }

     //  At this point, "i" = number of trailing blanks, "ptr" on last non-blank char.
     //  (Note: If < 2 trailing blanks, or entire field blank, nothing more to do...)
     if ( (i >= 2) && (i < field_width) )   
          {
          //  We want to divide i by 2 (truncate) and shift the characters this amount.
          //  That way we add half the blanks to the left, and retain half the blanks to the right.
          //  If 4 blank spaces, we'll move 2 spaces to the right:  "xxxx...."  ==>  "..xxxx.."
          //  If 3 blank spaces, we'll move 1 spaces to the right:  "xxxxx..."  ==>  ".xxxxx.."
          i = i >> 1;

          //  From end of text to beginning, move chars "i" spaces to the right
          while ( ptr >= field_ptr )
               {
               *(ptr+i) = *ptr;
               ptr--;
               }
          //  Now fill in "i" blanks at the beginning of the field
          ptr = field_ptr;
          do   {
               *(ptr++) = ' ';
               i--;
               } while ( i > 0 );
   
          }



     }



//  p u t _ x d i g 3 2 ( )           (32-bit unsigned)
//  Writes up to 10 digits at the put_ptr.
void put_xdig32( uint32_t uintNumber )
{
   // Biggest "printed" signed 32-bit number result is  "4294967295" -- 10 chars total
   #define NUM_TEXT_CHARS 10
   #define MAX_TEXT_INDEX (NUM_TEXT_CHARS-1)

   char     tempText[NUM_TEXT_CHARS];
   uint8_t  i;

   //  We construct number from the RIGHT to LEFT -- Least Significant Digit first -- so we can
   //  bail out once our "left side remaining" is 0.  For example, for number 123 we quit after
   //  three loops.  Most of our numbers will probably be only 1 to 4 digits ==> 1 to 4 loops.

   i = MAX_TEXT_INDEX;  //  Start right justified in last slot of the text array

   do
   {
      /*
      // ....................................................
      //  >>> stdlib.h "ldiv()" function = Mod & div in one.
      ldiv_t x;
      x = ldiv( uintNumber, 10 );       //  12345 ldiv 10 ==> quot 1234, rem 5

      tempText[i--] = '0' + x.rem;     //  text[i] = least sig digit: 12345 --> '5'
      uintNumber = x.quot;              //  decimal shift: 12345 --> 1234
      */

      // ....................................................
      //  >>> Orig Code
      tempText[i--] = '0' + (uintNumber % 10);   //  text[i] = least sig digit: 12345 --> '5'
      uintNumber = uintNumber / 10;              //  decimal shift: 12345 --> 1234
      // ....................................................

   } while ( uintNumber > 0 );

   i++;  //  bump 'i' back to start of number


   //  text[i] is start of number (i = 0..9).  10-i = num of chars in final result.
   memcpy( put_ptr, &tempText[i], NUM_TEXT_CHARS-i );
   put_ptr += NUM_TEXT_CHARS-i;

   #undef NUM_TEXT_CHARS
   #undef MAX_TEXT_INDEX
}


/*  end of file  */


