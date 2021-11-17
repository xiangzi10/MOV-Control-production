/*
//  RTC.c                               (c) 2012 Henny Penny Corp. - Eaton, OH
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
//  Drivers and API for the Real Time Clock module located on the
//  microcontroller.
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

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// CMSIS includes
#include <stm32f2xx.h>

#include "MyDefs.h"

// OpenRTOS includes
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include <semphr.h>


// application includes
#include "LovBoard.h"
#include "BackupDomain.h"
#include "RTC.h"
#include "RTC_public.h"

// Variables:

//  D o u b l e   B u f f e r e d   I n p u t   f r o m   T i m e K e e p e r 
//  Several systems in this project may be dependent on a reliable time-of-day clock. 
//
//  For reliability, we will buffer the data read from the TimeKeeper chip such that all of the data 
//  except the seconds value will have to agree in two consecutive readings from the TimeKeeper chip
//  before we will pass that data onto the high level "tod_xxx" values that are accessed by application level
//  routines.  Without this protection, a single "glitch" reading from the TimeKeeper could result in
//  an immediate reset of daily statistics totals, etc.
// 
//      get_tod_from_timekeeper:
//
//             <read chip data into "newest" yr, mo, day, etc.>
//
//             if ( newest data == prev data )*  tod_xxx = newest data;     // * Not incl seconds
//
//             prev data = newest data;
//     
//  With the buffered method described above, a "glitch" reading would not be passed on to the tod_xxx vars.
//  The "if (newest data == prev data)" test would fail, so the tod_xxx variables would not be updated
//  that time and would simply retain their previous value for an extra second.  (The test would fail twice --
//  when the glitch data is in "newest" and again when the glitch data is in "prev".)
//
//  When the time value legitimately rolls over to a new minutes value (or hours, day, etc.) the buffered
//  handling will result in a 1/2 second delay.  When the new time is in the "newest" data, the compare to
//  prev will fail.  A 1/2 second later, however, the new minutes value is in "prev" and the newest value
//  read from the chip should agree with it again, so the tod_xxx variables will be updated.  Note that
//  this 1/2 second delay occurs consistently at every minutes rollover.  If displaying only hours and
//  minutes for time (no seconds), then absolutely no delay is detectible.  (If seconds were to be
//  displayed, the 6:59:59 time would be displayed for 1-1/2 seconds, and the 7:00:00 time would only appear
//  for 1/2 second before incrementing to 7:00:01

//  These hold the most recent data read from the TimeKeeper chip
uint8_t new_rdg_year;            //  0..99
uint8_t new_rdg_month;           //  1..12
uint8_t new_rdg_date;            //  1..31
uint8_t new_rdg_hours;           //  0..23
uint8_t new_rdg_minutes;         //  0..59
uint8_t new_rdg_seconds;         //  0..59

//  These hold the data read from the TimeKeeper chip during the previous transfer
uint8_t prev_rdg_year;           //  0..99
uint8_t prev_rdg_month;          //  1..12
uint8_t prev_rdg_date;           //  1..31
uint8_t prev_rdg_hours;          //  0..23
uint8_t prev_rdg_minutes;        //  0..59
uint8_t prev_rdg_seconds;        //  0..59

uint8_t new_rdg_values_are_dst;  //  TRUE ==> values are operating as Daylight Saving Time


// Function prototypes:

bool IsLeap(uint16_t);     				// determines if a year is a leap year
void RTCcontrolBit(uint32_t, uint8_t); // set or rest a bit in RTC_CR register
void GetRTC(Date *);        				// reads the rtc data from the rtc, doesn't care about DST.
void GetDateAndTime(year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST);
void SetTheRTC( year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST );
void InitRTC(uint8_t ForceINIT);

// Module variables:

Date date_time;

const char months[12][10] =
{
  "January",
  "February",
  "March",
  "April",
  "May",
  "June",
  "July",
  "August",
  "September",
  "October",
  "November",
  "December"
};

const char days[7][10] =
{
  "Monday",
  "Tuesday",
  "Wednesday",
  "Thursday",
  "Friday",
  "Saturday",
  "Sunday"
};


bool IsLeap(uint16_t yr)
/*
// Determines if the year 'yr' is a leap year or not. Returns TRUE if 'yr' is
// a leap year and FALSE otherwise.
//
//
// Receives:  yr - year for leap determination
//
// Returns:   bool - TRUE if 'yr' is a leap year and FALSE if not
*/
{
  // leap years are evenly divisable by 4 and 400 but not 100
  if(!((yr % 4) | (yr % 400)) && yr % 100)
    return TRUE;              // if leap year return true

  return FALSE;               // else return false
}


void RTCcontrolBit(uint32_t bit, uint8_t lvl)
/*
// Sets or clears a bit in the RTC_CR register. 'bit' holds the bit
// to be written and 'lvl' determines if it is to set or reset.
//
// The function "void OpenBackupDomainAccess(void)" must be called prior
// to the call to this function or the bit change will not happen.
//
//
// Receives: bit - bit to be written
//           lvl - logic level of the bit to be written
//
// returns:  void
*/
{
  // enable writes to all of the RTC registers
  RTC->WPR = 0xca;
  RTC->WPR = 0x53;

  if(lvl > 0)                   // if bit is to be set
    RTC->CR |= bit;             // OR it in

  else                          // if bit is to be reset
    RTC->CR &= ~bit;            // AND it out

  // disable writes to all of the RTC registers
  RTC->WPR = 0x37;
}


void GetRTC(Date *rtc)
/*
// Reads the RTC date and time registers then converts the data to readable
// integer representations inside the structure 'rtc'.
//
// NOTE:
// The other version of this routine (GetDateAndTime) reads the values into
// a date structure and a time structure (year_month_date_t & hour_min_sec_t).
// GetDateAndTime also handles a day light savings flag.
//
//
// Receives: rtc - pointer to a structure containing ASCII time and date data
//
// returns:  void
*/
{
uint32_t treg;
uint32_t dreg;

  treg = RTC->TR;             // read the RTC time and date registers
  dreg = RTC->DR;

  // get the date from the RTC_DR register into the date_time struct
  rtc->year = ((dreg >> 16) & 0x0f) + (((dreg >> 20) & 0x0f) * 10) + BASE_YEAR;
  rtc->dow = ((dreg >> 13) & 0x07);
  rtc->dom = (dreg & 0x0f) + (((dreg >> 4) & 0x03) * 10);
  rtc->month = ((dreg >> 8) & 0x0f) + (((dreg >> 12) & 0x01) * 10);

  // get the time from the RTC_TR register into the date_time struct
  rtc->hour = ((treg >> 16) & 0x0f) + (((treg >> 20) & 0x03) * 10);
  rtc->minutes = ((treg >> 8) & 0x0f) + (((treg >> 12) & 0x07) * 10);
  rtc->seconds = (treg & 0x0f) + (((treg >> 4) & 0x07) * 10);
}

// ------------------------------------------------------------------------------------------------
// GetDateAndTime
//
// Update the pointed to date and time structs as well as the day light savings time flag.
//
// This function converts the RTC BCD values into binary values and stores them in the 
// new_rdg_xxx variables.
// ------------------------------------------------------------------------------------------------

void GetDateAndTime(year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST)
{
   uint32_t treg;
   uint32_t dreg;

   //  NOTE: We always operate in 24-hour mode: hrs = 0..23
   // tod_date.year    0..99
   // tod_date.month   1..12
   // tod_date.date    1..31
   // tod_time.hour    0..23
   // tod_time.min     0..59
   // tod_time.sec     0..59

   //  Convert new reading BCD buffer values into binary form for tod_xxx variables.
   treg = RTC->TR;             // read the RTC time and date registers
   dreg = RTC->DR;

   // get the date from the RTC_DR register into the date vars
   new_rdg_year = ((dreg >> 16) & 0x0f) + (((dreg >> 20) & 0x0f) * 10);
   // >>> date_time.dow = ((dreg >> 13) & 0x07);
   new_rdg_date = (dreg & 0x0f) + (((dreg >> 4) & 0x03) * 10);
   new_rdg_month = ((dreg >> 8) & 0x0f) + (((dreg >> 12) & 0x01) * 10);

   // get the time from the RTC_TR register into the time vars
   new_rdg_hours = ((treg >> 16) & 0x0f) + (((treg >> 20) & 0x03) * 10);
   new_rdg_minutes = ((treg >> 8) & 0x0f) + (((treg >> 12) & 0x07) * 10);
   new_rdg_seconds = (treg & 0x0f) + (((treg >> 4) & 0x07) * 10);

   //  Read the Daylight Saving Time flag from the TimeKeeper battery-backed RAM location
   if(RTC->CR & RTC_CR_BCK) new_rdg_values_are_dst = TRUE;
	else new_rdg_values_are_dst = FALSE;
		
   //  If the last two readings agree (not incl seconds) then update the high-level tod_xxx
   //  variables.  This prevents "glitch" data from getting through to the tod_xxx variables
   //  -- unless we get the same glitch data two times in a row.  Each time minutes rolls over
   //  to a new value we actually get a 1/2 second delay before the new time value makes it into
   //  the tod_xxx variables.  (Old XX:59:59 value lasts 1.5 seconds.  New XX:00:00 value lasts
   //  only 0.5 seconds.)
   if ( (new_rdg_year == prev_rdg_year) && (new_rdg_month == prev_rdg_month)
          && (new_rdg_date == prev_rdg_date) && (new_rdg_hours == prev_rdg_hours)
          && (new_rdg_minutes == prev_rdg_minutes) )
   {
      //  Update the tod_date and tod_time variables.
      date->year = new_rdg_year;
      date->month = new_rdg_month;
      date->date = new_rdg_date;
      time->hour = new_rdg_hours;
      time->min = new_rdg_minutes;
      time->sec = new_rdg_seconds;
      //  Only allow TRUE or FALSE here for "values are dst"...
      if ( new_rdg_values_are_dst > 0 ) *valuesAreDST = TRUE;
      else *valuesAreDST = FALSE;

      //  Copy "newest" data into "previous".
      //  (NOTE: Only need to copy seconds -- we already proved all other values are the same...)
      prev_rdg_seconds = new_rdg_seconds;
   }

   else
   {
      //  ELSE NEWEST RDG AND PREVIOUS RDG DON'T AGREE!  DON'T update tod_xxx variables!
      //  Newest reading is either a glitch, or we have just rolled over to a new minute (hr, day, etc.)
      //  If simply a new minute (hr, day, etc.) then we will agree *next* time and will update tod_xxx's.

      //  Simply copy "newest" data into "prev" data for comparison next time
      prev_rdg_year = new_rdg_year;
      prev_rdg_month = new_rdg_month;
      prev_rdg_date = new_rdg_date;
      prev_rdg_hours = new_rdg_hours;
      prev_rdg_minutes = new_rdg_minutes;
      prev_rdg_seconds = new_rdg_seconds;
   }


   //  NOTE: If TimeKeeper is currently in 24-hour mode and PM bit is set on, the value
   //  in tod_hours will be wrong.  The PM bit looks like an extra "20" added to BCD hours.
   //  (7:00PM would look like 27:00, etc.)  We check for this condition at each power up
   //  and automatically correct it and update the TimeKeeper if we encounter 12-hour mode.
}


// ------------------------------------------------------------------------------------------------
//  SetTheRTC:
//
//  Translate the pointed to date and time for the RTC module, disable write protect on the RTC,
//  update RTC and day light savings time flag, and enable write protect.
// ------------------------------------------------------------------------------------------------

void SetTheRTC( year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST )
{
	uint32_t treg;
	uint32_t dreg;
	
	// put the date and the time into the format required of the RTC date and
	// time registers for writting to the RTC
	treg = 0;                     // zero the time and date register vars
	dreg = 0;
	
	treg |= (time->sec % 10);          // place the SU (second units) field
	// place the ST (second tens) field
	treg |= (((time->sec - (time->sec % 10)) / 10) << 4);
	
	treg |= ((time->min % 10) << 8);   // place the MU (minute units) field
	// place the MT (minute tens) field
	treg |= (((time->min - (time->min % 10)) / 10) << 12);
	
	treg |= ((time->hour % 10) << 16);  // place the HU (hour units) field
	// place the HT (hour tens) field
	treg |= (((time->hour - (time->hour % 10)) / 10) << 20);
	
	dreg |= (date->date % 10);          // place the DU (day of month units) field
	// place the DT (day of month tens) field
	dreg |= (((date->date - (date->date % 10)) / 10) << 4);
	
	dreg |= ((date->month % 10) << 8);  // place the MU (month units) field
	// place the MT (month tens) field
	dreg |= (((date->month - (date->month % 10)) / 10) << 12);
	
//	dreg |= (rtc->dow << 13);         // place the WDU (week day units) field

	dreg |= ((date->year % 10) << 16); // place the YU (year units) field
	// place the YT (year tens) field
	dreg |= (((date->year - (date->year % 10)) / 10) << 20);

	// Time, date, and dst flag are ready to be written.
	
	// enable writes to all of the RTC registers
	RTC->WPR = 0xca;
	RTC->WPR = 0x53;
	
	while(!(RTC->ISR & RTC_ISR_RSF))
	  ;
	
	RTC->ISR |= RTC_ISR_INIT;     // set the RTC INIT bit
	
	// wait here until the RTC flags that it is in the init state
	while(!(RTC->ISR & RTC_ISR_INITF))
	  ;
	
	// Set the time and date.
	RTC->TR = treg;
	RTC->DR = dreg;
	
	// Code uses CR "BCK" bit to remember if values are DST or not (Daylight Saving Time)
	// If don't care then leave DST bit as is.
  	if (*valuesAreDST != DST_DONT_CARE)
	{
		if(*valuesAreDST > 0) RTC->CR |= RTC_CR_BCK;
  		else RTC->CR &= ~RTC_CR_BCK;
	}

  	RTC->ISR &= ~RTC_ISR_INIT;    // set the RTC INIT bit
	
	// disable writes to all of the RTC registers
	RTC->WPR = 0x37;
}

// ------------------------------------------------------------------------------------------------
// InitRTC
// ------------------------------------------------------------------------------------------------

void InitRTC(uint8_t ForceINIT)
/*
// Initializes the realtime clock (RTC) to a running state. The
// calling function must first create and initialize the rtcib prior to
// calling this function. The rtcib is defined in typedefs.h.
//
// The RTC is clocked from the LSE (low speed external) clock at 32.768KHz
// and this initialization is based upon this hardware.
//
//
// Receives: ForceINIT - forces an initialization even if the INITS bit is set
//
// returns:  void
*/
{
	uint8_t BackupDomainWasProtected;   //  "Battery Backup Domain" has a write protect bit

	// if the RTC indicates it is initialized and an initialization is not being
	// forced by the caller then exit here without initializing the RTC
	if((RTC->ISR & RTC_ISR_INITS) && (ForceINIT == FALSE))
	{
		return;
	}
	
	//  If backup domain is currently locked, we'll need to unlock it.
	//   "DBP" = "Disable Backup Protection": 1 = protection disabled ==> ok to write
	if ( PWR->CR & PWR_CR_DBP )
	{
	   BackupDomainWasProtected = FALSE;
	}
	else
	{
	   //  Currently locked: unlock it now by setting the "Disable Protection" bit
	   BackupDomainWasProtected = TRUE;
	   PWR->CR |= PWR_CR_DBP;
	}
	
	// The RCC_BDCR register has a backup domain software reset bit (BDRST).
	// The RCC_BDCR register is cleared (reset value) when the BDRST bit is set.
	// This is turn disables the RTC clock, selects No clock for the RTC clock,
	// and turns off the LSE (low speed external oscillator).
	// The ARM reference manual states that the RTC registers are reset as well
	// when the BDRST bit is set.  This is true; but, doesn't occur instantaneously.
	// The RCC_BDCR must be set up again to select a clock source and then enable
	// the RTC clock.  After this is done the RTC registers will then be reset
	// from the previous backup domain reset.  There is no need to Unlock the
	// RTC registers before calling the back up domain reset.  The BDRST bit
	// is an override of the standard protection system.  The RTC registers
	// are locked from access when the back up domain reset is done.

	// Reset backup domain.
	RCC_BackupResetCmd(ENABLE);
	RCC_BackupResetCmd(DISABLE);	

	// Turn on the LSE osclillator.
	RCC_LSEConfig(RCC_LSE_ON);				
	while (RCC_GetFlagStatus(RCC_FLAG_LSERDY) == RESET)
	{ 
		// wait here until LSE is running or timeout with error.
	}		
	
	// Select the LSE oscillator as the RTC clock source.
	RCC_RTCCLKConfig(RCC_RTCCLKSource_LSE);
	

/*
	// Use LSI for board with broken LSE.
	RCC_LSICmd(ENABLE);
	while (RCC_GetFlagStatus(RCC_FLAG_LSIRDY) == RESET)
	{ 
		// wait here until LSI is running or timeout with error.
	}		
	// Select the LSI oscillator as the RTC clock source.
	RCC_RTCCLKConfig(RCC_RTCCLKSource_LSI);
*/	

	// Enable the RTC clock.  NOTE: The time and date registers are reset from the
	// back up reset above after this function is complete.
	RCC_RTCCLKCmd(ENABLE);
	// Check for sychronization of calendar registers with shadow registers.
	while(!(RTC->ISR & RTC_ISR_RSF))
	  ;
	
	//  Unlock the RTC registers by writing 0xCA, 0x53 to the WRP write protect reg
	RTC->WPR = 0xCA;
	RTC->WPR = 0x53;
		
	// set the RTC INIT bit to allow initialization writes to the date
	// register RTC_DR, the time register RTC_TR and the prescaler register
	// RTC_PRER
	RTC->ISR |= RTC_ISR_INIT;      // set the RTC INIT bit
	
	// wait here until the RTC flags that it is in the init state
	while(!(RTC->ISR & RTC_ISR_INITF))
	  ;
	
	//  Initialize the RTC prescaler, although this value is the default power on value it is
	//  written here just in case it was corrupted.  This value provides a 1Hz clock to the
	//  time/calendar hardware from a 32768Hz clock source.
//	RTC->PRER = (uint32_t) 0x007f00ff;
	// NOTE:  The PRER register must be written in two parts: synchronous and then asynchronous.
	
	RTC->PRER = ((RTC->PRER & ~RTC_PRER_PREDIV_S) | 0x000000ff);
	RTC->PRER = ((RTC->PRER & ~RTC_PRER_PREDIV_A) | 0x007f0000);
	
	// set the initial time and date into the RTC_TR and RTC_DR registers.
	// initial date and time is Midnight, January 1, 2013 (Tuesday).
	RTC->TR = 0;
	RTC->DR = (uint32_t) 0x00134101;
	
	// Set to 24 hour/day format.
	RTC->CR &= ~RTC_CR_FMT;
	
	// exit init mode disabling writes to the TR, DR and PRER registers
	RTC->ISR &= ~RTC_ISR_INIT;
	
	// disable writes to all of the RTC registers by writing 0x37 to Write Protect Reg
	RTC->WPR = 0x37;
	
	//  If entire backup domain was locked when we entered here, lock it up again
	if ( BackupDomainWasProtected )
	{
	   PWR->CR &= ~PWR_CR_DBP;
	}

	// write the initial RTC date and time to the date_time structure
	date_time.year = 2013;      // year
	date_time.month = 1;        // month
	date_time.dom = 1;          // day of month
	date_time.dow = 2;          // day of week (Tuesday)
	date_time.hour = 0;         // hour
	date_time.minutes = 0;      // minutes
	date_time.seconds = 0;      // seconds
}
