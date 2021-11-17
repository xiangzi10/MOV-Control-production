/*
// GPTimer2.h                           (c) 2012 Henny Penny Corp. - Eaton, OH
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

#ifndef GPTIMER2_H
#define GPTIMER2_H

#include "GPTimer2_public.h"

// macros
//

// If the system needs 1 timer, set this value to 1, then this timer would have an index of 0.
// Typical value is 8, if system needs these timers.
// Set value to 0 to turn this feature off.
#define MAX_SYS_TIMERS 1


#define DISPLAY_PERIOD 9

// Function prototypes:

uint8_t StartTimer(uint32_t, SYSTMR *);
void AbortTimer(SYSTMR *);
void Delay(uint32_t);
void InitTimer2(void);

#endif // GPTIMER2_H





