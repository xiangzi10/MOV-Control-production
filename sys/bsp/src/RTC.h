/*
// RTC.h                                (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Harold Ritter, Craig Vagedes; Henny Penny Corporation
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

#ifndef RTC_H
#define RTC_H

#include <stdbool.h>
#include "RTC_public.h"

// macros:

// *** RTC Base Year ***
// The RTC date register has a tens field with a maximum possible value of 15
// which represents 150 years. Therefore a base year value must be added to get
// a correct year value for the date
#define BASE_YEAR  (uint16_t) 2000  // must be added to year fields of RTC->DR

// Function prototypes:

bool IsLeap(uint16_t);
void RTCcontrolBit(uint32_t, uint8_t);
// bool InitRTC(Date *, bool);
void InitRTC(uint8_t ForceINIT);


// Module variables made external for the application:

extern const char months[12][10];
extern const char days[7][10];

#endif // RTC_H




