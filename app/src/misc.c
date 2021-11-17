/* *********************************************************************** */
/*                                                                         */
/*                             M i s c . C                                 */
/*                                                                         */
/*  This file supplies miscellaneous variables and routines which may be   */
/*  shared among various operating modes, etc.                             */
/* *********************************************************************** */

#define  FILE_Misc_C


#include "MyDefs.h"
#include "Misc.h"

/*  E X T E R N A L   V A R I A B L E S  */



/*   V A R I A B L E   D E C L A R A T I O N S    */
uint8_t  deg_c_mode  			__attribute__((section(".battBup_noinit")));  /*  TRUE ==> should operate in Centigrade units  */

/*  TRUE ==> some "qualified" routine is requesting   */
/*  operation in deg F mode, even if that contradicts */
/*  the current user's programmed preference.         */
uint8_t  req_deg_f_override 	__attribute__((section(".battBup_noinit")));

uint8_t  language_code 			__attribute__((section(".battBup_noinit")));

uint8_t  use_second_language  __attribute__((section(".battBup_noinit")));

uint8_t  spkr_vol 			   __attribute__((section(".battBup_noinit")));
uint8_t  use_second_spkr_vol  __attribute__((section(".battBup_noinit")));

uint8_t  tmp_info_disp_code 	__attribute__((section(".battBup_noinit")));
uint16_t tmp_info_disp_tmr    __attribute__((section(".battBup_noinit")));        /* 16 Hz countdown -- stops at 0  */
uint8_t  tmp_info_latched_on  __attribute__((section(".battBup_noinit")));      /*  TRUE: keep info display even after INFO button released  */

uint8_t	user_polish_confirm_timer;


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( Misc_Code )

// #pragma function=non_banked


//-------------------------------------------------------------------------------------------------
//  c a l c d _ c h e c k v a l u e
//
//  This routine calculates the checkvalue for the data pointed to by "start_ptr", and returns
//  the calculated value to the caller.  The number of bytes to include in the calculation is
//  indicated by the "num_bytes" parameter.
//
//  NOTE: This checkvalue is NOT compatible with the old version written in HC11 assy language!
//
//-------------------------------------------------------------------------------------------------
uint16_t calcd_checkvalue( void *start_ptr, uint16_t num_bytes )
{
   //  Checkvalue is implemented as a Fletcher16 checksum.

   uint16_t  sum1 = 0x00AB;
   uint16_t  sum2 = 0x00CD;
   uint8_t   *dataPtr;
   uint16_t  count;

   dataPtr = start_ptr;
   count = num_bytes;

   while ( count > 0 )
   {
      sum1 = (sum1 + *dataPtr) % 255;
      sum2 = (sum2 + sum1) % 255;

      dataPtr++;
      count--;
   }

   return (sum2 << 8) | sum1;
}


/* ***************************************************************************
 *       
 *        Y   =   M * X  +  B     S U P P O R T   R O U T I N E S 
 *
 ***************************************************************************** */


/*-----------------------------------------------------------------------------
*  c a l c _ i n t _ m x _ b _ p a r m s
*
*  This function calculates new "m" (slope) and "b" (offset) values for
*  the int_mx_b data structure pointed to by "mx_b_ptr".
*-----------------------------------------------------------------------------*/
void calc_int_mx_b_parms( int_mx_b_type *mx_b_ptr )
{
	int32_t	TempInt32;
	int16_t	TempInt16;

	/*  Set all 4 bytes to 0's  */
	TempInt32 = 0000;
	// Put "y2-y1" in two most significant bytes of long variable, bottom 2 bytes are 0.
	TempInt32 = (mx_b_ptr->y2 - mx_b_ptr->y1)<<16;

	//  Put "x2-x1" into two-byte int variable.
	TempInt16 = mx_b_ptr->x2 - mx_b_ptr->x1;
	/*  We now have (x2-x1) in TempInt16  */


	/*  Now calculate the slope: 
	*      Top (numerator) format is format of Y's (plus 16 more fractional bits)
	*      Bottom (divisor) format is format of X's.
	*   Result will be same size as numerator (ie 32 bits), 
	*   but the number of integer bits in the result will be increased
	*   by the number of fractional bits in the divisor. 
	*  */

	mx_b_ptr->m = TempInt32 / TempInt16;


	//  We have "m" (the slope).  Now calculate "b" (the offset).
	//    b = y1 - m*x1;    (b will be same [i:f] format as y's)
	TempInt32 = mx_b_ptr->m * mx_b_ptr->x1;
	TempInt16 = TempInt32>>16;
	if ( TempInt32 & b15 ) TempInt16++;

	mx_b_ptr->b = mx_b_ptr->y1 - TempInt16;
}





/*-----------------------------------------------------------------------------
*  i n t _ m x _ b 
*
*  This fuction accepts an integer "X" value and returns a "y" value 
*  calculated from the "y=mx+b" formula pointed to by mx_b_ptr.
*
*  The [i:f] formats of the x and y values must match the formats of the
*  (X1,Y1) and (X2,Y2) values used to calculate the mx+b parameters.
*-----------------------------------------------------------------------------*/
int16_t int_mx_b_calc( int16_t input_x, int_mx_b_type *mx_b_ptr )
     {
     int32_t	TempInt32;
	  int16_t	TempInt16;

	  /*  Calculate function output "y" value for input value "x"  */
     /*    y = m*x + b   */
     TempInt32 = mx_b_ptr->m * input_x;      /*  TempInt32 = m*x  */

     /*  Extract a 16-bit m*x intermediate result (rounded).  */
     TempInt16 = TempInt32>>16;
     if ( TempInt32 & b15 ) TempInt16++;

     /*  Now add in the "b" offset: [12i:4f].  */
     TempInt16 += mx_b_ptr->b;
          
     return( TempInt16  );
       
     }                



/*-----------------------------------------------------------------------------
*  D e g F T o D e g C  (Degrees F to Degrees C)  Function
*
*  This function returns the Centigrade equivalent of the Fahrenheit value 
*  passed here.
*
*  NOTE:  This routine handles SIGNED INTEGER values.  A negative value will
*  be returned for Fahrenheit values below 32�F.
*
*-----------------------------------------------------------------------------*/
        
int16_t degf_to_degc( int16_t tmpf )
     {
     int16_t	TempInt16;

     /*  We need to keep the first fractional bit to see if we round up or  */
     /*  down.  We'll do this by shifting the integer tmp left one position */
     /*  before we perform the calculation, so we actually have a [15i:1f]  */
     /*  temperature value (word = 15 integer bits and 1 fractional bit).   */
     /*  This will then give us a [15i:1f] result.  We can then examine the */
     /*  fractional bit and decide whether or not we need to round up.      */
     TempInt16 = (tmpf-32)*2 * 5 / 9;   /*  [15i:1f] result  */


     /*  Add "1/2" to temp_word by adding a 1 to the fractional bit. */
     /*  If we already had a 1 in the fractional bit, this causes a  */
     /*  carry into the integer lsb -- integer part rounded up.  If  */
     /*  we had a '0' in the fractional bit, we now have a '1', but  */
     /*  integer part of temp_word is unaffected.                    */
     /*  Shift right once to convert back to pure integer [16i:0f].  */     
     return( (TempInt16+1) >> 1 );

     }        



/*-----------------------------------------------------------------------------
*  D e g C T o D e g F  (Degrees C to Degrees F)  Subroutine
*
*
*-----------------------------------------------------------------------------*/

/* Theory: DegF = (9/5 * DegC) + 32  */
        
int16_t degc_to_degf( int16_t tmpc )
     {
	  int16_t	TempInt16;

     /*  We need to keep the first fractional bit to see if we round up or  */
     /*  down.  We'll do this by shifting the integer tmp left one position */
     /*  before we perform the calculation, so we actually have a [15i:1f]  */
     /*  temperature value (word = 15 integer bits and 1 fractional bit).   */
     /*  This will then give us a [15i:1f] result.  We can then examine the */
     /*  fractional bit and decide whether or not we need to round up.      */

     TempInt16 = tmpc*2 * 9 / 5;   /*  [15i:1f] result  */

     /*  Add "1/2" to temp_word by adding a 1 to the fractional bit. */
     /*  If we already had a 1 in the fractional bit, this causes a  */
     /*  carry into the integer lsb -- integer part rounded up.  If  */
     /*  we had a '0' in the fractional bit, we now have a '1', but  */
     /*  integer part of temp_word is unaffected.                    */
     /*  Shift right once to convert back to pure integer [16i:0f].  */     
     return (   ( (TempInt16+1) >> 1 )   + 32    );

     }        


//-----------------------------------------------------------------------------------------------------------
//  o f s _ d e g f _ t o _ d e g c  (Offset Degrees F to Degrees C)  Function
//
//  This function returns the Centigrade equivalent of the Fahrenheit OFFSET value passed here.
//
//  This routine is for converting temperature offsets (not temperature values) from one unit to the other.
//
//-----------------------------------------------------------------------------------------------------------
        
int16_t ofs_degf_to_degc( int16_t ofs_f )
     {
 	  int16_t	TempInt16;

     //  We need to keep the first fractional bit to see if we round up or down.  We'll do this by shifting
     //  the integer tmp left one position before we perform the calculation, so we actually have a [15i:1f]
     //  ofset value (word = 15 integer bits and 1 fractional bit).  This will then give us a [15i:1f] result.
     //  We can then examine the fractional bit and decide whether or not we need to round up.
     TempInt16 = (ofs_f)*2 * 5 / 9;   /*  [15i:1f] result  */


     //  Add "1/2" to temp_word by adding a 1 to the fractional bit.  If we already had a 1 in the fractional
     //  bit, this causes a carry into the integer lsb -- integer part rounded up.  If we had a '0' in the
     //  fractional bit, we now have a '1', but integer part of temp_word is unaffected. 
     //  Shift right once to convert back to pure integer [16i:0f].
     return( (TempInt16+1) >> 1 );

     }        


//-----------------------------------------------------------------------------------------------------------
//  o f s _ d e g c _ t o _ d e g f  (Offset Degrees C to Degrees F)  Function
//
//  This function returns the Fahrenheit equivalent of the Centigrade OFFSET value passed here.
//
//  This routine is for converting temperature offsets (not temperature values) from one unit to the other.
//
//-----------------------------------------------------------------------------------------------------------
        
int16_t ofs_degc_to_degf( int16_t ofs_c )
     {
	  int16_t	TempInt16;

     //  We need to keep the first fractional bit to see if we round up or down.  We'll do this by shifting
     //  the integer tmp left one position before we perform the calculation, so we actually have a [15i:1f]
     //  ofset value (word = 15 integer bits and 1 fractional bit).  This will then give us a [15i:1f] result.
     //  We can then examine the fractional bit and decide whether or not we need to round up.
     TempInt16 = (ofs_c)*2 * 9 / 5;   /*  [15i:1f] result  */


     //  Add "1/2" to temp_word by adding a 1 to the fractional bit.  If we already had a 1 in the fractional
     //  bit, this causes a carry into the integer lsb -- integer part rounded up.  If we had a '0' in the
     //  fractional bit, we now have a '1', but integer part of temp_word is unaffected. 
     //  Shift right once to convert back to pure integer [16i:0f].
     return( (TempInt16+1) >> 1 );

     }        





/*  end of file  */


