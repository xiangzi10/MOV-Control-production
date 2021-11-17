/* *********************************************************************** */
/*                                                                         */
/*                         D D r v r . C                         				*/
/*                                                                         */
/*  This file supplies the display driver updating routines.  These        */
/*  routines convert the high level display information (ASCII codes and   */
/*  Attribute values, etc) into actual segment and led information.        */
/*                                                                         */
/* *********************************************************************** */


#define  FILE_DDrvr_C

#include <stm32f2xx.h>
#include "LovBoard.h"
#include "MyDefs.h"
#include "DDrvr_public.h"
#include "Display_public.h"
#include "SPI2_public.h"
#include "DDrvr.h"

// Function prototypes:
void UpdateDisplayDriverBuffers ( Display * display, uint32_t leds, uint8_t moreLeds);
void strobeAndUpdateDisplayDrvrs(void);

/*   V A R I A B L E   D E C L A R A T I O N S    */

#pragma pack(1)	//  +++ Pack these structures -- don't let compiler pad w/blanks to align 16-bits

typedef struct // 14 bytes.
{
	uint8_t NullByte;		

	union
   {  
		DDrvrData bits;	
		uint16_t data;
	} DDrvr1;	
	
	union
   {  
		DDrvrData bits;	
		uint16_t data;
	} DDrvr2;	
		
	union
   {  
		DDrvrData bits;	
		uint16_t data;
	} DDrvr3;

	union
   {  
		DDrvrData bits;	
		uint16_t data;
	} DDrvr4;	

	union
	{  
		LEDDrvrData1 bits;	// * Once working, combine the two LEDDrvrs into a 32 bit block.
		uint16_t data;
	} LEDDrvr1; 	

	union
	{  
		LEDDrvrData2 bits;	// * Once working, combine the two LEDDrvrs into a 32 bit block.
		uint16_t data;
	} LEDDrvr2;	
	
	uint8_t BankDrvr;
} DataStream;

#pragma pack()


// ARM display driver buffers:

#define	NUM_PAGES 2
#define  NUM_DDRVR_BANKS 4
#define  MAX_DDRVR_BANK  3

//	DataStream DDriverBuf[NUM_PAGES][NUM_DDRVR_BANKS];

union
{
	uint8_t  Buf1[NUM_PAGES][NUM_DDRVR_BANKS][14];  
	
	DataStream Buf2[NUM_PAGES][NUM_DDRVR_BANKS];

} DDriver;

// The display driver buffer page value is either 0 or 1.  There are two buffer pages, the one that can be updated
// and the one that is currently being displayed (its contents can be clocked out the SPI).
uint8_t DDrvrBufPage;

// Display driver bank number [0-3].
uint8_t DDrvrBankNum;            // Current display bank number

#define MAX_NUM_OF_BANKS 4


/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++   C o n s t S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory = constseg( DDrvr_Const )


/*-----------------------------------------------------------------------------
*   a s c i i _ t o _ 1 4 s e g _ t b l    (look-up table)
*
*
*                              -------- Output (word) ---------
*           a
*       ---------           bit:   b15 b14 b13 b12 b11 b10 b9  b8  b7  b6  b5  b4  b3  b2  b1  b0
*      |p   g   h|
*      | \  |  / |
*    f |  \ | /  | b        pin:    x   x  18  17  15  14  13  12  10  9   7   6   5   4   2   1   
*      |    |    |
*       ---   ---           seg:    x   x   f   p   g   h   n   a   b  c   d   j   k   l   m   e 
*      | n  |  j |
*    e |  / | \  | c        NOTE: the segments shown here might not 
*      | /  |  \ |                be in the actual order implemented
*      |m   l   k|     
*       ---------   o               -- this is just a "sample"
*           d       dp
*
*
* This table defines the entire ASCII character set for fourteen-segment 
* display digits.  Standard characters are defined in their normal positions.
* To make numeric displays easier, however, the first 16 characters have
* been defined to display the 16 hexidecimal numbers.  In addition,
* characters in the second group of 16 (ie ASCII 16..31) have been used
* to represent non-standard ASCII characters, like the Degree and Celsius
* symbols, and "il", "li", "ll", etc.
*
* To make this character set easily portable as the hardware connections
* to the display digits change, each character is defined as a sum of
* individual segment codes.  If the connection order changes, only the
* 14 segment definitions will need to be changed -- not the entire table.
* All FCBs are returned right-justified (b13..b0), in hardware connection
* (display driver) order.  
* 
*-----------------------------------------------------------------------------*/


/* Individual segment definitions: 

* Bit definitions for the individual segments are established in the 
* Display.H file.

- */
 
#define    a       (SEG14_A)
#define    b       (SEG14_B)
#define    c       (SEG14_C)
#define    d       (SEG14_D)
#define    e       (SEG14_E)
#define    f       (SEG14_F)
#define    g       (SEG14_G)
#define    h       (SEG14_H)
#define    j       (SEG14_J)
#define    k       (SEG14_K)
#define    l       (SEG14_L)
#define    m       (SEG14_M)
#define    n       (SEG14_N)
#define    p       (SEG14_P)
      
#define    unused  (a+b+j+l)       //  Undefined characters will look like "?"


#define num_chars 255

const uint16_t ascii_to_14seg_tbl[] =

     //  First 15 characters are for Segments Test Pattern
             {
                b,               // 0  These first 15 characters (0..14) 
                c,               // 1   are the segment patterns used 
                e,               // 2   for the tech/mfg Segments Test
                f,               // 3 
                a,               // 4 
                n+j,             // 5 
                d,               // 6 

                g,               // 7 
                h,               // 8 
                j,               // 9 
                k,               // 10
                l,               // 11
                m,               // 12
                n,               // 13
                p,               // 14

                0,               // 15
                    
                                                 
     //  Next 16 codes -- special characters (degree symbol, celsius, etc)
     //  (Many of these are NOT used...)
                                                 
     //  NOTE: the order of these characters MUST match definitions in STD.LIB file
                                                 
                a+f+n+j,        /* 16 Celsius (superscript "c")                  */
                a+b+f+n+j,      /* 17 Degree (superscript circle)                */
                b+c+e,          /* 18 il ("i" and "l" in one display)            */ 
                c+e+f,          /* 19 li ("l" and "i" in one display)            */ 
                b+c+e+f,        /* 20 ll (double l's in one display)             */
                a+c+e+n+j,      /* 21 nBar  ("n" with overbar -- Spanish)        */
                a+c+d+e+n+j,    /* 22 oBar  ("o" with overbar -- German umlaut)  */
                a,              /* 23 HiBar (segment A)                          */
                d,              /* 24 LoBar (segment D)                          */
                a+d+n+j,        /* 25 Triple bar                                 */
                e+m+h,          /* 26 Checkmark                                  */
                0,              /* 27                                            */
                a+b+c+d+e+f+l+n, /* 28  "lower left..."                          */
                a+b+c+d+e+f+l+j, /* 29  "lower right..."                         */
                a+b+c+d+e+f+g+n, /* 28  "upper left..."                          */
                a+b+c+d+e+f+g+j, /* 30  "upper right..."                         */

                       
     //  Standard ASCII codes 

               0,               /* 32     (Blank space)        */
               g+l+d,           /* 33  !  (Exclamation)        */     //  was b+c,
               f+g,             /* 34  "  (Double quote)       */
               b+c+d+g+l+n+j,   /* 35  #  (Pound)              */     //  was b+c+d+e+f+n+j,
               a+c+d+f+n+j+g+l, /* 36  $  (Dollar)             */
               c+f+h+m,         /* 37  %  (Percent)            */
               a+c+d+e+h+p+k+n, /* 38  &  (Ampersand)          */     //  was a+d+e+f+g+j+l+n
               h,               /* 39  '  (Apostrophe)         */
               a+d+e+f,         /* 40  (  (Open Parenthesis)   */
               a+b+c+d,         /* 41  )  (Close Parenthesis)  */
               g+h+j+k+l+m+n+p, /* 42  *  (Asterisk)           */
               g+j+l+n,         /* 43  +  (Plus)               */
               n+m,             /* 44  ,  (Comma)              */
               n+j,             /* 45  -  (Minus)              */
               m,               /* 46  .  (Period)             */
               h+m,             /* 47  /  (Slash)              */
                         
     //  Numeric digits

               a+b+c+d+e+f,    /* 48  0                       */
               b+c,            /* 49  1                       */
               a+b+d+e+n+j,    /* 50  2                       */
               a+b+c+d+n+j,    /* 51  3                       */
               b+c+f+n+j,      /* 52  4                       */
               a+c+d+f+n+j,    /* 53  5                       */
               a+c+d+e+f+n+j,  /* 54  6                       */
               a+b+c,          /* 55  7                       */
               a+b+c+d+e+f+n+j,/* 56  8                       */
               a+b+c+f+n+j,    /* 57  9                       */
               g+e,            /* 58  :  (Colon)              */      //  was g+l,
               f+m,            /* 59  ;  (Semicolon)          */      //  was g+m,
               h+k, //+n,      /* 60  <  (Less Than)          */
               d+n+j,          /* 61  =  (equals)             */
               p+m, //+j,      /* 62  >  (Greater Than)       */
               a+b+j+l,        /* 63  ?  (Question)           */
                         
     //  Alphabet -- Upper Case

               a+b+c+d+e+n+l,  /* 64  @                       */
               a+b+c+e+f+n+j,  /* 65  A                       */
               a+b+c+d+g+l+j,  /* 66  B                       */
               a+d+e+f,        /* 67  C                       */
               a+b+c+d+g+l,    /* 68  D                       */
               a+d+e+f+n,      /* 69  E                       */
               a+e+f+n,        /* 70  F                       */
               a+c+d+e+f+j,    /* 71  G                       */
               b+c+e+f+n+j,    /* 72  H                       */
               a+d+g+l,        /* 73  I                       */          
               b+c+d+e,        /* 74  J                       */
               e+f+n+h+k,      /* 75  K                       */
               d+e+f,          /* 76  L                       */
               b+c+e+f+p+h,    /* 77  M                       */
               b+c+e+f+p+k,    /* 78  N                       */
               a+b+c+d+e+f,    /* 79  O                       */
               a+b+e+f+n+j,    /* 80  P                       */
               a+b+c+d+e+f+k,  /* 81  Q                       */
               a+b+e+f+k+n+j,  /* 82  R                       */
               a+c+d+f+n+j,    /* 83  S                       */
               a+g+l,          /* 84  T                       */
               b+c+d+e+f,      /* 85  U                       */
               e+f+h+m,        /* 86  V                       */
               b+c+e+f+k+m,    /* 87  W                       */
               h+k+m+p,        /* 88  X                       */
               f+b+n+j+l,      /* 89  Y                       */
               a+d+h+m,        /* 90  Z                       */
               a+d+e+f,        /* 91  [  (Open Bracket)       */
               p+k,            /* 92  \  (Backslash)          */
               a+b+c+d,        /* 93  ]  (Close Bracket)      */
               f+p,            /* 94  ^  (Caret)              */
               d,              /* 95  _  (Underscore)         */
                         
     // Alphabet (Lower Case) 
                    
               p,              /*  96  `                      */
               d+m+n+k,        /*  97  a                      */
               c+d+e+f+n+j,    /*  98  b                      */
               d+e+n+j,        /*  99  c                      */
               b+c+d+e+n+j,    /* 100  d                      */
               e+d+m+n,        /* 101  e                      */
               a+e+f+n+j,      /* 102  f  (F)                 */
               a+b+c+d+f+n+j,  /* 103  g                      */
               c+e+f+j+n,      /* 104  h                      */
               l+d+n,          /* 105  i                      */
               b+c+d+e,        /* 106  j  (J)                 */
               e+f+h+k+n,      /* 107  k  (looks like "K")    */
               g+l,            /* 108  l                      */
               c+e+j+l+n,      /* 109  m                      */
               c+e+n+j,        /* 110  n                      */
               c+d+e+j+n,      /* 111  o                      */
               a+b+g+l+j,      /* 112  p  (P)                 */
               a+d+g+l+f+n,    /* 113  q                      */
               e+n+j,          /* 114  r                      */
               d+k+j,          /* 115  s  (S)                 */
               g+j+l+n,        /* 116  t                      */
               c+d+e,          /* 117  u                      */
               e+m,            /* 118  v                      */
               c+e+m+k,        /* 119  w                      */
               h+k+m+p,        /* 120  x  (X)                 */
               b+c+d+g+j,      /* 121  y                      */
               d+n+m,          /* 122  z  (looks like "2")    */
               a+d+p+m,        /* 123  {  (Open Brace)        */
               g+l,            /* 124  |  (Vertical Bar)      */
               a+d+h+k,        /* 125  }  (Close Brace)       */
               f+p+h,          /* 126  ~  (Tilde)             */
          a+b+c+d+e+f+g+h+j+k+l+m+n+p,   /* 127  ALL SEGS ON  */

     //  ASCII Characters 128 (0x80) and above:
     //  We implement the code page 1251 Cyrillic (Russian) alphabet

               unused,        //  0x80
               unused,        //  0x81
               unused,        //  0x82
               unused,        //  0x83
               unused,        //  0x84
               unused,        //  0x85
               unused,        //  0x86
               unused,        //  0x87
               unused,        //  0x88
               unused,        //  0x89
               unused,        //  0x8A
               unused,        //  0x8B
               unused,        //  0x8C
               unused,        //  0x8D
               unused,        //  0x8E
               unused,        //  0x8F

               unused,        //  0x90
               unused,        //  0x91
               unused,        //  0x92
               unused,        //  0x93
               unused,        //  0x94
               unused,        //  0x95
               unused,        //  0x96
               unused,        //  0x97
               unused,        //  0x98
               unused,        //  0x99
               unused,        //  0x9A
               unused,        //  0x9B
               unused,        //  0x9C
               unused,        //  0x9D
               unused,        //  0x9E
               unused,        //  0x9F

               unused,        //  0xA0
               unused,        //  0xA1
               unused,        //  0xA2
               unused,        //  0xA3
               unused,        //  0xA4
               unused,        //  0xA5
               unused,        //  0xA6
               unused,        //  0xA7
               a+d+e+f+n,     //  0xA8    E with two dots
               unused,        //  0xA9
               unused,        //  0xAA
               unused,        //  0xAB
               unused,        //  0xAC
               unused,        //  0xAD
               unused,        //  0xAE
               unused,        //  0xAF

               unused,        //  0xB0
               unused,        //  0xB1
               a+d+g+l,       //  0xB2    I (obsolete since 1918)
               unused,        //  0xB3
               unused,        //  0xB4
               unused,        //  0xB5
               unused,        //  0xB6
               unused,        //  0xB7
               unused,        //  0xB8
               unused,        //  0xB9
               unused,        //  0xBA
               unused,        //  0xBB
               unused,        //  0xBC
               unused,        //  0xBD
               unused,        //  0xBE
               unused,        //  0xBF

               a+b+c+e+f+n+j, //  0xC0    A
               a+c+d+e+f+n+j, //  0xC1    6
               a+b+c+d+g+l+j, //  0xC2    B
               a+e+f,         //  0xC3    gamma -- backwards 7
               a+b+c+d+g+m,   //  0xC4    looks a chair? (Equiv to our "D")
               a+d+e+f+n,     //  0xC5    E 
            //   g+h+k+l+m+p,   //  0xC6    back-to-back K's
             c+e+g+h+j+l+n+p, //  0xC6    back-to-back K's
               a+c+d+h+j,     //  0xC7    3
               b+c+e+f+h+m,   //  0xC8    backwards N 
               b+c+e+f+h+m,   //  0xC9    backwards N with arc above
               e+f+n+h+k,     //  0xCA    K
               a+b+c+g+m,     //  0xCB    pi
               b+c+e+f+p+h,   //  0xCC    M
               b+c+e+f+n+j,   //  0xCD    H
               a+b+c+d+e+f,   //  0xCE    O
               a+b+c+e+f,     //  0xCF    n

               a+b+e+f+n+j,   //  0xD0    P
               a+d+e+f,       //  0xD1    C
               a+g+l,         //  0xD2    T
               b+c+d+j+p,     //  0xD3    y
             a+b+c+d+e+f+g+l, //  0xD4    phi (O with vertical line through it)
               h+k+m+p,       //  0xD5    X
               b+c+d+e+f,     //  0xD6    U
               b+c+f+n+j,     //  0xD7    4 (with open top)
               b+c+d+e+f+g+l, //  0xD8    W
               b+c+d+e+f+g+l, //  0xD9    W with tail
               a+c+d+g+j+l,   //  0xDA    b with flag (to the left) at top
               b+c+d+e+f+l+n, //  0xDB    bI
               c+d+e+f+n+j,   //  0xDC    b
               a+b+c+d+j+n,   //  0xDD    3, but rounded like a backward Euro symbol
               b+c+e+f+h+k+n, //  0xDE    IO
               a+b+c+f+j+m+n, //  0xDF    backwards R

               unused,        //  0xE0
               unused,        //  0xE1
               unused,        //  0xE2
               unused,        //  0xE3
               unused,        //  0xE4
               unused,        //  0xE5
               unused,        //  0xE6
               unused,        //  0xE7
               unused,        //  0xE8
               unused,        //  0xE9
               unused,        //  0xEA
               unused,        //  0xEB
               unused,        //  0xEC
               unused,        //  0xED
               unused,        //  0xEE
               unused,        //  0xEF

               unused,        //  0xF0
               unused,        //  0xF1
               unused,        //  0xF2
               unused,        //  0xF3
               unused,        //  0xF4
               unused,        //  0xF5
               unused,        //  0xF6
               unused,        //  0xF7
               unused,        //  0xF8
               unused,        //  0xF9
               unused,        //  0xFA
               unused,        //  0xFB
               unused,        //  0xFC
               unused,        //  0xFD
               unused,        //  0xFE
               unused         //  0xFF

               };             //  End of character generator table

                         
#undef a
#undef b
#undef c
#undef d
#undef e
#undef f
#undef g
#undef h
#undef j
#undef k
#undef l
#undef m
#undef n
#undef p
      
/*-----------------------------------------------------------------------------
*  B a n k   D r i v e r   S e t t i n g s
*  These arrays are used to reference the MIC5891 bank drive bits 
*  for the various display banks.
* -----------------------------------------------------------------------------*/
                
const uint8_t BankDriver[MAX_NUM_OF_BANKS] = { DDRVR_BANK_2_6, DDRVR_BANK_0_4, DDRVR_BANK_1_5, DDRVR_BANK_3_7};
				
		
// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */






/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

/* ++++++++++++++++++++++++++++++++++++++++++++   C o d e S e g   ++++++++++++++++++++++++++++++++++++++++++++++ */

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma codeseg( DDrvr_Code )

// #pragma function=banked

// --------------------------------------------------------------------------------------
// UpdateDisplayDriverBuffers
//
// This rountine translates the display information into the bit stream that is
// sent to the segment drivers, led drivers, and bank driver.  
// Since there are 4 banks, 4 buffers are needed, one for each bank.
// The load is shared by pairing banks; so:
// Display: 8888 8888 8888 8888 
//				|||| |||| |||| ||||
// Digit:	0123 4567 89.. ....
//				|||| |||| |||| ||||
// Driver	A    B    C    D	 
//				|||| |||| |||| ||||
//	Bank:		2013 2013 6457 6457
//	2 is paired with 6, 0 with 4, 1 with 5, 3 with 7.	
// Bank order can be changed by manipulating BankDriver[]. 
// 
// Data Flow:
//   
// SPI2 MOSI -> Bank Driver -> LED2 Driver -> LED1 Driver -> Driver D -> C -> B -> A.
//
// Buffer Array size:
// The SPI is set up to transmit 16 bits of data at one time (less interrupts then 8 at a time).
// All drivers accept 16 bits with the exception of the Bank Driver which requires only 8 bits.
// Since the bank driver only requires 8 bits of data the first byte in the buffer array is
// stuffed with 0 (.NullByte).  This byte will pass through driver A and be discarded.
// Therefore each buffer array has a length of 14 bytes even though only 13 bytes are required.
//
// The Ascii table will return a 16 bit value which consists of 14 segment bits and two
// zeroed bits when converting ascii code to segments.  The extra two bits are for the
// decimal point and an led that is attached to each driver.  The driver code only needs
// to set the decimal point or led if they are requested on; otherwise, the dp and led for each 
// driver will be off.

// --------------------------------------------------------------------------------------

// Old method:
// DDriver.Buf1[DDrvrBufPage][0][0] = 0;
//	DDriver.Buf1[DDrvrBufPage][0][1] = HIGH_BYTE (ascii_to_14seg_tbl[ main_disp.digit[0] ]);
//	DDriver.Buf1[DDrvrBufPage][0][2] = LOW_BYTE  (ascii_to_14seg_tbl[ main_disp.digit[0] ]);
// if ( main_disp.dec_pts & DIG0_DEC_PT ) DDriver.Buf1[DDrvrBufPage][0][1] |= SEG14_DP;

// >>>  pass parameters:  starting address of main display, data length in bytes.

// void UpdateDisplayDriverBuffers ( uint8_t * displayPtr /*, uint8_t numOfDigits */ )

/*
// C8000 Display driver
void UpdateDisplayDriverBuffers ( Display * display, uint32_t leds, uint8_t moreLeds)
{
	// Select current page to update.
	if (DDrvrBufPage >= 1) DDrvrBufPage = 0;
	else DDrvrBufPage = 1;

	// Update buffers for display->digit[0,4,8, and 12] with alphanumeric data.
	
	DDriver.Buf2[DDrvrBufPage][0].NullByte = 0x55;	
	DDriver.Buf2[DDrvrBufPage][0].DDrvr1.data = ascii_to_14seg_tbl[ display->digit[0]];
	DDriver.Buf2[DDrvrBufPage][0].DDrvr2.data = ascii_to_14seg_tbl[ display->digit[4]];
	DDriver.Buf2[DDrvrBufPage][0].DDrvr3.data = ascii_to_14seg_tbl[ display->digit[8]];
	DDriver.Buf2[DDrvrBufPage][0].DDrvr4.data = ascii_to_14seg_tbl[ display->digit[12]];

	if ( display->dec_pts & DIG0_DEC_PT ) DDriver.Buf2[DDrvrBufPage][0].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG4_DEC_PT ) DDriver.Buf2[DDrvrBufPage][0].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG8_DEC_PT ) DDriver.Buf2[DDrvrBufPage][0].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG12_DEC_PT ) DDriver.Buf2[DDrvrBufPage][0].DDrvr4.bits.DP = 1;

	// Update buffers for display->digit[1,5,9, and 13] with alphanumeric data..
	
	DDriver.Buf2[DDrvrBufPage][1].NullByte = 0;
	DDriver.Buf2[DDrvrBufPage][1].DDrvr1.data = ascii_to_14seg_tbl[ display->digit[1]];
	DDriver.Buf2[DDrvrBufPage][1].DDrvr2.data = ascii_to_14seg_tbl[ display->digit[5]];
	DDriver.Buf2[DDrvrBufPage][1].DDrvr3.data = ascii_to_14seg_tbl[ display->digit[9]];
	DDriver.Buf2[DDrvrBufPage][1].DDrvr4.data = ascii_to_14seg_tbl[ display->digit[13]];

	if ( display->dec_pts & DIG1_DEC_PT ) DDriver.Buf2[DDrvrBufPage][1].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG5_DEC_PT ) DDriver.Buf2[DDrvrBufPage][1].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG9_DEC_PT ) DDriver.Buf2[DDrvrBufPage][1].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG13_DEC_PT ) DDriver.Buf2[DDrvrBufPage][1].DDrvr4.bits.DP = 1;
	
	// Update buffers for display->digit[2,6,10, and 14] with alphanumeric data.

	DDriver.Buf2[DDrvrBufPage][2].NullByte = 0;
	DDriver.Buf2[DDrvrBufPage][2].DDrvr1.data = ascii_to_14seg_tbl[ display->digit[2]];
	DDriver.Buf2[DDrvrBufPage][2].DDrvr2.data = ascii_to_14seg_tbl[ display->digit[6]];
	DDriver.Buf2[DDrvrBufPage][2].DDrvr3.data = ascii_to_14seg_tbl[ display->digit[10]];
	DDriver.Buf2[DDrvrBufPage][2].DDrvr4.data = ascii_to_14seg_tbl[ display->digit[14]];
	
	if ( display->dec_pts & DIG2_DEC_PT ) DDriver.Buf2[DDrvrBufPage][2].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG6_DEC_PT ) DDriver.Buf2[DDrvrBufPage][2].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG10_DEC_PT ) DDriver.Buf2[DDrvrBufPage][2].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG14_DEC_PT ) DDriver.Buf2[DDrvrBufPage][2].DDrvr4.bits.DP = 1;

	// Update buffers for display->digit[3,7,11, and 15] with alphanumeric data.	

	DDriver.Buf2[DDrvrBufPage][3].NullByte = 0;
	DDriver.Buf2[DDrvrBufPage][3].DDrvr1.data = ascii_to_14seg_tbl[ display->digit[3]];
	DDriver.Buf2[DDrvrBufPage][3].DDrvr2.data = ascii_to_14seg_tbl[ display->digit[7]];
	DDriver.Buf2[DDrvrBufPage][3].DDrvr3.data = ascii_to_14seg_tbl[ display->digit[11]];
	DDriver.Buf2[DDrvrBufPage][3].DDrvr4.data = ascii_to_14seg_tbl[ display->digit[15]];

	if ( display->dec_pts & DIG3_DEC_PT ) DDriver.Buf2[DDrvrBufPage][3].DDrvr1.bits.DP = 1;	
	if ( display->dec_pts & DIG7_DEC_PT ) DDriver.Buf2[DDrvrBufPage][3].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG11_DEC_PT ) DDriver.Buf2[DDrvrBufPage][3].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG15_DEC_PT ) DDriver.Buf2[DDrvrBufPage][3].DDrvr4.bits.DP = 1;
	
	// Clear master led buffers:
	DDriver.Buf2[DDrvrBufPage][0].LEDDrvr1.data = 0;
   DDriver.Buf2[DDrvrBufPage][0].LEDDrvr2.data = 0;
	
	// Update LED data:  Update once then copy to other 3 streams of data.

	DDriver.Buf2[DDrvrBufPage][0].LEDDrvr1.data = (uint16_t) (leds & 0x0000FFFF);
   DDriver.Buf2[DDrvrBufPage][0].LEDDrvr2.data = (uint16_t) (leds >> 16);

	// Apply negative true logic to light bars.
	DDriver.Buf2[DDrvrBufPage][0].LEDDrvr1.data ^= 0x1800;

	// These LEDS are included in the alphanumeric data stream.
	if ( moreLeds & LED9 )
	{
		DDriver.Buf2[DDrvrBufPage][0].DDrvr1.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][1].DDrvr1.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][2].DDrvr1.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][3].DDrvr1.bits.LED = 1;
	}

	if ( moreLeds & LED22 )
	{
		DDriver.Buf2[DDrvrBufPage][0].DDrvr2.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][1].DDrvr2.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][2].DDrvr2.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][3].DDrvr2.bits.LED = 1;
	}

	if ( moreLeds & LED31 )
	{
		DDriver.Buf2[DDrvrBufPage][0].DDrvr3.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][1].DDrvr3.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][2].DDrvr3.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][3].DDrvr3.bits.LED = 1;
	}

	if ( moreLeds & LED47 )
	{
		DDriver.Buf2[DDrvrBufPage][0].DDrvr4.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][1].DDrvr4.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][2].DDrvr4.bits.LED = 1;
		DDriver.Buf2[DDrvrBufPage][3].DDrvr4.bits.LED = 1;
	}
	
	// Copy led information over to other 3 buffers.  If led on then on for all four banks.
	// If different brightness was needed could do combination of buffer copying (on, off, on, off, etc.).
	
	DDriver.Buf2[DDrvrBufPage][3].LEDDrvr1.data = DDriver.Buf2[DDrvrBufPage][2].LEDDrvr1.data = DDriver.Buf2[DDrvrBufPage][1].LEDDrvr1.data = DDriver.Buf2[DDrvrBufPage][0].LEDDrvr1.data;
	DDriver.Buf2[DDrvrBufPage][3].LEDDrvr2.data = DDriver.Buf2[DDrvrBufPage][2].LEDDrvr2.data = DDriver.Buf2[DDrvrBufPage][1].LEDDrvr2.data = DDriver.Buf2[DDrvrBufPage][0].LEDDrvr2.data;

	// Update bank driver data.	
	DDriver.Buf2[DDrvrBufPage][0].BankDrvr = BankDriver[0];	
	DDriver.Buf2[DDrvrBufPage][1].BankDrvr = BankDriver[1];	
	DDriver.Buf2[DDrvrBufPage][2].BankDrvr = BankDriver[2];	
	DDriver.Buf2[DDrvrBufPage][3].BankDrvr = BankDriver[3];	
	
//
//uint8_t i;
//
//	for (i=0; i<4; i++)
//	{	
//		DDriver.Buf2[DDrvrBufPage][i].BankDrvr = BankDriver[i];
//	}
//
}
*/


// LOV Display driver.
void UpdateDisplayDriverBuffers ( Display * display, uint32_t leds, uint8_t moreLeds)
{
	uint8_t pageIndex;

	// Select current page to update.
	if (DDrvrBufPage >= 1) pageIndex = 0;
	else pageIndex = 1;

	// Update buffers for display->digit[0,4,8, and 12] with alphanumeric data.
	
	DDriver.Buf2[pageIndex][0].NullByte = 0x55;	
	DDriver.Buf2[pageIndex][0].DDrvr1.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[0]];
	DDriver.Buf2[pageIndex][0].DDrvr2.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[4]];
	DDriver.Buf2[pageIndex][0].DDrvr3.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[8]];
	DDriver.Buf2[pageIndex][0].DDrvr4.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[12]];

	if ( display->dec_pts & DIG0_DEC_PT ) DDriver.Buf2[pageIndex][0].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG4_DEC_PT ) DDriver.Buf2[pageIndex][0].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG8_DEC_PT ) DDriver.Buf2[pageIndex][0].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG12_DEC_PT ) DDriver.Buf2[pageIndex][0].DDrvr4.bits.DP = 1;

	// Update buffers for display->digit[1,5,9, and 13] with alphanumeric data..
	
	DDriver.Buf2[pageIndex][1].NullByte = 0;
	DDriver.Buf2[pageIndex][1].DDrvr1.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[1]];
	DDriver.Buf2[pageIndex][1].DDrvr2.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[5]];
	DDriver.Buf2[pageIndex][1].DDrvr3.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[9]];
	DDriver.Buf2[pageIndex][1].DDrvr4.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[13]];

	if ( display->dec_pts & DIG1_DEC_PT ) DDriver.Buf2[pageIndex][1].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG5_DEC_PT ) DDriver.Buf2[pageIndex][1].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG9_DEC_PT ) DDriver.Buf2[pageIndex][1].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG13_DEC_PT ) DDriver.Buf2[pageIndex][1].DDrvr4.bits.DP = 1;
	
	// Update buffers for display->digit[2,6,10, and 14] with alphanumeric data.

	DDriver.Buf2[pageIndex][2].NullByte = 0;
	DDriver.Buf2[pageIndex][2].DDrvr1.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[2]];
	DDriver.Buf2[pageIndex][2].DDrvr2.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[6]];
	DDriver.Buf2[pageIndex][2].DDrvr3.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[10]];
	DDriver.Buf2[pageIndex][2].DDrvr4.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[14]];
	
	if ( display->dec_pts & DIG2_DEC_PT ) DDriver.Buf2[pageIndex][2].DDrvr1.bits.DP = 1;
	if ( display->dec_pts & DIG6_DEC_PT ) DDriver.Buf2[pageIndex][2].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG10_DEC_PT ) DDriver.Buf2[pageIndex][2].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG14_DEC_PT ) DDriver.Buf2[pageIndex][2].DDrvr4.bits.DP = 1;

	// Update buffers for display->digit[3,7,11, and 15] with alphanumeric data.	

	DDriver.Buf2[pageIndex][3].NullByte = 0;
	DDriver.Buf2[pageIndex][3].DDrvr1.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[3]];
	DDriver.Buf2[pageIndex][3].DDrvr2.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[7]];
	DDriver.Buf2[pageIndex][3].DDrvr3.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[11]];
	DDriver.Buf2[pageIndex][3].DDrvr4.data = ascii_to_14seg_tbl[ (uint8_t)display->digit[15]];

	if ( display->dec_pts & DIG3_DEC_PT ) DDriver.Buf2[pageIndex][3].DDrvr1.bits.DP = 1;	
	if ( display->dec_pts & DIG7_DEC_PT ) DDriver.Buf2[pageIndex][3].DDrvr2.bits.DP = 1;
	if ( display->dec_pts & DIG11_DEC_PT ) DDriver.Buf2[pageIndex][3].DDrvr3.bits.DP = 1;
	if ( display->dec_pts & DIG15_DEC_PT ) DDriver.Buf2[pageIndex][3].DDrvr4.bits.DP = 1;
	
	// Clear master led buffers:
	DDriver.Buf2[pageIndex][0].LEDDrvr1.data = 0;
   DDriver.Buf2[pageIndex][0].LEDDrvr2.data = 0;
	
	// Update LED data:  Update once then copy to other 3 streams of data.

	DDriver.Buf2[pageIndex][0].LEDDrvr1.data = (uint16_t) (leds & 0x0000FFFF);
   DDriver.Buf2[pageIndex][0].LEDDrvr2.data = (uint16_t) (leds >> 16);

	// These LEDS are included in the alphanumeric data stream.

	if ( moreLeds & LED1 )
	{
		DDriver.Buf2[pageIndex][0].DDrvr1.bits.LED = 1;
		DDriver.Buf2[pageIndex][1].DDrvr1.bits.LED = 0;
		DDriver.Buf2[pageIndex][2].DDrvr1.bits.LED = 1;
		DDriver.Buf2[pageIndex][3].DDrvr1.bits.LED = 0;
	}

	if ( moreLeds & LED3 )
	{
		DDriver.Buf2[pageIndex][0].DDrvr2.bits.LED = 1;
		DDriver.Buf2[pageIndex][1].DDrvr2.bits.LED = 0;
		DDriver.Buf2[pageIndex][2].DDrvr2.bits.LED = 1;
		DDriver.Buf2[pageIndex][3].DDrvr2.bits.LED = 0;
	}

	if ( moreLeds & LED21 )
	{
		DDriver.Buf2[pageIndex][0].DDrvr3.bits.LED = 0;
		DDriver.Buf2[pageIndex][1].DDrvr3.bits.LED = 1;
		DDriver.Buf2[pageIndex][2].DDrvr3.bits.LED = 0;
		DDriver.Buf2[pageIndex][3].DDrvr3.bits.LED = 1;
	}

	if ( moreLeds & LED25 )
	{
		DDriver.Buf2[pageIndex][0].DDrvr4.bits.LED = 0;
		DDriver.Buf2[pageIndex][1].DDrvr4.bits.LED = 1;
		DDriver.Buf2[pageIndex][2].DDrvr4.bits.LED = 0;
		DDriver.Buf2[pageIndex][3].DDrvr4.bits.LED = 1;
	}
	
	// Copy led information over to other 3 buffers.  If led on then on for all four banks.
	// If different brightness was needed could do combination of buffer copying (on, off, on, off, etc.).
	
	//DDriver.Buf2[pageIndex][3].LEDDrvr1.data = DDriver.Buf2[pageIndex][2].LEDDrvr1.data = DDriver.Buf2[pageIndex][1].LEDDrvr1.data = DDriver.Buf2[pageIndex][0].LEDDrvr1.data;
	DDriver.Buf2[pageIndex][3].LEDDrvr1.data = DDriver.Buf2[pageIndex][1].LEDDrvr1.data = 0; 
	DDriver.Buf2[pageIndex][2].LEDDrvr1.data = DDriver.Buf2[pageIndex][0].LEDDrvr1.data;
	//DDriver.Buf2[pageIndex][3].LEDDrvr2.data = DDriver.Buf2[pageIndex][2].LEDDrvr2.data = DDriver.Buf2[pageIndex][1].LEDDrvr2.data = DDriver.Buf2[pageIndex][0].LEDDrvr2.data;
	DDriver.Buf2[pageIndex][3].LEDDrvr2.data = DDriver.Buf2[pageIndex][1].LEDDrvr2.data = DDriver.Buf2[pageIndex][0].LEDDrvr2.data;
	DDriver.Buf2[pageIndex][2].LEDDrvr2.data = DDriver.Buf2[pageIndex][0].LEDDrvr2.data = 0;

	// Update bank driver data.	
	DDriver.Buf2[pageIndex][0].BankDrvr = BankDriver[0];	
	DDriver.Buf2[pageIndex][1].BankDrvr = BankDriver[1];	
	DDriver.Buf2[pageIndex][2].BankDrvr = BankDriver[2];	
	DDriver.Buf2[pageIndex][3].BankDrvr = BankDriver[3];	
	
	DDrvrBufPage = pageIndex;
}



// --------------------------------------------------------------------------------------
// strobeAndUpdateDisplayDrvrs
//
// Set the strobe line.
// Update the bank driver.
// Reset the strobe line.
// Send out the next data stream (14 bytes) to the display drivers and bank driver.
// --------------------------------------------------------------------------------------

void strobeAndUpdateDisplayDrvrs(void)
{
	uint8_t *bufPtr; // Pointer to current display driver bank's data.	 	    
	
	// Strobe the previously written data from the shift registers
  	// to the parallel outputs.
  	GPIOB->BSRRL = BIT14;     //  BSRRL: set the indicated port bit HIGH.

	// Advance to next display bank.	
	if (++DDrvrBankNum >= MAX_NUM_OF_BANKS)  
	{
		DDrvrBankNum = 0;
	}	
	
	// Get the address of the current ddrvr buffer bank.
	// bufPtr = &(DDriver.Buf2[DDrvrBufPage][DDrvrBankNum]);
	bufPtr = &(DDriver.Buf1[DDrvrBufPage][DDrvrBankNum][0]);
	
  	// reset the strobe here
  	GPIOB->BSRRH = BIT14;     //  BSRRH: set the indicated port bit LOW.   	
  
  	// Perform the data transfer.  We send out a total of 14 bytes.
  	// SPI2 interrupts will take over from here, sending out 16-bit data each intr until done.
  	SPI2PutString( bufPtr, 14 );
  
}  





/*  end of file  */
