// Display_public.h
//

#ifndef DISPLAY_PUBLIC_H
#define DISPLAY_PUBLIC_H

/* ------------------- D I S P L A Y   V A R I A B L E S -------------------- */


/*  D e c i m a l   P o i n t s   a n d   C o l o n s :

*  Decimal points and colons are handled separately from the ascii display 
*  characters.  The standard definitions below will accomodate control of 
*  decimal points in display groups up to 16-digits.

- */

// (moved from display.h)

// Bit definitions for dec_pts variable in Display struct.

#define  DIG0_DEC_PT  0x8000  /*  Decimal point bits for digits 0..15, left to right  */
#define  DIG1_DEC_PT  0x4000
#define  DIG2_DEC_PT  0x2000
#define  DIG3_DEC_PT  0x1000
#define  DIG4_DEC_PT  0x0800
#define  DIG5_DEC_PT  0x0400
#define  DIG6_DEC_PT  0x0200
#define  DIG7_DEC_PT  0x0100
#define  DIG8_DEC_PT  0x0080
#define  DIG9_DEC_PT  0x0040
#define  DIG10_DEC_PT 0x0020
#define  DIG11_DEC_PT 0x0010
#define  DIG12_DEC_PT 0x0008
#define  DIG13_DEC_PT 0x0004
#define  DIG14_DEC_PT 0x0002
#define  DIG15_DEC_PT 0x0001

#endif // DISPLAY_PUBLIC_H