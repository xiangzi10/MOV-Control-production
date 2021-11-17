/* ***********************************************************************************
 * LegacyMain.h
 * *********************************************************************************** */

#ifndef LEGACY_MAIN_H
#define LEGACY_MAIN_H

extern uint8_t  pwr_up_delay;
extern uint8_t  pwr_up_delay_tmr_16hz;

//  m a i n _ l o o p _ c n t 
//  "main_loop_cnt" is incremented every pass through the main loop.  The main purpose of this variable
//  is simply to track the number of times we make it through the main loop in a given amount of time, 
//  as an indication of how heavily loaded our execution resources are.
extern uint16_t main_loop_cnt;           //  Incr by main loop; reset each second by timer interrupt
extern uint16_t main_loops_per_sec;      //  Updated by timer interrupt routine once each second

extern uint8_t	bothVatsAreOff;

// Function prototype:
void legacyMain( void );

#endif // LEGACY_MAIN_H