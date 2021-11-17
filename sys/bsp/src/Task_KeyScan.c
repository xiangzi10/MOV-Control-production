/*
//  Task_KeyScan.c                      (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Handles all key input including debounce and validation. New key presses
//  are converted to scan codes and placed in the key input buffer. The
//  application calls "uint8_t GetKey(void)" to get key presses from the input
//  buffer.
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

#define task_keyscanc 1        // for protos.h and vars.h

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
#include "Task_KeyScan.h"
#include "SPI1.h"


// Module function prototypes
void vKeyScanTask(void *);
void ScanKeys(void);
void PutKey(uint8_t);
uint8_t GetKey(void);
uint8_t KeyIsPressed(uint8_t);
void EnableKeyRepeat(uint8_t, uint16_t, uint16_t);
void DoRepeat(void);
void DisableKeyRepeat(uint8_t);
void NoRepeatHandler(void);
void InitialDelayHandler(void);
void RepeatingHandler(void);



// Module variables
//
xTaskHandle KeyScanHandle;
xSemaphoreHandle BinSem_ScanKeys;
uint8_t KeyIn;
uint8_t KeyOut;
uint8_t KeyCount;
uint8_t CurrentRepeatKey;
uint8_t RepeatState;            // states defined in TigerBoard Rev ?.h
uint16_t RepeatInitialDelay;    // value represents time in 20ms increments
uint16_t RepeatPeriod;          // value represents time in 20ms increments
uint16_t RunningInitialDelay;
uint16_t RunningPeriod;
uint32_t keysRawCurrent;
uint32_t keysRawLast;
uint32_t keysCurrentDebounced;
uint32_t keysLastDebounced;
uint32_t keysNew;
uint32_t keysRepeatEnable;
uint8_t KeyPressBuff[MAX_KEY_BUF + 1];
void (*RepeatHandlers[3])(void);

const uint8_t scancodes[MAX_SCANCODES] =
{
  ACTION_1_KEY,
  MENU_KEY,
  INFO_KEY,
  ACTION_4_KEY,
  ACTION_6_KEY,
  ACTION_5_KEY,
  NOT_USED,
  NUMBER_10_KEY,
  NUMBER_1_KEY,
  NUMBER_9_KEY,
  NUMBER_8_KEY,
  NUMBER_7_KEY,
  NUMBER_6_KEY,
  NUMBER_5_KEY,
  NUMBER_4_KEY,
  NUMBER_3_KEY,
  NUMBER_2_KEY,
  NOT_USED,
  ACTION_3_KEY,
  ACTION_2_KEY
};



void vKeyScanTask(void *pvParameters)
/*
// Runs every 20 milliseconds, scans and debounces the key ports and
// handles the key repeat function.
//
//
//
// Receives:  *pvParameters - pointer to task parameter(s)
//
// Returns:   void
*/
{
uint8_t i;
portTickType xLastWakeTime;

  /*
  // all task initializers happen here prior to entering the task's
  // infinite loop, ( while(TRUE) )
  */

  keysRawLast = 0;
  keysRawCurrent = 0;
  keysCurrentDebounced = 0;
  keysLastDebounced = 0;
  keysNew = 0;
  keysRepeatEnable = 0;
  RepeatInitialDelay = 0;
  RepeatPeriod = 0;
  RunningInitialDelay = 0;
  RunningPeriod = 0;
  CurrentRepeatKey = 0;
  RepeatState = NO_REPEAT;

  // set up the repeat state handler pointer array to call the
  // correct repeat handler per the repeat state
  RepeatHandlers[NO_REPEAT] = NoRepeatHandler;
  RepeatHandlers[INITIAL_DELAY] = InitialDelayHandler;
  RepeatHandlers[REPEATING] = RepeatingHandler;

  // key buffer indexes and counter
  KeyIn = 0;
  KeyOut = 0;
  KeyCount = 0;

  // init xLastWakeTime for use with vTaskDelayUntil()
  xLastWakeTime = xTaskGetTickCount();

  // KeyScan task loop. This loop uses vTaskDelayUntil() to be scheduled
  // to run once every 20 millie seconds.
  //
  // Every 20 milliseconds the key input ports are read, debounced
  // and recorded. The key repeat functionality is also included every
  // pass through the loop
  while(TRUE)
  {
    // This function call ensures that the keys are scanned
    // at 20 millisecond intervals
    vTaskDelayUntil(&xLastWakeTime, (20 / portTICK_RATE_MS));

    // get raw key data, debounce and determine new key presses
    ScanKeys();

    // read and write the IO board serial IO
    SPI1PutBytes(IOoutBuf.obBuf);

    // if any new key presses put them in the key press buffer
    if(keysNew > 0)
    {
      // convert raw key press data into scan codes and place them in
      // the key press buffer
      for(i = 0; i < MAX_SCANCODES; i++)
      {
        if(keysNew & 1)
          PutKey(scancodes[i]);

        keysNew >>= 1;
      }
    }

    //                ***  KEY REPEAT   ***
    //
    // Key repeate functionality is divided into 3 distinct states which
    // are 'NO_REPEAT', 'INITIAL_DELAY' and 'REPEATING'.
    //
    // Each repeat state has its own function for handling that state.
    // Pointers to these state handlers are written into the locations of
    // the function pointer array 'RepeatHandlers[]' and the value of
    // 'RepeatState' is used to call the correct state handler. After
    // initialization 'RepeatState' is managed by the state handlers
    // them selves.
    //
    // The use of a STATE code structure coupled with an array of function
    // pointers and a current state variable allows for a single function call
    // to handle the repeat functionality without the use of time consuming
    // "switch and case" or "if, else if" code structures.
    RepeatHandlers[RepeatState]();
  }

  // if for any reason task execution reaches this point the task
  // must delete itself befor it executes its return instruction
  vTaskDelete(NULL);
}


void ScanKeys(void)
/*
// Reads the key inputs from their ports and assembles them into a single
// 32 bit word.
//
//
// Receives:  void
//
// Returns:   void
*/
{
uint32_t buf;

    // copy old current key presses to keysLast
    keysLastDebounced = keysCurrentDebounced;
    keysRawLast = keysRawCurrent;

    // read the port B key inputs
    buf = (GPIOB->IDR & PORTB_SWITCH_MASK);

    // compact the bits to fit neatly in the key press vars
    if(buf & BIT5)          // if bit5 is hi
    {
      buf |= BIT6;          // copy it to bit6
      buf &= ~BIT5;         // and erase bit5
    }

    // place PORTB key presses in the current key press holder
    keysRawCurrent = (buf << 10);   // shifted into the upper 16 bits (16 - 19)

    // read the port D key inputs
    buf = (GPIOD->IDR & PORTD_SWITCH_MASK);

    // compact the bits to fit neatly in the key press vars
    if(buf & BIT12)         // if bit 12 is hi
    {
      buf |= BIT2;          // copy it to bit2
      buf &= ~BIT12;        // and erase bit 12
    }

    if(buf & BIT15)         // if bit15 is hi
    {
      buf |= BIT8;          // copy it to bit8
      buf &= ~BIT15;        // and erase bit15
    }

    // place PORTD key presses in the current key press holder
    keysRawCurrent |= buf;

    // place PORTE key presses in the current key press holder
    // no packing necessary
    keysRawCurrent |= (GPIOE->IDR & PORTE_SWITCH_MASK);

    // place PORTG key presses in the current key press holder
    // no packing necessary
    keysRawCurrent |= (GPIOG->IDR & PORTG_SWITCH_MASK);

    // keysCurrentDebounced represents the debounced key inputs
    // both TRUE or PRESSED and FALSE or NOT PRESSED
    keysCurrentDebounced |= (keysRawCurrent & keysRawLast);
    keysCurrentDebounced &= (keysRawCurrent | keysRawLast);

    // record any new key presses
    keysNew = ((keysCurrentDebounced ^ keysLastDebounced) & keysCurrentDebounced);
}


void PutKey(uint8_t keycode)
/*
// Places a scan code 'keycode' in the keypress ring buffer
//
//
// Receives:  keycode - key scan code to be placed in the buffer
//
// Returns:   void
*/
{
  // place the key code in the buffer
  KeyPressBuff[KeyIn++] = keycode;
  ++KeyCount;                   // increment the key counter

  if(KeyIn > MAX_KEY_BUF)       // manage the buffer index
    KeyIn = 0;
}


uint8_t GetKey(void)
/*
// Retrieves and returns a scan code from the keypress ring buffer
//
//
// Receives:  void
//
// Returns:   a key scan code from the buffer or NO_KEY if none available
*/
{
uint8_t key;

  if(KeyCount == 0)             // if no key codes in the buffer
    return NO_KEY;              // let caller know

  --KeyCount;                   // decrement the key counter
  key = KeyPressBuff[KeyOut++]; // get the next key code

  if(KeyOut > MAX_KEY_BUF)      // manage the buffer index
    KeyOut = 0;

  return key;                   // return the key code
}


uint8_t KeyIsPressed(uint8_t keyCode)
/*
// performs the key repeat function on the repeat enabled key if any
//
//
// Receives:  keycode - key scan code to enable auto repeat for
//
// Returns:   TRUE or FALSE if passed in key pressed / not pressed.
*/
{
uint8_t i;
uint32_t kbuf;

  kbuf = keysRawCurrent;  // make a copy of the keys currently pressed

  // look to see if keyCode matches a currently pressed key
  for(i = 0; i < 20; i++)
  {
    if(kbuf & 1)          // always looking at the least significant bit
    {                     // if this key is pressed return TRUE
      if(scancodes[i] == keyCode)
        return TRUE;
    }

    kbuf >>= 1;           // look at next key
  }

  return FALSE;           // no keys match, return FALSE
}


void EnableKeyRepeat(uint8_t keyCode, uint16_t initialDelay_10ths, uint16_t repeatPeriod_10ths)
/*
// Enables the auto repeat of a key 'keyCode' held pressed
//
//
// Receives:  keycode - key scan code to enable auto repeat for
//
// Returns:   void
*/
{
uint8_t i;

  // get the bit index for this keycode
  for(i = 0; i < 20; i++)
  {
    if(keyCode == scancodes[i])
      break;
  }

  // or in the bit for this keycode to enable auto repeat
  // for this keycode
  keysRepeatEnable = (1 << i);

  // record the repeat key scan code
  CurrentRepeatKey = keyCode;

  RepeatInitialDelay = (initialDelay_10ths * 5);
  RepeatPeriod = (repeatPeriod_10ths * 5);
}


void DisableKeyRepeat(uint8_t keycode)
/*
// Disables the auto repeat of a key 'keycode'
//
//
// Receives:  keycode - key scan code to disable auto repeat for
//
// Returns:   void
*/
{
  // reset the repeatkey bit indicator
  keysRepeatEnable = 0;

  // reset the repeat key scan code, the time keepers and the
  // repeat state indicator
  CurrentRepeatKey = 0;
  RepeatInitialDelay = 0;
  RepeatPeriod = 0;
  RepeatState = NO_REPEAT;
}


void NoRepeatHandler(void)
/*
// Repeat function 'NO_REPEAT' state handler
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // if a key is enabled for repeat and is also pressed start a
  // repeat cycle for that key
  if((keysCurrentDebounced & keysRepeatEnable) > 0)
  {
    RunningInitialDelay = 0;      // reset the time keeping arguments
    RunningPeriod = 0;
    RepeatState = INITIAL_DELAY;  // and advance the repeat state to
  }                               // perform the initial delay
}


void InitialDelayHandler(void)
/*
// Repeat function 'INITIAL_DELAY' state handler
// Handles delay before key starts repeating.
//
// Receives:  void
//
// Returns:   void
*/
{
  // if the key to be repeated is not pressed go back to the NO_REPEAT state
  if((keysCurrentDebounced & keysRepeatEnable) == 0)
    RepeatState = NO_REPEAT;

  // else perform the initial delay until it has expired
  else
  {
    // increment the initial delay time keeper until it expires
    if(RunningInitialDelay < RepeatInitialDelay)
      ++RunningInitialDelay;

    // initial delay has expired, repeat the key once here and advance
    // to the repeating state
    else
    {
      PutKey(CurrentRepeatKey);
      RepeatState = REPEATING;
    }
  }
}


void RepeatingHandler(void)
/*
// Repeat function 'REPEATING' state handler
//
//
// Receives:  void
//
// Returns:   void
*/
{
  // if the key to be repeated is not pressed go back to the NO_REPEAT state
  if((keysCurrentDebounced & keysRepeatEnable) == 0)
    RepeatState = NO_REPEAT;

  // else perform the repeat by placing the keycode into the key buffer
  // every expiration of the repeat period until the key is no longer
  // pressed or until repeat is disabled
  else
  {
    if(RunningPeriod < RepeatPeriod)
      ++RunningPeriod;

    else
    {
      RunningPeriod = 0;
      PutKey(CurrentRepeatKey);
    }
  }
}




