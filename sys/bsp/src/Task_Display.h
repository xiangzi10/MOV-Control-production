/*
// Task_Display.h                       (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Tim Landwehr, Henny Penny Corporation

//  Ported to ARM
//  CM3 by:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//
//
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/
#define  FILE_dmArmDotMatrix_H

// macros
//
// Display High Level Task Constants and Macros
#define DISPLAYHL_TASK_STACKSIZE (configMINIMAL_STACK_SIZE + 64)
#define DISPLAYHL_TASK_PRIORITY  ( tskIDLE_PRIORITY + 7 )

//  D o t   M a t r i x   D i s p l a y s
//  This data structure manages a single "dot matrix display" area.
//  The Tiger control has four such displays, each consisting of a horizontal
//  block of individual dot matrix modules, or a similar arrangement of
//  discrete LED's.

//  "DMD" = "Dot Matrix Display"
#define dm_NUM_COLS     75      //  Display has 75 dots across (visible)
#define dm_NUM_ROWS      7      //  Display has 7 rows of dots
#define dm_BYTES_PER_ROW 11     //  75 cols ==> 10 bytes, but we'll use 11. (*See Note 1)
#define dm_MAX_COL  (dm_NUM_COLS-1)
#define dm_MAX_ROW  (dm_NUM_ROWS-1)
#define dm_MIDDLE_COL   (dm_NUM_COLS/2)   //  i.e. col 37 is the midpoint of 0..74
#define dm_RIGHT_COL    dm_MAX_COL
#define dm_CENTER_COL   (dm_NUM_COLS/2)
#define dm_LEFT_COL     0
#define NUM_DOT_ROWS 14
#define MAX_DOT_ROW (NUM_DOT_ROWS - 1)

//  H a r d w a r e   A s s i g n m e n t s

//  Each 65x7 display has it's own, dedicated ULN 5891 row driver.
//  These defines match the 5891 outputs to the rows.

#define DOT_ROW_DRVR0 0x01    //  Top row of the matrix display
#define DOT_ROW_DRVR1 0x02
#define DOT_ROW_DRVR2 0x04
#define DOT_ROW_DRVR3 0x08
#define DOT_ROW_DRVR4 0x10
#define DOT_ROW_DRVR5 0x20
#define DOT_ROW_DRVR6 0x40    //  Bottom row of the matrix display

//  N U M B E R   B U T T O N   L E D S
//  LED's for the 10 number buttons

// extern uint16_t  numberButtonLeds;

#define  N1_BTN_LED      0x8000
#define  N2_BTN_LED      0x4000
#define  N3_BTN_LED      0x2000
#define  N4_BTN_LED      0x1000
#define  N5_BTN_LED      0x0800

#define  N6_BTN_LED      0x0400
#define  N7_BTN_LED      0x0200
#define  N8_BTN_LED      0x0100
#define  N9_BTN_LED      0x0080
#define  N10_BTN_LED     0x0040


#define NUMERIC_KEYPAD_LEDS (N1_BTN_LED+N2_BTN_LED+N3_BTN_LED+N4_BTN_LED+N5_BTN_LED+\
                             N6_BTN_LED+N7_BTN_LED+N8_BTN_LED+N9_BTN_LED+N10_BTN_LED)

//  TABLE OF BIT MASKS FOR LEDS FOR THE NUMBER BUTTONS 1..10 (accessed by 0-based index 0..9)
// #ifdef FILE_dmArmDotMatrix_C
// const uint16_t NumberBtnLed[10] =
//           { N1_BTN_LED, N2_BTN_LED, N3_BTN_LED, N4_BTN_LED, N5_BTN_LED,
//             N6_BTN_LED, N7_BTN_LED, N8_BTN_LED, N9_BTN_LED, N10_BTN_LED };
// #else
// extern const uint16_t NumberBtnLed[10];
// #endif

#define  LEFT_PROD_LEDS  (N1_BTN_LED + N2_BTN_LED + N3_BTN_LED + N4_BTN_LED + N5_BTN_LED )
#define  RIGHT_PROD_LEDS (N6_BTN_LED + N7_BTN_LED + N8_BTN_LED + N9_BTN_LED + N10_BTN_LED )
#define  ALL_PROD_LEDS  (LEFT_PROD_LEDS + RIGHT_PROD_LEDS)

//  A C T I O N   B U T T O N   L E D S
//  LED's for the "Action Buttons" -- the ATM style buttons

// extern uint8_t ActionBtnLeds;

#define  A1_BTN_LED      0x80
#define  A2_BTN_LED      0x40
#define  A3_BTN_LED      0x20
#define  A4_BTN_LED      0x10
#define  A5_BTN_LED      0x08
#define  A6_BTN_LED      0x04


//  M I S C   L E D S
//  LED's for other buttons, heat led, pressure led, etc.

// extern uint8_t MiscLeds;

#define  INFO_BTN_LED         0x80
#define  MENU_BTN_LED         0x40

#define  HEAT_ON_LED          0x20
#define  PRESSURE_ON_LED      0x10



//  B l i n k   T i m i n g
//  These bit masks may be used with the blink_tmr to determine the
//  blink ON and OFF cycles.  A reference bit = 1 normally indicates
//  the ON phase for the indicated blink rate.
//
//  Example:  We want to blink the "X" led twice per second.
//  Assuming the led bit is turned off unless we say otherwise:
//
//    if ( blink_tmr & BLINK_2HZ )  BIT_SET( leds, X_LED );
//
//  The values defined below are based on an 8Hz display update rate
//  (ie bln_tmr incremented 8 times per second.)

// extern uint8_t  dmBlinkTmr;          // Snapshot of BlinkTmr -- at top of Main Loop

#define BLINK_TMR_HZ  8

#define BLINK_4HZ  0x01
#define BLINK_2HZ  0x02
#define BLINK_1HZ  0x04
#define BLINK_1SEC 0x08
#define BLINK_2SEC 0x10
#define BLINK_4SEC 0x20

//  The blink timer CAN be used to generate message sequences,
//  provided the "set_blink_tmr()" routine is used to reset the timer.
//  The following definitions may be used to reload the timer or to
//  test the time remaining in the blink timer.
//
//  REMEMBER... the blink_tmr DOES NOT stop at 0!
//  Code using blink_tmr countdown will have to look for rollover
//  (--> 0xFF, etc) to detect the "end" of the timed sequence.

#define BLINK_FOUR_SEC_REM    (BLINK_4SEC-1)
#define BLINK_TWO_SEC_REM     (BLINK_2SEC-1)
#define BLINK_ONE_SEC_REM     (BLINK_1SEC-1)
#define BLINK_HALF_SEC_REM    (BLINK_1HZ-1)
#define BLINK_QTR_SEC_REM     (BLINK_2HZ-1)
#define BLINK_EIGHTH_SEC_REM  (BLINK_4HZ-1)

enum{
  dmPRINT_LEFT = 0,
  dmPRINT_CENTER,
  dmPRINT_RIGHT
};

enum
{
  NO_SPINNER = 0,
  DO_SPINNER,
  START_SPINNER
};



// User defined data types
//

//  One display "Row" consists of 75 dots (stored in 11 bytes).
//  Each dot corresponds to one bit, so one byte = 8 consecutive dots.
//      dots[0].msb is the leftmost dot on the display.
//      dots[0].lsb is the 8th-from-the-left dot.
//      dots[1].msb is the 9th-from-the-left dot, etc.
typedef struct
{
  uint8_t     Dots[dm_BYTES_PER_ROW];
} dmRow_t;


//  One "Display" is a monolithic block of dots: 7 rows of 65 dots each.
//      row[0] is the top row.  row[6] is the bottom row;
typedef struct
{
  dmRow_t     Row[dm_NUM_ROWS];   //  Each display has 7 rows of dots.  [0] at top.
} dmDisp_t;



// Module function prototypes made external for the application
//
extern void vDisplayTaskHL(void *);
extern void dmBlankEntireDisp(dmDisp_t *);
extern uint8_t dmDotColsNeeded(const char *, uint8_t);
extern void dmSetGraphicsMode(void);
extern void dmSetTextMode(void);
extern void dmSetPrintPtr(dmDisp_t *, uint8_t);
extern void dmPrintChar(const char);
extern void dmPrintNChars(const char *, uint8_t);
extern void dmPrintNCharsCenter(const char *, uint8_t);
extern void dmPrintNCharsRight(const char *, uint8_t);
extern void dmPrintText(const char *);
extern void dmPrintTextCenter(const char *);
extern void dmPrintTextRight(const char *);
extern void dmPrintUint16ViaTemplate(const char *, uint16_t);
extern void dmPrintSint16ViaTemplate(const char *, int16_t);
extern void dmPrintSint16ViaTemplatePosNeg(const char *, int16_t, char, char);
extern void dmUpdateDispDriverBufs(void);
extern void dmUpdateDispDriversISR(void);
extern void BlankDisplay(void);
extern void UnBlankDisplay(void);
extern void DoSpinner(char *, uint8_t, uint8_t);



// Module variables made external for the application
//
#ifndef task_displayc

extern xTaskHandle DisplayHLHandle;
extern uint8_t  dmAnimationSeq;
extern char dmTextArray[17];
extern dmDisp_t dmDisp[4];
extern uint8_t dispDotBuf[NUM_DOT_ROWS][24];
extern uint8_t dotRowNum;
extern uint16_t  numberButtonLeds;
extern uint8_t ActionBtnLeds;
extern uint8_t MiscLeds;
extern uint16_t  NumberBtnsToBlink;
extern uint8_t ActionBtnsToBlink;
extern uint8_t MiscBtnsToBlink;

extern const uint16_t NumberBtnLed[10];
extern const uint8_t ActionBtnLed[6];
extern uint8_t  dmDispUpdateTmr8Hz;
extern uint8_t  dmNeedDispUpdate;
extern uint8_t  dmBlinkTmr;

extern uint8_t dmPrinterLine1;
extern uint8_t dmPrinterLine2;
extern uint8_t dmPrinterLine3;
extern uint8_t dmColLine1;
extern uint8_t dmColLine2;
extern uint8_t dmColLine3;

extern struct
{
  dmDisp_t    *DispPtr;
  uint8_t     Col;
} dmPrintPtr;

extern struct
{
  uint8_t     InterCharBlankCols;
  uint8_t     MonoSpaceCols;
} dmConfig;

#endif





