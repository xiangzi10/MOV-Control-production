
/* *****************************************************************************
*
*       M y D e f s . H
*
*
*       This file contains the type definitions for Project X
*
*
***************************************************************************** */

#ifndef MYDEFS_H_
#define MYDEFS_H_

#include <stdint.h>

#define MENU_SELECT_LED (RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED)

#define MENU_EXIT_LED (RIGHT_X_LED+RIGHT_TMR2_BTN_LED)

//  This one used like an "Enter" button for data entry
#define PROG_SUBMIT_LED (RIGHT_CHECKMARK_LED+RIGHT_TMR1_BTN_LED)
#define PROG_SUBMIT_LED_LEFT (LEFT_CHECKMARK_LED+LEFT_TMR1_BTN_LED)

//  This one used to exit programming modes and menus
#define PROG_EXIT_LED (RIGHT_X_LED+RIGHT_TMR2_BTN_LED)


//  M c D o n a l d ' s   N a v i g a t i o n   v s .   H P   N a v i g a t i o n
//  The McDonald's menuing scheme uses Up and Down to step through menues, 
//  Checkmark to select, "X" to exit out of a mode, etc.
//
//  The traditional Henny Penny navigation system uses the four progamming
//  "arrow" buttons, where Left and Right are used to step through modes.
//
//  We currently have a mix of the two modes.  Some routines will be designed
//  to support both methods, so a parameter will be passed to the routine
//  to indicate which navigation method that routine should perform.
#define UP_DOWN_NAV_MODE      0
#define LEFT_RIGHT_NAV_MODE   1



/*    C   L I B R A R Y   R O U T I N E S                             */
/*  All LIBRARY includes are placed here so that we have just one     */
/*  file to change if the compiler subdirectory or filenames change.  */


#include <stdint.h>
#include <string.h>      //  string functions: strcmp(), strcpy(), etc.
#include <ctype.h>       //  character functions: toupper(), tolower(), etc. 



/*  First of all, define "byte" and "word"  */

//typedef   unsigned char  byte;

//typedef   unsigned int   word;

typedef   unsigned char  string;        /* ie "string MsgStr[31]" will allow  */
/*  a 30-character msg + 1 byte NUL   */



//  Standard "C" definitions 
#ifndef FALSE
#define  FALSE  0
#endif

#ifndef TRUE
#define  TRUE   1
#endif

#define	LEFT_SIDE	1
#define	RIGHT_SIDE	2

//  Special ASCII codes for communications, etc.

#define  NUL   ((char)0 )          /*  Null-terminator for strings...  */

#define  STX   ((char)02)          // ASCII "Start of Text" character

#define  ETX   ((char)03)          // ASCII "End of Text" character

#define  XON   ((char)17)          /*  Flow control "X-On" character  */

#define  XOFF  ((char)19)          /*  Flow control "X-Off" character  */

#define  cCR    ((char)13)          /*  Carriage Return character  */

#define  LF    ((char)10)          /*  Carriage Return character  */

#define  cEOF   ((char)27)          //  End-of-file marker, for DOS-type files

// NOTE:  Eventually all of these codes will be preceded by a "c" for character.
// mc_MemoryCard used EOF.  EOF was already defined in "stdio.h".  So needed
// to change the def here.  mc_MemoryCard will be removed from the project for now
// and added back in or replaced by usb drive files in the future.  cjv.




/*  Y / N   F l a g   V a l u e s
*  Typically, a simple boolean flag would be tested as "if (x_mode_flag) then do_x". This means that 
*  ANY non-zero flag value would result in performing "do_x".  In order to achieve a little bit better 
*  validation, some flags will use a very specific "YES" or "NO" value, and any other other value will be 
*  recognized as invalid.  This will presumeably reduce the possibility of noise spikes or other data corruption
*  accidentally enabling a mode or setting.  (Note: we could probably achieve the same improvement by testing
*  "if (x_mode_flag = TRUE)", but the normal TRUE and FALSE flags (1 and 0) only differ by a single bit.  
*  Using the specific "Y" and "N" codes may offer a slight improvement.)  */

#define YN_YES 'y'     /*  ASCII 0x79, = 0111 1001  */
#define YN_NO  'n'     /*  ASCII 0x6E, = 0110 1110  */
#define YN_ACKD 'a'      

/* Labels for bit manipulation and declaration */

#define   b0   0x01             /* bit 0 */
#define   b1   0x02             /* bit 1 */
#define   b2   0x04             /* bit 2 */
#define   b3   0x08             /* bit 3 */
#define   b4   0x10             /* bit 4 */
#define   b5   0x20             /* bit 5 */
#define   b6   0x40             /* bit 6 */
#define   b7   0x80             /* bit 7 */
#define   b8   0x0100
#define   b9   0x0200
#define   b10  0x0400
#define   b11  0x0800
#define   b12  0x1000
#define   b13  0x2000
#define   b14  0x4000
#define   b15  0x8000


/*    S p e c i a l   C h a r a c t e r s   --    A S C I I   C o d e s

* The following special characters are defined in the ASCII 16..31 range.
* Actual ASCII characters in this range include data control codes, and 
* file record separator codes, etc.)

- */

#define CHAR_DEGREE_EXT    ' '     //  Degree symbol to be used for external comm to PC or printer
//  (This could be a blank space: "123 F", for example)

#define CHAR_CELSIUS       16      /* Superscript "c" for Celsius display    */
#define CHAR_DEGREE        17      /* Superscript "o" for Fahrenheit display */
#define CHAR_il            18      /* ("il" in one display) */
#define CHAR_li            19      /* ("li" in one display) */
#define CHAR_nBAR          21      /* ("n" with overbar -- Spanish tilde)  */
#define CHAR_oBAR          22      /* ("o" with overbar -- German umlaut?) */
#define CHAR_HIBAR         23      /* Segment A of 7-segment display */
#define CHAR_LOBAR         24      /* Segment D of 7-segment display */
#define CHAR_TRIPLEBAR     25      /* Segment A+D+G of 7-segment display */
#define CHAR_CHECKMARK     26      /* CheckMark character...  */

#define CHAR_ALL_SEGS_ON  127      /* ASCII 127 defined for all segments on! */

/*  These definitions allow special characters to be placed into  */
/*  text strings, message definitions, etc.                       */
#define sCHAR_CELSIUS     "\x10"
#define sCHAR_DEGREE      "\x11"
#define sCHAR_ALL_SEGS_ON "\x7F"
#define sCHAR_CHECKMARK   "\x1A"   /* CheckMark character...  */

#define sCR_LF "\r\n"
#define sCRLF sCR_LF 				// For compatibility with imported EEX XML Files.



//  D a t e   a n d   T i m e 
//  These data structures are used to compress data storage and also to allow direct comparison, addition,
//  and subtaction operations on dates and times.

//  y e a r _ m o n t h _ d a t e _ t
//  The "year_month_day_t" data structure simply establishes a standard structure for storing a date.
//  A single byte "year" value (00..99) is IMPLICITLY a year 2000..2099!  Historical dates earlier than
//  Jan 1, 2000 are NOT supported.

typedef struct {
	uint8_t      year;          //  Year 00..99, which implicitly represents 2000..2099
	uint8_t      month;         //  Month, 1..12 (January..December)
	uint8_t      date;          //  Day of the month -- 1..31
}  year_month_date_t;

//  h o u r _ m i n _ s e c _ t
//  The "hour_min_sec_t" data structure establishes a standard structure for storing a time.
//  The time is ALWAYS stored in 24-hour format!
typedef struct {
	uint8_t      hour;          //  Hours 0..23 since midnight, in 24-hour mode
	uint8_t      min;           //  Minutes, 0..59
	uint8_t      sec;           //  Seconds, 0..59
}  hour_min_sec_t;


//  c d a y
//  A "cday" (century day) value is a way of representing a year/month/date as "days since Jan 1, 2000".
//  Converting a date (year/month/date) to a single "cday" saves memory (2 bytes, vs. 3 bytes as y/m/d)
//  and allows easy subtraction and addition operation.  For example, the number of days elapsed between
//  two cday values is a simple subtraction equation: days = cday_2 - cday_1.  When working with
//  y/m/d this calculation is much more complex:  how many days between Sept 29, 2002 and Dec 25, 2001?

//  t w o s e c
//  A "twosec" is another compressed data value -- this one for time rather than date.  If we converted
//  an hours/minutes/seconds value to strictly seconds, we would only be able to hold about 18 hours worth
//  of time in a 16-bit word.  Consequently, we will store the time value to the nearest two seconds (rather
//  than to the nearest second) in order to fit a full day into a single 16-bit variable.





/*      C l o c k s   a n d   T i m e r s 

*  Timers (XxxTmr) count down toward 0.  Clocks count up, measuring elapsed time.
*  Some clocks and timers have a "status" byte, which indicates whether or not   
*  the timer is running, and whether or not it is timed out.  Some timers --
*  like those used for blinking references, etc -- are free running, and roll
*  under from 0 to $FF, etc.  Other coundown timers always stop at 0.
*
*  Note that the lowest-order component of these timers is defined somewhat
*  vaguely as the "ticks" value, rather than "huns" (hundredths of seconds).
*  This is so we can use whatever timebase is appropriate for the clock or
*  timer.  For a cook timer, we might use hundredths of seconds.  For other
*  timers, where precision is not so critical, we may use a 16 Hz timebase --
*  the "ticks" value counts down from 15..0, then the "ticks" are reloaded
*  to 15 and the "SS" (seconds) component is decremented.  (Making a timer
*  16Hz-based rather than 100Hz-based saves a lot of processor time.)

- */

#define TMR_RUNNING 0x80        /* = 1 ==> Time is currently running */
#define TMR_TIMED_OUT 0x40      /* = 1 ==> Timer has counted down to 00:00 */


//  d b y t e _ s e c s _ t m r _ t y p e :  (double-byte seconds timer)
//
//  Timers are internally managed as pure seconds countdown bytes, rather than mm:ss or hh:mm:ss.
//  Where the timer value is presented to the user, the display routine will convert seconds to
//  mm:ss or hh:mm:ss, as appropriate.
//
//  By working with seconds, programming routines, interrupt timer routines, and many other timer-
//  related routines are greatly simplified.
//
//  The mm_ss Timer Type is typically started at MM:SS:99 (for 100 Hz tick rate). 
//  The TimedOut bit is set to 1 when the timer has counted down to 00:00.99. 

typedef struct
{
	uint8_t      status;   //  Status byte -- uses TMR_RUNNING & TMR_TIMED_OUT bits

	uint16_t      secs;     //  Time, in seconds.  Display routine will convert to mm:ss or hh:mm:ss if necessary.
	//  (This word-size "secs" value can time up to 18 hrs 12 min 15 sec.)
	
	uint8_t      ticks;    //  Lowest order -- 1/100 sec?  1/16 sec?  (determined by application requirements)

	uint8_t      new_sec_flag;  //  Set to TRUE by Tmr ISR each time secs changes.
	//  May be monitored and cleared by application code as needed.
}   dbyte_secs_tmr_type;





/*      W O R D _ A T   and   B Y T E _ A T

*  These macros allow convenient byte and word access to any variable
*
*  Examples:
*
*    Assign values to two consecutive bytes with equiv of LDD/STD:
*      WordAt( Buf[0] ) = 0x1234;  where Buf[0] is array of bytes
*
*    Fetch two consecutive bytes into a word variable:
*
*      EEpromWord = WordAt( EpromData[10] );   
*     ==> get data bytes[10] and [11] as a single "word" variable 
*

- */

// #define WORD_AT( AnyVar )  ( *(word *)&(AnyVar) )

// #define BYTE_AT( AnyVar )  ( *(byte *)&(AnyVar) )

// #define LONG_AT( AnyVar )  ( *(long *)&(AnyVar) )

/*      H I G H _ B Y T E,    L O _ B Y T E

*  These macros allow byte-access to the high and low bytes of
*  any double-byte variable.  HiByte is the byte at the 
*  +0 byte of the variable, and LoByte is the byte at the +1 byte
*  of the variable. 

- */

#define HIGH_BYTE( Any16BitVar)  (uint8_t)(Any16BitVar>>8)

#define LOW_BYTE( Any16BitVar )  (uint8_t)(Any16BitVar & 0x00FF)




/*      T W O _ B Y T E S  

*  This macro allows two individual bytes to be combined to form a double-byte
*  (integer) assignment  
*
*  For example, "wordvar = TwoBytes( 11, 22 );" would assign the value "11" to 
*  the high byte of the wordvar, and "22" to the low byte.  This is particularly
*  convenient to use with HHMM( tmr ) macro's above:  
*   "HHMM( SomeTmr ) = TwoBytes( 1, 30 )"  sets SomeTmr to 1 hour 30 minutes.

- */

#define TWO_BYTES( a, b )  ( ((word)a<<8)+b )





/*   B i t   V a l u e   A s s i g n m e n t s

*  Rather than use bit fields -- which seem terribly inefficient --
*  we will use a simple macro to do bit field value assignments.
*  To set or clear individual bits or multi-bit fields, we have
*  BIT_SET and BIT_CLEAR macros.  To assign a *value* to a bit
*  or a multi-bit field, we have BIT_ASSIGN.  In this case, the
*  value must already be alligned with the appropriate bit mask.
*
*  Note: in all cases, the "mask" value is to contain 1's where
*  bits are to be included in the operation.  0 bits in the mask
*  will be left untouched by these macros.
*
*  Examples:   BIT_SET( hc11_PORT1, b5 );
*              BIT_CLEAR( hc11_PORT1, b7+b6+b4 );
*              BIT_ASSIGN( hc11_PORT1, b7+b6+b5+b4, 0x20 );
*  */

#define BIT_SET(var,mask)   ( (var) |= (mask) )

#define BIT_CLEAR(var,mask) ( (var) &= ~(mask) )

#define BIT_ASSIGN(var,mask,value)  ( (var) = ((var) & ~(mask)) | (value) ) 






/*  C e n t i g r a d e - t o - F a h r e n h e i t 
*  This define lets us store, as a constant, the Fahrenheit equivalent of a Centigrade constant. 
*  This is useful for default temperatures, default product records, etc, where Centigrade values 
*  are specified for the user, but the internal workings are actually Fahrenheit.
*
*  For example, "const word low_lmt = { F_CONST(100) }" will define a constant "low_lmt" with the value 212 -- 
*  the Faherenheit equiv of 100C.
*
*  Conversion:  tmp_f = ( tmp_c *9/5 ) + 32;
* 
*  We actually do a little extra work here to get rounding from the integer math.  The left-shift of c_tmp 
*  makes it a [15i:1f] format number.  (The 16 bit word is 15 integer bits & 1 fraction bit).  The +1 causes 
*  the 15i bits to be rounded up if the fractional bit was already "1" after the "*9/5".  The right-shift 
*  converts the word back to a normal 16-bit unsigned integer.  */

#define F_CONST(c_tmp)  ( (( (( (word)c_tmp<<1 )*9/5) +1) >>1) +32)




/*  i n t _ m x _ b  _ t y p e :

*  This data structure is used to implement "y = m*x + b" type functions,
*  where the x and y values are type integer (could be fixed point integer).
*
*  Support routines in the "Misc.h" file can be called to calculate the
*  new "m" (slope) and "b" (offset) values.
*
* */


typedef struct
{
	int16_t       x1;       /*  calibration point x1 (function input value)   */
	int16_t       y1;       /*  calibration point y1 (function output value)  */
	int16_t       x2;       /*  calibration point x2 (function input value)   */
	int16_t       y2;       /*  calibration point y2 (function output value)  */

	int32_t       m;        /*  slope -- calculated from x & y values  */
	int16_t       b;        /*  offset -- calculated from x & y values  */
}   int_mx_b_type;

/*
*  F i x e d   P o i n t   F o r m a t s :
*  The notation used is [Ai:Bf] format, where A = the number of integer bits
*  and B = the number of fractional bits (A+B = total number of bits).
*
*  These variables are defined as SIGNED integers and long integers.
*  The caller must assure that the [i:f] formats established will accomodate
*  the required range of values for the inputs and outputs, WITHOUT messing 
*  up the sign bits.  The calculated slopes and offsets may be negative.
*
*  The m and b values are calculated as follows:
*
*         m = (Y2-Y1) / (X2-X1);        b = Y1 - m*X1;
*
*  The X (function input) values and the Y (function output) values need not
*  be in the same [i:f] format.  The "b" value will end up in the same [i:f]
*  format as the Y values, just by nature of the calculations.  The "m" value 
*  will be [ (Yi+Xf)i : (32-i)f ] format.  That is, the number of integer bits
*  in the "m" value will be equal to the number of integer bits in the Y values
*  format plus the number of FRACTIONAL bits in the X value format, and the 
*  number of fractional bits in "m" will be whatever is left over.
*
*  */



/*  A u t o   E x i t   (Prog Mode, Config Mode, etc)   */

#define AUTO_EXIT_WARNING_SECS (112)

#define AUTO_EXIT_SECS (120)



// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//
//                      L a n g u a g e   d e f i n i t i o n s


#define  LCODE_ENGLISH             0
#define  LCODE_FRENCH              1
#define  LCODE_CANADIAN_FRENCH     2
#define  LCODE_SPANISH             3
#define  LCODE_PORTUGUESE          4
#define  LCODE_GERMAN              5
#define  LCODE_SWEDISH             6
#define  LCODE_RUSSIAN             7

#define  MAX_LCODE   7

#define  SECOND_LANGUAGE_NONE     0xFF



// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//
//                 P r o d u c t   R e c o r d   d e f i n i t i o n s


// Only software built with cook intervals supported packs the alarms:
// By packing the alarm-type structure, 72 bytes are saved.
// If unpacked the alarm struct will take up 4 bytes.
// If packed the alarm struct will take up 3 bytes.
// There are 3 alarms per product; so, 3 bytes are saved by packing per product.
// Since there are 24 products and 3 bytes saved per product a total of 72 bytes is saved by packing.

#ifdef COOK_INTERVALS_SUPPORTED
#pragma pack(1)
#endif

//   A L A R M S

// Note: See comments in AppHistory.txt 2020.09.17 regarding why McD has different definitions.
//
// Basically, we are trying to maintain the original McD spec for alarms so that reflashing a McD
// fryer with "new" software will not break the product record structure, so we can retain the
// product settings already in the fryer even after the reflash.  Original McD MOV software
// had only 2 alarms, and each alarm had only a .secs field.
//
// Later software made changes to the alarm struct and to the number of alarms, so all non-McD
// software will have 3 alarms, and each alarm has .secs and .xxx_max_active_secs -- even though
// that second field is not used anywhere in the program.  However, since the released software
// has that field defined, we need to keep it in order to keep the product record the same size.

#ifdef  McDONALDS_MOV							// KEEP THE ORIGINAL McD ALARM TYPE
typedef struct
{
	uint16_t   secs;             //  Countdown Minutes and Seconds of this alarm 
} alarm_type;
#else
	typedef struct									// ELSE EVERYBODY ELSE GETS THE NEWER ALARM TYPE
	{
		uint16_t   secs;							// Countdown Minutes and Seconds of this alarm
		uint8_t	  xxx_max_active_secs;		// <-- NOT ACTUALLY USED ANYWHERE!
	} alarm_type;									// 	(but need to keep it to not break prod record size)
#endif

#define	MAX_ALARM_ACTIVE_SECONDS		60
#define	DEFAULT_ALARM_ACTIVE_SECONDS	05


#define PROD_NAME_NUM_CHARS  8      /*  NOTE: Name is NOT handled as a STRING!  No "terminating \0" at end...  */
#define PROD_NAME_MAX_CHAR  (PROD_NAME_NUM_CHARS-1)

#define PROD_ABBREV_NUM_CHARS  3   /*  NOTE: Abbrev is NOT handled as a STRING!  No "terminating \0" at end...  */
#define PROD_ABBREV_MAX_CHAR  (PROD_ABBREV_NUM_CHARS-1)

#ifdef COOK_INTERVALS_SUPPORTED
#define PROD_REC_NUM_INTVLS 5	// Maximum # of intervals, based on memory sizing with 24 products.  See NUM_PRODS.
#define PROD_REC_MAX_INTVL_INDEX  (PROD_REC_NUM_INTVLS-1)
#endif

#ifdef  McDONALDS_MOV
	#define PROD_REC_NUM_ALARMS 2		// Original McD LOV/MOV has only two alarms
#else
	#define PROD_REC_NUM_ALARMS 3		// Gen Mkt and others since 2018.06.20 have three alarms
#endif

#define PROD_REC_MAX_ALARM  (PROD_REC_NUM_ALARMS-1)

// Product flags (prod_type.product_flags).
#define PRODUCT_FLAG_AIF_DISABLE                0x01   // Setting this bit means this product should NOT count for filtering.
                                                       // Clearing this bit means this product DOES count for filtering,
                                                       // as indicated by filter cycles value.
                                                       // WARNING: DO NOT change the value of PRODUCT_FLAG_AIF_DISABLE. There may
                                                       //          be legacy code that assumes variables set to its value are equal
                                                       //          to TRUE (1).
#define PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED    0x02   // Setting this bit means the operator will be asked for a quantity when
                                                       // cooking this product. Clearing the bit means the operator will not be asked.

//  Mask of all valid product flags.  Used to validate product_flags field in product records.
#define PRODUCT_FLAGS_VALID_MASK  (PRODUCT_FLAG_AIF_DISABLE | PRODUCT_FLAG_QUANTITY_INPUT_REQUIRED)

// Note:  Watch out for this one it is a NOT defined.  There is a pack already triggered above for cook interval code.
#ifndef COOK_INTERVALS_SUPPORTED
#pragma pack(1)
#endif

#ifdef COOK_INTERVALS_SUPPORTED
typedef struct
{
	uint16_t secs; //  Cook timer seconds -- start of this intvl (i.e. 180 seconds displayed as 3:00)
	int16_t oil_tmp_setpt_f; //  Pot temperature setpoint -- Fahrenheit  // was int
} interval_type;
#endif

//   P R O D U C T   R E C O R D
typedef struct
{
	//  We put checkvalue at the START of the record to make it easier to upgrade software and add
	//  additional items here without trashing out the product records.  If new software only adds fields
	//  to the end of the product record, then after upgrading software we can test checkvalue on the
	//  first X bytes of the record to see if data is valid for the "old" record size.  If so, we can
	//  leave all those values as is, and only initialize the additional parameters that were added.
	uint16_t  checkvalue;        //  Checkvalue for this data block

	//  Product Name
	char  name[PROD_NAME_NUM_CHARS];    //  NOT a string!  Array of 8 chars...

	//  Product Abbreviation -- very short (3 character) identifier
	char  abbrev[PROD_ABBREV_NUM_CHARS];  //  NOT a string!  Array of 3 chars...

	uint8_t  name_was_edited;        //  If user has customized name, we won't overwrite it
	//  with default name when changing languages

#ifdef COOK_INTERVALS_SUPPORTED

	uint8_t num_of_intvls; 			// Number of intervals programmed. 0 = none.  1 = only intvl[0].  etc.
	interval_type intvl[PROD_REC_NUM_INTVLS]; 	// Intervals array.

#else // 1 interval only.

	//  C o o k   S e t t i n g s
	//  These settings are generally different for gas/elec, and for different world zones
	//  Cook time and temperature
	uint16_t  cook_secs;              //  Cook time duration (in pure seconds)
	int16_t   oil_tmp_setpt_f;        //  Pot temperature regulating setpoint -- Fahrenheit

#endif // COOK_INTERVALS_SUPPORTED

	uint8_t  load_comp;              //  Load Compensation factor

	signed char  load_comp_ofs_f; //  Load Compensation reference temperature as an OFFSET...
	//  ie 0 = LC Ref same as setpt.  -15  ==>  LCRef = (Setpt - 15).

	uint8_t  load_anticip_secs;      //  Use load anticipation during first X seconds of cook cycle

	uint8_t  cooking_pc_factor;      //  PC Factor to use during cook cycle


	//  C o r e   S e t t i n g s
	//  These settings are generally the same for gas/elec, and for different world zones
	//  Alarms
	alarm_type     alarm[PROD_REC_NUM_ALARMS];  //  Alarms array


	//  Hold Timer (Quality timer) 
	uint16_t           quality_secs;  //  Simple timer -- no alarms in hold, etc.

	//  Various product flags.
	//  Previously, this byte held only the boolean value AIF DISABLE. Now it holds up to eight (but currently
	//  two) boolean flags: AIF DISABLE and QUANTITY_INPUT_REQUIRED. By placing both flags in this byte the size
	//  of prod_type remains the same. If its size were to change an upgrade would result in the fryer throwing out
	//  all product data as invalid.
	uint8_t  product_flags; // was: aif_disable;


} prod_type;

#if COOK_QUANTITY_ENABLED

#define COOK_QUANTITY_MIN         0
#define COOK_QUANTITY_MAX         255

#if COOK_QUANTITY_MAX > 999
   #define COOK_QUANTITY_WIDTH   4
#elif COOK_QUANTITY_MAX > 99
   #define COOK_QUANTITY_WIDTH   3
#elif COOK_QUANTITY_MAX > 9
   #define COOK_QUANTITY_WIDTH   2
#else
   #define COOK_QUANTITY_WIDTH   1
#endif

#endif // COOK_QUANTITY_ENABLED

#pragma pack()

/*  N u m b e r   o f   P r o d u c t s :   */
/*  The number of products supported is defined globally here   */
/*  because it has so many connections -- product definitions,  */
/*  stats "usage" accumulators,  etc.                           */

/*  These defines establish how many product programs we have.  */
/*  Product #0 is used for manual mode operation.               */
#ifdef COOK_INTERVALS_SUPPORTED
#define NUM_PRODS 24 	// CJV was 30.  
#else
#define NUM_PRODS 30	// RLH WAS 40!
#endif	

#define MAX_PROD_INDEX (NUM_PRODS-1)


//  P r o d u c t   I n i t   I n f o
//  This record holds the default cook settings for a product,
//  plus arrays listing the names and abbreviations in each language.
//  (Default products defined in Def73658.C)
typedef struct 
{
	char         name[MAX_LCODE+1][PROD_NAME_NUM_CHARS];

	char         abbrev[MAX_LCODE+1][PROD_ABBREV_NUM_CHARS];
	
	struct
	{
		uint16_t 			alarm_secs[PROD_REC_NUM_ALARMS];		// See note 1 below.
		uint16_t           quality_secs;
		uint8_t            aif_disable;
		uint8_t            quantity_input_required;
	} core_settings;

#ifdef COOK_INTERVALS_SUPPORTED
	uint8_t num_of_intvls;
#endif
	
	struct
	{
		//  Array with multiple elements 
		// (US-elec, US-gas, Europe-elec, Europe-gas, nonUS-elec, nonUS-gas, etc.)
#ifdef COOK_INTERVALS_SUPPORTED
		interval_type intvl[PROD_REC_NUM_INTVLS];
#else
		uint16_t          cook_secs;
		int16_t           oil_tmp_setpt_f;
#endif
		uint8_t           load_comp;
		signed char       load_comp_ofs_f;
		uint8_t           load_anticip_secs;
		uint8_t           cooking_pc_factor;
	} cook_settings[8];
	
} prod_init_type;

// Note 1: For all but McD software, the product record definition has an alarm struct with
// alarm.secs and alarm.alarm_max_active_secs.  However, the prod.alarm[].alarm_max_active_secs
// is not actually used anywhere!  Instead, a global sys2 setting controls how long the alarm
// beeps before optional self cancel.
//
// The prod INITIALIZER record is therefore defined to have only the Alarm Seconds in the
// prod init record -- don't want to confuse the initializers by specifying a field that
// actually is totally ignored in the software.


//  P r o d u c t   B u t t o n s
//  We have 10 product buttons, and each button can be mapped to any of the 40 products.
//  Stats Cook Counts are maintained just for each of the 10 product buttons, not for
//  each of the 40 products.  Cook count arrays are indexed 0..9, corresponding 
//  left-to-right to the 10 product buttons on the front panel.
//  That is, prod_btn_num 0..9 corresponds to buttons #1..#10 (labeled '1'..'9' and '0').
#define NUM_PROD_BTNS  (10)
#define MAX_PROD_BTN_NUM  (NUM_PROD_BTNS-1)  //  zero-base indices, 0..9



/* ************************************************************************* */
/* **********************   Q U I C K   C O N F I G S   ******************** */
/* ************************************************************************* */

//  This data structure offers a quick way to configure the product button assignments
//  and the dedicated/non-dedicated timer assignments, etc.  These configurations
//  don't alter any of the programmed product settings, just which products are
//  assigned to which buttons, and which buttons are dedicated, etc.

//  (const structures of this type are declared in the Def73658.C file)
typedef struct
{
    char  id_text8[9];

    // Product button assignments
    // Since the MOV control has 10 product buttons, index using 0-9.
    // The array holds values of prod_num index 0-MAX_PROD_INDEX, 0xFF = unassigned
    uint8_t buttonToProductIdx[NUM_PROD_BTNS];

    // Initial vat tmps come from the indicated products (even if MultiProd mode)
    uint8_t left_side_tmr_mode;                //  TM_MULTI or TM_DEDICATED
    uint8_t left_side_dedicated_prod_btn_idx;  //  Product button index, 0..9

    uint8_t right_side_tmr_mode;
    uint8_t right_side_dedicated_prod_btn_idx;
} quick_config_type;



// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//
//                            v a t _ d a t a _ t y p e
//
//  This structure contains data items related to a fryer vat.  In a split vat fryer, 
//  each vat can have its own fryer mode (Melt, Cook, Etc.), On/Off status, Error Codes,
//  inputs and outputs, etc.

typedef struct
{

	//  U s e r - I O
	char  *disp8_ptr;                  //  left: &main_disp.digit[0]   right: &main_disp.digit[8]

	uint8_t  filter_btn;                  //  Keycode of the filter button for this side
	uint16_t  filter_btn_led;              //  misc_leds Bit mask for Filter button LED

	uint8_t  yes_btn;                     //  Keycode of Timer 1 button
	uint16_t  yes_btn_led;                 //  misc_leds bit mask for Timer 1

	uint8_t  no_btn;                      //  Keycode of Timer 2 button
	uint16_t  no_btn_led;                  //  misc_leds bit mask for Timer 2

	uint16_t  tmr1_btn_led;                //  misc_leds bit mask for Timer 1
	uint16_t  tmr2_btn_led;                //  misc_leds bit mask for Timer 2

	uint8_t  user_io_step;                //  Used to assist user-io sequence, init new mode, etc.
	uint8_t  user_io_prev_fryer_mode;     //  Reset user_io_step to 0 whenever fryer mode changes
	
	//  d i s p l a y _ c o d e ,   _ s u b c o d e,   d i s p l a y _ t m r
	//  General-use display variables, typically used for momentary special display items.
	uint8_t  disp_code;         //  Code = 0 ==> no special display active right now

	uint8_t  disp_subcode;      //  Self-running displays can set subcode = 99 to cancel
	#define   THIS_DISP_DONE  99

	uint16_t  disp_tmr;

	//  This timer may be used by the current user-io routine for periodic reminder messages.
	uint8_t  disp_reminder_tmr_1hz;

	//  m a i n _ d i s p _ a l r e a d y _ d o n e
	//  Sometimes a higher level function -- like tmp info display, etc. -- takes over the
	//  entire display, or half of it.  We still need to call lower level routines to update
	//  LED's, sound beeps, handle keypresses, but we need to let them know that the main_disp
	//  has already been taken over by some higher level function.
	uint8_t  main_disp_already_done;      //  TRUE ==> main disp digits already used -- don't mess
	


	//  O n / O f f  
	//  This status flag is what specifies the current On or Off mode of this vat.
	//  It is a logic flag that basically follows the state of the "virtual" pwr switch
	//  described below.  Note that there may be a brief delay in following an off-to-on
	//  transition of the virtual pwr switch, as the low-level routines will be allowed
	//  to complete eeprom writes or communications items before the fryer actually
	//  changes modes from Off to On.
	uint8_t  fryer_on_off_mode;
	#define fm_FRYER_OFF  'F'  // o'F'F  //  Instead of 0 and 1 values, use ASCII values that differ by more than 1 bit.
	#define fm_FRYER_ON   'N'  // o'N'   //  If a single bit flips, can recognize "invalid" value and reset to default.

	uint8_t  pwr_on_off_tmr_16hz;    //  16 Hz countdown timer -- stops at 0 -- up to 15.9 seconds timing

     // Needed a count up clk that could track how long the vat was on for tracking filters.
     // If a filter is occurring (has occurred) and vat is on for > 2 minutes and drain is closed
     // then give a credit for the filter and reset the filter variables.
     // This clock is cleared in interrupts when virtual power is off and counts up to max value when
     // virtual power is on. 
     uint16_t VatOnClk16Hz;

	//  When a fryer is "off" and is changed to "on", we can't always immediately
	//  go to the "on" state.  If we are presently writing to eeprom, for example,
	//  then we'll wait (a fraction of a second) to complete the eeprom or communications
	//  activity before doing the power on reset.  However, we don't want to ignore
	//  a transition on the front panel soft power switch.  So what we'll do is
	//  simulate a hardware switch, like we always had before.  When the soft pwr
	//  switch is pressed, we'll immediately toggle the status of this virtual pwr switch,
	//  then the normal "determine_pwr_on_or_off()" routine (called each time through
	//  the main loop) will monitor the virtual switch -- just like a hardware switch --
	//  and will transition to the new state as soon as possible.
	uint8_t  virtual_on_off_switch;


	//  If both sides are off and one side turned on, we do a "real" power up.
	//  Do ctrl reset, call pu_init_xxx routines, etc.  If one side already on
	//  and the other side is turned on, we do a "fake" pwr up on the second side --
	//  just sound 5-beeps, do 8888's in displays etc.  pu_init rtns are NOT called.
	uint8_t  fake_pwr_up_intro_code;           // 0 = not in use.  Else set to 1 to start disp seq.


	//  F r y e r  M o d e 
	//  Overall operating mode of the fryer
	uint8_t  fryer_mode;

	#define fm_INIT_GO_MELT       0
	#define fm_MELT_MODE          1         //  Melt Mode or gentle heatup mode
	#define fm_COOK_MODE          2         //  Cooking mode
	#define fm_IDLE_MODE          3         //  Standby Idle mode
	#define fm_CLEAN_OUT_MODE     4         //  Clean-out mode -- water & chemicals to clean frypot

	#define fm_MAX_FRYER_MODE  4

	uint8_t  fryer_submode;   //  state within the current fryer_mode

	//  Cold-start Heat-up:  we have special handling for things like the 
	//  ready range (Low Temp display) on cold start or after filtering.
	uint8_t  cold_start_heatup;
	#define COLD_START_TMP_F  240  
	
	uint8_t  low_tmp_condition;      //  TRUE: show "LOW TEMP" and block cook cycles 
	#define COLD_START_OK_TMP_RANGE 5      //  Cold start or after filter: LOW TEMP if < setpt-5
	#define NORMAL_OK_TMP_RANGE 15         //  Normal operation: LOW TEMP if < setpt-15
	#define COOKING_OK_TMP_RANGE 45        //  While Cooking: LOW TEMP if < setpt-45

	//  l o w   t e m p   /   o k   t o   c o o k ?
	//  Normally we won't let the user start a cook cycle if we have a LOW TEMP condition.
	//  However, we want to be a little lenient if we were above LOW TEMP when the user dropped
	//  the basket, but then dropped below before he hit the timer button.  Might have been
	//  borderline when dropped, or might have dropped and then user slow to press start btn.
	//  This timer specifically is monitoring how long it has been since we were in the 
	//  normal ok-to-cook range -- i.e. at or above setpt-15.  Anytime we are doing a 
	//  cold start heat-up the timer is forced to a high value.  Else if >= setpt-15, secs
	//  clk held at 0.  Else once we drop below setpt-15, seconds allowed to count up.
	//  (This variable is maintained by the cook mode routines -- not interrupts.)
	//
	//  For Example:  Currently not cooking and at Setpt-19, so we have "LOW TEMP".
	//  But "secs_since_ok_to_cook" is only up to 8 seconds, so we know we *just* transitioned
	//  to "low temp" (from "ok") so therefore we *will* let the user start the cook cycle.
	uint8_t  secs_since_ok_to_cook;
	#define LOW_TMP_COOK_OK_SECS  10   //  Allow 10-second grace period after we drop into LOW TEMP
	//  (Only for the "normal" LOW TEMP of Setpt-15 when nothing cooking)

	//  Thess flags kept up-to-date for all modes -- i.e. kept false if in Melt Mode, etc.
	uint8_t  cooking_cnt;            //  Number of timers actually cooking right now
	uint8_t  cooking_right_now;      //  TRUE --> this side cooking (fryer_mode == COOK)


	//  u s e r _ r e q _ f r y e r _ m o d e
	//  User I/O routines use this variable to request a manual transition,
	//  i.e. manual exit from Melt to Cook, user request Cook to Idle, etc.
	uint8_t  user_req_fryer_mode;


	//  f r y e r _ m o d e _ u r g e n t _ f l a g
	//  This flag is set by the fryer mode / cook state routines when some "urgent"
	//  condition exists that warrants overriding the normal user-io arbitration in the
	//  main loop to give control back to the "normal mode" user-io routine.  Generally, 
	//  this flag is set when we have an alarm or an end-of-cycle.  This is the means by
	//  which an alarm or eoc interrupts programming or configuration mode, for example, 
	//  until the alarm/eoc is acknowledged.  The main loop user-io arbitrator normally
	//  gives program modes a higher priority than the normal display mode, but when the
	//  "urgent" flag is set, the normal io routine will be assigned a very high priority.
	//
	//  Note: This flag is always reset at the top of the "do_fryer_mode_ctrl" routine, 
	//  and then is set, if needed, by the currently active fryer mode/cook state routine.

	uint8_t  fryer_mode_urgent_flag;      //  != 0  ==>  Fryer Mode ctrl routine
	//   has some urgent condition to report.

	
	uint16_t  fryer_mode_clk_16hz;    //  16 Hz upcount clock -- stops at 0xFFFF -- up to 
	//  68 minutes timing.  Use is up to current fryer mode.
	//  RESET TO 0 ON EACH POWER UP -- EVEN IF RESUMING SAME MODE, ETC.
	
	uint16_t  misc_clk_16hz_real_time;     //  16Hz Upcount -- reset to 0 at start of new cook cycle

	uint16_t  cook_idle_secs;    //  1 hz up-count clock -- held at 0 if below ready range

	//  Setpoint for this vat when in cooking mode
	int16_t   cook_tmp_setpt_f;            

	int16_t   prev_cook_tmp_setpt_f;      //  Used by cook state ctrl to recognize changes in cook setpt


	//  O i l   T e m p e r a t u r e   a n d   S t a t u s
	//  (These variables are kept updated by the analog routines)
	int16_t   oil_tmp_f;         //  Integer value
	int16_t   oil_tmp_f_4f;      //  Oil Tmp with 4 fractional bits
	int16_t   oil_tmp_deg_f_per_sec_8f;
	int16_t   oil_tmp_fast_deg_f_per_sec_8f;
	uint8_t   oil_tmp_status;    //  AINP_NORMAL, AINP_FAILED, etc.
	
	//  R e a d y   S t a t u s
	// The ready status code is determined by comparing the current oil temperature
	// against the ready range thresholds.  The ready range thresholds are defined in CookMode.c.
	// In particular, the defines are READY_RANGE_BELOW_F and READY_RANGE_ABOVE_F.
	uint8_t  ready_status_code;

	#define RSC_INIT          0        // "RSC" = "ready status code"...
	#define RSC_BELOW_READY   1
	#define RSC_READY         2
	#define RSC_ABOVE_READY   3

	uint8_t  ready_status_1hz_tick;

	//  For each prod BUTTON we'll keep track of whether or not that product is in "Ready" range,
	//  or how long it has been since it was in Ready range.  255 second timer for each pbtn,
	//  held at 0 when that product is currently in ready range, and allowed to count up once
	//  each second when out of ready range.  Prod might be "ready" when user drops basket, but
	//  if user is slow to press the start button it might otherwise look like "not ready" because
	//  dropped out of ready range by the time he hit start.  So for example, we might say "if
	//  this prod was in Ready range in last 10 seconds, then okay to start cook & consider it 'ready',
	//  even if we have actually dropped below ready range by the time the user hits the start btn".
	uint8_t  secs_since_ready_for_btn[NUM_PROD_BTNS];   //  indexed by BTN, 0..9
	
	//  I n p u t   S t a t u s   F l a g s
	//  These are *high-level*, debounced input status flags for this fryer.
	//  (These inputs are kept updated by the digital input routines.)
	uint8_t  input_status;
	//  These inputs updated by Digital Inputs routines
	#define fm_PWR_SW_IS_ON            (b7)      //  Soft Pwr switch monitor input (not interlock chain dependent)
	#define fm_HIGH_LIMIT_IS_OPEN      (b6)      //  Mechanical high limit -- open == 'overheated'
	#define fm_DRAIN_SW_IS_OPEN        (b5)      //  Drain valve switch or jumper wire is open

	#define fm_ELEMENTS_UP_OR_NO_DRAFT (b4)      //  Same input used for element tilt or vac switch:
	#define fm_ELEMENTS_UP             (b4)      //  ELEC: Heating Elements are up
	#define fm_NO_DRAFT                (b4)      //  GAS: Vacuum Sw/No draft -- Hood not on?

	#define fm_GAS_IGN_MV_INP          (b3)      //  MV input from gas ignition module


	//  O u t p u t s
	//  Outputs for this fryer.  These outputs are monitored and passed on to the
	//  actual outputs by the normal output control routines.     
	uint8_t  outp_ctrl_data;
	
	#define fm_HEAT_PRIMARY_ON    (b7)      //  Primary contactor / redundant valve
	#define fm_GAS_DRAFT_FAN_ON   (b6)      //  GAS: Draft fan on (Note: split has only one fan!)
	#define fm_GAS_IGN_MOD_ON     (b5)      //  GAS: Ignition Module on
	#define fm_HEAT_ON            (b4)      //  Regulating contactor

	#define fm_DRAIN_VALVE_OPEN   (b1)      //  These are local outputs
	#define fm_RETURN_VALVE_OPEN  (b0)

	#define fm_HEAT_OUTPS         (fm_HEAT_PRIMARY_ON+fm_GAS_DRAFT_FAN_ON+fm_GAS_IGN_MOD_ON+fm_HEAT_ON)
	#define fm_OIL_MGMT_OUTPS     (fm_DRAIN_VALVE_OPEN+fm_RETURN_VALVE_OPEN)


	uint16_t  heat_on_clk_10hz;            //  Main Heat (regulating contactor) on/off clocks
	uint16_t  heat_off_clk_10hz;     


	//  G a s   C o n t r o l   /   I g n i t i o n   S e q u e n c i n g
	//  These variables are used to implement the proper gas ignition sequence.
	uint8_t  gas_ctrl_state;
	uint8_t  gas_ctrl_substate;
	uint16_t  gas_ctrl_clk_16hz;
	
	#define  gcs_INIT                      0    //  Pwr up init
	#define  gcs_ALL_OUTP_OFF              1    //  "OFF" state -- all outputs off
	#define  gcs_FAN_OFF_WAIT_FAN_SW_OPEN  2    //  While fan still off, confirm fan sensor is open 
	#define  gcs_FAN_ON_WAIT_FAN_SW_CLOSED 3    //  Turn fan on, wait for fan sensor to close
	#define  gcs_FAN_GOOD_WAIT_IGN         4    //  Fan confirmed, turn ign mod on and wait for ign
	#define  gcs_IGN_GOOD_READY_TO_USE     5    //  Ign confirmed, pilot established and ready to use
	#define  gcs_GAS_CTRL_ERR              6    //  Ignition Error: Fan problem, ignition problem

	uint8_t  gas_ctrl_err_yn;        //  Set to YES when state machine detects an error condition

	uint8_t  gas_ctrl_failure_id;    //  If GAS CTRL ERR state, this identifies specific failure

	#define  gcfi_FAN_SENSOR_STUCK_CLOSED 1    //  Fan sw contacts stuck closed when fan off
	#define  gcfi_FAN_NO_RESPONSE         2    //  Fan on but fan sw contacts didn't close
	#define  gcfi_IGN_MOD_NO_FLAME_DETECT 3    //  Ignition attempted but no flame detect
	
	

	//  H e a t   C o n t r o l

	uint8_t  req_heat_system_enable;      //  Set TRUE or FALSE by heat control routine

	uint8_t  heat_ready_to_use;      //  Set TRUE or FALSE by the specific heat system control routine.
	//  For example, set TRUE by gas ctrl rtn when pilot flame is ready.

	uint8_t  heat_ctrl_method;       //  Melt Pulsing?  Cook/PID?  Standy/Idle?  E-Save?
	uint8_t  heat_ctrl_state;
	uint8_t  heat_ctrl_substate;

	uint8_t  heat_ctrl_tmr;          //  16 Hz countdown timer, stops at 0

	uint8_t  req_pc_factor;          //  Can have different PC factor while cooking, etc.

	int16_t   req_oil_tmp_setpt_f;
	#define fm_REQ_OIL_TMP_HEAT_OFF  0   // Special Tmp Code to request oil heat kept OFF

	uint8_t  hc_heat_duty_pcnt;      //  Calculated heat duty.  i.e. 25 = 25% on duty

	uint16_t  hc_pulse_on_10ths;      //  10ths of a second ON time for current temperature

	uint16_t  hc_pulse_off_10ths;     //  10ths of a second OFF time for current temperature

	int16_t   hc_off_max_oil_tmp_f;   //  Cook mode: We track peak temperature in between heat pulses
	
	uint16_t  hc_extra_on_10ths;      //  Cook mode: Add extra on time to 1st pulse when heat has
	//  been off for a while -- ie 1st pulse after overshoot.

	uint8_t  hc_rate_of_rise_adj_active;

	int16_t   hc_rate_of_rise_adj_f;  //  This is the Adjustment calculated for rate-of-rise compensation.
	//     working_tmp = measured_tmp + rate_of_rise_adj
	int16_t   hc_working_tmp_f; 
	
	uint8_t  hc_load_anticip_heat_required;    //  TRUE ==> Load Anticipation heating is currently required.


	//  " H e a t   F a i l "   m o n i t o r i n g
	//  Since the controls in an electric fryer run from a separate line cord than the
	//  heating elements, it is possible for the control to be running and be *thinking*
	//  that its heating when the big power cord is unplugged.  We will try to detect
	//  this situation by signaling an alarm if the vat has been heating for a long 
	//  time and doesn't see a corresponding increase in temperature.  This should
	//  also detect the situation where a gas fryer has a pilot flame and thinks it is
	//  heating, but the main valve has failed or the wire has come disconnected.
	
	uint16_t  hf_accum_monitor_10ths;      //  Accumulates elapsed time monitoring
	uint16_t  hf_accum_heat_on_10ths;      //  Accumulates "heat on" time
	int16_t   hf_starting_oil_tmp_f;       //  Oil temp at the start of the monitoring period

	uint8_t  hf_heat_failure_yn;          //  YES ==> failure to heat, signal an error

	

	//  E r r o r   S t a t u s
	uint8_t  sys_err_global;              //  TRUE ==> global error;  FALSE ==> error just this side
	uint8_t  sys_err_code;                //  Error code: 5, 6, 10, etc.
	uint8_t  sys_err_letter;              //  Associate letter: 'A', 'B', etc., or ' ' if unused
	int16_t  sys_err_data;                //  Optional data: a temperature or pressure reading, etc.
	
	uint8_t  err_report_step;
	uint8_t  err_report_substep;
	#define  ERS_NEW_ERROR  1          //  Brand new error code, w/ audible -- not yet acknowledged
	#define  ERS_USER_ACKD  2          //  User has acknowledged -- ok to silence the alarm

	uint8_t  prev_sys_err_code;           //  Error code last time we checked (or from prev power down)

	uint8_t  sys_err_requires_heat_shutdown;

	//  Error tracking variables
	uint8_t  oil_tmp_too_hot_cnt;         //  Used to monitor temperature "too hot" error

	uint8_t  oil_tmp_sensor_error_yn;     //  pot (oil) tmp sensor failed

	// >>> Not needed for LOV/EE ARM hardware.	  
	//     uint8_t  oil_tmp_circuit_fault_yn;    //  Tmp Circuit fault -- divider & tmp input disagree

	uint8_t  oil_tmp_too_hot_error_yn;    //  pot temperature too high

	uint8_t  high_limit_error_yn;         //  Mechanical high limit detection
	uint8_t  high_limit_error_letter;     //  At instant H/L opens, note the situation (in this order):
	//  C = Cooking right now, F = Filtering right now,
	//  Y = User said "YES" to Is Pot Filled less than 5 minutes ago
	//  D = Autofilter, control detected oil filled less than 5 minutes ago
	//  A = At or Above 300�F, B = Below 300�F

	//uint8_t  oil_level_sensor_error_yna[2];   //  Yes/No/Ack: One for each level sensor in vat: [0] = left, [1] = right
	//uint16_t  secs_since_level_sensor_err_ackd; // After ackd, we'll let err msg repeat every few hours...

	uint8_t  recovery_test_error_yna;     //  Timed heatup 250-300�F failed to complete in time (Yes/No/Ackd)

	uint8_t  drain_open_error_yn;         //  Manual Valve Only: Drain switch is open when it shouldn't be...

	uint8_t  drain_jumper_missing_error_yn;  //  Motorized Valve: Need a loop of wire in the drain switch interlock position

	uint8_t  elements_are_up_error_yn;    //  ELEC: Elements are tilted up when they shouldn't be

	//  Manifold Pressure too high: All controls see the same "pressure too high" bit from AIF bd.
	//  Only control using filter sys will signal error.  Else Vat #1R if nobody or RTI using filter.
	//uint8_t  err_pressure_too_high_yna;        //  Error on transtion from "ok" to "pr lmt tripped"
	//uint8_t  err_pressure_too_high_user;       //  ctrl 1, 2, 3, 4, 5; 6=JIB FILL; 7=RTI; 0=nobody.
	//uint8_t  err_pressure_too_high_psi;        //  err subcode = pppppuuu  (PSI 0..31 and filter user)
	//uint8_t  prev_pressure_limit_tripped;      //  Pressure too high/ok status from previous check
	
	//uint8_t bulkDisposeError;						// Software overpressure condition error tripped by 3 failed
	//uint8_t prev_bulkDisposeError;				// dispose attempts.  Input: PSI reading from AIF board converted
															// to pressure status.

	uint8_t  is_pot_filled_code;          //  0 = not in use. 
	#define ipf_NEED_CONFIRMATION     1     //  Drain open ==> set to "need confirmation"
	#define ipf_ASK_IS_POT_FILLED     2     //  Asking user "Is Pot Filled?"
	#define ipf_KEEP_OFF_UNTIL_FILLED 3     //  If response = "NO": set to 2 for "Turn Off Until Filled".
	
	//  High Limit -- Possible Causes?
	//  If high limit occurs within 5 minutes of end of an autofilter where the control
	//  detected the oil return, we'll log E-10D.  If within 5 minutes of user saying
	//  "YES" in response to "IS POT FILLED?" we'll log E-10Y.  When either of those
	//  events occur we'll reset this clock to 0 and set the code to "D" or "Y".
	//  NOTE: Includes any "Is Pot Filled" prompt -- not just with AutoFilter.
	uint8_t  possible_high_limit_cause_code;     //  'D'etected by ctrl or 'Y'es to Is Pot Filled
	uint16_t  possible_high_limit_cause_secs;
	
	#define phlc_MAX_SECS  (5*60)      //  Must be <= this time in order to "blame" event for H/L
	#define phlc_CODE_A_TMP (300)      //  E-10A: oil temp was at or above 300�F;  E-10B if below.


	//  F i l t e r   M o n i t o r i n g

	//  Filter Mode: Manually activated by press-and-hold filter button
	uint8_t  filter_btn_activated;             //  TRUE ==> push & hold to activate "Filter Yes/No" confirmation
	uint8_t  filter_btn_push_and_hold_clk_16hz;
	
	//  Filtering status variables -- when do we need to filter?

	uint8_t  filtering_needed;	//  TRUE when we have reached/exceeded our filter allowance,
										//  or when idle for X minutes even if we haven't reached allowance.

	uint8_t  wantFilterSysCtrl;        // Replaced ready_to_filter with this variable.
                                      // Request use of filter system.

	uint8_t  hasFilterSysCtrl;         // Low level comm. routines set this variable to true if
                                      // this vat is wanting filter system control and no other vats are
                                      // currently using the filter system.  Once set to true the vat
                                      // can proceed with filter prompting or filter menu.

   uint8_t  wantFilterPrompt;         // Conditions are right to trigger filter prompt message.  Still
                                      // need to have control of filter system to actually display prompt.


     uint8_t  recovering_after_filter;     //  Set TRUE after filter, until we hit Setpt-5.  While one
                                        //  vat recovering, we don't let another vat ask "Filter Now?"

     // The following two variables are described in Filter.h. 
     uint8_t  manualFilteringInProgressYN;

     // manualFilterDrainOpenClk16hz
     // The timer interrupt routine increments this clock every 1/16th of a second if it sees the
     // drain is currently open.
     //
     // This clock accumulates time that the drain is open, as an indication that the oil is being
     // drained and consequently that filtering is being performed.  It accumulates time over multiple
     // periods of opening and closing the drain -- as often occurs in normal filtering of the fryer.
     //
     // When the power switch is OFF and the "drain open" clock has accumulated sufficient open time,
     // the "monitorManualFilterOperations1Hz()" function resets the filter usage.
     //
     // When the manual filter operation is complete, this "drain open" clock is reset to 0,
     // so that a new opening of the drain valve starts a new accumulation of time.

     uint16_t  manualFilterDrainOpenClk16hz;
     
     #define MIN_TIME_TO_DRAIN_OIL_16THS  (20*16)
     
     
     //  F i l t e r   P r o m p t   C o d e
     //  These are special prompts related to the filter system
     uint8_t filter_prompt_code;                //  0 ==> no prompt active
     uint8_t filter_prompt_subcode;

     #define fpc_INACTIVE               0    //  Prompt code 0 ==> no prompt in progress
                             
     #define fpc_FILTER_IN_USE          1    //  Can't activate Filter Menu: filter already in use

     #define fpc_ASK_FILTER_NOW         2    //  "FILTER NOW" "YES/NO"

#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
     // The feature that passes "Open Purge Valve" prompt responsibility from ctrl to ctrl is disabled.
     #define fpc_ASK_OPEN_PURGE_VALVE   3    //  "OPEN PURGE VALVE" "CONFIRM"
#endif
     
	//  "aif" is used here in the Automatic Intermittent Filter sense -- not related to AIF board.
	//  Note "cooks" cnt vs. "cooks ended" cnt.  We filter after the *end* of the 12th load (typ.).
	//  Its possible to have started a 13th or 14th load, etc., before 12th load ends and triggers
	//  the "Filter Now?" prompt.  (Also, 12th load to stop might not be same load as 12th started.)
	
	uint8_t  cooks_started_since_filtered; 	//  Count of aif-enabled cook cycles since last filtered.
	//  This count incremented at START of cook cycle.

	uint8_t  cooks_ended_since_filtered;  	//  Count of aif-enabled cook cycles since last filtered.
	//  This count incremented at END of cook cycle.

	uint8_t  filter_prompt_trigger;	//  Cook cycle cnt that will trigger "Filter Now?" prompt.
	//  Starts out at "sys.filter_global_cycles" value, but can be
	//  extended, multiple times, if user declines to filter

	uint8_t  filter_declined_cnt;     //  Number of times user has been presented "FILTER NOW? YES/NO"
	//   and user has selected "NO", in order to keep on cooking.
	uint8_t  cooks_when_declined;     //  Number of accumulated cook cycles when user last declined to filter

	uint16_t  last_filter_cdate;      //  Date and time of the most recent filter operation.
	uint16_t  last_filter_ctime;      //  Date/Time captured at END of filter operation

	uint16_t  filter_clk_idle_secs;   //  Currently how long we've been idle
	//  (since last cook cycle, or since last filter decline, etc)

	//  Users seem to rarely use the proper "Dispose" function and instead do a 
	//  "Drain to Pan" followed by a "Fill From Bulk" or a manual fill from new oil jugs.
	//  Sometimes they don't even do a Drain to Pan -- they just pull the drain handle 
	//  open and tolerate the resulting E-15 error until the vat is drained.
	//
	//  We will try to detect these situations so we can count Drain to Pan's that
	//  aren't followed by Fill From Pan's as Dispose operations.  "drained_to_pan_but_
	//  not_returned" will be set TRUE when a Drain To Pan is performed, or when we
	//  drain the oil as part of an AutoFilter or Maintenance filter, or when the
	//  user pulls the drain handle for 10+ seconds with an E-15 and we see the main
	//  probe "air cooling".  The "drained_to_pan_but_not_returned" flag will be
	//  set FALSE if a subsequent Fill From Pan is performed, or if we believe the
	//  vat to be refilled at the end of an AutoFilter or Maintenance Filter.
	//  
	//  However, if "drained but not returned" is TRUE and the user powers up into
	//  normal Melt Mode and is asked "IS POT FILLED?", and the user replies YES, and
	//  the oil temperature is relatively cold, then we will count this as another
	//  Dispose operation.  We don't need to monitor whether user did a Fill From Bulk
	//  or manually filled with jugs of oil, etc.  If we drained the oil, and we
	//  never pumped it back up, and later we ask "IS POT FILLED?" and user indicates
	//  that it is, we'll count a dispose.  We DO qualify that the oil temperature
	//  must be "cool" to count as a dispose so that if user picked up the drain pan
	//  and poured it back in (hot), we would NOT count a dispose.
	uint8_t  drained_to_pan_but_not_yet_returned;   //  Set TRUE by performing "Drain to Pan".  
	//  Cleared by "Fill from Pan", etc.
	#define dtpbnyr_NEW_OIL_MAX_TMP_F  150
	
	//  In OilMgmt 1Hz Routine:  If user manually opens the drain for 10 seconds
	//  when NOT officially in a filter operation, we'll set the "drained but not
	//  yet returned" flag.  User could turn vat off, pull the drain handle open,
	//  and drain the oil (for disposal) while ignoring the E-15 error.  
	uint8_t  drain_open_clk_1hz;     //  Monitored by "oil mgmt 1hz" routine


	
	//  A u t o F i l t e r   O i l   R e f i l l   M o n i t o r i n g
	//  These variables are only updated during AutoFilter operations.  We monitor the
	//  temperature activity on the main temperature probe to try to detect when the
	//  oil has drained below the main temp probe, and when it has been pumped back above it.

	int16_t  af_main_probe_min_tmp_f_4f;      //  Min temp seen on main tmp probe during fill 
	int16_t  af_main_probe_above_min_f_4f;    //  Have we increased above minimum temperature?

	uint8_t af_main_probe_x_above_min_hits;  //  Once each sec: are we X deg above min?

	uint8_t af_main_probe_refill_status;     //  Monitoring oil refill during AutoFilter.
	//  USES SAME rs_xxxx CODES AS DEFINED ABOVE FOR LEVEL SENSORS



	//  O i l   M a n a g e m e n t

	// *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** 
	//  NOTE: We normally will resume the oil_mgmt_mode at power up.  However, we
	//  don't want to resume a trashed out oil_mgmt_mode, or "resume" whatever mode
	//  happens to be in memory on a new control or one that was just reflashed, so
	//  we will keep a second copy and an "inverse" copy of the oil_mgmt_mode down below.
	//  At pwr up, if all three variables match up, then we will resume the oil_mgmt_mode
	//  -- with the "stopped" flag set -- and will presume all variables in between
	//  have survived the power down as well.  If all three DON'T match up at
	//  power up, then we will reset the oil_mgmt_mode to "not in use", and will set
	//  the "need 'Is Pot Filled?'" flag to TRUE.

	uint8_t oil_mgmt_mode;            //  Redundant copies -- see below v v v

	// Filter & Add Oil states (all in one state machine)
   #define PWR_UP_INIT                0

   #define FILTER_IDLE                1         //  Spend most of our time here
   #define USER_POLISH                2
   #define QUICK_FILTER               3         //  These are the "filter action" states,
   #define MAINTENANCE_FILTER         4         //  where we are actually in the middle
   #define DISPOSE                    5         //  of doing something.
   #define FILL_POT_FROM_PAN          6
   #define DRAIN_POT_TO_PAN           7
   #define CLEAN_OUT                  8

   // Special oil mgmt mode:  If user manually filters code will track it.  But this is not
   // considered to be a "standard" oil mgmt mode as the filter menu is not used.  So,
   // it is not considered an action state and is outside of the normal 1-8 steps.
   // DON'T INCREMENT THE MAX_OIL_MGMT_MODE TO INCLUDE THIS VALUE!
   #define MANUAL_FILTER              9

	//  Range of states where we are actually doing something and need "Req to Use".
	//  Also, states we might want to resume in the event of a power loss, or user turns pwr sw off/on.
   #define FIRST_OIL_MGMT_ACTION_STATE            2
   #define LAST_OIL_MGMT_ACTION_STATE             8

   #define MAX_OIL_MGMT_MODE  8

	//  State machine for the current oil_mgmt_mode.
	//  For example, Mode = AutoFilter: States = Skim, Confirm, WaitPan, Drain, Wash, etc.
	uint8_t omm_state; 
	uint8_t omm_substate;

   uint8_t numberOfFillAttempts;		// While filtering: how many times have we performed "filling" step?

	uint8_t oil_mgmt_stop_code;      //  Normally 0 to allow filter/oil_mgmt to proceed.
	//  Code >= 1 freezes current oil mgmt mode and shuts down
	//  all valves, pumps (like e-stop) until user indicates
	//  to resume filter or to cancel the filter.

	#define sc_STOPPED            1 
   #define sc_ASK_CONTINUE       2
   #define sc_ASK_QUIT           3

	uint8_t oil_mgmt_stop_code_cause;          //  Reason we are stopped
	#define scc_ON_OFF_BTN             1    //  User pressed the On/Off button while filtering (panic stop?)
	#define scc_PWR_LOSS               2    //  Power loss, or user pressed master power switch

	uint16_t oil_mgmt_clk_16hz;       //  Up Counting 1/16 second resolution


	//  F i l t e r   M e n u   C o d e
	//  Filter Menu activated by pressing and holding a Filter button  
	uint8_t filter_menu_code;                  //  0 ==> Filter Menu not active
	uint8_t filter_menu_subcode;
	
	#define fmc_INACTIVE               0

	#define fmc_MENU_TITLE             1    //  Brief "FILTER MENU" display
   #define fmc_ASK_QUICK_FILTER       2    //  1.QUICK FILTER
   #define fmc_ASK_MAINTENANCE_FILTER 3    //  2.MAINTENANCE FILTER
   #define fmc_ASK_DISPOSE            4    //  3.DISPOSE
   #define fmc_ASK_DRAIN_TO_PAN       5    //  4.DRAIN
   #define fmc_ASK_FILL_FROM_PAN      6    //  5.FILL FROM PAN
   #define fmc_ASK_QUIT               7

	#define fmc_EXITING_MENU           8

	#define fmc_MAX_VALUE              8

   #define fmc_FIRST_MENU_ITEM  (fmc_ASK_QUICK_FILTER)
	#define fmc_LAST_MENU_ITEM   (fmc_ASK_QUIT)


	#define	MIN_POLISH_TIME					5*60
	#define  MAX_POLISH_TIME					120*60
	


	//  " f i l t e r _ s t a t e "   r e d u n d a n t   c o p i e s
	//  These variables must be updated each time the vat.filter_state variable is
	//  updated.  At power up, these redundant copies are checked as a verification
	//  that the filter_state variable contains a valid value.  If so, then the
	//  indicated filter_state is resumed.  This prevents users from escaping from
	//  a filter sequence by turning the main power switch off and back on.
	uint8_t oil_mgmt_mode_copy;           //  Copy of the "oil_mgmt_mode" variable above
	uint8_t oil_mgmt_mode_complement;      //  Bit-wise complement of "oil_mgmt_mode"
	
	// *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** *** 
	

	//  C l e a n   O u t
	#define CLEAN_OUT_16THS (60*60*16)       // 60 minutes * 60 secs/min * 16 ticks/sec



	//  Init values for sys.oil_drain_secs, sys.oil_fill_secs, sys.oil_wash_secs

   // The MOV vats are a little deeper than the LOV vats so give more time to drain.
   // The vats size was inbetween a standard LOV vat and a fish vat.
   // Increased the full time from 25 to 30 and the split time from 20 to 25.
   #define FULL_VAT_DRAIN_SECS  (30)		// wait while shortening is emptying from pot,
   #define SPLIT_VAT_DRAIN_SECS (25)		//  then start the "wash" step

   // TAL 2020/09 -- I am guessing at these values.
	#define FULL_VAT_WASH_SECS   (60)		// Wash step = filtering the oil w/ drain open.
	#define SPLIT_VAT_WASH_SECS  (45)

   // TAL 2020/09 -- I am guessing at these values.  This is the time where the "Is Pot Filled?"
   // prompt will activate.  Set these longer than normal.  User can press button to advance sooner.
	#define FULL_VAT_FILL_SECS   (80)		// Filling: how long to fill an empty vat.
	#define SPLIT_VAT_FILL_SECS  (60)		// (but user can cancel out sooner than this)
	

	//  Activated from "Filter Now? Yes No" prompt?
	//  We might do things slightly differently depending on whether this AutoFilter was
	//  activated from the "Filter Now?" prompt or was manually activated from Filter Menu.
	uint8_t  af_activated_from_filter_now_prompt;   //  TRUE ==> said YES to Filter Now?
	//  FALSE ==> activate via Filter MENU
	
#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
   //GJS  This variable is set whenever a filter operation requests the user to close the purge valve.
   //   It is used to determine if the "open purge valve" message should be displayed after the filter
   //   menu is exited.
   //   When a filteration occurs that closes the purge valve, this flag will get set.  It will also
   //   trigger the communications to send the ID of the vat that requested it to all of the other
   //   controls.  Upon exiting the filter menu and after a set delay (around 20 seconds), if the
   //   comms. ID matches the same as the vat that receives the message, the "open purge valve"
   //   message will display.  If, at any time after extiting the filter menu, but before the delay
   //   expires, another filter operation on a different vat commences, that control will change the
   //   ID of that gets passed around.  Also, if this variable is set but we receive an ID other than
   //   our own, we'll clear this value and the delay timer.
   uint8_t filter_open_purge_valve_msg_status;  //filter_purge_valve_requested_close; //?
#endif




	//  P r e s s   a n d   H o l d . . .
	//  These variables are used to monitor "press and hold" functions, 
	//  ie press and hold Timer button to cancel a cook cycle...

	uint8_t  p_h_function_code;      //  > 0  ==>  no "press and hold to stop" in progress

	uint8_t  p_h_function_tmr_16hz;  //  16 Hz countdown, stops at 0

	uint8_t  p_h_function_key;       //  Key being held to perform the special function

	//  M f g   T e s t   M o d e
	//  We need to run each side independently during Mfg test mode
	uint8_t  runtest_step;


	//  A c t i v i t y   L o g
	//  Each "vat" record has variables that monitor fryer mode, inputs, outputs,
	//  filter status, error code, etc.  The activity log monitoring routine
	//  compares current inputs, outputs, etc., to "alog_mgr inps, outps", and
	//  automatically logs events when an input or output changes state.
	uint8_t  alog_fryer_mode;
	uint8_t  alog_oil_mgmt_mode;      //  Oil Mgmt states
	uint8_t  alog_input_status;
	uint8_t  alog_outp_ctrl_data;
	uint8_t  alog_oil_tmp_f;
	uint8_t  alog_low_tmp_condition;
	
	uint8_t  alog_vat_io_status;		// Activity Log version of vat I/O information.
	uint8_t  alog_prev_vat_io_status;
	
	//  R e c o v e r y   T i m e s
	//  These variables are used to automatically time the heat-up from 250�F to 300�F
	//  for each cold start. 
	uint8_t  recovery_test_state;
	#define  rts_INIT            0
	#define  rts_WAIT_START_TMP  1    //  Waiting to reach start temp (250)
	#define  rts_TIMING          2    //  Timing right now
	#define  rts_COMPLETE        3    //  Reached ending temp (300) or max time -- clock now frozen
	#define  rts_QUIT            4    //  Had to quit -- pwr off/error during test, etc
	#define  rts_WARM_START      5    //  Couldn't time heatup -- too warm at pwr up
	
	uint16_t  recovery_test_secs;     //  Inc by ISR when recov state == TIMING
	
	uint16_t  last_recovery_test_secs;     //  MSB = 1 ==> Test was QUIT before reaching end temp
	
	uint8_t  consec_recovery_faults_cnt;    //  OK, or one bad, or two bad (signal repeating fault msg)
	
	uint16_t  recovery_fault_msg_delay_secs;
	#define RECOVERY_FAULT_REPEAT_SECS (60*60)   //  repeat each hour.

} vat_data_type;


#if 0	// SHARED PURGE PROMPT MGMT IS DISABLED.  Each filter operation does its own Close/Open prompts.
     enum eOPEN_PURGE_MSG_STATUS
     {
      PURGE_MSG_CLEARED = 0,            // When the control has not indicated it was the last control to close the purge valve.
      PURGE_MSG_OWNED_BY_ANOTHER_CTRL,  // When another vat on the network will be responsible for showing the "open purge valve" message.
      PURGE_MSG_REQUESTED,              // When the control has requested that the purge valve be closed, but has not yet updated the MovCom Master Packet.
      PURGE_MSG_MOVCOM_ACKNOWLEDGED,    // When the control has updated the Master Packet that it is the last vat to indicate the purge valve is closed.
      PURGE_MSG_USER_ACKNOWLEDGED,      // When the user confirms that the purge valve is opened.
      NUM_PURGE_MSG_STATUSES
     };
#endif


// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//
//                            C o o k i n g   T i m e r 

//  The stictly seconds timer is typically started at xxx:99 (for 100 Hz tick rate). 
//  The TimedOut bit is set to 1 when the timer has counted down to 00:00.99.
//  Also, this timer maintains elapsed seconds (clock time).
typedef struct
{
	uint8_t	status;			//  Status byte -- uses TMR_RUNNING & TMR_TIMED_OUT bits
	
	uint16_t secs;          //  Seconds countdown (65535 seconds = 18 hrs 12 min 15 secs)
	uint8_t  ticks;         //  BYTE size ticks (100hz) -- max load comp would be 255/100's
	
	uint8_t  new_ss_flag;   //  Set to TRUE by Tmr ISR each time ss changes.
	//  May be monitored and cleared by application code as needed.
	
	uint16_t elapsed_secs;  //  Tracks elapsed seconds (clock time) since timer was started.
	//  (Basically, every time secs counts down, elapsed_secs counts up)
	//  Used to adjust time when switching products in first 60 seconds...

}  cooking_tmr_type;



// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//                       c o o k _ t m r _ t y p e

//  We need one of these structures for each cook cycle that can be running. 
//  (i.e. one structure for each timer button)
typedef struct
{
	uint8_t                prod_idx;      //  What is the index (0-39) of the product being cooked.
	uint8_t                prod_btn_num;  //  What product button (0..9) is this product assigned to
	
	uint8_t                cook_state;    //  Cook State (CS_NOT_COOKING, CS_COOKING)
	uint8_t                cook_substate; //  Substate of the present Cook State

#ifdef COOK_INTERVALS_SUPPORTED
    // Interval tracking is needed during cooking.
    uint8_t cook_intvl_index;      // Index numbering: 0..PROD_REC_MAX_INTVL.
    interval_type *cook_intvl_ptr; // Points to cooking product's current interval (time, temp) settings.
#endif

	cooking_tmr_type       cooking_tmr;        //  Cooking timer, load compensated
	int16_t                deg_f_below_lc_ref;
	uint8_t                lc_adj_ticks_per_sec; 
	int16_t                lc_accum_100th_sec_bucket;    //  Lonworks triggers VE_Timer_Update after accum XX seconds
	uint16_t               cooking_clk_16hz_real_time;
	uint8_t                load_anticip_heat_required;   //  TRUE: Cooking, and in 1st X secs of cook cycle
	//  FALSE: Not Cooking, or past 1st X secs of cook
	//  Alarms
	uint8_t                alarm_active;       //  > 0 ==> alarm is currently active (1=Duty1, 2=Duty2, etc.)
	uint8_t                alarm_active_secs;
	uint8_t                alarm_eoc_signal_cnt;    //  8hz upcount alarm auto-cancel clock, incr by DISPLAY rtns
	//  Reset to 0 by cook mode rtns at start of alarm or eoc.

	//  Quality Timers
	uint8_t                quality_tmr_prod_num;    //  Product number being timed by Quality Timer
	uint8_t                quality_tmr_state;  //  State: Not-in-use, Timing, or EOC
	uint8_t                quality_tmr_substate;
	int16_t                quality_tmr_secs;   //  Countdown seconds -- KEEPS GOING BELOW 0!
	// (If pwr up w/ Q Tmr running & timed out, we can see
	//  how long ago it hit 0 -- discard if > 30 minutes past EOC?)

	//  Timer Button: All Timer Button activations are monitored as a push-and-hold.
	//  If released quickly, then "push-and-release" function performed.  Else if held
	//  long enough, "push-and-hold" function performed.
	uint8_t                tmr_btn;            //  Key code for corresponding Timer button
	uint16_t               tmr_btn_led;        //  misc_leds Bit mask for Timer button LED
	
	uint8_t                tmr_btn_activated;       //  Set TRUE when we first see tmr btn has been pressed.
	uint8_t                push_and_hold_clk_16hz;  //  Reset to 0 when we see tmr btn. Counts up at 16hz.

	char                   *tmr_disp_ptr;      //  Points to 4-digit timer display
	uint16_t               tmr_colon_leds;     //  Bit mask for main_disp.dec_pts

} cook_tmr_type;


#define ALARM_ACTIVE_SECS_MAX 0xff

// - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - 
//
//                       c o o k _ g r o u p _ t y p e
//
//  This structure manages a group of cooking timers.  In this case, each side of the
//  fryer has two cook timers that are managed together -- sharing a dedicated product
//  settings (when operating in dedicated mode), etc.

typedef struct
{
	//  C o o k i n g   S t a t e   M a c h i n e s
	//  Declare an array of "cooking" data structures, one for each timer.
	//  We have up to two timers (two baskets) on each side, with the left one being
	//  cook_tmr[0], and the right one being cook_tmr[1].
	#define NUM_COOK_TMRS_PER_GROUP  (2)
	#define MAX_COOK_TMR_PER_GROUP   (NUM_COOK_TMRS_PER_GROUP-1)
	cook_tmr_type  cook_tmr[NUM_COOK_TMRS_PER_GROUP];

	//  D e d i c a t e d / M u l t i c o o k
	//  Each side may be dedicated to a single product, or may be set to allow
	//  selection of any temperature-compatible product
	uint8_t  tmr_mode;
#define TM_MULTI      0            //  Shows "----". Must select product btn, then press Timer btn
#define TM_DEDICATED  1            //  Dedicated product already displayed. Just press Timer btn.
#define TM_MAX_VALUE  1

	uint8_t  dedicated_prod_btn_idx; //  Dedicated product *button* index (0..9) (NOT prod num...)

	//  Any Cook Alarm, Cook End-of-Cycle, or Quality Timer End-of-Cycle?
	uint8_t  any_alarm_or_eoc_right_now;

	//  Are any cooking products on this side still in first X seconds (load anticipation period)?
	uint8_t  load_anticip_heat_required;

	uint8_t  cooking_cnt;            //  Number of timers actually cooking right now
	uint8_t  quality_tmr_cnt;        //  Number of timers actually running quality tmr right now

	vat_data_type *vat_ptr;       //  What vat owns this timer group?
	//  Full Vat Mode: right_vat owns both timer groups
	//  Split Vat Mode: left_vat owns left_side, right_vat owns right_side
} cook_group_type;


#endif // MYDEFS_H_

/*  end of file  */



