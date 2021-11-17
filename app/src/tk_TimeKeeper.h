/* *********************************************************************** */
/*                                                                         */
/*                      t k _ T i m e K e e p e r . H                      */
/*                                                                         */
/*  This file provides the routines and variables used to communicate      */
/*  with the DS1302 time keeper.                                           */
/* *********************************************************************** */



extern const char tod_day_text3[7][4];
extern const char tod_month_text3[13][4];


//  T i m e K e e p e r   D a t e / T i m e   V a l i d a t i o n
//  At the end of the normal power up delay, we check the date and time from the TimeKeeper chip and
//  compare it to the date and time the last time we were running, as indicated by values in the 
//  stats record.  
//
//  If the TimeKeeper.date is < stats.date, the tk date is apparently invalid.  The present TimeKeeper.date
//  is set to the stored stats.date+1, the time is set to 12:00 AM, and then Clock Set mode is actived.
//
//  If the TimeKeeper.date is > stats.date+365, we consider the date/time as invalid, since we don't expect
//  there is any chance the date could still be accurate after more than 12 months (with capacitor backup).
//  The date is reset to stats.date+1, 12:00 AM, and Clock Set mode is activated automatically. 
//                             
//  (Note: due to Daylight Savings adjustments, the 12:00AM times might jump immediately to 1:00AM.)
//
//  If the TimeKeeper.date is > stats.date+10, we automatically activate Clock Set mode as well, since we 
//  are suspicious of the accuracy of any TimeKeeper date after being unpowered for 10 days or more.
//  In this case, however, we don't consider the date "invalid" -- we keep the existing TimeKeeper data,
//  but we want the user to check it out.
//
//  The validation routine is called from Main at the end of the power up delay.  The code in Main
//  will set the sys.misc_options MISC_NEED_TO_SET_CLOCK bit flag if we find an invalid date.  This
//  causes the Clock Set mode to be activated at each power up until the user steps ahead far enough
//  to see the Time values.


//  M a x   V a l i d   C D a y : 
//  This limit is used when trying to determine if a cdate date from a log record, etc.,
//  is valid or is garbage.  Any date > this value is considered garbage -- like an
//  uninitialized RAM or EEPROM location.  Since the timekeeper year is a two digit number,
//  we can only program dates up to 2099.  Therefore, the year 2100 is unachievable, so any
//  cdate that appears to be from Jan 1, 2100 or later must be junk.  (Note: eeproms seem to
//  default to FFFF's, so this lets us show uninitialized eeprom records as "empty".)

#define TK_MAX_VALID_CDATE  36525   //  Dec 31, 2199  (or close to it)


// bbbbbbbbbbbbbbbbbbbbbbbbbbb  B A T T E R Y - B A C K E D   R A M  bbbbbbbbbbbbbbbbbbbbbbbbbbbbbb

// __attribute__((section(".battBup_noinit")))




// vvvvvvvvvvvvvvvvvvvvvvvv  V O L A T I L E   R A M   V A R I A B L E S  vvvvvvvvvvvvvvvvvvvvvvvvv
	  

//  c d a t e    ("compressed date" -- century day)
//  A "cdate" value is a way of representing a year/month/date as "number of days since
//  Jan 1, 2000".  Converting a date (year/month/date) to a single "cdate" saves memory
//  (2 bytes, vs. 3 bytes as y/m/d) and allows easy subtraction and addition operation.
//  For example, the number of days elapsed between two cdate values is a simple
//  subtraction equation: days = cdate_2 - cdate_1.  When working with y/m/d this
//  calculation is much more complex: for example, how many days between Sept 29, 2002
//  and Dec 25, 2001?  A 16-bit cdate value holds ~179 years worth of days. (2000..2179)

//  c t i m e    ("compressed time" -- twosec's since midnight)
//  A "ctime" is another compressed data value -- this one for time of day rather than
//  date.  If we converted an hours/minutes/seconds value to strictly seconds, we would
//  only be able to hold about 18 hours worth of time in a 16-bit word.  Consequently,
//  we will store the time value to the nearest two seconds (rather than to the nearest 
//  second) in order to fit a full day into a single 16-bit variable.




//  " t o d "   v a r i a b l e s
//  These "tod" variables are the main application level values for the "Time-of-day" clock/calendar feature.  
//
//  All tod variables are stored in simple binary form (not BCD like the TimeKeeper chip), and the clock
//  time is always maintained in 24-hour mode.  If the user wishes to see the clock displayed in 24-hour mode,
//  that conversion is performed by the display routine at the instant the time is displayed.
//
//  Note: If the Auto-DST feature is enabled, the TimeKeeper routines will automatically adjust for Daylight
//  Saving Time by setting the TimeKeeper chip values one hour ahead at the start of Daylight Time, and by
//  setting the chip values one hour back at the end of Daylight Time (or if the Auto-DST function is
//  disabled.)


//  The present Date:
extern year_month_date_t  tod_date;
          //   .year          //  0..99
          //   .month         //  1..12
          //   .date          //  1..31

extern uint16_t tod_cdate;        //  Day number since Sat, Jan 1, 2000.  (ie. Jan 1, 2000 = 1; Jan 1, 2001 = 367, etc.)

extern uint16_t tod_day_of_the_year;   //  Day number in present year.  (ie. Jan 1 = 1; Feb 10 = 41, etc.)



//  The present Time:
extern hour_min_sec_t  tod_time;
          //   .hour          //  0..23
          //   .min           //  0..59
          //   .sec           //  0..59

extern uint16_t tod_ctime;        //  Present time of day, as "seconds/2" since midnight
                              //  i.e.  "100" = 200 seconds since midnight = 12:03:20.
                              //        "12345" = 24690 seconds = 6:51:30.
                              //        23:59:59 = 86399 seconds = 43199.   > Note: truncates to an even
                              //        "43199" = 86398 seconds = 23:59:58  >     two second period.


extern uint8_t tod_day_of_the_week;   //  0..6    NOTE!  TimeKeeper stores as 1..7 but we want 0..6 for arrays!
                                   //          We will need to adjust when reading from or writing to TimeKeeper
#define SUNDAY      0
#define MONDAY      1
#define TUESDAY     2
#define WEDNESDAY   3
#define THURSDAY    4
#define FRIDAY      5
#define SATURDAY    6

//  D a y l i g h t   S a v i n g   T i m e
//  This flag indicates whether or not the tod_xxx variables are presently in "Daylight Saving Time".
//  The code that fetches the tod_xxx variables from the TimeKeeper chip will automatically convert from
//  Std Time to Daylight time and vice-versa.
//
//  Since the controller might not be plugged in and running at the normal changeover time, the controller
//  will always need an indicator of whether or not the values have already been converted.  For example, 
//  the fryer might be built and boxed with the time set to standard time.  By the time the fryer is delivered
//  and plugged in, we could be several weeks (or months) into Daylight Saving Time.  The fryer will examine
//  this flag -- which is stored in one of the TimeKeeper chip RAM locations -- and will immediately realize
//  the time read in from the TimeKeeper is standard time.  At this point it will then automatically adjust 
//  the time to DST, set the "tod_values_are_dst_yn" to YES, and see to it that the TimeKeeper chip gets
//  updated with the new time values.  
//
//  At the end of DST the reverse adjustment will automatically be performed.
//
//  Note that adding or subtracting 1 hour to convert between Std Time and DST can also result in changing
//  the date, the month, and even the year (i.e. if the conversion occurs in the hour before or after
//  midnight, depending on which direction the conversion is going).  As illustrated by the scenario
//  described above, we need to be able to handle the conversion at any hour of the day and any day of the year.

// extern uint8_t tod_values_are_dst;         //  TRUE ==> tod_xxx values reflect Daylight Saving Time


//  t o d _ t i m e  _ t o _ u p d _ t o d _ v a r s
//  This flag -- set twice per second by the timer interrupt routines -- indicates to the main loop
//  when we need to read date/time information from the TimeKeeper chip.
extern uint8_t tod_time_to_upd_tod_vars;


//  t o d _ n e e d _ t o _ u p d _ t i m e k e e p e r _ y n _ f l a g
//  This flag indicates that we need to send data TO the TimeKeeper chip, to update the chip based
//  on values currently in the tod_xxx variables.  Normally, this flag is set only when the user is in
//  Clock Set mode and has changed a date or time setting.
//
//  Updates to the TimeKeeper chip are performed at the same place in the Main loop where we would normally
//  read data from the TimeKeeper chip to update the tod_xxx vars.  If the "need_to_upd_tod_vars" flag
//  is set (twice per second?), then the code will write TO the timekeeper if this flag == YES, otherwise
//  it will read data FROM the timekeeper and update the tod_xxx RAM variables.
extern uint8_t tod_need_to_upd_timekeeper_yn;



//  Function prototypes:

// #pragma function=banked

void tk_pu_init0_tod_and_timekeeper( void );

void tod_check_tod_date_and_time( void );

void get_tod_from_timekeeper( void );

void send_tod_to_timekeeper( void );


uint8_t days_in_month( const uint8_t month, const uint8_t year );     // month 1..12, year 0..99 (2000..2099)

uint8_t cdate_day_of_the_week( uint16_t cdate );

void conv_ymd_to_cdate( const year_month_date_t  ymd_date,  uint16_t *cdate_ptr );

void conv_cdate_to_ymd( uint16_t cdate,  year_month_date_t *ymd_ptr );

void conv_hms_to_ctime( const hour_min_sec_t  hms_time,  uint16_t *ctime_ptr );

void conv_ctime_to_hms( const uint16_t  ctime_time,  hour_min_sec_t  *hms_ptr ); 


//  - - - - -  I N C / D E C   R O U T I N E S  - - - - -
//  Set Date and Time -- Inc/Dec routines (for Mfg Modes)
void prog_tod_date_var( const uint8_t tod_var );    // 'Y' = tod_year;  'M' = tod_month;  'D' = tod_date

void prog_tod_time_var( const uint8_t tod_var );    // 'H' = tod_hours;  'M' = tod_minutes;



//  - - - - -  K E Y P A D   E N T R Y   R O U T I N E S  - - - - -
//  Set Date and Time -- Keypad entry

// >>> These 4 routines are specific to LOV, not supported by Tiger code.  cjv.

void tk_prog_tod_date_value( void );

void tk_prog_tod_24hr_time_value( void );

void tk_prog_tod_am_pm_time_value( void );

void tk_prog_sys_auto_dst_adj( void );


void tkDoClockSetModeUserIo( void );

// #pragma function=default

//  end of file 

                          
