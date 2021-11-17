/*
// GPTimer4.h                           (c) 2012 Henny Penny Corp. - Eaton, OH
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

// Module function prototypes made external for the application
//
// extern void TurnAudio(uint8_t);
extern void SetAudioFrequency(uint16_t);
extern void SetAudioDutyCycle(uint16_t);
extern void SetAudioParameters(uint16_t, uint8_t, uint8_t);
extern void InitTimer4(void); 												// >>> Make sure this routine is initialized correctly.



// Module variables made external for the application:

extern uint16_t AudioFrequency;
extern uint16_t AudioDutyCycle;






