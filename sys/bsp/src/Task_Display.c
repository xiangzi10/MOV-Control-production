/*
// Task_Display.c                       (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Harold Ritter, Henny Penny Corporation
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

#define  FILE_dmArmDotMatrix_C
#define  task_displayc    1        // for protos.h and vars.h


// ..................................................................
// >>> THESE ITEMS ARE NORMALLY DEFINED IN MyDefs.h

#define  PRIVATE static

#define  NUL    ((char)0)       //  Null-terminator for strings...


#define  BIT_SET(var,mask)   ((var) |= (mask))

#define  BIT_CLEAR(var,mask) ((var) &= ~(mask))



// IAR Tools library includes
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>


// CMSIS includes
#include <stm32f2xx.h>


// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>


// application includes
#include "TigerBrdA.h"
#include "System.h"
#include "Task_Display.h"


// Module function prototypes
//
void vDisplayTaskHL(void *);
void dmDotMatrixPwrUpInit0(void);
void dmBlankEntireDisp( dmDisp_t *);
uint8_t dmDotColsNeeded(const char *, uint8_t);
void dmSetGraphicsMode(void);
void dmSetTextMode(void);
void dmSetPrintPtr(dmDisp_t *, uint8_t);
void dmPrintChar(const char);
void dmPrintNChars(const char *, uint8_t);
void dmPrintNCharsCenter(const char *, uint8_t);
void dmPrintNCharsRight(const char *, uint8_t);
void dmPrintText(const char *);
void dmPrintTextCenter(const char *);
void dmPrintTextRight(const char *);
void dmPrintUint16ViaTemplate(const char *, uint16_t);
void dmPrintSint16ViaTemplate(const char *, int16_t);
void dmPrintSint16ViaTemplatePosNeg(const char *, int16_t, char, char);
void dmUpdateDispDriverBufs(void);
void dmUpdateDispDriversISR(void);
void BlankDisplay(void);
void UnBlankDisplay(void);
void DoSpinner(char *, uint8_t, uint8_t);



// Module variables
//
xTaskHandle DisplayHLHandle;
uint8_t  dmAnimationSeq;      //  Incr 8 hz, stops at 255 (main loop)
char dmTextArray[17];         //  Old alphanumeric display was 16 chars. (+NUL)
dmDisp_t dmDisp[4];
uint8_t dispDotBuf[NUM_DOT_ROWS][24];
uint8_t dotRowNum;            //  Currently active dot row number (0..13)
uint16_t  numberButtonLeds;
uint8_t ActionBtnLeds;
uint8_t MiscLeds;
uint16_t  NumberBtnsToBlink;
uint8_t ActionBtnsToBlink;
uint8_t MiscBtnsToBlink;
uint8_t  dmDispUpdateTmr8Hz;  // 8-Hz free-running timer -- Tmr ISR driven
uint8_t  dmNeedDispUpdate;
uint8_t  dmBlinkTmr;
uint8_t dmPrinterLine1;
uint8_t dmPrinterLine2;
uint8_t dmPrinterLine3;
uint8_t dmColLine1;
uint8_t dmColLine2;
uint8_t dmColLine3;
uint8_t dmBlank;
uint8_t Spi;
uint8_t SSstate;
char *Spinstr;

void (*dmTextPrinter[3])(const char *);

const uint16_t NumberBtnLed[10] =
          { N1_BTN_LED, N2_BTN_LED, N3_BTN_LED, N4_BTN_LED, N5_BTN_LED,
            N6_BTN_LED, N7_BTN_LED, N8_BTN_LED, N9_BTN_LED, N10_BTN_LED };
const uint8_t ActionBtnLed[6] = { A1_BTN_LED, A2_BTN_LED, A3_BTN_LED, A4_BTN_LED, A5_BTN_LED, A6_BTN_LED };


struct
{
  dmDisp_t    *DispPtr;     //  Pointer to dot matrix display structure
  uint8_t     Col;          //  Indicates what column (0..64) the next print will start in
} dmPrintPtr;

struct
{
  uint8_t     InterCharBlankCols;     //  How many blank columns between characters

  uint8_t     MonoSpaceCols;          //  For monospaced char printing: X cols per char
                                      //  i.e. for data entry, print a char every 6th col
} dmConfig;



typedef   uint8_t    byte;
typedef   uint16_t   word;


#define HIGH_BYTE( Any16BitVar )  ( (uint8_t)((Any16BitVar >> 8) & 0x00FF) )

#define LOW_BYTE( Any16BitVar )   ( (uint8_t)(Any16BitVar & 0x00FF) )



extern uint8_t DisplayPeriodCounter;

// ..................................................................




//  At least for now, we'll implement the new Dot Matrix display routines
//  by calling the old "PutXDig" routines to put the desired chars into this
//  utility array, then passing those results onto the "dmDispText()" routine.
PRIVATE char dmTempString[21];


// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++   C o d e S e g   +++++++++++++++++++++++++++++++++

// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++

/*
#pragma function=banked
#pragma codeseg( dmDotMatrix_Code )
#pragma memory = constseg( dmDotMatrix_Const )
*/

typedef struct
{
  uint8_t       Width;
  uint8_t       Pattern[7];
} CharGen_t;


const CharGen_t   CharGenTbl[] =

{

  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     0
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     1
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     2
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     3
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     4
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     5
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     6
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     7
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     8
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     9
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     10
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     11
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     12
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     13
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     14
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //     15

  { 4, {0x80, 0xC0, 0xE0, 0xF0, 0xE0, 0xC0, 0x80} },    //     16   big triangle right
  { 4, {0x10, 0x30, 0x70, 0xF0, 0x70, 0x30, 0x10} },    //     17   big triangle left
  { 5, {0x70, 0x50, 0x70, 0x00, 0x00, 0x00, 0x00} },    //     18   Degree
  { 5, {0x70, 0x40, 0x70, 0x40, 0x40, 0x00, 0x00} },    //     19   Fahrenheit

//  { 5, {0x70, 0x40, 0x40, 0x70, 0x00, 0x00, 0x00} },    //     20   Celsius
  { 5, {0x30, 0x40, 0x40, 0x30, 0x00, 0x00, 0x00} },    //     20   Celsius

  { 5, {0x00, 0x08, 0x10, 0xA0, 0xC0, 0x80, 0x00} },    //     21   Checkmark
  { 5, {0x00, 0x88, 0x50, 0x20, 0x50, 0x88, 0x00} },    //     22   X - Cancel
  { 5, {0x20, 0x70, 0xF8, 0x00, 0xF8, 0x70, 0x20} },    //     23   up down triangles
  { 5, {0x20, 0x70, 0xA8, 0x20, 0x20, 0x20, 0x20} },    //     24   arrow up
  { 5, {0x20, 0x20, 0x20, 0x20, 0xA8, 0x70, 0x20} },    //     25   arrow down
  { 5, {0x00, 0x20, 0x10, 0xF8, 0x10, 0x20, 0x00} },    //     26   arrow right
  { 5, {0x00, 0x20, 0x40, 0xF8, 0x40, 0x20, 0x00} },    //     27   arrow left
  { 3, {0x00, 0x80, 0xC0, 0xE0, 0xC0, 0x80, 0x00} },    //     28   small triangle right
  { 3, {0x00, 0x20, 0x60, 0xE0, 0x60, 0x20, 0x00} },    //     29   small triangle left
  { 5, {0x00, 0x20, 0x70, 0xF8, 0x00, 0x00, 0x00} },    //     30   small triangle up
  { 5, {0x00, 0x00, 0x00, 0xF8, 0x70, 0x20, 0x00} },    //     31   small triangle down

  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //      32
  { 5, {0x20, 0x20, 0x20, 0x20, 0x00, 0x00, 0x20} },    //  !   33
  { 3, {0xA0, 0xA0, 0x00, 0x00, 0x00, 0x00, 0x00} },    //  "   34
  { 5, {0x50, 0x50, 0xF8, 0x50, 0xF8, 0x50, 0x50} },    //  #   35
  { 5, {0x20, 0x78, 0xA0, 0x70, 0x28, 0xF0, 0x20} },    //  $   36
  { 5, {0xC0, 0xC8, 0x10, 0x20, 0x40, 0x98, 0x18} },    //  %   37
  { 5, {0x60, 0x90, 0xA0, 0x40, 0xA8, 0x90, 0x68} },    //  &   38
  { 5, {0x60, 0x20, 0x40, 0x00, 0x00, 0x00, 0x00} },    //  '   39
  { 5, {0x10, 0x20, 0x40, 0x40, 0x40, 0x20, 0x10} },    //  (   40
  { 5, {0x40, 0x20, 0x10, 0x10, 0x10, 0x20, 0x40} },    //  )   41
  { 5, {0x20, 0xA8, 0x70, 0x20, 0x70, 0xA8, 0x20} },    //  *   42
  { 5, {0x00, 0x20, 0x20, 0xF8, 0x20, 0x20, 0x00} },    //  +   43
  { 5, {0x00, 0x00, 0x00, 0x00, 0x60, 0x20, 0x40} },    //  ,   44
  { 5, {0x00, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00} },    //  -   45

//  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x60} },    //  .   46
//  { 2, {0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0xC0} },    //  .   46
  { 4, {0x00, 0x00, 0x00, 0x00, 0x00, 0x60, 0x60} },    //  .   46

  { 5, {0x00, 0x08, 0x10, 0x20, 0x40, 0x80, 0x00} },    //  /   47

  { 5, {0x70, 0x88, 0x98, 0xA8, 0xC8, 0x88, 0x70} },    //  0   48
  { 5, {0x20, 0x60, 0x20, 0x20, 0x20, 0x20, 0x70} },    //  1   49
  { 5, {0x70, 0x88, 0x08, 0x10, 0x20, 0x40, 0xF8} },    //  2   50
  { 5, {0x70, 0x88, 0x08, 0x30, 0x08, 0x88, 0x70} },    //  3   51
  { 5, {0x88, 0x88, 0x88, 0xF8, 0x08, 0x08, 0x08} },    //  4   52
  { 5, {0xF8, 0x80, 0x80, 0xF0, 0x08, 0x08, 0xF0} },    //  5   53
  { 5, {0x30, 0x40, 0x80, 0xF0, 0x88, 0x88, 0x70} },    //  6   54
  { 5, {0xF8, 0x08, 0x10, 0x20, 0x40, 0x40, 0x40} },    //  7   55
  { 5, {0x70, 0x88, 0x88, 0x70, 0x88, 0x88, 0x70} },    //  8   56
  { 5, {0x70, 0x88, 0x88, 0x78, 0x08, 0x10, 0x20} },    //  9   57

//  { 5, {0x00, 0x60, 0x60, 0x00, 0x60, 0x60, 0x00} },    //  :   58
//  { 2, {0x00, 0xC0, 0xC0, 0x00, 0xC0, 0xC0, 0x00} },    //  :   58
  { 4, {0x00, 0x60, 0x60, 0x00, 0x60, 0x60, 0x00} },    //  :   58

  { 5, {0x00, 0x60, 0x60, 0x00, 0x60, 0x20, 0x40} },    //  ;   59
  { 5, {0x00, 0x10, 0x20, 0x40, 0x20, 0x10, 0x00} },    //  <   60
  { 5, {0x00, 0x00, 0x70, 0x00, 0x70, 0x00, 0x00} },    //  =   61
  { 5, {0x00, 0x40, 0x20, 0x10, 0x20, 0x40, 0x00} },    //  >   62
  { 5, {0x70, 0x88, 0x08, 0x10, 0x20, 0x00, 0x20} },    //  ?   63

  { 5, {0x70, 0x88, 0x08, 0x68, 0xA8, 0xA8, 0x70} },    //  @   64
  { 5, {0x20, 0x50, 0x88, 0x88, 0xF8, 0x88, 0x88} },    //  A   65
  { 5, {0xF0, 0x88, 0x88, 0xF0, 0x88, 0x88, 0xF0} },    //  B   66
  { 5, {0x70, 0x88, 0x80, 0x80, 0x80, 0x88, 0x70} },    //  C   67
  { 5, {0xE0, 0x90, 0x88, 0x88, 0x88, 0x90, 0xE0} },    //  D   68
  { 5, {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8} },    //  E   69
  { 5, {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0x80} },    //  F   70
  { 5, {0x70, 0x88, 0x80, 0xB8, 0x88, 0x88, 0x78} },    //  G   71
  { 5, {0x88, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88} },    //  H   72
  { 5, {0x70, 0x20, 0x20, 0x20, 0x20, 0x20, 0x70} },    //  I   73
  { 5, {0x38, 0x10, 0x10, 0x10, 0x10, 0x90, 0x60} },    //  J   74
  { 5, {0x88, 0x90, 0xA0, 0xC0, 0xA0, 0x90, 0x88} },    //  K   75
  { 5, {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0xF8} },    //  L   76
  { 5, {0x88, 0xD8, 0xA8, 0xA8, 0x88, 0x88, 0x88} },    //  M   77
  { 5, {0x88, 0x88, 0xC8, 0xA8, 0x98, 0x88, 0x88} },    //  N   78
  { 5, {0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70} },    //  O   79

  { 5, {0xF0, 0x88, 0x88, 0xF0, 0x80, 0x80, 0x80} },    //  P   80
  { 5, {0x70, 0x88, 0x88, 0x88, 0xA8, 0x90, 0x68} },    //  Q   81
  { 5, {0xF0, 0x88, 0x88, 0xF0, 0xA0, 0x90, 0x88} },    //  R   82
  { 5, {0x70, 0x88, 0x80, 0x70, 0x08, 0x88, 0x70} },    //  S   83
  { 5, {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20} },    //  T   84
  { 5, {0x88, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70} },    //  U   85
  { 5, {0x88, 0x88, 0x88, 0x88, 0x88, 0x50, 0x20} },    //  V   86
  { 5, {0x88, 0x88, 0x88, 0xA8, 0xA8, 0xA8, 0x50} },    //  W   87
  { 5, {0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88} },    //  X   88
  { 5, {0x88, 0x88, 0x88, 0x50, 0x20, 0x20, 0x20} },    //  Y   89
  { 5, {0xF8, 0x08, 0x10, 0x20, 0x40, 0x80, 0xF8} },    //  Z   90
  { 5, {0x70, 0x40, 0x40, 0x40, 0x40, 0x40, 0x70} },    //  [   91
  { 5, {0x00, 0x80, 0x40, 0x20, 0x10, 0x08, 0x00} },    //  \   92
  { 5, {0x70, 0x10, 0x10, 0x10, 0x10, 0x10, 0x70} },    //  ]   93
  { 5, {0x20, 0x50, 0x88, 0x00, 0x00, 0x00, 0x00} },    //  ^   94
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8} },    //  _   95

  { 5, {0x40, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00} },    //  `   96
  { 5, {0x00, 0x00, 0x70, 0x08, 0x78, 0x88, 0x78} },    //  a   97
  { 5, {0x80, 0x80, 0x80, 0xF0, 0x88, 0x88, 0xF0} },    //  b   98
  { 5, {0x00, 0x00, 0x70, 0x80, 0x80, 0x88, 0x70} },    //  c   99
  { 5, {0x08, 0x08, 0x08, 0x78, 0x88, 0x88, 0x78} },    //  d   100
  { 5, {0x00, 0x00, 0x70, 0x88, 0xF8, 0x80, 0x70} },    //  e   101
  { 5, {0x30, 0x48, 0x40, 0xE0, 0x40, 0x40, 0x40} },    //  f   102
  { 5, {0x00, 0x78, 0x88, 0x88, 0x78, 0x08, 0x70} },    //  g   103
  { 5, {0x80, 0x80, 0xB0, 0xC8, 0x88, 0x88, 0x88} },    //  h   104
  { 5, {0x20, 0x00, 0x60, 0x20, 0x20, 0x20, 0x70} },    //  i   105
  { 5, {0x10, 0x00, 0x30, 0x10, 0x10, 0x90, 0x60} },    //  j   106
  { 5, {0x80, 0x80, 0x90, 0xA0, 0xC0, 0xA0, 0x90} },    //  k   107
  { 5, {0x60, 0x20, 0x20, 0x20, 0x20, 0x20, 0x70} },    //  l   108
  { 5, {0x00, 0x00, 0xD0, 0xA8, 0xA8, 0x88, 0x88} },    //  m   109
  { 5, {0x00, 0x00, 0xB0, 0xC8, 0x88, 0x88, 0x88} },    //  n   110
  { 5, {0x00, 0x00, 0x70, 0x88, 0x88, 0x88, 0x70} },    //  o   111

  { 5, {0x00, 0x00, 0xF0, 0x88, 0xF0, 0x80, 0x80} },    //  p   112
  { 5, {0x00, 0x00, 0x70, 0x90, 0x70, 0x10, 0x18} },    //  q   113
  { 5, {0x00, 0x00, 0xB0, 0xC8, 0x80, 0x80, 0x80} },    //  r   114
  { 5, {0x00, 0x00, 0x70, 0x80, 0x70, 0x08, 0xF0} },    //  s   115
  { 5, {0x40, 0x40, 0xE0, 0x40, 0x40, 0x48, 0x30} },    //  t   116
  { 5, {0x00, 0x00, 0x88, 0x88, 0x88, 0x98, 0x68} },    //  u   117
  { 5, {0x00, 0x00, 0x88, 0x88, 0x88, 0x50, 0x20} },    //  v   118
  { 5, {0x00, 0x00, 0x88, 0x88, 0xA8, 0xA8, 0x50} },    //  w   119
  { 5, {0x00, 0x00, 0x88, 0x50, 0x20, 0x50, 0x88} },    //  x   120
  { 5, {0x00, 0x00, 0x88, 0x88, 0x78, 0x08, 0x70} },    //  y   121
  { 5, {0x00, 0x00, 0xF8, 0x10, 0x20, 0x40, 0xF8} },    //  z   122
  { 5, {0x10, 0x20, 0x20, 0x60, 0x20, 0x20, 0x10} },    //  {   123
  { 5, {0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20} },    //  |   124
  { 5, {0x40, 0x20, 0x20, 0x30, 0x20, 0x20, 0x40} },    //  }   125
  { 5, {0x40, 0xA8, 0x10, 0x00, 0x00, 0x00, 0x00} },    //  ~   126
  { 5, {0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8} },    //  (del)   127


  //  Miscellaneous graphics characters
  { 5, {0x00, 0x00, 0xF8, 0x00, 0xF8, 0x00, 0x00} },    //  DOUBLE_LINE5 128   Double line, 5 dots wide
  { 8, {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00} },    //  DOUBLE_LINE8 129   Double line, 8 dots wide
  { 5, {0x00, 0xF8, 0xF8, 0xF8, 0xF8, 0xF8, 0x00} },    //  STOP        130   Square stop button, like DVD player
  { 8, {0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00} },    //  HANDLE      131   Scrub brush handle

  // { 6, {0xFC, 0xFC, 0xFC, 0xA8, 0xA8, 0xA8, 0xA8} },    //  BRISTLES    132   Scrub brush bristles
  { 6, {0xFC, 0xFC, 0xFC, 0x54, 0x54, 0x54, 0x54} },    //  BRISTLES    132   Scrub brush bristles

  { 5, {0x00, 0x00, 0x70, 0x80, 0x80, 0x80, 0x78} },    //  RECIRC_L    133   Left half of recirc symbol for wash
  { 6, {0x20, 0x40, 0xF8, 0x44, 0x24, 0x04, 0xF8} },    //  RECIRC_R    134   Right half of recirc symbol for wash
  { 5, {0xF0, 0x30, 0x30, 0x30, 0x30, 0x38, 0x38} },    //  PAN_L       135   Filter pan, left edge
  { 5, {0x78, 0x60, 0x60, 0x60, 0x60, 0xE0, 0xE0} },    //  PAN_R       136   Filter pan, right edge
  { 8, {0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF} },    //  PAN_BOT     137   Filter pan bottom, no paper
  { 8, {0x00, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0xFF} },    //  PAN_BOT_PAPER 138 Filter pan bottom, with paper
  { 5, {0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //  TOP_LINE5   139   Top line of 5x7 matrix (5 dots wide)
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8} },    //  BOT_LINE5   140   Bottom line of 5x7 matrix (5 dots wide)
  { 1, {0x00, 0x80, 0x80, 0x80, 0x80, 0x80, 0x00} },    //  VERT_LINE5  141   Vertical line, 5 dots high (1 dot wide)
  { 4, {0x80, 0xC0, 0x60, 0x30, 0x60, 0xC0, 0x80} },    //  ENTRY_L     142   Data entry field marker, left
  { 4, {0x10, 0x30, 0x60, 0xC0, 0x60, 0x30, 0x10} },    //  ENTRY_R     143   Data entry field marker, right


  { 5, {0x00, 0x00, 0x00, 0xA8, 0x00, 0x00, 0x00} },    //  ELLIPSES   144   Ellipses: 1..5
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //      159


//  Two columns of Japanese Katakana -- not the entire thing
//  (Using 0xB0-0xCF from M16SD08KA font table -- just for examples)
  { 5, {0x00, 0x00, 0x00, 0xF8, 0x00, 0x00, 0x00} },    //     160  0xA0
  { 5, {0xF8, 0x08, 0x28, 0x30, 0x20, 0x20, 0x40} },    //     161
  { 5, {0x08, 0x10, 0x20, 0x60, 0xA0, 0x20, 0x20} },    //     162
  { 5, {0x20, 0xF8, 0x88, 0x88, 0x08, 0x10, 0x20} },    //     163
  { 5, {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0xF8} },    //     164
  { 5, {0x10, 0xF8, 0x10, 0x30, 0x50, 0x90, 0x10} },    //     165
  { 5, {0x40, 0xF8, 0x48, 0x48, 0x48, 0x48, 0x90} },    //     166
  { 5, {0x20, 0xF8, 0x20, 0xF8, 0x20, 0x20, 0x20} },    //     167
  { 5, {0x78, 0x48, 0x88, 0x08, 0x08, 0x10, 0x60} },    //     168
  { 5, {0x40, 0x78, 0x90, 0x10, 0x10, 0x10, 0x20} },    //     169
  { 5, {0xF8, 0x08, 0x08, 0x08, 0x08, 0x08, 0xF8} },    //     170
  { 5, {0x50, 0xF8, 0x50, 0x50, 0x10, 0x20, 0x40} },    //     171
  { 5, {0xC0, 0x08, 0xC8, 0x08, 0x08, 0x10, 0xE0} },    //     172
  { 5, {0x00, 0xF8, 0x08, 0x10, 0x20, 0x50, 0x88} },    //     173
  { 5, {0x40, 0xF8, 0x48, 0x50, 0x40, 0x40, 0x38} },    //     174
  { 5, {0x00, 0x88, 0x88, 0x48, 0x08, 0x10, 0x60} },    //     175

  { 5, {0x00, 0x78, 0x48, 0xA8, 0x18, 0x10, 0x60} },    //     176  0xB0
  { 5, {0x10, 0xE0, 0x20, 0xF8, 0x20, 0x20, 0x40} },    //     177
  { 5, {0x00, 0xA8, 0xA8, 0xA8, 0x08, 0x10, 0x20} },    //     178
  { 5, {0x70, 0x00, 0xF8, 0x20, 0x20, 0x20, 0x40} },    //     179
  { 5, {0x40, 0x40, 0x40, 0x60, 0x50, 0x40, 0x40} },    //     180
  { 5, {0x20, 0x20, 0xF8, 0x20, 0x20, 0x40, 0x80} },    //     181
  { 5, {0x00, 0x70, 0x00, 0x00, 0x00, 0x00, 0xF8} },    //     182
  { 5, {0x00, 0xF8, 0x08, 0x50, 0x20, 0x50, 0x80} },    //     183
  { 5, {0x20, 0xF8, 0x10, 0x20, 0x70, 0xA8, 0x20} },    //     184
  { 5, {0x10, 0x10, 0x10, 0x10, 0x10, 0x20, 0x40} },    //     185
  { 5, {0x00, 0x20, 0x10, 0x88, 0x88, 0x88, 0x88} },    //     186
  { 5, {0x80, 0x80, 0xF8, 0x80, 0x80, 0x80, 0x78} },    //     187
  { 5, {0x00, 0xF8, 0x08, 0x08, 0x08, 0x10, 0x20} },    //     188
  { 5, {0x00, 0xC0, 0x00, 0x08, 0x08, 0x10, 0xE0} },    //     189
  { 5, {0x40, 0x20, 0x80, 0x40, 0x00, 0x00, 0x00} },    //     190
  { 5, {0xE0, 0xA0, 0xE0, 0x00, 0x00, 0x00, 0x00} },    //     191


//  Russian Characters C0..DF -- Using our standard HP character set
  { 5, {0x20, 0x50, 0x88, 0xF8, 0x88, 0x88, 0x88} },    //     192  0xC0
  { 5, {0xF0, 0x80, 0x80, 0xF0, 0x88, 0x88, 0xF0} },    //     193
  { 5, {0xF0, 0x88, 0x88, 0xF0, 0x88, 0x88, 0xF0} },    //     194
  { 5, {0xF8, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80} },    //     195
  { 5, {0x70, 0x50, 0x50, 0x50, 0x50, 0xF8, 0x88} },    //     196
  { 5, {0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8} },    //     197
  { 5, {0xA8, 0xA8, 0x70, 0x20, 0x70, 0xA8, 0xA8} },    //     198
  { 5, {0x70, 0x88, 0x08, 0x30, 0x08, 0x88, 0x70} },    //     199
  { 5, {0x88, 0x88, 0x98, 0xA8, 0xC8, 0x88, 0x88} },    //     200
  { 5, {0x70, 0x00, 0x88, 0x98, 0xA8, 0xC8, 0x88} },    //     201
  { 5, {0x88, 0x90, 0xA0, 0xC0, 0xA0, 0x90, 0x88} },    //     202
  { 5, {0x78, 0x48, 0x48, 0x48, 0x48, 0x48, 0x88} },    //     203
  { 5, {0x88, 0xD8, 0xA8, 0xA8, 0x88, 0x88, 0x88} },    //     204
  { 5, {0x88, 0x88, 0x88, 0xF8, 0x88, 0x88, 0x88} },    //     205
  { 5, {0x70, 0x88, 0x88, 0x88, 0x88, 0x88, 0x70} },    //     206
  { 5, {0xF8, 0x88, 0x88, 0x88, 0x88, 0x88, 0x88} },    //     207

  { 5, {0xF0, 0x88, 0x88, 0xF0, 0x80, 0x80, 0x80} },    //     208  0xD0
  { 5, {0x70, 0x88, 0x80, 0x80, 0x80, 0x88, 0x70} },    //     209
  { 5, {0xF8, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20} },    //     210
  { 5, {0x88, 0x88, 0x50, 0x20, 0x20, 0x20, 0x40} },    //     211
  { 5, {0x20, 0x70, 0xA8, 0xA8, 0xA8, 0x70, 0x20} },    //     212
  { 5, {0x88, 0x88, 0x50, 0x20, 0x50, 0x88, 0x88} },    //     213
  { 5, {0x90, 0x90, 0x90, 0x90, 0x90, 0xF0, 0x08} },    //     214
  { 5, {0x88, 0x88, 0x88, 0x78, 0x08, 0x08, 0x08} },    //     215
  { 5, {0xA8, 0xA8, 0xA8, 0xA8, 0xA8, 0xA8, 0xF8} },    //     216
  { 5, {0xA8, 0xA8, 0xA8, 0xA8, 0xA8, 0xF8, 0x08} },    //     217
  { 5, {0xC0, 0x40, 0x40, 0x70, 0x48, 0x48, 0x70} },    //     218
  { 5, {0x88, 0x88, 0x88, 0xE8, 0xA8, 0xA8, 0xE8} },    //     219
  { 5, {0x80, 0x80, 0x80, 0xF0, 0x88, 0x88, 0xF0} },    //     220
  { 5, {0x70, 0x88, 0x08, 0x38, 0x08, 0x88, 0x70} },    //     221
  { 5, {0xB8, 0xA8, 0xA8, 0xE8, 0xA8, 0xA8, 0xB8} },    //     222
  { 5, {0x78, 0x88, 0x88, 0x78, 0x28, 0x48, 0x88} },    //     223


//  Two more blocks that are unused

  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //      224  0xE0
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //      239


  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //      240  0xF0
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} },    //
  { 5, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00} }     //      255




};


// #pragma memory = default



/*-----------------------------------------------------------------------------
 *  d m B l a n k E n t i r e D i s p
 *
 *  Reset all the "dots" to 0 (off) and reset the NextCol variable to 0.
 *-----------------------------------------------------------------------------*/
void dmBlankEntireDisp( dmDisp_t *DispPtr )
{
  //  This sets *everything* in the structure to 0.
  //  This includes all the dot matrix "dots" in this data structure.
  memset( DispPtr, 0, sizeof(dmDisp_t) );

}


/*-----------------------------------------------------------------------------
 *  d m D o t M a t r i x P w r U p I n i t 0
 *
 *-----------------------------------------------------------------------------*/
void dmDotMatrixPwrUpInit0( void )
{
  //  Zero out the entire set of display driver buffers (14 rows x 22 bytes ea)
  memset( &dispDotBuf, 0, sizeof(dispDotBuf) );

  //  Blank out the high level dot matrix displays and reset the NextCol.
  dmBlankEntireDisp( &dmDisp[0] );
  dmBlankEntireDisp( &dmDisp[1] );
  dmBlankEntireDisp( &dmDisp[2] );

  //  By default, only one blank dot column between characters
  dmConfig.InterCharBlankCols = 1;

  //  If monospaced characters: use 6 dot columns per character
  dmConfig.MonoSpaceCols = 6;

  //  Zero out the discrete leds
  numberButtonLeds = 0;
  ActionBtnLeds = 0;
  MiscLeds = 0;
  NumberBtnsToBlink = 0;
  ActionBtnsToBlink = 0;
  MiscBtnsToBlink = 0;

  // set up initial printer for the lines
  dmPrinterLine1 = dmPRINT_LEFT;
  dmPrinterLine2 = dmPRINT_LEFT;
  dmPrinterLine3 = dmPRINT_LEFT;

  // initialize the printer function pointer array
  dmTextPrinter[0] = dmPrintText;
  dmTextPrinter[1] = dmPrintTextCenter;
  dmTextPrinter[2] = dmPrintTextRight;

  dmBlank = FALSE;        // no blanking to start with
  SSstate = NO_SPINNER;


  //  Update the low-level display driver buffers
// >>>  dmUpdateDotMatrixBufs( FALSE );

}


/*-----------------------------------------------------------------------------
 *  d m D o t C o l s N e e d e d
 *
 *  This routine calculates the total dot columns needed for the N characters
 *  of text passed here.
 *
 *  NOTE: This routine does NOT strip off trailing spaces!  Do that before
 *  calling this routine if needed.  For example, if 10-character string, but
 *  last two chars are blanks, then pass "8" to this routine for the CharCnt.
 *
 *  The calculation is based solely on the specified character widths in the
 *  character generator table, plus the currently configured inter-character
 *  spacing columns.  (i.e. no attempt is made to examine the individual
 *  character patterns and determine the actual number of dots that will
 *  actually be lighted.)
 *
 *  The calculation includes intercharacter spacing *between* the N characters,
 *  but not before or after.  For example, if N = 9, then there are 8 (i.e. N-1)
 *  inter-character spaces added in to the calculation.
 *-----------------------------------------------------------------------------*/

uint8_t dmDotColsNeeded( const char *CharPtr, uint8_t CharCnt )
{
  uint8_t     NeededCols;
  uint8_t     i;

  //  Now calculate the actual number of dots we need for printing.
  //  This code specifically examines the dot width of each character,
  //  and adds in the inter-character spacing (as currently configured)
  //  *between* each character, but not adding any to the end.
  NeededCols = 0;

  //  Total up specific width of each character
  for ( i = 0; i < CharCnt; i++ )
    NeededCols += CharGenTbl[*(CharPtr+i)].Width;

  //  Add in the currently configured "inter character spacing" needs
  NeededCols += (CharCnt-1) * dmConfig.InterCharBlankCols;

  return ( NeededCols );

}


/*-----------------------------------------------------------------------------
 *  d m S e t G r a p h i c s M o d e
 *
 *-----------------------------------------------------------------------------*/
void dmSetGraphicsMode( void )
{
  //  No space between characters.  Graphics characters printed out
  //  directly next to each other can look like one long image.
  dmConfig.InterCharBlankCols = 0;
}


/*-----------------------------------------------------------------------------
 *  d m S e t T e x t M o d e
 *
 *-----------------------------------------------------------------------------*/
void dmSetTextMode( void )
{
  //  Restore the normal 1 dot column space between characters
  dmConfig.InterCharBlankCols = 1;
}



/*-----------------------------------------------------------------------------
 *  d m S e t P r i n t P t r
 *
 *-----------------------------------------------------------------------------*/
void dmSetPrintPtr( dmDisp_t *DispPtr, uint8_t Col )
{
  dmPrintPtr.DispPtr = DispPtr;
  dmPrintPtr.Col = Col;
}


/*-----------------------------------------------------------------------------
 *  d m P r i n t C h a r
 *
 *  This routine copies the dots for a single character to the indicated
 *  display, starting at the location identified by dmPrintPtr.Col.
 *
 *  After the character image is copied, the Col variable is incremented
 *  by the width of the character plus the number of "intercharacter spacing"
 *  columns specified in the dmConfig variable.
 *
 *  This routine assumes that the area where this character is being placed
 *  is already blank.  This routine DOES NOT clear dots that are supposed to
 *  be off -- it only OR's on the dots that are supposed to be on.
 *-----------------------------------------------------------------------------*/

void dmPrintChar( const char C )
{
CharGen_t const *CharGenPtr;
uint8_t CharWidth;
uint8_t *DestBytePtr;
uint8_t RShiftCnt;     //  Shift dot pattern to align to dest
uint8_t LShiftCnt;     //  Shift dot pattern to align to dest
uint8_t r;

  //  METHOD:
  //  The horizontal rows of dots are represented by an array of bytes, where each
  //  bit of each byte represents one dot.  Dots[0] is the leftmost group of dots
  //  in the display.  Dots[0].msb is is the leftmost dot, and Dots[0].lsb is the
  //  8th-from-the-left dot.  Dots[1].msb is the 9th-from-the-left dot.
  //
  //  The character generator table specifies the width of each character pattern
  //  (not including inter-character blank spacing), and holds a dot-pattern byte
  //  for each of the seven rows of the display.  The dot pattern is left-justified.
  //
  //  The ASCII code of the character we are about to copy is specified by "X".
  //  The left edge of the character pattern is to start in column "NextCol".
  //  The dot pattern can be a maximum of 8 dots wide (not incl space).
  //
  //  The display arrays are purposely designed such that as long as the NextCol
  //  value is valid at the start, we can copy any character pattern up to 8 bits
  //  wide and not have to worry about checking for any kind of overrun.  There is
  //  no assurance that all the dots of the caracter will be visible, but there are
  //  enough hidden bits off to the right side of the display that we don't have to
  //  worry about buffer overruns.
  //
  //  The "Dots" arrays are byte oriented, but the character pattern we are copying
  //  could span across two such bytes.  We will move the 8-bit pattern into the top
  //  half of a 16-bit working variable, then shift those 16-bits right as needed
  //  to align them to the destination.  We'll OR the top byte of the pattern into
  //  the targeted Dots[i] byte, and OR the pattern low byte into the Dots[i+1] byte.
  //
  //  Once we calculate a pointer to the top row Dots[i] byte, we'll access the same
  //  relative byte in successive rows by adding the appropriate fixed offset.
  //  (i.e. if each row is 10 bytes, then add 10 to get same relative byte in 2nd row,
  //  add 20 to get the same relative byte in the 3rd row, etc.)
  //
  //  Finally, the "NextCol" variable will be incremented by the width of this
  //  character plus the currently specified number of inter-character blank cols.


  //  Locate the Character Generator Table entry for this character
  CharGenPtr = &CharGenTbl[C];
  CharWidth = (*CharGenPtr).Width;

  //  What byte in top row of this display will receive the new character?
  //  8 Cols per byte ==> *byte* offset into dots array = "starting Col div by 8".
  //  We'll OR into this byte and maybe into next (if pattern straddles two bytes).
  //  Cols 0..7 start in Dots[0] byte.  Cols 8..15 ==> start in Dots[1] byte.  Etc.
  DestBytePtr = &( (*(dmPrintPtr.DispPtr)).Row[0].Dots[dmPrintPtr.Col >> 3] );

  //  How much do we have to shift the 8-bit-left-justified bit pattern
  //  in order to align the pattern to the destination byte or bytes?
  //
  //  Get the 8-bit pattern into top of 16-bit var, shift right "Col mod 8" times.
  //  Col 0 ==> shr 0.  Col 1 ==> shr 1.  Col 2 ==> shr 2.  Col 7 ==> shr 7.
  //  Col 8 ==> shr 0.  Col 9 ==> shr 1.  Col 10 ==> shr 2.  Col 15 ==> shr 7.

  RShiftCnt = dmPrintPtr.Col & 0x07;

  //  OPTIMIZATION:
  //  Depending on the width of the character and the starting dot column, the bit
  //  pattern may or may not straddle two bytes.  If we can see that all of the
  //  pattern will fit in the first byte, we can execute a byte-width copy loop.
  //  Otherwise, execute a loop that copies a double-byte pattern.
  if ( RShiftCnt+CharWidth <= 8 )
  {
    //  P a t t e r n   A l i g n s   I n   O n e   B y t e
    //  For each of the 7 rows of the dot matrix display:
    //  1. Fetch the 8-bit dot pattern for this row of the character into an 8 bit var
    //  2. Shift pattern in 8-bit variable right to align it to destination columns
    //  3. OR the 8-bit pattern into the dot matrix row data (only one byte)
    r = 0;
    do
    {
      *DestBytePtr = *DestBytePtr | ( ((*CharGenPtr).Pattern[r]) >> RShiftCnt );

      //  Bump the destination pointer by 10 bytes to point to same offset in the next row
      DestBytePtr += dm_BYTES_PER_ROW;
      r++;

    } while ( r <= 6 );

  }

  else
  {
	uint16_t  temp16;

    //  P a t t e r n   S t r a d d l e s   T w o   B y t e s
    //  For each of the 7 rows of the dot matrix display:
    //  1. Fetch the 8-bit dot pattern for this row of the character into a 16-bit var
    //  2. Shift pattern in 16-bit variable to align it to destination columns
    //  3. OR the 16-bit pattern into the dot matrix row data (spanning two bytes)
    LShiftCnt = 8 - RShiftCnt;  // *1 see below

    r = 0;   //  (do-while is slightly more efficient than for(r=0;r<=6;r++)
    do
    {
      //  Get the left-justified 8-bit dot pattern for this row into low byte of 16-bit.
      //  Shift left as needed to align it to the destination.
      //  OR it into the *two* bytes for this row (high byte first, low byte second).
	    temp16 = (uint16_t)((*CharGenPtr).Pattern[r]) << LShiftCnt;
      *(DestBytePtr) |= HIGH_BYTE( temp16 );
      *(DestBytePtr+1) |= LOW_BYTE( temp16 );

      //  Bump the destination pointer by 10 bytes to point to same offset in the next row
      DestBytePtr += dm_BYTES_PER_ROW;
      r++;

    } while ( r <= 6 );
  }

  //  Finally, bump the column pointer by the width of this character
  //  plus the currently-specified "inter character blank columns".
  dmPrintPtr.Col += CharWidth + dmConfig.InterCharBlankCols;


  //  *1: Logically, we want to move 8-bit pattern into upper byte of 16 bit var,
  //      then shift to the right as needed to allign to destination.  If we figure
  //      most characters are 5 bits wide, and we know this pattern straddles two
  //      bytes, then the above method would typically require SHR 4 to SHR 7.
  //      If we load into low byte of 16-bit var and shift left, we expect the
  //      same circumstances to only require SHL 1 to SHL 4.


  //  NOTE: For efficiency I tried "unrolling" the loop above so that we had
  //  7 nearly duplicate sets of code (for copying each row), but the
  //  compiler kept "optimizing" and making its own little subroutines
  //  for little bits and pieces of common code.

}


/*-----------------------------------------------------------------------------
 *  d m P r i n t N C h a r s
 *
 *  This routine copies the dots for the N number of characters pointed to by
 *  CharPtr to the indicated display, starting at the location identified by
 *  dmPrintPtr.Col.
 *
 *  After the character string is copied, the Col variable is incremented
 *  by the width of the text plus the number of "intercharacter spacing"
 *  columns specified in the dmConfig variable.
 *
 *  This routine assumes that the area where this character is being placed
 *  is already blank.  This routine DOES NOT clear dots that are supposed to
 *  be off -- it only OR's on the dots that are supposed to be on.
 *-----------------------------------------------------------------------------*/

void dmPrintNChars( const char *CharPtr, uint8_t CharCnt )
{
  //  Examine the characters in the text string and copy the dot patterns
  //  to the indicated display until we hit the end of the string or
  //  until the "next col" exceeds the right side of the display.
  while ( (CharCnt > 0) && (dmPrintPtr.Col <= dm_MAX_COL) )
  {
    dmPrintChar( *CharPtr++ );
    CharCnt--;
  }

  //  NOTE: Display data structure has enough extra dots (not visible) off the
  //  right edge of the display matrix that we can copy a character pattern
  //  up to 8 bits wide that starts in the very last column and we won't
  //  have to worry about any kind of overflow problems.

}


/*-----------------------------------------------------------------------------
 *  d m P r i n t N C h a r s C e n t e r
 *
 *  This is like the dmPrintNChars routine above except that the caller first
 *  places the print pointer to where he wants the text to be centered.
 *  Trailing blanks in the text are stripped, then the string is printed such
 *  that it ends up centered from where the cursor was originally placed.
 *
 *  This routine calculates the total dot columns needed for the text passed
 *  here, then backs up half that much and prints the text.
 *
 *  On return from this routine the col pointer is set to the column just
 *  past the end of the text that was printed, plus the appropriate
 *  intercharacter spacing columns.
 *
 *  NOTE: If the dots required for printing would result in backing up past
 *  column 0, this routine will start at column 0 and will print characters
 *  starting at the beginning of the text string.
 *
 *-----------------------------------------------------------------------------*/

void dmPrintNCharsCenter( const char *CharPtr, uint8_t CharCnt )
{
  const char  *EndPtr;
  int16_t    StartCol;    //  Allow for possible neg value during calculation

  //  Figure out how many trailing blanks we have, and ignore them by reducing
  //  the CharCnt appropriately.  If we are passed "ABC DEF  " (9 chars),
  //  we'll detect the two trailing blanks, we'll reduce CharCnt from 9 to 7,
  //  and we'll only work with "ABC DEF" (7 chars).
  //  NOTE: This routine DOES NOT stip off leading blanks!
  EndPtr = CharPtr + CharCnt-1;
  while ( ((*EndPtr) == ' ') && (CharCnt > 1) )
  {
    CharCnt--;
    EndPtr--;
  }

  //  Back up (to the left) half the number of dot columns needed.
  //  (Note: StartCol is a signed variable and could go negative here)
  StartCol = dmPrintPtr.Col - ( dmDotColsNeeded(CharPtr,CharCnt) / 2 );

  //  If we backed up to the left of col 0 (neg value), start at 0.
  //  (String is too wide to center as specified.)
  if ( StartCol < 0 )
    StartCol = 0;

  //  Examine the characters in the text string and copy the dot patterns
  //  to the indicated display until we hit the end of the string or
  //  until the "next col" exceeds the right side of the display.
  dmPrintPtr.Col = StartCol;
  while ( (CharCnt > 0) && (dmPrintPtr.Col <= dm_MAX_COL) )
  {
    dmPrintChar( *CharPtr++ );
    CharCnt--;
  }

}


/*-----------------------------------------------------------------------------
 *  d m P r i n t N C h a r s R i g h t
 *
 *  This is like the dmPrintNCharsCenter routine above except that the caller
 *  first places the print pointer to where he wants the text to *end*.
 *  Trailing blanks in the text are stripped, then the string is printed such
 *  that it ends up (last char column) where the cursor was originally placed.
 *
 *  This routine calculates the total dot columns needed for the text passed
 *  here (without trailing blanks), then backs up one less than that much and
 *  prints the text.
 *
 *  On return from this routine the col pointer is set to the column just
 *  past the end of the text that was printed, plus the appropriate
 *  intercharacter spacing columns.
 *
 *  NOTE: If the dots required for printing would result in backing up past
 *  column 0, this routine will start at column 0 and will print characters
 *  starting at the beginning of the text string.
 *
 *-----------------------------------------------------------------------------*/

void dmPrintNCharsRight( const char *CharPtr, uint8_t CharCnt )
{
  const char  *EndPtr;
  int16_t    StartCol;    //  Allow for possible neg value during calculation

  //  Figure out how many trailing blanks we have, and ignore them by reducing
  //  the CharCnt appropriately.  If we are passed "ABC DEF  " (9 chars),
  //  we'll detect the two trailing blanks, we'll reduce CharCnt from 9 to 7,
  //  and we'll only work with "ABC DEF" (7 chars).
  //  NOTE: This routine DOES NOT stip off leading blanks!
  EndPtr = CharPtr + CharCnt-1;
  while ( ((*EndPtr) == ' ') && (CharCnt > 1) )
  {
    CharCnt--;
    EndPtr--;
  }

  //  Back up (to the left) one less than the number of dot columns needed.
  //  For example, if we need 5 dot columns, back up 4.  The 5th dot column
  //  will then end up exactly where the print pointer was as we entered here.
  //  (Note: StartCol is a signed variable and could go negative here)
  StartCol = dmPrintPtr.Col - dmDotColsNeeded(CharPtr,CharCnt) + 1;

  //  If we backed up to the left of col 0 (neg value), start at 0.
  //  (String is too wide to right-justify as specified.)
  if ( StartCol < 0 )
    StartCol = 0;

  //  Examine the characters in the text string and copy the dot patterns
  //  to the indicated display until we hit the end of the string or
  //  until the "next col" exceeds the right side of the display.
  dmPrintPtr.Col = StartCol;
  while ( (CharCnt > 0) && (dmPrintPtr.Col <= dm_MAX_COL) )
  {
    dmPrintChar( *CharPtr++ );
    CharCnt--;
  }

}



/*-----------------------------------------------------------------------------
 *  d m P r i n t T e x t
 *
 *  This routine copies the dots for specified text string to the indicated
 *  display, starting at the location identified by dmPrintPtr.Col.
 *
 *  After the character string is copied, the Col variable is incremented
 *  by the width of the text plus the number of "intercharacter spacing"
 *  columns specified in the dmConfig variable.
 *
 *  This routine assumes that the area where this character is being placed
 *  is already blank.  This routine DOES NOT clear dots that are supposed to
 *  be off -- it only OR's on the dots that are supposed to be on.
 *-----------------------------------------------------------------------------*/

void dmPrintText( const char *TextPtr )
{
  //  Examine the characters in the text string and copy the dot patterns
  //  to the indicated display until we hit the end of the string or
  //  until the "next col" exceeds the right side of the display.
  while ( (*TextPtr != 0) && (dmPrintPtr.Col <= dm_MAX_COL) )
  {
    dmPrintChar( *TextPtr++ );
  }

  //  NOTE: Display data structure has enough extra dots (not visible) off the
  //  right edge of the display matrix that we can copy a character pattern
  //  up to 8 bits wide that starts in the very last column and we won't
  //  have to worry about any kind of overflow problems.

}



/*-----------------------------------------------------------------------------
 *  d m P r i n t T e x t C e n t e r
 *
 *  This is like the dmPrintText routine above except that the caller first
 *  places the print pointer to where he wants the text to be centered.
 *  Trailing blanks in the text are stripped, then the string is printed such
 *  that it ends up centered from where the cursor was originally placed.
 *
 *  This routine calculates the total dot columns needed for the text passed
 *  here, then backs up half that much and prints the text.
 *
 *  On return from this routine the col pointer is set to the column just
 *  past the end of the text that was printed, plus the appropriate
 *  intercharacter spacing columns.
 *
 *  NOTE: If the dots required for printing would result in backing up past
 *  column 0, this routine will start at column 0 and will print characters
 *  starting at the beginning of the text string.
 *
 *-----------------------------------------------------------------------------*/

void dmPrintTextCenter( const char *TextPtr )
{

  //  Calculate the length of the string passed here, then call
  //  the "Print N Chars Center" routine to handle everything.

  //  The "Print N Chars Center" routine will reduce N to strip off trailing blanks.
  dmPrintNCharsCenter( TextPtr, strlen(TextPtr) );

}


/*-----------------------------------------------------------------------------
 *  d m P r i n t T e x t R i g h t
 *
 *  This is like the dmPrintTextCenter routine above except that the caller
 *  first places the print pointer to where he wants the text to *end*.
 *  Trailing blanks in the text are stripped, then the string is printed such
 *  that it ends up (last char column) where the cursor was originally placed.
 *
 *  This routine calculates the total dot columns needed for the text passed
 *  here (without trailing blanks), then backs up one less than that much and
 *  prints the text.
 *
 *  On return from this routine the col pointer is set to the column just
 *  past the end of the text that was printed, plus the appropriate
 *  intercharacter spacing columns.
 *
 *  NOTE: If the dots required for printing would result in backing up past
 *  column 0, this routine will start at column 0 and will print characters
 *  starting at the beginning of the text string.
 *
 *-----------------------------------------------------------------------------*/

void dmPrintTextRight( const char *TextPtr )
{

  //  Calculate the length of the string passed here, then call
  //  the "Print N Chars Right" routine to handle everything.

  //  The "Print N Chars Right" routine will reduce N to strip off trailing blanks.
  dmPrintNCharsRight( TextPtr, strlen(TextPtr) );

}






// ****************************************************************************
// ****************************************************************************
//
//      B A S I C   N U M E R I C   S U P P O R T   R O U T I N E S
//
// ****************************************************************************
// ****************************************************************************



//  Caller sets these values:

PRIVATE uint16_t Num16;    //  Neg nums must be converted to positive...

PRIVATE char SignChar;     //  Sign char to print with this number

PRIVATE const char * TemplatePtr;       //  Pointer to the formatting template string


//  These variables are used by the put_Num16_using_Template routine.
//  Arrays sized so that we could support 32 bit numbers, and > six template sub chars.

PRIVATE char Digits[11];       //  Signed 32-bit is up to +/-2,147,483,647 ==> 10 digits.
                               //  Add one more digit to hold the sign character.

PRIVATE char *c;              //  Char pointer into the Template and destination arrays

PRIVATE char *src, *dst;      //  char ptrs used to copy template into destination array

PRIVATE uint8_t  d;            //  Index into the "Digits" array
PRIVATE uint8_t  ZBlankLimit;  //  Index into the "Digits" array -- limit to zero blanking

PRIVATE uint8_t  SubCnt;       //  substitution count: number of 9's and Z's in template

PRIVATE uint8_t  SignLocationFound;   //  found a '~' (sign char position) in the template


PRIVATE void PutNum16ToTempStringViaTemplate ( void )
{
  //  This routine "prints" the specified number into the dmTempString using the
  //  specified template, and adds a NUL to the end.  On return, the dmTempString
  //  contains the specified template, filled in with the numeric digits as appropriate,
  //  all in printable ASCII, with a terminating NUL character.

  //  If original working with a signed int, caller must have already converted
  //  original number to unsigned (if necessary) and placed it into Num16.
  //  Caller must have already put the final sign char (+,-, or ' ') into SignChar.

  //  Convert the number in Num16 (unsigned version) to printable digits.
  //  First, fill the Digits array with all 0's -- stored as *printable* 0's

  Digits[0] = Digits[1] = Digits[2] = Digits[3] = Digits[4] = Digits[5] = ' ';

  Digits[6] = Digits[7] = Digits[8] = Digits[9] = Digits[10] = '0';

  //  *NOTE: "Digits" is 11 digits long, to handle 32-bit plus sign.  But we know
  //  that we are only doing 16 bits and the biggest number is 65535, so we'll
  //  just work with the last 5 digits in the array.  If the user specifies a
  //  template with more than five 9's in it, he will get sign or zero-blanked
  //  digits in the leftmost 9's positions.

  while( Num16 >= 10000 )
  {
    Num16 -= 10000;
    Digits[6]++;
  }

  while( Num16 >= 1000 )
  {
    Num16 -= 1000;
    Digits[7]++;
  }

  while( Num16 >= 100 )
  {
    Num16 -= 100;
    Digits[8]++;
  }

  while( Num16 >= 10 )
  {
    Num16 -= 10;
    Digits[9]++;
  }

  Digits[10] += Num16;


  //  OKAY.  We now have a "printable ASCII' version of our number in the Digits array.
  //  First six digits are blanks, with five non-blanked digits at the right.
  //    i.e. 5 = "      00005".       123 = "      00123".       65535 = "      65535"

  //  Zero-Blanking and Digit substitution:
  //  Initially *assume* we'll Zero-blank ALL 11 digits, then scan through the template
  //  and see how many "forced" digits (9's) we have.  For each forced digit, back up
  //  the zero-blanking limit by one position to the left. i.e. if we find 3 forced
  //  digits ("ZZZZ99.9") then our zero-blank limit backs up to index 7.  This will let
  //  us zero-blank digits 6..7 of the Digits[] array, leaving Digits 8, 9, 10 intact.
  //
  //  Also, while we scan through the template, keep track of the total number of
  //  substitution characters (9's and Z's) that are defined in the mask.

  ZBlankLimit = 10;       //  Digit[10] is the last (rightmost) digit
  SubCnt = 0;
  SignLocationFound = FALSE;
  c = (char *)TemplatePtr;        //  Pointer to first char in the template

  while ( *c != 0 )       //  Scan through template until we hit NUL
  {
    if ( *c == '9' )
    {
      ZBlankLimit--;
      SubCnt++;
    }
    else if ( *c == 'Z' )
      SubCnt++;
    else if ( *c == '~' )
      SignLocationFound = TRUE;
    c++;
  }

  //  Now zero-blank the left part of Digits array, but leave N "forced digits" at end.
  //  "ZBlankLimit" is the index of the last char we're allowed to zero-blank.
  //  (Note: We start at digit[6] -- the first place we could have a digit with 16-bit.)
  d = 6;
  while ( (Digits[d] == '0') && (d <= ZBlankLimit) )
  {
    Digits[d] = ' ';
    d++;
  }
  //  "d" is now one past the last blank char in "digits[]" array (always have at least
  //  one non-blank...) and is now at the first non-blank digit we will print.  If user
  //  did not specify a particular position for the sign character, back up to that last
  //  blank digit and place the sign character as appropriate -- just before the number.
  if ( SignLocationFound == FALSE )
    Digits[d-1] = SignChar;

  //  Next, copy the entire *template*, as is, into the dmTempString destination.
  src = (char*)TemplatePtr;
  dst = (char*)&dmTempString[0];
  while ( *src != NUL )
    *dst++ = *src++;
  //  Add a NUL terminating char just past the end of the template.
  *dst = NUL;

  //  Finally, start at the *right* end of the printed template and the right end of
  //  the Digits array.  Back up through the template chars and replace 9's and Z's
  //  with characters (digits, sign, or blanks) from the Digits[] array as appropriate.
  //  We already know exactly how many substitutions we have to make.  Stop when done.
  c = dst-1;
  d = 10;

  while ( SubCnt > 0 )
  {
    //  For each substituion char in template, replace with digit
    if ( (*c == 'Z') || (*c == '9') )
    {
      *c = Digits[d];
      d--;
      SubCnt--;
    }
    else if ( *c == '~' )
    {
      *c = SignChar;
    }

    //  Back up to to the left in the template area
    c--;
  }

}





/*-----------------------------------------------------------------------------
 *  d m P r i n t U i n t 1 6 V i a T e m p l a t e  (Print Unsigned 16-bit)
 *
 *  d m P r i n t S i n t 1 6 V i a T e m p l a t e  (Print Signed 16-bit)
 *
 *  d m P r i n t S i n t 1 6 V i a T e m p l a t e N e g P o s
 *                              (Signed, with user specified neg, pos chars)
 *
 *  This routine prints a 16-bit number using a specified template, similar
 *  to "PIC" (picture) formatting in COBOL or PL/I.  The caller sends
 *  a char string with a printing template, and a 16-bit unsigned integer
 *  or signed integer value.
 *
 *  Template substitution characters:
 *     9 ==> unconditionally print a numeric digit
 *     Z ==> print numeric digit unless leading zero, then print sign or blank
 *     ~ ==> print sign character at this specific location (else automatic sign)
 *
 *  All other chars in the template (blanks, periods, commas, any other character)
 *  are copied straight through from the template to the put ptr output.
 *
 *  If the neg-pos version is used, the caller must also indicate what sign
 *  chars to use for negative numbers and positive numbers.  This option is
 *  typically used to specify '-' for negative and '+' for positive, so that
 *  offset values always have a +/- sign.  However, this option could also
 *  be used to specify alternative sign chars, like down arrow for neg and
 *  up arrow for pos, or left arrow for neg and right arrow for pos.
 *
 *  The print data always occupies the same number of characters as the
 *  template that was passed here.  All 9's and Z's in the template are
 *  replaced by numeric digits from the Number value.  A '~' may be used
 *  to locate the sign char at a specific position; otherwise, the sign
 *  char floats with the number content and appears in the 'Z' char just
 *  to the left of the complete number.
 *
 *  This makes it easy to print fixed point numbers to appear as floating
 *  point values.  For example, printing 123 using the template "  ZZ9.99"
 *  results in printing the value "    1.23".  Printing the value 5 using
 *  the same template results in the output "    0.05".  Since the "9"
 *  characters always print a non-zero-blanked digit, we get the desired
 *  output "0.05".  Without special handling, the normal zero-blanked
 *  output would be " . 5".
 *
 *  In all three versions of the routine, the caller can specify where the
 *  sign character goes by inserting a "~" at the desired location in the
 *  template.  This can be anywhere in the template, like at the right side
 *  of the number:
 *
 *       print -123 using "ZZZ9.99~" ==> "   1.23-".
 *       print  123 using "ZZZ9.99~" ==> "   1.23 ".  (normal mode with blank for pos)
 *       print +123 using "ZZZ9.99~" ==> "   1.23+".  (assuming '+' pos sign option)
 *
 *  The sign could also be far left, detached from the number:
 *       print -123 using "~ZZ9.99"  ==> "-  1.23".
 *
 *  You can actually specify more than one "~" if desired:
 *       print -123 using "~9.99~"   ==> "-1.23-".
 *       print  123 using "~9.99~"   ==> "+1.23+".    (pos sign = '+' option)
 *
 *
 *  UINT16 VERSION:  UNSIGNED
 *  The "unsigned" version can print a number from 0..65535 (5 digits).
 *  If a sign character is printed in a Z or '~' location, it is blank.
 *
 *  The template *can* have more than five substition chars (9's and Z's) and this
 *  routine will work properly, except that if there are more than five 9's
 *  (non-zero-blanking subs) some of the 9's will receive zero-blanked digits.
 *
 *    e.g. 25333 printed with template "9999999" ==> "  25333".
 *
 *  Based on the template those first two blanks should be hardcoded 0's, but for
 *  efficiency this 16-bit routine only works with 5-digit numbers.
 *
 *
 *  SINT16 VERSION:  DEFAULT SIGN CHARACTERS
 *  The normal "signed" version can print a number from -32764 .. +32763 (6 digits
 *  incl sign).  A sign character can appear ONLY in a "Z" digit or the '~' digit,
 *  as 9's are always filled with numeric digits (except if there are more than
 *  five 9's, the extra 9's act like Z's).
 *
 *  A '-' char is always printed for negative numbers and a blank char is always
 *  printed for non-negative numbers (0 and positive numbers).
 *
 *  The template *can* have more than six substition chars (9's and Z's) and this
 *  routine will work properly, except that if there are more than five 9's
 *  (non-zero-blanking subs) the extra 9's will act like Z's and receive zero-blanked
 *  digits or the sign character:
 *
 *    e.g. -25333 printed with template "9999999" ==> " -25333".
 *
 *  Based on the template those first two blanks should be hardcoded 0's, but for
 *  efficiency this 16-bit routine only works with 5-digit numbers, so the extra sub
 *  chars end up acting like Z's.
 *
 *
 *  SINT16 VERSION:  SIGN CHARACTERS SPECIFIED BY USER
 *  This is identical to the normal SINT16 version except the user must specify
 *  what char to use for a negative sign and what char to use for positive sign.
 *  Typically '-' and '+' would be used, but any printable char may be specified.
 *  For example, down and up arrows could be used for falling/rising values, or
 *  left and right arrows could be used for items pictured as varying left and
 *  right.
 *
 *-----------------------------------------------------------------------------*/

void dmPrintUint16ViaTemplate( const char *Template, uint16_t Number )
{
  //  Unsigned int passed here: sign always ' '
  SignChar = ' ';
  Num16 = Number;
  TemplatePtr = Template;

  //  Call the routine that does all the work
  PutNum16ToTempStringViaTemplate();

  //  Copy the results to the dot matrix display
  dmPrintText( dmTempString );
}


void dmPrintSint16ViaTemplate( const char *Template, int16_t Number )
{
  //  First of all, set the sign char, and if Number neg, convert to positive.
  if ( Number < 0 )
  {
    Num16 = -Number;      //  Convert to positive version of orig number.
    SignChar = '-';       //  Negative number always gets '-' sign
  }
  else
  {
    Num16 = Number;
    SignChar = ' ';
  }

  TemplatePtr = Template;

  PutNum16ToTempStringViaTemplate();

  //  Copy the results to the dot matrix display
  dmPrintText( dmTempString );
}


void dmPrintSint16ViaTemplatePosNeg( const char *Template, int16_t Number,
                                     char PosSignChar, char NegSignChar )
{
  //  First of all, set the sign char, and if Number neg, convert to positive.
  if ( Number < 0 )
  {
    Num16 = -Number;      //  Convert to positive version of orig number.
    SignChar = NegSignChar;   //  User sends us what sign to use for negative
  }
  else
  {
    Num16 = Number;
    if ( Num16 == 0 )     //  A number exactly = 0 gets no sign at all (blank)
      SignChar = ' ';
    else                      //  Else user sends us what sign to use for positive:
      SignChar = PosSignChar; //    typically a plus ('+'), but could be arrow, etc.
  }

  TemplatePtr = Template;

  PutNum16ToTempStringViaTemplate();

  //  Copy the results to the dot matrix display
  dmPrintText( dmTempString );
}





// **************************************************************************************
// **************************************************************************************
// **************************************************************************************
// **************************************************************************************

// >>>  THESE ROUTINES CONVERT THE INFO IN THE "DOT BUFFERS" (THE ARRAYS WE "PRINT" INTO)
// >>>  INTO THE LOW-LEVEL DATA WE NEED TO CLOCK OUT TO THE DISPLAY DRIVER CHIPS.


uint8_t   Driver5Leds;    //  Led bits for 5th driver in the chain
uint8_t   Driver10Leds;   //  Led bits for 10th driver in the chain
uint16_t  Driver11Leds;   //  Led bits for 11th driver in the chain

uint8_t   *DotsPtr;  //  Source pointer to dot matrix display info
uint8_t   *BufPtr;   //  Destination pointer into ddrvr buffers

/*-----------------------------------------------------------------------------
 *  P r e p a r e L e d s D a t a
 *
 *  Examine the high level LED requests and map those requests to the
 *  Drvr5Leds and Drvr10Leds bits.  Those variables are then OR'd into the
 *  actual display driver buffers at the appropriate locations.
 *----------------------------------------------------------------------------- */

PRIVATE void PrepareLedsData( void )
{
  //  These masks are used to selectively dim leds
  #define D5KeepLightBars (0x1000+0x0400+0x0800)
  #define D5KeepYellows (0x0100)
  #define D10KeepYellows (0x007F)


  //  Reset the leds data, then OR on the appropriate bits
  Driver5Leds = 0;    //  8-bit  -- top 3 bits are dot matrix, bottom 5 are LEDs
  Driver10Leds = 0;   //  8-bit  -- top 3 bits are dot matrix, bottom 5 are LEDs
  Driver11Leds = 0;   //  16-bit -- all bits are LEDs


  //  Miscellaneous LED's:  INFO and MENU, HEAT, PRESSURE
  if ( MiscLeds & MENU_BTN_LED )
    BIT_SET( Driver11Leds, 0x8000 );

  if ( MiscLeds & INFO_BTN_LED )
    BIT_SET( Driver10Leds, 0x10 );

  // if ( misc_leds & HEAT_ON_LED )       //  LED22
  //   BIT_SET( Driver5Leds, 0x10 );

  // if ( misc_leds & PRESSURE_ON_LED )   //  LED21
  //   BIT_SET( Driver5Leds, 0x08 );


  //  Action Button LEDs (ATM buttons)
  if ( ActionBtnLeds & A1_BTN_LED )
    BIT_SET( Driver11Leds, 0x1000 );

  if ( ActionBtnLeds & A2_BTN_LED )
    BIT_SET( Driver11Leds, 0x2000 );

  if ( ActionBtnLeds & A3_BTN_LED )
    BIT_SET( Driver11Leds, 0x4000 );

  if ( ActionBtnLeds & A4_BTN_LED )
    BIT_SET( Driver5Leds, 0x04 );

  if ( ActionBtnLeds & A5_BTN_LED )
    BIT_SET( Driver5Leds, 0x02 );

  if ( ActionBtnLeds & A6_BTN_LED )
    BIT_SET( Driver5Leds, 0x01 );


  //  Number Button LEDs
  if ( numberButtonLeds & N1_BTN_LED )
    BIT_SET( Driver11Leds, 0x0400 );

  if ( numberButtonLeds & N2_BTN_LED )
    BIT_SET( Driver11Leds, 0x0200 );

  if ( numberButtonLeds & N3_BTN_LED )
    BIT_SET( Driver11Leds, 0x0100 );

  if ( numberButtonLeds & N4_BTN_LED )
    BIT_SET( Driver11Leds, 0x0080 );

  if ( numberButtonLeds & N5_BTN_LED )
    BIT_SET( Driver11Leds, 0x0040 );

  if ( numberButtonLeds & N6_BTN_LED )
    BIT_SET( Driver11Leds, 0x0020 );

  if ( numberButtonLeds & N7_BTN_LED )
    BIT_SET( Driver11Leds, 0x0010 );

  if ( numberButtonLeds & N8_BTN_LED )
    BIT_SET( Driver11Leds, 0x0008 );

  if ( numberButtonLeds & N9_BTN_LED )
    BIT_SET( Driver11Leds, 0x0004 );

  if ( numberButtonLeds & N10_BTN_LED )
    BIT_SET( Driver11Leds, 0x0002 );


}


/*-----------------------------------------------------------------------------
 *  C o p y 7 5 D o t s P l u s L e d s T o B u f
 *
 *  This routine loads up 5 segment driver bufs with 80 bits of information.
 *  The first 75 bits are segment info for dot matrix displays.
 *  the last 5 bits are segment info for discrete LED's.
 *
 *  For efficiency, this routine is declared to copy 9 whole bytes from DotsPtr
 *  to BufPtr, then copy the top 3 bits of the 10th byte from DotsPtr to BufPtr,
 *  blended with the LEDs bits passed here.
 *
 *  [dddddddd] [dddddddd] [dddddddd] [dddddddd]
 *  [dddddddd] [dddddddd] [dddddddd] [dddddddd]       'd' = dot matrix dots
 *  [dddddddd] [dddlllll]                             'l' = discrete leds
 *
 *  The compiler keeps wanting to optimize duplicate code by creating little
 *  (inefficient) subroutines anyway, so hopefully this works out better.
 *----------------------------------------------------------------------------- */

PRIVATE void Copy75DotsPlusLedsToBuf( const uint8_t LedsData )
{

  //  Brute force copy 10 bytes from src to dest.
  //  Would memcpy be faster or more efficient?
  *(BufPtr+0) = *(DotsPtr+0);
  *(BufPtr+1) = *(DotsPtr+1);
  *(BufPtr+2) = *(DotsPtr+2);
  *(BufPtr+3) = *(DotsPtr+3);
  *(BufPtr+4) = *(DotsPtr+4);
  *(BufPtr+5) = *(DotsPtr+5);
  *(BufPtr+6) = *(DotsPtr+6);
  *(BufPtr+7) = *(DotsPtr+7);
  *(BufPtr+8) = *(DotsPtr+8);

  //  10th byte is dot info in top 3 bits, discrete LED info in bottom 5 bits
  *(BufPtr+9) = (*(DotsPtr+9) & 0xE0) | ( LedsData );
}


/*-----------------------------------------------------------------------------
 *  d m U p d a t e D i s p D r i v e r B u f s
 *
 *  This routine examines the current mid-level dot matrix display information
 *  and updates the low-level dot matrix display driver buffers as needed.
 *
 *  NOTE: This routine DISABLES and ENABLES interrupts!
 *        Don't call this routine if interrupts are not yet enabled!
 *----------------------------------------------------------------------------- */

void dmUpdateDispDriverBufs( void )
{
  uint8_t   r;      //  "row" index

  //  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
  //  We have a total of 14 display driver banks that we cycle through, stepping
  //  to the next bank every 1/900th of a second.  Consequently we need 14 sets
  //  of data for the display drivers, so that at each interrupt we can simply
  //  grab the next data buffer (mod 14) and clock it out to the drivers.
  //
  //  Each of the 14 display driver buffer arrays looks like this:
  //  [RowDrvr1] <- [RowDrvr2] <- [SegDrvr1] <- [SegDrvr2] <- ... <- [SegDrvr10]
  //    8-bit         8-bit         16-bit        16-bit               16-bit
  //
  //  For each of the 14 buffers, copy the dot matrix data from the mid level
  //  "dot" variables into the display driver data, then add in the info for
  //  the discrete LED's.
  //  - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -

  //  Calculate the low-level on/off status of each LED.
  //  This data will be merged with the "dots" data below as we
  //  update the contents of each display driver "row" buffer.
  PrepareLedsData();


  //  Put the static "row driver" info into each buffer (first two bytes)
  //    dispDotBuf[i][0] is the row driver for the bottom display of each pair
  //    dispDotBuf[i][1] is the row driver for the top display of each pair

  //  ** NOTE **
  //  This initial data should always be the same, so we don't need to worry about
  //  disabling interrupts here.  (The data we are writing *should* be the same
  //  as what's already there, but we rewrite each time just to be safe.)

  //  TOP DISPLAY (of each pair of displays)
  dispDotBuf[0][0] = 0;               //  Buf[0] is top row of 1-out-of-14
  dispDotBuf[0][1] = DOT_ROW_DRVR0;

  dispDotBuf[1][0] = 0;               //  Buf[1] is 2nd row of 1-out-of-14
  dispDotBuf[1][1] = DOT_ROW_DRVR1;

  dispDotBuf[2][0] = 0;               //  Buf[2] is 3rd row of 1-out-of-14
  dispDotBuf[2][1] = DOT_ROW_DRVR2;

  dispDotBuf[3][0] = 0;               //  Buf[3] is 4th row of 1-out-of-14
  dispDotBuf[3][1] = DOT_ROW_DRVR3;

  dispDotBuf[4][0] = 0;               //  Buf[4] is 5th row of 1-out-of-14
  dispDotBuf[4][1] = DOT_ROW_DRVR4;

  dispDotBuf[5][0] = 0;               //  Buf[5] is 6th row of 1-out-of-14
  dispDotBuf[5][1] = DOT_ROW_DRVR5;

  dispDotBuf[6][0] = 0;               //  Buf[6] is 7th row of 1-out-of-14
  dispDotBuf[6][1] = DOT_ROW_DRVR6;

  //  BOTTOM DISPLAY (of each pair of displays)
  dispDotBuf[7][0] = DOT_ROW_DRVR0;    //  Buf[7] is 8th row of 1-out-of-14
  dispDotBuf[7][1] = 0;

  dispDotBuf[8][0] = DOT_ROW_DRVR1;    //  Buf[8] is 9th row of 1-out-of-14
  dispDotBuf[8][1] = 0;

  dispDotBuf[9][0] = DOT_ROW_DRVR2;    //  Buf[9] is 10th row of 1-out-of-14
  dispDotBuf[9][1] = 0;

  dispDotBuf[10][0] = DOT_ROW_DRVR3;   //  Buf[10] is 11th row of 1-out-of-14
  dispDotBuf[10][1] = 0;

  dispDotBuf[11][0] = DOT_ROW_DRVR4;   //  Buf[11] is 12th row of 1-out-of-14
  dispDotBuf[11][1] = 0;

  dispDotBuf[12][0] = DOT_ROW_DRVR5;   //  Buf[12] is 13th row of 1-out-of-14
  dispDotBuf[12][1] = 0;

  dispDotBuf[13][0] = DOT_ROW_DRVR6;   //  Buf[13] is bottom row of 1-out-of-14
  dispDotBuf[13][1] = 0;


  //  Now update the column (segment) information.
  //  Take care of all 7 rows of the TOP display of EACH PAIR
  //  (do-while is slightly more efficient than "for" loop)
  r = 0;
  do
  {
    //  Since interrupt routine accesses these display driver buffers,
    //  we need to keep interrupts disabled until new data is complete.
  // do not allow interrupts or other tasks to run while programming
  // a FLASH word. Otherwise the micro ends up at the hard fault handler
  taskENTER_CRITICAL();

    //  TOP DISPLAY OF UPPER PAIR         (dmDisp[0] is the top display)
    DotsPtr = &(dmDisp[0].Row[r].Dots[0]);
    //  Set BufPtr to start of upper half's segment driver info (seg drvrs 1..5)
    BufPtr = &(dispDotBuf[r][2]);

    Copy75DotsPlusLedsToBuf( Driver5Leds );

    //  TOP DISPLAY OF LOWER PAIR       (Disp[2] is 3rd from top)
    DotsPtr = &(dmDisp[2].Row[r].Dots[0]);
    //  Set BufPtr to start of lower half's segment driver info (seg drvrs 6..10)
    BufPtr = &(dispDotBuf[r][12]);

    Copy75DotsPlusLedsToBuf( Driver10Leds );

    //  LAST SEGMENT DRIVER = DISCRETE LEDs
    dispDotBuf[r][22] = HIGH_BYTE( Driver11Leds );
    dispDotBuf[r][23] = LOW_BYTE( Driver11Leds );


    taskEXIT_CRITICAL();        // allow interrupts and other tasks
    r++;

    /* ***********************************************************************************
    //  Kill the LEDS:  The LED's are not banked -- they can be on 100%, if needed.
    //  However, they are way too bright at 100%, so after the first N banks we will
    //  zero out the leds data so that they are off for banks N+1 to 13.
    if ( r == 1 )
    {   //  Green LEDs are only on for banks/rows 0
      Driver5Leds = Driver5Leds & (D5KeepYellows+D5KeepLightBars);
      Driver10Leds = Driver10Leds & D10KeepYellows;
    }
    if ( r == 6 )
    {   //  Yellow LEDs are only on for banks/rows 0..5
      Driver5Leds = Driver5Leds & D5KeepLightBars;
      Driver10Leds = 0;
    }
    *********************************************************************************** */

  } while ( r <= 6 );


  //  Take care of all 7 rows of the BOTTOM display of EACH PAIR
  //  (do-while is slightly more efficient than "for" loop)
  r = 0;
  do
  {
    //  Since interrupt routine accesses these display driver buffers,
    //  we need to keep interrupts disabled until new data is complete.
    taskENTER_CRITICAL();         //  +++ INTERRUPTS DISABLED +++

    //  BOTTOM DISPLAY OF UPPER PAIR    (Disp[1] is 2nd from top)
    DotsPtr = &(dmDisp[1].Row[r].Dots[0]);
    //  Set BufPtr to start of upper half's segment driver info (seg drvrs 1..5)
    BufPtr = &(dispDotBuf[r+7][2]);

    Copy75DotsPlusLedsToBuf( Driver5Leds );


    //  BOTTOM DISPLAY OF LOWER PAIR   (Disp[3] is 4th from top)   <<< DOES NOT EXIST NOW
    DotsPtr = &(dmDisp[3].Row[r].Dots[0]);
    //  Set BufPtr to start of lower half's segment driver info (seg drvrs 6..10)
    BufPtr = &(dispDotBuf[r+7][12]);

    Copy75DotsPlusLedsToBuf( Driver10Leds );

    //  LAST SEGMENT DRIVER = DISCRETE LEDs
    dispDotBuf[r+7][22] = HIGH_BYTE( Driver11Leds );
    dispDotBuf[r+7][23] = LOW_BYTE( Driver11Leds );


    taskEXIT_CRITICAL();      // allow interrupts and other tasks
    r++;
  } while ( r <= 6 );

}


void vDisplayTaskHL(void *pvParameters)
/*
// This task uses vTaskDelayUntil() to run periodically 8 times per second
// or every 125mS. This task is executed to update the display buffers
// with new display data.
//
//
// Receives:  *pvParameters - pointer to task parameter(s)
//
// Returns:   void
*/
{
portTickType xLastWakeTime;
uint8_t MsgTmr;

  /*
  // all task initializers happen here prior to entering the task's
  // infinite loop, ( while(TRUE) )
  */

  // PORTC bit 13 is the display driver strobe. After data is shifted
  // into the dislay drivers it must be strobed through to the paralell
  // outputs
  GPIOC->MODER |= GPIO_MODER_MODER13_0;     // make PC13 an output

  // set the output type to push/pull
  GPIOC->OTYPER &= ~GPIO_OTYPER_OT_13;

  GPIOG->MODER |= GPIO_MODER_MODER4_0;     // make PG4 an output
  GPIOG->OTYPER &= ~GPIO_OTYPER_OT_4;
  GPIOG->ODR &= ~BIT4;

  // init xLastWakeTime for use with vTaskDelayUntil()
  xLastWakeTime = xTaskGetTickCount();
  dotRowNum = 0;
  dmBlinkTmr = 0;
  MsgTmr = 0;

  TIM3->CR1 |= BIT0;                // enable the timer3 IRQ

  while(TRUE)
  {
    // this task runs at 8 Hz
    vTaskDelayUntil(&xLastWakeTime, (125 / portTICK_RATE_MS));
    ++dmBlinkTmr;
    ++MsgTmr;

    //  We TURN OFF ALL leds/dec pts and BLANK ALL DIGITS here at the top of the main loop.
    //  The current user-io code only needs to turn on the digits, leds, and decimal pts
    //  it actively wants on;  otherwise, the user-io code can assume digits are blank,
    //  leds & dec pts already off.
    MiscLeds = 0;
    numberButtonLeds = 0;
    ActionBtnLeds = 0;
    //  Blank out the high level dot matrix displays
    dmBlankEntireDisp( &dmDisp[0] );
    dmBlankEntireDisp( &dmDisp[1] );
    dmBlankEntireDisp( &dmDisp[2] );

    if(dmBlank == FALSE)
    {
      //  Set up for normal text printing -- 1-dot-column spacing between chars
      dmSetTextMode();

      //  Animation seq increments every 1/8th of a second
      if ( dmAnimationSeq < 255 )
        dmAnimationSeq++;

      if(SSstate == DO_SPINNER)
        DoSpinner(0, 0, DO_SPINNER);


      //  All displays blanked and all LEDs are off.
      //  We only need to turn on what we want on -- don't have
      //  to do anything for the leds that should be off.
      //
      // DispLine1[] - DispLine3[] are written to externally
      dmSetPrintPtr( &dmDisp[0], dmColLine1);
      dmTextPrinter[dmPrinterLine1](DispLine1);

      dmSetPrintPtr( &dmDisp[1], dmColLine2);
      dmTextPrinter[dmPrinterLine2](DispLine2);

      dmSetPrintPtr( &dmDisp[2], dmColLine3);
      dmTextPrinter[dmPrinterLine3](DispLine3);


      // if the blink timer has lapsed
      if(dmBlinkTmr == 8)
      {
        dmBlinkTmr = 0;
        numberButtonLeds = NumberBtnsToBlink;
        ActionBtnLeds = ActionBtnsToBlink;
        MiscLeds = MiscBtnsToBlink;
      }


// >>> THIS CODE GOES AT THE BOTTOM OF THE MAIN LOOP

      //  U p d a t e   D i s p l a y   B u f f e r s ?
      //  Periodically, we need to update the display driver buffers
      //  This "update disp bufs()" routine examines the current high-level display
      //  (dot) arrays and updates the low-level driver data arrays that hold the
      //  bits we actually clock out to the display driver chips.
      dmUpdateDispDriverBufs();
      dmNeedDispUpdate = FALSE;
    }
  }
}


void BlankDisplay(void)
/*
// Blanks all 3 lines of the display and then sets a flag that the display
// task will reset so that it is ensured that the blanking took place.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  dmBlank = TRUE;         // blank the display

  // blanking is indicated, zero out the display driver buffers
  memset( &dispDotBuf, 0, sizeof(dispDotBuf) );

  // allow the display system time to blank the display
  vTaskDelay(130 / portTICK_RATE_MS);
}


void UnBlankDisplay(void)
/*
// Blanks all 3 lines of the display and then sets a flag that the display
// task will reset so that it is ensured that the blanking took place.
//
//
// Receives:  void
//
// Returns:   void
*/
{
  dmBlank = FALSE;        // blank the display
}


void DoSpinner(char *dispstr, uint8_t i, uint8_t ss)
/*
// Places and animates a spinner object in the string 'dispstr' at
// index i
//
//
// Receives:  *dispstr  - display line string to display the spinner
//            i         - index into dispstr to place the spinner
//            ss        - stop/continue/start displaying the spinner
//
// Returns:   void
*/
{
uint8_t addi, addf;
static uint8_t si;
static char sch[] = {'|', '/', '-', '\\'};

  // if ss (spin state) == START_SPINNER then init and start the spinner
  if(ss == START_SPINNER)
  {
    if(i > 11)                  // if the spinner index is beyond 11
      return;                   // then return without starting the spinner

    addf = 0;                   // flag for adding spaces to the display string

    // the spinner index may have been specified beyond the display string's
    // NULL terminator. If so, spaces must be added so that it is displayed
    for(addi = 0; addi <= i; addi++)
    {
      if(dispstr[addi] == '\0') // if the NULL terminator has been reached
        addf = 1;               // set the "add spaces' flag

      if(addf == 1)             // if the 'add spaces' flag is set
        dispstr[addi] = ' ';    // put a space at this index location
    }

    si = 0;                     // si indexes the spinner characters in sch[]
    Spi = i;                    // Spi holds the spinner index
    Spinstr = dispstr;          // Spinstr points to the display string used
    Spinstr[Spi] = sch[si++];   // place the first spinner char
    Spinstr[Spi + 1] = '\0';    // NULL terminate just beyond the spinner index
    SSstate = DO_SPINNER;       // advance the spin state to DO_SPINNER
  }

  // if ss (spin state) == DO_SPINNER then perform the spinner function
  else if(ss == DO_SPINNER)
  {
    Spinstr[Spi] = sch[si++];   // display the spin char and advance the index
                                // to the next spin char
    if(si > 3)                  // if index is beyond the last spin char
      si = 0;                   // reset it to the first char
  }

  // if ss (spin state) == NO_SPINNER then halt the spinner function
  else if(ss == NO_SPINNER)
  {
    Spi = 0;                    // reset the spinner index
    Spinstr = 0;                // NULL the display string pointer
    SSstate = NO_SPINNER;       // and set the spin state to NO_SPINNER
  }
}





