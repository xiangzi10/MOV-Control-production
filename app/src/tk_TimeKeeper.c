/* *********************************************************************** */
/*                                                                         */
/*                        T i m e K e e p e r . C                          */
/*                                                                         */
/*  This file provides the routines and variables used to communicate      */
/*  with the DS1302 time keeper.                                           */
/* *********************************************************************** */

#define  FILE_tk_TimeKeeper_C

#include "MyDefs.h"
#include "Products.h"

#include "DefXxxxx.h"

#include "ActivityLog.h"
#include "Display_public.h"
#include "Display.h"
#include "KeyInp.h"
#include "SpkrCtrl.h"
#include "Put.h"
#include "Misc.h"
#include "DataEntr.h"
#include "Prog.h"
#include "OutpCtrl.h"
#include "SysParms.h"
#include "Stats.h"
#include "Msgs.h"
#include "ProgMenu.h"
#include "tk_TimeKeeper.h"
#include "RTC_public.h"

// Variables:

//  Day of week in our program is 0..6!  (TimeKeeper stores as 1..7)
const char tod_day_text3[7][4] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };

//  Month is 1..12 (index 0 is not used)
const char tod_month_text3[13][4] = { "XXX", "JAN", "FEB", "MAR", "APR", "MAY", "JUN", 
                                             "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };

year_month_date_t  tod_date;
          //   .year          //  0..99
          //   .month         //  1..12
          //   .date          //  1..31

uint16_t tod_cdate;        //  Day number since Sat, Jan 1, 2000.  (ie. Jan 1, 2000 = 1; Jan 1, 2001 = 367, etc.)

uint16_t tod_day_of_the_year;   //  Day number in present year.  (ie. Jan 1 = 1; Feb 10 = 41, etc.)



//  The present Time:
hour_min_sec_t  tod_time;
          //   .hour          //  0..23
          //   .min           //  0..59
          //   .sec           //  0..59

uint16_t tod_ctime;        //  Present time of day, as "seconds/2" since midnight
                              //  i.e.  "100" = 200 seconds since midnight = 12:03:20.
                              //        "12345" = 24690 seconds = 6:51:30.
                              //        23:59:59 = 86399 seconds = 43199.   > Note: truncates to an even
                              //        "43199" = 86398 seconds = 23:59:58  >     two second period.


uint8_t tod_day_of_the_week;   //  0..6    NOTE!  TimeKeeper stores as 1..7 but we want 0..6 for arrays!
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

uint8_t tod_values_are_dst;         //  TRUE ==> tod_xxx values reflect Daylight Saving Time


//  t o d _ t i m e  _ t o _ u p d _ t o d _ v a r s
//  This flag -- set twice per second by the timer interrupt routines -- indicates to the main loop
//  when we need to read date/time information from the TimeKeeper chip.
uint8_t tod_time_to_upd_tod_vars;


//  t o d _ n e e d _ t o _ u p d _ t i m e k e e p e r _ y n _ f l a g
//  This flag indicates that we need to send data TO the TimeKeeper chip, to update the chip based
//  on values currently in the tod_xxx variables.  Normally, this flag is set only when the user is in
//  Clock Set mode and has changed a date or time setting.
//
//  Updates to the TimeKeeper chip are performed at the same place in the Main loop where we would normally
//  read data from the TimeKeeper chip to update the tod_xxx vars.  If the "need_to_upd_tod_vars" flag
//  is set (twice per second?), then the code will write TO the timekeeper if this flag == YES, otherwise
//  it will read data FROM the timekeeper and update the tod_xxx RAM variables.
uint8_t tod_need_to_upd_timekeeper_yn;



//  t o d _ r e q _ u s e r _ s e t _ d a t e _ a n d _ t i m e
//  This flag is set at power up by the initialization routines when the power up code detects or suspects
//  a problem with the data in the TimeKeeper chip.  If the TimeKeeper data appears invalid or uninitialized
//  -- as with a new unit or one that has been unplugged for a long time -- the main loop will know to 
//  automatically activate the Clock Set programming mode, so that the user can set the date and time.
//
//  NOTE: We will keep this flag set until we EXIT the Clock Set prog mode.  If we see that Clock Set mode
//  has been activated automatically instead of by user request (via push and hold Prog button...), we
//  will blink the UP/DOWN and BACK/NEXT Led's in order to assist a user who might not be familiar
//  with how to program the settings.
uint8_t tod_req_user_set_date_and_time;

// CONSTANTS:

//  These "default" values are used when user is programming the date or time.
//  Pressing UP and DOWN simultaneously will assign these values.

// Default date and time is 1-1-2013, 12:00:00, clock will operate in 24 hour mode (military time).

#define TOD_DEFAULT_YEAR     13         //  2013
#define TOD_DEFAULT_MONTH     1
#define TOD_DEFAULT_DATE      1
#define TOD_DEFAULT_HOUR      7         //  7AM 
#define TOD_DEFAULT_MIN       0
#define TOD_DEFAULT_SEC       0

// External functions:

// #define NOP _opc(0x01)

//  =============================  S O N G S ,   T E X T ,   M E S S A G E S  ===============================

//  W a r n i n g s   D i s a b l e d 
//  Normally, each of these "xxxx_xxx[]" definitions generates a warning message "Warning[27]: Size of extern
//  object 'xxxx_xxx' unknown".  We'll disable warnings momentarily -- just for the extern const song, message,
//  and text declarations here -- then enable warnings again below. 
// #pragma warnings=off 

//  ----------------- M e s s a g e s -----------------------

extern const char cs_set_date_and_time_intro_msg[];
extern const char cs_hour_msg[];
extern const char cs_minute_msg[];
extern const char cs_month_msg[];
extern const char cs_date_msg[];
extern const char cs_year_msg[];
extern const char cs_misc_24hr_clock_msg[];
extern const char cs_auto_dst_adj_msg[];
extern const char cs_begin_new_day_twosec_msg[];

extern const char tk_set_date_xx_xx_xx_msg[];
extern const char tk_set_time_msg[];

extern const char lcoded_too_high_text8[MAX_LCODE+1][9];

//  -------------------- S o n g s --------------------------

extern const song_type  general_exit_song[];
extern const song_type  menu_exit_song[];
extern const song_type  data_entry_accept_song[];

 
//  --------------------- T e x t ---------------------------
extern const char lcoded_mmddyy_text8[MAX_LCODE+1][9];
extern const char lcoded_ddmmyy_text8[MAX_LCODE+1][9];



//  W a r n i n g s   E n a b l e d 
//  Warnings back on (subject to "-w" command line option)
// #pragma warnings=default      

//  These are used for Daylight Saving Time auto-adjust
uint16_t dst_start_day;
uint16_t dst_end_day;
uint8_t dst_active_now;



/* +++++++++++++++++++++++++++++++++++++++++++   C o n s t S e g   +++++++++++++++++++++++++++++++++++++++++++++ */

// #pragma memory=constseg(tk_TimeKeeper_Const)

                                      		// xx  Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec
const uint8_t normal_year_days_in_month[] = { 0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
const uint8_t leap_year_days_in_month[] =   { 0, 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };


//  Number of days in the year BEFORE the indicated month starts.  This helps us figure out the day
//  of the year.  Example: July 4th.  days_before_month[Jul] = number of days total from Jan to Jun.
//  So we can calculate day-of-the-year for July 4th as "days_before_month[Jul] + 4".  (185, or 186 in leap year).

                                          		//  xx  Jan  Feb  Mar  Apr  May  Jun  Jul  Aug  Sep  Oct  Nov  Dec
const uint16_t normal_year_days_before_month[13] = { 0,  0,  31,  59,  90,  120, 151, 181, 212, 243, 273, 304, 334 };
const uint16_t leap_year_days_before_month[13] =   { 0,  0,  31,  60,  91,  121, 152, 182, 213, 244, 274, 305, 335 };


//  d a y s _ b e f o r e _ y e a r [ Y ] 
//
//  This table returns the number of days before the start of year "Y" -- i.e. the total number of days
//  in all years from year 0 (2000) to year Y-1.  This table is useful in calculating the cdate for any given
//  date.  For a date MM-DD-YY, calculate the "day of the year" using MM and DD, then add the 
//  "days_before_year[YY]".  Essentially, the value listed below for year = YY is the cdate of Dec 31, (YY-1).
//
//        cdate_X = day_of_the_year(MM,DD,YY) + days_before_year(YY);
//
//                                  LpYr   Norm   Norm   Norm
//  Days in year                     366    365    365    365         //  Year Number:
const uint16_t days_before_year[100] =  {  0,   366,   731,  1096,        //  00, 01, 02, 03
                                    1461,  1827,  2192,  2557,        //  04, 05, 06, 07
                                    2922,  3288,  3653,  4018,        //  08, 09, 10, 11
                                    4383,  4749,  5114,  5479,        //  12, 13, 14, 15
                                    5844,  6210,  6575,  6940,        //  16, 17, 18, 19
                                    7305,  7671,  8036,  8401,        //  20, 21, 22, 23
                                    8766,  9132,  9497,  9862,        //  24, 25, 26, 27
                                   10227, 10593, 10958, 11323,        //  28, 29, 30, 31
                                   11688, 12054, 12419, 12784,        //  32, 33, 34, 35
                                   13149, 13515, 13880, 14245,        //  36, 37, 38, 39
                                   14610, 14976, 15341, 15706,        //  40, 41, 42, 43
                                   16071, 16437, 16802, 17167,        //  44, 45, 46, 47
                                   17532, 17898, 18263, 18628,        //  48, 49, 50, 51
                                   18993, 19359, 19724, 20089,        //  52, 53, 54, 55
                                   20454, 20820, 21185, 21550,        //  56, 57, 58, 59
                                   21915, 22281, 22646, 23011,        //  60, 61, 62, 63
                                   23376, 23742, 24107, 24472,        //  64, 65, 66, 67
                                   24837, 25203, 25568, 25933,        //  68, 69, 70, 71
                                   26298, 26664, 27029, 27394,        //  72, 73, 74, 75
                                   27759, 28125, 28490, 28855,        //  76, 77, 78, 79
                                   29220, 29586, 29951, 30316,        //  80, 81, 82, 83
                                   30681, 31047, 31412, 31777,        //  84, 85, 86, 87
                                   32142, 32508, 32873, 33238,        //  88, 89, 90, 91
                                   33603, 33969, 34334, 34699,        //  92, 93, 94, 95
                                   35064, 35430, 35795, 36160  };     //  96, 97, 98, 99

//  A l t e r n a t i v e   t o   " d a y s _ b e f o r e _ y e a r "   T a b l e   ( a b o v e )
//  The above table requires 200 bytes of ROM.  If such memory is not available, the table above can be eliminated
//  and the data values can be calculated as follows:

/* ----------------------------------------------------------------------------------------------------------
     //  How many days since Jan 1, 2000?
     
     //  First of all, how many days up to the beginning of the present year?
     //  i.e.  year 0..99 is number of *completed* years up to present day (i.e. not incl present year): 
     //        yr = 0  ==>  0 complete years since Jan 1, 2000.  
     //        yr = 05 ==>  5 complete years (2000, 2001, 2002, 2003, 2004)
     //
     //  so to start with, add 365 days for each completed year...
     temp_word = 365 * ymd_date.year;
     
     //  Leap Years:  We need to add 1 day for each leap year BEFORE the present year
     if ( ymd_date.year > 0 )      // (no years before present year if present year is 2000)
          temp_word += 1 + ((ymd_date.year - 1) >> 2);   //  Else 2000 was a leap year, plus lp year every 4 years
     
---------------------------------------------------------------------------------------------------------- */


/* **********************************************************************************************************
 *
 *										D A Y L I G H T   S A V I N G   T I M E
 *
 ********************************************************************************************************* */

// These tables are used for the various Daylight Saving Time start date and end date calculations.
// Typically, the calculation is looking for "Second Sunday in March", or "First Sunday in November", etc.
// These tables are indexed by year.  Since a 7-day, leap-year-every-4-years calendar repeats every
// 28 years, these tables only cover a 28 year period.  They should be indexed by (YY mod 28), where
// YY is the last two digits of the year.  (i.e. use index 14 for 2014, use index (55 mod 28) for 2055.
//
// The tables return a "day of the year" value.  The macros MAR, APR, OCT, NOV show how many days there
// are (day of the year) *before* the start of the indicated month.  The macros ly_MAR, ly_APR, ly_OCT,
// ly_NOV show how many days there are, before the indicated month, in a Leap Year.
//
// Consequently, a value "APR+3" would return the day-of-the-year value for April 3rd in a normal year,
// and ly_APR+3 would return the day-of-the-year value for April 3rd in a leap year.
//
// Tables are constructed as needed to support whatever Daylight Saving Time methods are implemented.

#define FEB (31)        // Normal Year: Number of days in year *before* Feb: Jan = (31)
#define ly_FEB (31)     // Leap Year: No different, because leap day is not in Jan = (31)

#define MAR (59)        // Normal Year: Number of days in year *before* March: 59 = (31+28)
#define ly_MAR (60)     // Leap Year: Feb has 29 days: 60 = (31+29)

#define APR (90)        // Normal Year: Number of days in year *before* April: 90 = (31+28+31)
#define ly_APR (91)     // Leap Year: Feb has 29 days: 91 = (31+29+31)

#define MAY (120)       // Normal Year: Number of days in year *before* April: 120 = (31+28+31+30)
#define ly_MAY (121)    // Leap Year: Feb has 29 days: 1211 = (31+29+31+30)

#define SEP (243)       // Normal Year: days before Sep = (31+28+31+30+31+30+31+31)
#define ly_SEP (244)   	// Leap Year: one more day

#define OCT (273)       // Normal Year: days before Oct = (31+28+31+30+31+30+31+31+30)
#define ly_OCT (274)   	// Leap Year: one more day

#define NOV (304)       // Normal Year: days before Nov = (31+28+31+30+31+30+31+31+30+31)
#define ly_NOV (305)   	// Leap Year: one more day


// Tables return "Day of the year" for the indicated qualifier.
// Same pattern repeats every 28 years (2000..2027, 2028..2055, 2056..2083, etc).
// Table should be indexed by [YY mod 28].  Specifically: last 2 digits of year, mod 28.

// To find second Sunday of month X: 	get first Sunday of month X and add 7 days.
// To find third Sunday of month X: 	get first Sunday of month X and add 14 days.
// To find fourth Sunday of month X: 	get first Sunday of month X and add 21 days.
// To find last Sunday of month X: 		get first Sunday of month X+1, then subtract 7 days.

const uint16_t firstSundayInFebruary[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_FEB+6,  FEB+4,  FEB+3,  FEB+2,   //  00, 01, 02, 03
   ly_FEB+1,  FEB+6,  FEB+5,  FEB+4,   //  04, 05, 06, 07
   ly_FEB+3,  FEB+1,  FEB+7,  FEB+6,   //  08, 09, 10, 11
   ly_FEB+5,  FEB+3,  FEB+2,  FEB+1,   //  12, 13, 14, 15
   ly_FEB+7,  FEB+5,  FEB+4,  FEB+3,   //  16, 17, 18, 19
   ly_FEB+2,  FEB+7,  FEB+6,  FEB+5,   //  20, 21, 22, 23
   ly_FEB+4,  FEB+2,  FEB+1,  FEB+7    //  24, 25, 26, 27
};

const uint16_t firstSundayInMarch[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_MAR+5,  MAR+4,  MAR+3,  MAR+2,   //  00, 01, 02, 03
   ly_MAR+7,  MAR+6,  MAR+5,  MAR+4,   //  04, 05, 06, 07
   ly_MAR+2,  MAR+1,  MAR+7,  MAR+6,   //  08, 09, 10, 11
   ly_MAR+4,  MAR+3,  MAR+2,  MAR+1,   //  12, 13, 14, 15
   ly_MAR+6,  MAR+5,  MAR+4,  MAR+3,   //  16, 17, 18, 19
   ly_MAR+1,  MAR+7,  MAR+6,  MAR+5,   //  20, 21, 22, 23
   ly_MAR+3,  MAR+2,  MAR+1,  MAR+7    //  24, 25, 26, 27
};

const uint16_t firstSundayInApril[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_APR+2,  APR+1,  APR+7,  APR+6,   //  00, 01, 02, 03
   ly_APR+4,  APR+3,  APR+2,  APR+1,   //  04, 05, 06, 07
   ly_APR+6,  APR+5,  APR+4,  APR+3,   //  08, 09, 10, 11
   ly_APR+1,  APR+7,  APR+6,  APR+5,   //  12, 13, 14, 15
   ly_APR+3,  APR+2,  APR+1,  APR+7,   //  16, 17, 18, 19
   ly_APR+5,  APR+4,  APR+3,  APR+2,   //  20, 21, 22, 23
   ly_APR+7,  APR+6,  APR+5,  APR+4    //  24, 25, 26, 27
};

const uint16_t firstSundayInMay[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_MAY+7,  MAY+6,  MAY+5,  MAY+4,   //  00, 01, 02, 03
   ly_MAY+2,  MAY+1,  MAY+7,  MAY+6,   //  04, 05, 06, 07
   ly_MAY+4,  MAY+3,  MAY+2,  MAY+1,   //  08, 09, 10, 11
   ly_MAY+6,  MAY+5,  MAY+4,  MAY+3,   //  12, 13, 14, 15
   ly_MAY+1,  MAY+7,  MAY+6,  MAY+5,   //  16, 17, 18, 19
   ly_MAY+3,  MAY+2,  MAY+1,  MAY+7,   //  20, 21, 22, 23
   ly_MAY+5,  MAY+4,  MAY+3,  MAY+2    //  24, 25, 26, 27
};
const uint16_t firstSundayInSeptember[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_SEP+3,  SEP+2,  SEP+1,  SEP+7,   //  00, 01, 02, 03
   ly_SEP+5,  SEP+4,  SEP+3,  SEP+2,   //  04, 05, 06, 07
   ly_SEP+7,  SEP+6,  SEP+5,  SEP+4,   //  08, 09, 10, 11
   ly_SEP+2,  SEP+1,  SEP+7,  SEP+6,   //  12, 13, 14, 15
   ly_SEP+4,  SEP+3,  SEP+2,  SEP+1,   //  16, 17, 18, 19
   ly_SEP+6,  SEP+5,  SEP+4,  SEP+3,   //  20, 21, 22, 23
   ly_SEP+1,  SEP+7,  SEP+6,  SEP+5    //  24, 25, 26, 27
};

const uint16_t firstSundayInOctober[28] =
{
//  Leap Yr   Norm    Norm    Norm  	//  Year Number:
   ly_OCT+1,  OCT+7,  OCT+6,  OCT+5,   //  00, 01, 02, 03
   ly_OCT+3,  OCT+2,  OCT+1,  OCT+7,   //  04, 05, 06, 07
   ly_OCT+5,  OCT+4,  OCT+3,  OCT+2,   //  08, 09, 10, 11
   ly_OCT+7,  OCT+6,  OCT+5,  OCT+4,   //  12, 13, 14, 15
   ly_OCT+2,  OCT+1,  OCT+7,  OCT+6,   //  16, 17, 18, 19
   ly_OCT+4,  OCT+3,  OCT+2,  OCT+1,   //  20, 21, 22, 23
   ly_OCT+6,  OCT+5,  OCT+4,  OCT+3    //  24, 25, 26, 27
};

const uint16_t firstSundayInNovember[28] =
{
// Leap Yr    Norm    Norm    Norm     //  Year Number:
   ly_NOV+5,  NOV+4,  NOV+3,  NOV+2,   //  00, 01, 02, 03
   ly_NOV+7,  NOV+6,  NOV+5,  NOV+4,   //  04, 05, 06, 07
   ly_NOV+2,  NOV+1,  NOV+7,  NOV+6,   //  08, 09, 10, 11
   ly_NOV+4,  NOV+3,  NOV+2,  NOV+1,   //  12, 13, 14, 15
   ly_NOV+6,  NOV+5,  NOV+4,  NOV+3,   //  16, 17, 18, 19
   ly_NOV+1,  NOV+7,  NOV+6,  NOV+5,   //  20, 21, 22, 23
   ly_NOV+3,  NOV+2,  NOV+1,  NOV+7    //  24, 25, 26, 27
};

// 2014.11.05-07  TAL -- I verified all entries of the Feb, Mar, Apr, May, Sep, Oct, and Nov tables above,
// compared against an online calendar generator "http://www.timeanddate.com/calendar/?year=2000&country=1",
// for all of the calendar years 2000 through 2027.

/*----------------------------------------------------------------------------------------------------------
 * getSecondSundayInMarch(year)
 *
 * Returns the "day of the year" of the second Sunday in March for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getSecondSundayInMarch(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	// Second Sunday in March is exactly 7 days after first Sunday in March.
	return firstSundayInMarch[year % 28] + 7;
}


/*----------------------------------------------------------------------------------------------------------
 * getLastSundayInMarch(year)
 *
 * Returns the "day of the year" of the last Sunday in March for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getLastSundayInMarch(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	// Last Sunday in March is exactly 7 days before first Sunday in April.
	return firstSundayInApril[year % 28] - 7;
}


/*----------------------------------------------------------------------------------------------------------
 * getFirstSundayInApril(year)
 *
 * Returns the "day of the year" of the first Sunday in April for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getFirstSundayInApril(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	return firstSundayInApril[year % 28];
}


/*----------------------------------------------------------------------------------------------------------
 * getFirstSundayInSeptember(year)
 *
 * Returns the "day of the year" of the second Sunday in September for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getFirstSundayInSeptember(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	return firstSundayInSeptember[year % 28];
}


/*----------------------------------------------------------------------------------------------------------
 * getLastSundayInSeptember(year)
 *
 * Returns the "day of the year" of the last Sunday in September for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getLastSundayInSeptember(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	// Last Sunday in September is exactly 7 days before first Sunday in October.
	return firstSundayInOctober[year % 28] - 7;
}


/*----------------------------------------------------------------------------------------------------------
 * getFirstSundayInOctober(year)
 *
 * Returns the "day of the year" of the first Sunday in October for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getFirstSundayInOctober(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	return firstSundayInOctober[year % 28];
}


/*----------------------------------------------------------------------------------------------------------
 * getLastSundayInOctober(year)
 *
 * Returns the "day of the year" of the last Sunday in October for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getLastSundayInOctober(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	// Last Sunday in October is exactly 7 days before the first Sunday in November.
	return firstSundayInNovember[year % 28] - 7;
}


/*----------------------------------------------------------------------------------------------------------
 * getFirstSundayInNovember(year)
 *
 * Returns the "day of the year" of the first Sunday in November for the indicated year.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getFirstSundayInNovember(uint16_t year)
{
	// "year" parameter can be passed as full YYYY value, or as just last two digits YY value.
	// We need to work with it here (for table index) as just last 2 digits: 2014 -> 14.
	year = year % 100;

	return firstSundayInNovember[year % 28];
}


/*----------------------------------------------------------------------------------------------------------
 * getDstStartDay()
 *
 * Returns the "day of the year" of start of Daylight Saving Time for the specified year and DST setting.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getDstStartDay(uint16_t year, uint8_t dstChoice)
{
	uint16_t  startDay;

	switch (dstChoice)
	{
	case DST_USA:				// USA and CANADA
		startDay = getSecondSundayInMarch(year);
		break;

	case DST_EUROPE:
		startDay = getLastSundayInMarch(year);
		break;

	case DST_MEXICO:
		startDay = getFirstSundayInApril(year);
		break;

	case DST_AUSTRALIA:
		startDay = getFirstSundayInOctober(year);			// (Southern Hemisphere -- starts in October)
		break;

	case DST_NEW_ZEALAND:	// NZ and SAMOA
		startDay = getLastSundayInSeptember(year);		// (Southern Hemisphere -- starts in September)
		break;

	case DST_CHILE:
		startDay = getFirstSundayInSeptember(year);		// (Southern Hemisphere -- starts in September)
		break;

	default:
		startDay = getSecondSundayInMarch(year);			// Invalid DST choice -- just use USA date
		break;
	}

	return startDay;
}


/*----------------------------------------------------------------------------------------------------------
 * getDstEndDay()
 *
 * Returns the "day of the year" of end of Daylight Saving Time for the specified year and DST setting.
 * The year may be passed here as a full YYYY value, or as just the last two digits YY value.
 *-------------------------------------------------------------------------------------------------------- */
uint16_t getDstEndDay(uint16_t year, uint8_t dstChoice)
{
	uint16_t  endDay;

	switch (dstChoice)
	{
	case DST_USA:				// USA and CANADA
		endDay = getFirstSundayInNovember(year);
		break;

	case DST_EUROPE:
		endDay = getLastSundayInOctober(year);
		break;

	case DST_MEXICO:
		endDay = getLastSundayInOctober(year);
		break;

	case DST_AUSTRALIA:
		endDay = getFirstSundayInApril(year);			// (Southern Hemisphere -- ends in April)
		break;

	case DST_NEW_ZEALAND:	// NZ and SAMOA
		endDay = getFirstSundayInApril(year);			// (Southern Hemisphere -- ends in April)
		break;

	case DST_CHILE:
		endDay = getFirstSundayInApril(year);			// (Southern Hemisphere -- ends in April)
		break;

	default:
		endDay = getFirstSundayInNovember(year);		// Invalid DST choice -- just use USA date
		break;
	}
	return endDay;
}


/*----------------------------------------------------------------------------------------------------------
 * update_dstActiveNow_northernHemisphere()
 *
 * Sets dst_active_now flag TRUE or FALSE to indicate whether the current time-of-day (tod) date and time
 * is in Daylight Saving Time or not, based on the already established dst_start_day and dst_end_day values.
 * For the period between 1am and 2am on the DST end day, the value of dst_active_now will be unchanged
 * by this routine.  Otherwise, this routine assigns a TRUE or FALSE value to the dst_active_now flag.
 *
 * Northern Hemisphere: start day is early in the year, end day is late in the year.
 *
 * To simplify things here, for all regions we transition in/out of DST at 2 AM local time.
 * This does *not* match the legally specified transition time for many DST systems!  Some zones, like
 * EUROPE, transition at a specific UTC so that the change occurs at the same moment across multiple
 * time zones.  For our purposes, however, making the transition at 2AM local time is probably okay.
*-------------------------------------------------------------------------------------------------------- */
static void update_dstActiveNow_northernHemisphere(void)
{
	// NOTE: For all regions, we transition in/out of DST at 2 AM local time.
	// This does *not* match the legally specified transition time for many DST systems!

	// NORTHERN HEMISPHERE: start day is early in the year, end day is late in the (same) year.

	//       Jan   Feb   Mar   Apr   May   Jun   Jul   Aug   Sep   Oct   Nov   Dec
	//  DST: .............XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX..........
   //       |            |                                              |         |
   //  day: 1          start                                           end       365

	if ( (tod_day_of_the_year > dst_start_day) && (tod_day_of_the_year < dst_end_day) )
	{
		dst_active_now = TRUE;				// Solidly *inside* the DST date range (not incl start/end days)
	}
	else if ( (tod_day_of_the_year < dst_start_day) || (tod_day_of_the_year > dst_end_day) )
	{
		dst_active_now = FALSE;				// Solidly *outside* of the DST date range (not incl start/end days).
	}
	else if (tod_day_of_the_year == dst_start_day)
	{                                   // Today is transition into DST day.
		if (tod_time.hour >= 2)
		{
			dst_active_now = TRUE;			// At 2AM we enter DST and spring ahead to 3AM
		}
		else
		{
			dst_active_now = FALSE;    	// Else before 2AM, DST still off.
		}
	}
	else if (tod_day_of_the_year == dst_end_day)
	{                                   // Today is transition out of DST day.
		if (tod_time.hour < 1)
		{
			dst_active_now = TRUE;			// Less than 1AM, we are definitely still in DST
		}
		else if (tod_time.hour >= 2)
		{
			dst_active_now = FALSE;			// At 2AM and later, we are definitely out of DST
		}
		else
		{
			// Else in between 1am & 2am: hysteresis; keep existing value of "dst_active_now" flag.
			// First time through, from midnight to 2am, dst_active_now = TRUE.  We hit 2am, toggle active
			// flag to FALSE, and go back to 1am.  Since we don't touch active flag between 1am and 2am,
			// the second time through the 1am to 2am period the dst_active_now flag will be FALSE (not DST).
		}
	}
	else
	{
		dst_active_now = FALSE;		// This should never happen.  First 4 conditions above cover everything?
	}
}


/*----------------------------------------------------------------------------------------------------------
 * update_dstActiveNow_southernHemisphere()
 *
 * Sets dst_active_now flag TRUE or FALSE to indicate whether the current time-of-day (tod) date and time
 * is in Daylight Saving Time or not, based on the already established dst_start_day and dst_end_day values.
 * For the period between 1am and 2am on the DST end day, the value of dst_active_now will be unchanged
 * by this routine.  Otherwise, this routine assigns a TRUE or FALSE value to the dst_active_now flag.
 *
 * Southern Hemisphere: start day is late in the year, end day is early in the next year.
 *
 * To simplify things here, for all regions we transition in/out of DST at 2 AM local time.
 * This does *not* match the legally specified transition time for many DST systems!  Some zones, like
 * EUROPE, transition at a specific UTC so that the change occurs at the same moment across multiple
 * time zones.  For our purposes, however, making the transition at 2AM local time is probably okay.
*-------------------------------------------------------------------------------------------------------- */
static void update_dstActiveNow_southernHemisphere(void)
{
	// NOTE: For all regions, we transition in/out of DST at 2 AM local time.
	// This does *not* match the legally specified transition time for many DST systems!

	// SOUTHERN HEMISPHERE: start day is late in the year, end day is early in the (next) year.

	//  		Jan   Feb   Mar   Apr   May   Jun   Jul   Aug   Sep   Oct   Nov   Dec
	//  DST: XXXXXXXXXXXXXXXXXXX...................................XXXXXXXXXXXXXXXXX
   //       |                 |                                   |               |
	//  day: 1                end                                start            365

	if ( (tod_day_of_the_year < dst_end_day) || (tod_day_of_the_year > dst_start_day) )
	{
		dst_active_now = TRUE;				// Solidly *inside* the DST date range (not incl start/end days)
	}
	else if ( (tod_day_of_the_year > dst_end_day) && (tod_day_of_the_year < dst_start_day))
	{
		dst_active_now = FALSE;				// Solidly *outside* of the DST date range (not incl start/end days).
	}
	else if (tod_day_of_the_year == dst_start_day)
	{                                   // Today is transition into DST day.
		if (tod_time.hour >= 2)
		{
			dst_active_now = TRUE;			// At 2AM we enter DST and spring ahead to 3AM
		}
		else
		{
			dst_active_now = FALSE;    	// Else before 2AM, DST still off.
		}
	}
	else if (tod_day_of_the_year == dst_end_day)
	{                                   // Today is transition out of DST day.
		if (tod_time.hour < 1)
		{
			dst_active_now = TRUE;			// Less than 1AM, we are definitely still in DST
		}
		else if (tod_time.hour >= 2)
		{
			dst_active_now = FALSE;			// At 2AM and later, we are definitely out of DST
		}
		else
		{
			// Else in between 1am & 2am: hysteresis; keep existing value of "dst_active_now" flag.
			// First time through, from midnight to 2am, dst_active_now = TRUE.  We hit 2am, toggle active
			// flag to FALSE, and go back to 1am.  Since we don't touch active flag between 1am and 2am,
			// the second time through the 1am to 2am period the dst_active_now flag will be FALSE (not DST).
		}
	}
	else
	{
		dst_active_now = FALSE;		// This should never happen.  First 4 conditions above cover everything?
	}
}



// ------------------------------------------------------------------------------------------------
//  a d j _ t o d _ f r o m _ d s t _ t o _ s t d _ t i m e
//
// ------------------------------------------------------------------------------------------------
static void adj_tod_from_dst_to_std_time( void )
{
   //  Subtract 1 hour from tod time, rippling into date, month, year if necessary
   if ( tod_time.hour >= 1 )
   {
      //  Hour >= 1  ==>  subtract 1, all done!
      tod_time.hour--;
   }
   else
   {
      //  Else Hour == 0  ==>  back up to last hour of previous day
      tod_time.hour = 23;
      //  Back up to previous day
      tod_day_of_the_year--;
      tod_cdate--;

      if ( tod_date.date >= 2 )
      {
         //  Date >= 2  ==>  subtract 1, all done!  (date still >= 1)
         tod_date.date--;
      }
      else
      {
         //  Else todays date = 1 (or 0?): Back up to last day of previous month.
         //  Special handling for February in Leap Year (29 days instead of normal 28 days)
         if ( (tod_date.month == 3) && ((tod_date.year & 0x03) == 0) )
         {
            //  Change from Mar 1 back to Feb 29
            tod_date.date = 29;
            tod_date.month = 2;
         }
         //  Special handling for Jan 1 (back up to Dec 31 previous year)
         else if ( tod_date.month == 1 )
         {
            tod_date.month = 12;
            tod_date.year--;
            if ( (tod_date.year & 0x03) == 0 )
               tod_day_of_the_year = 366;
            else
               tod_day_of_the_year = 365;
         }
         //  Else normal back-up to last day of previous month
         else
         {
            tod_date.month--;
            tod_date.date = normal_year_days_in_month[tod_date.month];
         }
      }
      //  Update the day of the week
      tod_day_of_the_week = cdate_day_of_the_week( tod_cdate );
   }

   //  The tod_xxx values are now set for Standard Time
   tod_values_are_dst = FALSE;

   //  Now set a flag to instruct the main loop to send updated tod_xxx values out to the TimeKeeper chip
   tod_need_to_upd_timekeeper_yn = YN_YES;
}


// ------------------------------------------------------------------------------------------------
//  a d j _ t o d _ f r o m _ s t d _ t i m e _ t o _ d s t
//
// ------------------------------------------------------------------------------------------------
static void adj_tod_from_std_time_to_dst( void )
{
   //  Add 1 hour to tod time, rippling into date, month, year if necessary
   tod_time.hour++;
   if ( tod_time.hour > 23 )
   {
      tod_time.hour = 0;
      //  Advance to next day
      tod_day_of_the_year++;
      tod_cdate++;

      tod_date.date++;
      //  Special handling for February in Leap Year (29 days instead of normal 28 days)
      if ( (tod_date.month == 2) && ((tod_date.year & 0x03) == 0) )
      {
         if ( tod_date.date > 29 )
         {
            //  Advance Feb 29 to Mar 1
            tod_date.date = 1;
            tod_date.month = 3;
         }
      }
      //  Else not leap year, or maybe it is leap year but month isn't February
      else
      {
         if ( tod_date.date > normal_year_days_in_month[tod_date.month] )
         {
            tod_date.date = 1;
            //  Advance to next month
            tod_date.month++;
            if ( tod_date.month > 12 )
            {
               //  Advance to Jan 1 next year
               tod_date.month = 1;
               tod_date.year++;
               tod_day_of_the_year = 1;
            }
         }
      }
      //  Update the day of the week
      tod_day_of_the_week = cdate_day_of_the_week( tod_cdate );
   }

   //  The tod_xxx values are now set for Daylight Saving Time
   tod_values_are_dst = TRUE;

   //  Now set a flag to instruct the main loop to send updated tod_xxx values out to the TimeKeeper chip
   tod_need_to_upd_timekeeper_yn = YN_YES;
}


// ==========================================================================================================
// g e t _ t o d _ f r o m _ t i m e k e e p e r 
//
// Update the tod_xxx variables and dst status by reading the current data from the RTC.
// Update the compressed date and time values (tod_cdate, tod_ctime).
// Update the day of the week. 
// Adjust for day light savings time if needed.
// ==========================================================================================================

static uint8_t last_dst_check_sec = 99;  // We'll check for automatic Daylight Saving Time adjust once per second.

void get_tod_from_timekeeper( void )
{
	GetDateAndTime( &tod_date, &tod_time, &tod_values_are_dst);

	// Update cdate and ctime values:

	// Figure out what day of the year this is (i.e. Jan 1 = day 1, Feb 10 = day 41, etc.)
	// First look up number of days *before* the present month, then add the present day of the month.
	if ( (tod_date.year & 0x03) == 0 )
	     tod_day_of_the_year = leap_year_days_before_month[tod_date.month] + tod_date.date;
	else tod_day_of_the_year = normal_year_days_before_month[tod_date.month] + tod_date.date;
	
	//  Now calculate the "century day" for the present date: take the just calculated "day_of_the_year"
	//  and add to it the number of days from start of century up to start of present year.
	tod_cdate = tod_day_of_the_year + days_before_year[tod_date.year];
	
	//  Easy to get "day of the week" (0 = Sunday, 1=Monday, ... 6=Saturday) from the cdate value.
	//  Century Day 1 (Jan 1, 2000) was a Saturday (day of the week = 6).  
	//  For cdate 1: Saturday (6) = cdate + 5.  
	//  Same relationship holds for all cdates if result taken mod 7 (0..6)
	tod_day_of_the_week = (tod_cdate+5) % 7;
	
	//  Calculate the "compressed time" value: number of twosecs since midnight (i.e. sec div 2)
	tod_ctime = 30 * ((60 * tod_time.hour) + tod_time.min) + (tod_time.sec >> 1);
	
	// AUTOMATIC DAYLIGHT SAVING TIME ADJUSTMENT
   // DST changes just twice per year, but we have to continually monitor it.  User could change
   // the date/time at any moment, or change the DST setting at any moment.  We used to check for
   // update just once per minute, then try to force continual update while in Clock Set mode, so
   // that DST changes almost instantly if user changes month/day/time.  Now we'll just check for
   // up update every second.  Won't need to force for Clock Set mode, Setup Mode, Mfg Mode, etc.
	if ( (sys2.auto_dst_adj != DST_OFF) && (tod_time.sec != last_dst_check_sec) )
	{
      last_dst_check_sec = tod_time.sec;

		// Calculate DST start and end days for this year, for specified DST zone.
		dst_start_day = getDstStartDay(tod_date.year, sys2.auto_dst_adj);
		dst_end_day = getDstEndDay(tod_date.year, sys2.auto_dst_adj);

		// Should we be in DST mode right now?  Based on current tod date and time?
		// Southern hemisphere has start_day late in year and end_day early in next year, so the
		// assessment is slightly different for southern hemisphere vs. northern hemisphere.
		if (dst_start_day < dst_end_day)
		{
			update_dstActiveNow_northernHemisphere();
		}
		else
		{
			update_dstActiveNow_southernHemisphere();
		}

      // If TimeKeeper DST flag is invalid (not YES and not NO) we will assume tod time matches DST status.
      if ( (tod_values_are_dst != FALSE) && (tod_values_are_dst != TRUE) )
      {
         tod_values_are_dst = dst_active_now;
      }

      // If DST should be active now and values in the TimeKeeper are not DST, we need to adjust
		// values by adding an hour.  Likewise if values are DST but DST now inactive, back up 1 hour.
		if ( (dst_active_now == TRUE) && (tod_values_are_dst == FALSE) )
		{
			adj_tod_from_std_time_to_dst();			// Std Time + 1 Hr  ==>  DST Time
			alog_add_to_activity_log(0, log_MISC_EVENT, log_DAYLIGHT_SAVING_ADJ, dst_active_now);
		}
		else if ( (tod_values_are_dst == TRUE) && (dst_active_now == FALSE) )
		{
			adj_tod_from_dst_to_std_time();			// DST Time - 1 hr  ==>  Std Time
			alog_add_to_activity_log(0, log_MISC_EVENT, log_DAYLIGHT_SAVING_ADJ, dst_active_now);
		}
	}

}


// ----------------------------------------------------------------------------------------------------------
// s e n d _ t o d _ t o _ t i m e k e e p e r 
// ----------------------------------------------------------------------------------------------------------

// >>> Comments from HC11 design that need verified.  cjv.
// >>> In other words make sure this functionality still works the same as it did before.

//  NOTE: We always want the TimeKeeper to be running (not halted), and we always want to operate 
//  in 24-hour mode (not AM/PM) mode.  These functions are controlled by bits in the Seconds (buf[0])
//  and Hours (buf[2]) registers.  This code forces these functions to the desired mode (running,
//  24-hour mode) each time we send data to the TimeKeeper chip.

// *Note: We'll write the "day of the week" out to the TimeKeeper chip, but we really don't use the
//  day of the week read in from the TimeKeeper chip.  Instead, we *calculate* day based on y/m/d.

void send_tod_to_timekeeper( void )
{
	SetTheRTC(&tod_date, &tod_time, &tod_values_are_dst);		
}	


// ======================================================================================
//   t k _ p u _ i n i t 0 _ t o d _ a n d _ t i m e k e e p e r  
//                                               (called before timer interrupts enabled)
//
//  The timer chip should be initialized to 24 hour mode (Hour,b7 = 0) and the CH(b7) 
//  flag in the seconds byte should be cleared so that the oscillator is running.
//
// ======================================================================================

void tk_pu_init0_tod_and_timekeeper( void )
{
	// Assume that all data read from time keeper is correct and date and time do NOT need to be set by user.
	tod_need_to_upd_timekeeper_yn = YN_NO; 
	tod_time_to_upd_tod_vars = FALSE; 
	tod_req_user_set_date_and_time = FALSE;
	

// >>> Revise this old comment block.   cjv.
	
		//  But... date and time not "validated" yet.  Will need to wait until end of pwr up delay to do that.
		//  We'll compare timekeeper date/time with stats record date/time from last time we were running.
		//  If timekeeper date < stats.date, the timekeeper capacitor has obviously faded.
	
		//  Get the date and time values.  Seven values (seconds-year) are read in.                                  
		//  NOTE: Two important bits (the clock halt flag and the 12/24 hour mode flag) are
		//  masked off when the timekeeper data is copied into tod_seconds and the tod_hours.
		//  However, we always want to make sure the clock is running and is operating in 24-hour mode.
		//  If the data we read into the tk_send_rcv_buf indicates either bit is incorrect, we will 
		//  call for an update: ALL calls to "send_tod_to_timekeeper()" force those bits to correct values.

	
	// The GetDateAndTime function is called 3x's here, twice and then one time in get_tod_from_timekeeper.
	// GetDateAndTime must see a match from it's last time reading in the year, month, date, hours, and minutes
	//	values to update the tod_date, tod_time, and dst flag values.  By calling this function 3x's the code 
	// guarantees that the date, time, and day light savings flag are updated.
	
	GetDateAndTime( &tod_date, &tod_time, &tod_values_are_dst); 
	GetDateAndTime( &tod_date, &tod_time, &tod_values_are_dst);
   get_tod_from_timekeeper();	// Adjust for DST if needed, also update tod_cdate, tod_ctime, and tod_day_of_the_week.

	//  Check range on timer values.  If out of range, we will automatically call for activation of the
	//  routine that lets the user set the time and date.  NOTE: This will activate if year = 2000!
	if ( (tod_date.year == 0) || (tod_date.year > 99) || (tod_date.month == 0) || (tod_date.month > 12) || 
	     (tod_date.date == 0) || (tod_date.date > 31) || (tod_day_of_the_week > 6) ||
	     (tod_time.hour > 23) || (tod_time.min > 59) || (tod_time.sec > 59) ||
	     (tod_values_are_dst > TRUE) )
	{
		//  Values are out of range, request user to program in correct values.
		tod_req_user_set_date_and_time = TRUE;
	}

	
	// >>> This code is not in Tiger, ask Tim/Harold why not???	 cjv.

	// Tim has a reference to a stats record time stamp check.
	
	// ----------------------------------------------------------	

	// >>> Original HC11 code had a check for 12 hour mode here, if 12 hour mode found would force 24 hour mode.
	// >>> Had a safety check (and reset to 0) if hours value was greater than 23.
	// >>> Also had a check if RTC clock was running. If either incorrect setting was found then the
	// >>> tod_req_user_set_date_and_time flag was set TRUE.

/*
     //  If anything is wrong with the time keeper values (wrong mode, value not in range, osc. halted, etc.)
     //  the values will be modified above and then sent to the time keeper here.  We will send an update
     //  to the TimeKeeper chip right now, and will also automatically activate the Clock Set mode for the
     //  user as soon as we can after power up, so the user can look at the values we currently have and
     //  update them to the correct values if necessary.
     if ( tod_req_user_set_date_and_time == TRUE ) 
          { 
          send_tod_to_timekeeper();
          }     
*/
	
// ----------------------------------------------------------		  
	  
}



// ==========================================================================================================
//   t o d _ c h e c k _ t o d _ d a t e _ a n d _ t i m e
//
//  This routine compares the present timekeeper tod date to the date stored in the stats record the
//  last time the controller was running.  If the TimeKeeper date is OLDER than the date from the last
//  time the controller was running, the TimeKeeper capacitor must have faded out (fryer unplugged for
//  a very long time?).  If the TimeKeeper date is more than 10 dayse NEWER than the last time we were
//  running, we want the user to confirm the date and time (accuracy of capacitor backed-up date decreases
//  the longer the fryer is without power).
//
//  We call this routine at the end of the normal power up delay because we need to have a valid stats
//  record for comparison.  If the stats record in RAM has faded out, we should have the eeprom copy by now.
//
//  THIS ROUTINE DOES NOT ATTEMPT TO CORRECT THE DATE OR TIME!  It simply sets the "req user set date/time"
//  flag, so that the main loop knows to activate Clock Set mode.
//
//  Once the user steps ahead far enough in Clock Set mode to see the Time value, we will clear the
//  "need to set date/time" flag -- whether the user changed anything or not.  It is really up to the user
//  to confirm the date and time, so we must simply rely on his actions and accept the date as valid.
//
// ==========================================================================================================

void tod_check_tod_date_and_time( void )
     {
     if ( (tod_cdate < stats1.last_upd_cdate) 
               ||  ((tod_cdate - stats1.last_upd_cdate) > 10) )
          {
          //  If TimeKeeper date is LESS THAN what we had last time we were running, the capacitor
          //  must have faded (fryer unplugged for weeks?).  Otherwise, if TimeKeeper date is more
          //  than 10 days ahead of last time controller was running, we want user to verify the date
          //  and time.  (we know capacitor backup time loses accuracy after a while...)

          //  Request automatic activation of Clock Set mode for user to verify date and time.
          //  (Main Loop will set the sys2.misc_options MISC_NEED_TO_SET_CLOCK flag.)
          tod_req_user_set_date_and_time = TRUE;
          }
     }



// **********************************************************************************************************
//
//                     T i m e   a n d   D a t e   U t i l i t y   R o u t i n e s 
//
// **********************************************************************************************************


//-----------------------------------------------------------------------------------------------------------
//  d a y s _ i n _ m o n t h
//
//  This routine returns the number of days in the specified month of the specified year.
//  This routine DOES correct for leap years.  
//
//  NOTE: This routine DOES WORK for all years 2000-2099, 
//        but does NOT work correctly for most other century years outside of that range.
// 
//  The rule for leap years is as follows:
//  "Any year evenly divisible by 4 is a leap year EXCEPT for years evenly divisible by 100.
//   Years evenly divisible by 100 are NOT leap years unless they are evenly divisible by 400."
//
//  For example, 2000 WAS a leap year, but 1900 was not, and 2100, 2200, and 2300 will not be.  2400 will be.
//   
//-----------------------------------------------------------------------------------------------------------

uint8_t days_in_month( const uint8_t month, const uint8_t year )     // month 1..12, year 0..99 (2000..2099)
     {
     //  The following works for all years EXCEPT for century years 1900, 2100, 2200, 2300, etc. (see above)
     if ( (year & 0x03) == 0 )
          return( leap_year_days_in_month[month] );
     else return( normal_year_days_in_month[month] );
     }


//-----------------------------------------------------------------------------------------------------------
//  c d a y _ d a y _ o f _ t h e _ w e e k 
//
//  This routine accepts a century day number (Jan 1, 2000 = cdate 1) and returns the day-of-the-week 0..6.
//
//  This routine works for all dates from Jan 1, 2000 to Dec 31, 2099.
//-----------------------------------------------------------------------------------------------------------

uint8_t cdate_day_of_the_week( uint16_t cdate ) 
     {
     //  Century Day 1 (Jan 1, 2000) was a Saturday (day of the week = 6)

     //  For cdate 1, Saturday (6) = cdate + 5.
     //  Same relationship holds for all cdates if result taken mod 7 (0..6)
     return(  (cdate+5) % 7 );
     
     }


//-----------------------------------------------------------------------------------------------------------
//  c o n v _ y m d _ t o _ c d a y 
//
//  This routine converts a date from year/month/date format to "century day" format (days since Jan 1, 2000).
//
//  This routine works for all dates from Jan 1, 2000 to Dec 31, 2099.
//-----------------------------------------------------------------------------------------------------------

void conv_ymd_to_cdate( const year_month_date_t  ymd_date,  uint16_t *cdate_ptr ) 
     {
	  uint16_t temp_word;

	  //  How many days since Jan 1, 2000?
     
     //  First of all, how many days up to the beginning of the present year?
     //  i.e.  year 0..99 is number of *completed* years up to present day (i.e. not incl present year): 
     //        yr = 0  ==>  0 complete years since Jan 1, 2000.  
     //        yr = 05 ==>  5 complete years (2000, 2001, 2002, 2003, 2004)
     temp_word = days_before_year[ymd_date.year];
     
     //  Now figure out how many days to add for all *completed* months in the present year...
     //  (i.e. how many days this year up to the start of the present month -- but not including this month)
     if ( (ymd_date.year & 0x03) == 0 )
          temp_word += leap_year_days_before_month[ymd_date.month];
     else temp_word += normal_year_days_before_month[ymd_date.month];

     //  Finally, add the number of days in the present month, including today
     temp_word += ymd_date.date;
     
     *cdate_ptr = temp_word;
     
     }


//-----------------------------------------------------------------------------------------------------------
//  c o n v _ c d a t e _ t o _ y m d
//
//  This routine converts a date from year/month/date format to "cdate" format (day number since Jan 1, 2000).
//
//  See notes below for special handling of the "0" date.  cdate = 0  ==>  return( 0-0-00 );
//
//  This routine works for all dates from Jan 1, 2000 to Dec 31, 2099.
//-----------------------------------------------------------------------------------------------------------

void conv_cdate_to_ymd( uint16_t cdate,  year_month_date_t *ymd_ptr ) 
     {
     uint8_t temp_byte;
	  uint16_t temp_word;

     //  S p e c i a l   C a s e :   E m p t y   R e c o r d
     //  January 1, 2000 is stored as "century day" = 1.  All valid cdate values should be >= 1.
     //  If the cdate value == 0, it is a special "empty record" date and we will return 0-0-00 for the y-m-d.
     if ( cdate == 0 )  
          {
          (*ymd_ptr).year = 0;
          (*ymd_ptr).month = 0;
          (*ymd_ptr).date = 0;
          }

     else {
          //  *Leap years in 2000, 2004, 2008, etc.  If ( (yr & 0x03) == 0 ), it's a leap year.
          //
          //               year:  00   01   02   03   04   05   06   07   08   09   10   11   12
          //                       *                   *                   *                   *
          //  Days in each year: 366, 365, 365, 365, 366, 365, 365, 365, 366, 365, 365, 365, 366  etc.
          //                     |-----------------| |-----------------| |----------------|
          //                          1461 days           1461 days           1461 days
          
          //  We can initially shift blocks of 4 years = 1461 days from days to years variables
          (*ymd_ptr).year = 4 * (cdate / 1461);
     
          //  Now get the days remaining in the current 4-year block.  This will give us 0 to 3 more years,
          //  plus whatever is left over will become months and days.
          temp_word = cdate % 1461;
          
          //  The number of days remaining follows the 366, 365, 365, 365 pattern.  Can only have up to
          //  364 in the last year, or we would have had another complete 4-year block above.  We must
          //  therefore have either 0, 1, 2, or 3 more years to remove from the remaining days, with the
          //  first year in the block having 366 days, the remaining years having 365 days.
          //  For Speed, coded here as discrete tests for each case (3, 2, or 1 years).
          if ( temp_word >= (366+365+365) ) 
               {
               temp_word = temp_word - (366+365+365);
               (*ymd_ptr).year += 3;
               }
          else if ( temp_word >= (366+365) ) 
               {
               temp_word = temp_word - (366+365);
               (*ymd_ptr).year += 2;
               }
          else if ( temp_word >= (366) ) 
               {
               temp_word = temp_word - (366);
               (*ymd_ptr).year += 1;
               }

          //  If we had an exactly even division above and we now have 0 days in temp_word, we need to
          //  back up to Dec 31 of the previous year.  We're all done...
          if ( temp_word == 0 )  
               {
               (*ymd_ptr).year--;
               (*ymd_ptr).month = 12;
               (*ymd_ptr).date = 31;
               }

          //  Else at this point the year is finalized and we should have <= 364 days in temp_word,
          //  unless the current year is a leap year in which case we have <= 365 days in temp_word.
          //  Find the biggest month that lets us take out "days_before_month" days and still have positive remainder.
          else {
               //  For speed, we'll test each case explicitly hear rather than using a loop     
               if ( ((*ymd_ptr).year & 0x03) == 0 )  
                    {
                    //  Leap year
                    if      ( leap_year_days_before_month[12] < temp_word )     temp_byte = 12;
                    else if ( leap_year_days_before_month[11] < temp_word )     temp_byte = 11;
                    else if ( leap_year_days_before_month[10] < temp_word )     temp_byte = 10;
                    else if ( leap_year_days_before_month[9]  < temp_word )     temp_byte = 9;
                    else if ( leap_year_days_before_month[8]  < temp_word )     temp_byte = 8;
                    else if ( leap_year_days_before_month[7]  < temp_word )     temp_byte = 7;
                    else if ( leap_year_days_before_month[6]  < temp_word )     temp_byte = 6;
                    else if ( leap_year_days_before_month[5]  < temp_word )     temp_byte = 5;
                    else if ( leap_year_days_before_month[4]  < temp_word )     temp_byte = 4;
                    else if ( leap_year_days_before_month[3]  < temp_word )     temp_byte = 3;
                    else if ( leap_year_days_before_month[2]  < temp_word )     temp_byte = 2;
                    else temp_byte = 1;

                    (*ymd_ptr).month = temp_byte;
                    (*ymd_ptr).date = temp_word - leap_year_days_before_month[temp_byte];
                    }
               else {
                    //  Normal year
                    if      ( normal_year_days_before_month[12] < temp_word )     temp_byte = 12;
                    else if ( normal_year_days_before_month[11] < temp_word )     temp_byte = 11;
                    else if ( normal_year_days_before_month[10] < temp_word )     temp_byte = 10;
                    else if ( normal_year_days_before_month[9]  < temp_word )     temp_byte = 9;
                    else if ( normal_year_days_before_month[8]  < temp_word )     temp_byte = 8;
                    else if ( normal_year_days_before_month[7]  < temp_word )     temp_byte = 7;
                    else if ( normal_year_days_before_month[6]  < temp_word )     temp_byte = 6;
                    else if ( normal_year_days_before_month[5]  < temp_word )     temp_byte = 5;
                    else if ( normal_year_days_before_month[4]  < temp_word )     temp_byte = 4;
                    else if ( normal_year_days_before_month[3]  < temp_word )     temp_byte = 3;
                    else if ( normal_year_days_before_month[2]  < temp_word )     temp_byte = 2;
                    else temp_byte = 1;
               
                    (*ymd_ptr).month = temp_byte;
                    (*ymd_ptr).date = temp_word - normal_year_days_before_month[temp_byte];
                    }
               }
          }
     }



//-----------------------------------------------------------------------------------------------------------
//  c o n v _ h m s _ t o _ c t i m e
//
//  This routine converts a time from hour/min/sec format to "twosec" format (seconds_since_midnight / 2).
//
//  This routine works for all times from 0:00:00 to 23:59:59.
//-----------------------------------------------------------------------------------------------------------

void conv_hms_to_ctime( const hour_min_sec_t  hms_time,  uint16_t *twosec_ptr ) 
     {
     //  How many two-second's since midnight?

     //  We work with sec-div-2 values because we can't fit a whole day of seconds (86400) into a 16-bit var.

     //  Calculate: completed_minutes = (completed_hours * 60min/hr) + minutes;
     //             Multiply completed_minutes by 30 twosecs/minute, and then add present seconds/2.

     *twosec_ptr =  30 * ((60 * hms_time.hour) + hms_time.min) + (hms_time.sec >> 1);

     }


//-----------------------------------------------------------------------------------------------------------
//  c o n v _ c t i m e _ t o _ h m s
//
//  This routine converts a time from hour/min/sec format to "twosec" format (seconds_since_midnight / 2).
//
//  This routine works for all times from 0:00:00 to 23:59:59.
//-----------------------------------------------------------------------------------------------------------

void conv_ctime_to_hms( const uint16_t  twosec_time,  hour_min_sec_t  *hms_ptr ) 
{
	  uint16_t temp_word;

	  //  We work with sec-div-2 values because we can't fit a whole day of seconds (86400) into a 16-bit var.

     //  How many completed *minutes* since midnight?
     temp_word = twosec_time / 30;      //  30 twosec's per minute

     //  Now break minutes down into hours and minutes
     (*hms_ptr).hour = temp_word / 60;
     (*hms_ptr).min = temp_word % 60;

     //  Seconds is (remainder of (twosec/30)) * 2
     (*hms_ptr).sec = ( twosec_time % 30 ) << 1;

}











// **********************************************************************************************************
//
//                               C l o c k   S e t   R o u t i n e s 
//
// **********************************************************************************************************




// ======================================================================================
//
//     T H E S E   R O U T I N E S   U S E   I N C / D E C   P R O G R A M M I N G .
//
//     U S E   T H E S E   R O U T I N E S   F O R   M F G   M O D E S   O N L Y.
//
// ======================================================================================


//-----------------------------------------------------------------------------------------------------------
//  p r o g _ t o d _ d a t e  _ v a r
//
//  This routine lets the user enter a new value for a tod_year, tod_month, or tod_date var...
//-----------------------------------------------------------------------------------------------------------

void prog_tod_date_var( const uint8_t tod_var )     // 'Y' = tod_year;  'M' = tod_month;  'D' = tod_date
     {

     //  I n i t ?
     if ( prog_substep == 0 )
          {
          prog_id_msg_step = 0;              // Reset the Id msg stuff.
          de_data_entry_step = de_INIT;      // Set up for data entry / initialize.
          prog_substep++;                    // Advance past the "init" step.
          }

     //  N u m e r i c   D a t a   E n t r y   P a r a m e t e r s
     //  Update the "entry value" from the running clock each time we arrive here.
     //  Otherwise, the date/time would freeze when we entered Clock Set mode.
     if ( tod_var == 'Y' )                   // Get the current value.
          de_data_entry_value = tod_date.year;
     else if ( tod_var == 'M' )
          de_data_entry_value = tod_date.month;
     else de_data_entry_value = tod_date.date;

     //  Set up the data entry limits and definitions.  For safety & reliability,
     //  do this each call here, rather than doing it just once in "init" step.
     if ( tod_var == 'Y' ) 
          {
          de_data_entry_option = DEO_STD_NUMERIC;    // stop decr at 2000, stop incr at 2099
          de_low_limit = 0;
          de_high_limit = 99;
          de_default_value = TOD_DEFAULT_YEAR;
          }
     else if ( tod_var == 'M' ) 
          {
          de_data_entry_option = DEO_ROLLOVER_OK;
          de_low_limit = 1;
          de_high_limit = 12;
          de_default_value = TOD_DEFAULT_MONTH;
          }
     else {         //  Date 
          de_data_entry_option = DEO_ROLLOVER_OK;     
          de_low_limit = 1;
          de_high_limit = days_in_month( tod_date.month, tod_date.year );
          de_default_value = TOD_DEFAULT_DATE;
          }     
     
     de_repeat_rate = FAST_KEY_REPEAT;
     de_repeat_inc_dec = 1;     //  Auto-repeat inc/dec still just +1, -1..

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  NOTE: ALL digits, leds and dec pts/colons are turned off at the
          //  top of the Main Loop.  We only need to turn ON what we want on.
          if ( tod_var == 'Y' )
               disp_prog_step_id( cs_year_msg, 8 );
          else if ( tod_var == 'M' )
               disp_prog_step_id( cs_month_msg, 8 );
          else disp_prog_step_id( cs_date_msg, 8 );

          //  NOTE: Since we update the tod_xxx variable as soon as any change is made,
          //  we can actually display the current "dd-mm-yyyy" from the tod variables.
          //  We will display all components of the date now, then blink off the item we are setting.
          put_ptr = &main_disp.digit[8];
          put_2dig( tod_date.month, ZBLANK_YES );
          put_text("-");
          put_2dig( tod_date.date, ZBLANK_NO );
          put_text("-");
          put_2dig( tod_date.year, ZBLANK_NO );

          //  Blink off whatever item we are currently programming:  MM-DD-YYYY
          //  (Except stop blinking if user is presently holding the UP or DOWN key to change the value)
          if ( (blink_tmr & BLINK_4HZ) && !key_is_pressed(UP_ARROW_KEY) && !key_is_pressed(DOWN_ARROW_KEY) )  
               {
               if ( tod_var == 'Y' )  
                    {
                    main_disp.digit[14] = ' ';
                    main_disp.digit[15] = ' ';
                    }
               else if ( tod_var == 'M' )  
                    {
                    main_disp.digit[8] = ' ';
                    main_disp.digit[9] = ' ';
                    }
               else {
                    main_disp.digit[11] = ' ';
                    main_disp.digit[12] = ' ';
                    }
               }
          }

     //  D a t a   E n t r y
     //  Call the data entry user-io routine
     do_inc_dec_numeric_data_entry();

     //  N e w   V a l u e ?
     //  We'll update the tod_variables each time even a single inc or dec is made by the user
     if ( de_got_new_value )
          {
          //  Update the byte value in system parameters record
          if ( tod_var == 'Y' )
               tod_date.year = de_data_entry_value;
          else if ( tod_var == 'M' )
               tod_date.month = de_data_entry_value;
          else tod_date.date = de_data_entry_value;

          //  Recalculate the "compressed" date value (number of days since Jan 1, 2000)
          conv_ymd_to_cdate( tod_date, &tod_cdate );     //  century day: day number since Jan 1, 2000
          tod_day_of_the_week = cdate_day_of_the_week( tod_cdate );
          
          //  Need to update the actual TimeKeeper chip (handled in Main)
          tod_need_to_upd_timekeeper_yn = YN_YES;           

          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }

     //  U n h a n d l e d   K e y s ?
     //  If the data entry routine has return "unhandled" keys (PROG? INFO? etc.),
     //  we'll pass them on to the Prog main block below, to see if it knows what to do with them.
     //  - - -  E x i t   K e y s  - - -
     if ( new_key == LEFT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( (key_is_pressed(RIGHT_ARROW_KEY)) && (prog_mode_active != MFG_MODE) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_BACK;
          }
               
     else if ( new_key == RIGHT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( (key_is_pressed(LEFT_ARROW_KEY)) && (prog_mode_active != MFG_MODE) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }

     else if ( new_key != 0 )
          {
          do_bad_key_sound();
          }

     new_key = 0;
     }



//-----------------------------------------------------------------------------------------------------------
//  p r o g _ t o d _ t i m e  _ v a r
//
//  This routine lets the user enter a new value for the tod_hours or tod_minutes var...
//-----------------------------------------------------------------------------------------------------------

void prog_tod_time_var( const uint8_t tod_var )     // 'H' = tod_hours;  'M' = tod_minutes;
     {
     //  I n i t ?
     if ( prog_substep == 0 )
          {
          prog_id_msg_step = 0;              // Reset the Id msg stuff.
          de_data_entry_step = de_INIT;         // Set up for data entry / initialize.
          prog_substep++;                    // Advance past the "init" step.
          }

     //  N u m e r i c   D a t a   E n t r y   P a r a m e t e r s
     //  Update the "entry value" from the running clock each time we arrive here.
     //  Otherwise, the date/time would freeze when we entered Clock Set mode.
     if ( tod_var == 'H' )              // Get the initial value.
          de_data_entry_value = tod_time.hour;
     else de_data_entry_value = tod_time.min;

     //  Set up the data entry limits and definitions.  For safety & reliability,
     //  do this each call here, rather than doing it just once in "init" step.

     //  NOTE: We actually program the Hours value from 0 to 23, even if user is viewing in AM/PM format.
     //  The inc/dec will always handle as 0..23, but the display code will show 13:xx, for example, as 1:xx PM.
     if ( tod_var == 'H' ) 
          {
          de_low_limit = 0;
          de_high_limit = 23;
          de_default_value = TOD_DEFAULT_HOUR;
          }
     else {    //  Minutes
          de_low_limit = 0;
          de_high_limit = 59;
          de_default_value = TOD_DEFAULT_MIN;
          }     
     
     de_data_entry_option = DEO_ROLLOVER_OK;
     de_repeat_rate = FAST_KEY_REPEAT;
     de_repeat_inc_dec = 1;     //  Auto-repeat inc/dec still just +1, -1..

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  NOTE: ALL digits, leds and dec pts/colons are turned off at the
          //  top of the Main Loop.  We only need to turn ON what we want on.
          if ( tod_var == 'H' )
               disp_prog_step_id( cs_hour_msg, 8 );
          else disp_prog_step_id( cs_minute_msg, 8 );

          //  NOTE: Since we update the tod_xxx variable as soon as any change is made,
          //  we can actually display the current "dd-mm-yyyy" from the tod variables.
          //  We will display all components of the date now, then blink off the item we are setting.

          //  Display the hours -- in 24-hour mode or 12-hour (am/pm) mode as selected by sys2.misc_options.

          //  Special display if Mfg mode: show seconds also -- to prove clock is running...
          if ( prog_mode_active == MFG_MODE ) 
               {
               //  "SET HOUR"   12:34A :56  --  We also show seconds to prove clock is running!
               //  (NOTE: disp_tod_hh_mm routines automatically uses AM/PM mode if Mfg Mode is active)
               disp_tod_hh_mm_5dig( tod_time.hour, tod_time.min, &main_disp.digit[8] );
               put_ptr = &main_disp.digit[14];
               put_2dig( tod_time.sec, ZBLANK_NO );
               BIT_SET( main_disp.dec_pts, DIG9_COLON+DIG13_COLON );
               }
          else if ( sys2.misc_options & misc_24HR_CLOCK )  
               {
               //   "SET HOUR"  24-HR 12:34
               if ( tod_var == 'H' ) {
                    put_ptr = &main_disp.digit[6];
                    put_text( "24-HR" );
                    }
               put_ptr = &main_disp.digit[12];
               put_2dig( tod_time.hour, ZBLANK_YES );
               put_2dig( tod_time.min, ZBLANK_NO );
               BIT_SET( main_disp.dec_pts, DIG13_COLON );
               }
          else {
               //   "SET HOUR"   12:34 AM
               //  Display routine automatically converts 0..23 hr time to AM/PM format
               disp_tod_hh_mm_7dig( tod_time.hour, tod_time.min, &main_disp.digit[8] );
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               }

          //  Blink off whatever item we are currently programming
          //  (Except stop blinking if user is presently holding the UP or DOWN key to change the value)
          if ( (blink_tmr & BLINK_4HZ) && !key_is_pressed(UP_ARROW_KEY) && !key_is_pressed(DOWN_ARROW_KEY) )  
               {
               if ( tod_var == 'H' )  
                    {
                    if ( prog_mode_active == MFG_MODE ) 
                         {
                         main_disp.digit[8] = ' ';
                         main_disp.digit[9] = ' ';
                         main_disp.digit[12] = ' ';
                         }
                    else if ( sys2.misc_options & misc_24HR_CLOCK )  
                         {
                         main_disp.digit[12] = ' ';
                         main_disp.digit[13] = ' ';
                         }
                    else {
                         main_disp.digit[8] = ' ';
                         main_disp.digit[9] = ' ';
                         main_disp.digit[13] = ' ';    // Blink AM/PM in case we are in 12-hour mode
                         main_disp.digit[14] = ' ';
                         }
                    }
               else {
                    if ( prog_mode_active == MFG_MODE ) 
                         {
                         main_disp.digit[10] = ' ';
                         main_disp.digit[11] = ' ';
                         }
                    else if ( sys2.misc_options & misc_24HR_CLOCK )  
                         {
                         main_disp.digit[14] = ' ';
                         main_disp.digit[15] = ' ';
                         }
                    else {
                         main_disp.digit[10] = ' ';
                         main_disp.digit[11] = ' ';
                         }
                    }
               }
          }

     //  D a t a   E n t r y
     //  Call the data entry user-io routine
     do_inc_dec_numeric_data_entry();

     //  N e w   V a l u e ?
     //  We'll update the tod_variables each time even a single inc or dec is made by the user
     if ( de_got_new_value )
          {
          //  Update the byte value in system parameters record
          if ( tod_var == 'H' )
               tod_time.hour = de_data_entry_value;
          else {
               tod_time.min = de_data_entry_value;
               //  We zero out the seconds each time user sets a new minutes value!
               tod_time.sec = 0;   
               }
          //  Recalculate the "compressed" time value (number of twosecs since midnight)
          conv_hms_to_ctime( tod_time, &tod_ctime );     //  Time, as number of twosecs since midnight (sec div 2)

          //  Need to update the actual TimeKeeper chip (handled in Main)
          tod_need_to_upd_timekeeper_yn = YN_YES;           
          
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }

     //  U n h a n d l e d   K e y s ?
     //  If the data entry routine has return "unhandled" keys (PROG? INFO? etc.),
     //  we'll pass them on to the Prog main block below, to see if it knows what to do with them.

     //  - - -  E x i t   K e y s  - - -
     if ( new_key == LEFT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( (key_is_pressed(RIGHT_ARROW_KEY)) && (prog_mode_active != MFG_MODE) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_BACK;
          }
               
     else if ( new_key == RIGHT_ARROW_KEY )
          {
          prog_substep = THIS_STEP_DONE;
          if ( (key_is_pressed(LEFT_ARROW_KEY)) && (prog_mode_active != MFG_MODE) )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }

     else if ( new_key != 0 )
          {
          do_bad_key_sound();
          }

     new_key = 0;
     }




// ======================================================================================
//
//       T H E S E   R O U T I N E S   U S E   C A L C U L A T O R - S T Y L E
//
//       P R O G R A M M I N G ,   A N D   U P / D O W N   N A V I G A T I O N 
//
// ======================================================================================

const char number_keypad_char[11] =
             { ' ', '1', '2', '3', '4', '5', '6', '7', '8', '9', '0' };  //  (slot 0 not used)



//---------------------------------------------------------------------------------------
//  t k _ p r o g _ t o d _ d a t e _ v a l u e
//
//  This routine implements KEYPAD NUMERIC ENTRY for the date (MM-DD-YY or DD-MM-YY).
//  Digit values are filled in from left to right.  The Left-arrow and Right-arrow keys
//  cannot be used to move left and right in the entry field.
//
//        EXAMPLE:       12-25-06        <-- Original value
//        -------
//           press [0]   0 -  -         <-- entry field cleared on first key
//           press [3]   03-  -         <-- entry field cleared on first key
//           press [1]   03-1 -      
//           press [9]   03-19-
//           press [0]   03-19-0
//           press [7]   03-19-07
//
//           press [DOWN]               New value accepted as 3-19-07
//
//---------------------------------------------------------------------------------------

void tk_prog_tod_date_value( void )
     {
     static uint8_t date_entry_text[6];    //  Ascii characters entered for data -- not incl -'s
     static uint8_t date_entry_index;      //  Array index [0] to [5] where *next* character goes
     static uint8_t exit_key;

     uint8_t i;
     uint8_t temp_byte;
     year_month_date_t temp_ymd;

     //  Substep 0 = init
     //  Substep 1 = unchanged
     //  Substep 2 = entering
     //  Substep 3 = new value accepted -- hangtime display
     //  Substep 4 = reject message -- "invalid"

     //  I n i t ?  
     if ( prog_substep == 0 )
          {
          //  Reset the Id msg stuff
          prog_id_msg_step = 0;
          date_entry_index = 0;
          //  Advance past the "init" step
          prog_substep = 1;
          }
     //  Or just finished reject message and need to start over?
     else if ( (prog_substep == 4) && (prog_tmr == 0) )
          {
          date_entry_index = 0;
          //  Advance past the "init" step
          prog_substep = 1;
          }

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Specify MM-DD-YY or DD-MM-YY in the message substitution digits
          if ( sys2.misc_options & misc_DDMMYY_DATE )
               memcpy( &msg_sub_digit[0], &lcoded_ddmmyy_text8[language_code][0], 8 );
          else memcpy( &msg_sub_digit[0], &lcoded_mmddyy_text8[language_code][0], 8 );

          disp_prog_step_id( tk_set_date_xx_xx_xx_msg, 8 );

          BIT_SET( number_btn_leds, NUMERIC_KEYPAD_LEDS );

          //  Substep 1: unchanged -- show (live) tod date
          //  Substep 3: changed -- hang time before moving on
          if ( (prog_substep == 1) || (prog_substep == 3))
               {
               //  MM-DD-YY or DD-MM-YY
               put_ptr = &main_disp.digit[8];
               if ( sys2.misc_options & misc_DDMMYY_DATE )
                    put_2dig( tod_date.date, ZBLANK_NO );
               else put_2dig( tod_date.month, ZBLANK_NO );
               *put_ptr++ = '-';
               if ( sys2.misc_options & misc_DDMMYY_DATE )
                    put_2dig( tod_date.month, ZBLANK_NO );
               else put_2dig( tod_date.date, ZBLANK_NO );
               *put_ptr++ = '-';
               put_2dig( tod_date.year, ZBLANK_NO );          
               }
          //  Substep 2: new value data entry in progress
          else if ( prog_substep == 2 )
               {
               main_disp.digit[8] = date_entry_text[0];
               main_disp.digit[9] = date_entry_text[1];
               main_disp.digit[10] = '-';
               main_disp.digit[11] = date_entry_text[2];
               main_disp.digit[12] = date_entry_text[3];
               main_disp.digit[13] = '-';
               main_disp.digit[14] = date_entry_text[4];
               main_disp.digit[15] = date_entry_text[5];
               //  Blinking cursor at the next entry position
               if ( blink_tmr & BLINK_2HZ )
                    { 
                    //  blink on phase...
                    }
               else if ( date_entry_index == 1 )
                    main_disp.digit[9] = ' ';
               else if ( date_entry_index == 2 )
                    main_disp.digit[11] = ' ';
               else if ( date_entry_index == 3 )
                    main_disp.digit[12] = ' ';
               else if ( date_entry_index == 4 )
                    main_disp.digit[14] = ' ';
               else if ( date_entry_index == 5 )
                    main_disp.digit[15] = ' ';

               //  If date_entry_index = 0 on substep 2, we have already entered
               //  all six digits -- light up the "checkmark" leds
               if ( date_entry_index == 0 )
                    BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED + RIGHT_CHECKMARK_LED );

               }               
          //  Else must be substep 4: reject display ("invalid")
          else {    
               put_ptr = &main_disp.digit[8];
               put_text( "INVALID" );
               }               
          }

     //  K E Y   H A N D L E R 
     //  Now see what new key (if any) was pressed.
     if ( new_key == 0 )
          {
          //  No key pressed...
          }

     else if ( (new_key >= NUMBER_1_KEY) && (new_key <= NUMBER_10_KEY) )
          {
          //  If this is first entry character, clear out the entry field
          //  For the DATE entry, we start at left and fill in to the right!
          if ( (prog_substep == 1) || (date_entry_index == 0) )
               {
               if ( sys2.misc_options & misc_DDMMYY_DATE ) 
                    memcpy( &date_entry_text, &lcoded_ddmmyy_text8[language_code], 8 );
               else memcpy( &date_entry_text, &lcoded_mmddyy_text8[language_code], 8 );

               date_entry_text[0] = number_keypad_char[new_key];
               date_entry_text[1] = '_';
               if ( sys2.misc_options & misc_DDMMYY_DATE ) 
                    {
                    date_entry_text[2] = lcoded_ddmmyy_text8[language_code][3];
                    date_entry_text[3] = lcoded_ddmmyy_text8[language_code][4];
                    }
               else {
                    date_entry_text[2] = lcoded_mmddyy_text8[language_code][3];
                    date_entry_text[3] = lcoded_mmddyy_text8[language_code][4];
                    }
               date_entry_text[4] = lcoded_mmddyy_text8[language_code][6];
               date_entry_text[5] = lcoded_mmddyy_text8[language_code][7];

               date_entry_index = 1;
               prog_substep = 2;
               }
          //  Else already entering... Save the next character.
          else if ( prog_substep == 2 )
               {          
               date_entry_text[date_entry_index] = number_keypad_char[new_key];
               if ( date_entry_index < 5 )
                    {
                    date_entry_index++;
                    if ( date_entry_index & 0x01 )
                         date_entry_text[date_entry_index] = '_';
                    }
               else date_entry_index = 0;
               }
          //  (Else if substep 3/hangtime or substep 4/reject -- ignore these buttons)
               
          new_key = 0;
          }

     //  One of the Exit Keys?
     else if ( (new_key == UP_ARROW_KEY) || (new_key == DOWN_ARROW_KEY)
                 || (new_key == RIGHT_CHECKMARK_KEY)  || (new_key == RIGHT_X_KEY) )
          {
          if ( prog_substep == 1 )
               {
               //  Unchanged -- move on immediately...               
               prog_substep = THIS_STEP_DONE;
               //  Where we go depends on what key was pressed
               if ( new_key == UP_ARROW_KEY )
                    prog_travel_code = STEP_BACK;
               else if ( new_key == RIGHT_X_KEY )
                    prog_travel_code = EXIT_THIS_MODE;
               else prog_travel_code = STEP_FWD;       // Down or Checkmark
               }

          else if ( prog_substep == 2 )      //  "entering" step
               {
               //  Get the new date entered by the user
               //  Text entry string has 6 digits: mmddyy or ddmmyy
               temp_ymd.month = 0;
               temp_ymd.date = 0;
               temp_ymd.year = 0;

               //  We probably should only allow a blank in very first position.
               //  For simplicity, however, we'll just replace ALL blanks with 0's.
               //  NOTE: We *COULD* replace blank pairs with "01"?
               for ( i = 0; i <= 5; i++ )
                    {
                    if ( (date_entry_text[i] < '0') || (date_entry_text[i] > '9') )
                         date_entry_text[i] = '0';
                    }

               //  Now convert text values to numeric
               temp_byte = 10*(date_entry_text[0]-'0')
                             + date_entry_text[1]-'0';

               if ( sys2.misc_options & misc_DDMMYY_DATE )
                    temp_ymd.date = temp_byte;
               else temp_ymd.month = temp_byte;

               temp_byte = 10*(date_entry_text[2]-'0')
                             + date_entry_text[3]-'0';

               if ( sys2.misc_options & misc_DDMMYY_DATE )
                    temp_ymd.month = temp_byte;
               else temp_ymd.date = temp_byte;

               temp_ymd.year = 10*(date_entry_text[4]-'0')
                                 + date_entry_text[5]-'0';

               //  Validation of user-entered date:
               if ( (temp_ymd.month < 1) || (temp_ymd.month > 12)
                         || (temp_ymd.date < 1) 
                         || (temp_ymd.date > days_in_month(temp_ymd.month,temp_ymd.year))
                         || (temp_ymd.year < 7) )      // Coding this in 2007...
                    {
                    //  REJECT: Brief "Invalid" display, then reset to let user try again
                    do_bad_key_sound();
                    prog_substep = 4;
                    prog_tmr = 24;
                    }
               else {
                    //  ACCEPT: Update the real Time-of-Day values
                    start_song( data_entry_accept_song );

                    tod_date = temp_ymd;
                    conv_ymd_to_cdate( tod_date, &tod_cdate );
                    tod_day_of_the_week = cdate_day_of_the_week( tod_cdate );
          
                    //  Need to update the actual TimeKeeper chip (handled in Main)
                    tod_need_to_upd_timekeeper_yn = YN_YES;           
          
                    //  Remember what key terminated the entry
                    exit_key = new_key;
          
                    //  Brief hangtime before we move on          
                    prog_substep = 3;
                    prog_tmr = 4;
                    }
               }
          new_key = 0;
          }
          
     else {
          do_bad_key_sound();
          new_key = 0;
          }

     //  A l l   D o n e ?  (after new entry "hangtime")
     if ( (prog_substep == 3) && (prog_tmr == 0) )
          {
          prog_substep = THIS_STEP_DONE;
          //  Where we go depends on what key we used to terminate entry          
          if ( exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( exit_key == RIGHT_X_KEY )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;  //  Down or Checkmark
          }

     }


//---------------------------------------------------------------------------------------
//  t k _ p r o g _ t o d _ 2 4 h r _ t i m e _ v a l u e
//
//  This routine implements KEYPAD NUMERIC ENTRY for programming the time of day.
//  All new keys are entered into the right-most display position, and all other keys
//  are shifted left.
//
//---------------------------------------------------------------------------------------

void tk_prog_tod_24hr_time_value( void )
     {
	  uint16_t temp_word;

	  //  I n i t ?
     if (prog_substep == 0)
          {
          reset_all_msg_disp();
          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = tod_ctime / 30;    //  ctime = 30 ticks/minute

          //  Advance past the "init" step
          prog_substep = 1;
          }

     //  D a t a   E n t r y 
     //  This item is programmed internally as minutes since midnight, 
     //  but is displayed to the user as HH:MM or as HH:MM A/P
     de_low_limit = 0;
     de_high_limit = 24*60 - 1;        //  Minutes in a day, minus 1 = 23:59
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Set the Time-of-Day
          disp_prog_step_id( tk_set_time_msg, 8 );

          //  2 4 - H r  C l o c k   M o d e
          //  This is easy -- just handle like any other time value.
          if ( de_data_entry_step <= de_UNCHANGED )
               {
               //  Convert live "ctime" value to pure minutes
               temp_word = tod_ctime / 30;    //  ctime = 30 ticks/minute
               //  Display as HH:MM
               disp_time_xx_xx( temp_word, &main_disp.digit[8] );
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               }
          //  Want colon ON in the "entering" display (calculator entry) 
          else if ( de_data_entry_step != de_REJECTING )
               {
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               }
          }


     //  N e w   V a l u e ? 
     if ( de_got_new_value )
          {
          //  Copy the data entry value into the prog_prod intvl time
          tod_ctime = de_data_entry_value*30;    // ctime = 30 ticks/minute 

          //  Update the tod_time.hour, .min, .sec value
          conv_ctime_to_hms( tod_ctime, &tod_time ); 

          //  Need to update the actual TimeKeeper chip (handled in Main)
          tod_need_to_upd_timekeeper_yn = YN_YES;           

          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          }
     
     //  E x i t ?
     //  When data entry routine hits "Exit" state, its time to move on...
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }     

     }


//---------------------------------------------------------------------------------------
//  t k _ p r o g _ t o d _ a m _ p m _ t i m e _ v a l u e
//
//  This routine implements KEYPAD NUMERIC ENTRY for programming the time of day.
//  All new keys are entered into the right-most display position, and all other keys
//  are shifted left.
//
//---------------------------------------------------------------------------------------

//  This version operates the way McDonald's described in their specification,
//  but it is a little cumbersome, as you have to first enter the HH:MM numbers,
//  then press the Down Arrow (or Checkmark?) and then you go to a step where
//  you can use Left/Right Arrows to toggle the AM/PM status.  When simply stepping
//  through the settings, each Time-of-day item occupies two steps.
//
//  With my version, below, you simply toggle AM/PM on the same step where you
//  can enter a new HH:MM value.  A Time-of-day item only occupies one step.

void tk_prog_tod_am_pm_time_value( void )
     {
     static uint16_t minutes;     //  Minutes since midnight.  New value can be entered by user.
     static uint8_t am_pm;       //  Only used if 12-Hr clock.  Ignore for 24-Hr clock.
     static uint8_t need_to_update_tod;    // True when we need to update time-of-day variables
     
     //  I n i t ? 
     if ( prog_substep == 0 )
          {
          reset_all_msg_disp();

          //  Even in AM/PM clock mode, we work with a 24-hr clock "minutes" value     
          minutes = tod_ctime / 30;     //  ctime = 30 ticks/minute
          if ( minutes >= 12*60 )
               am_pm = 'P';             //  does this correspond to AM or PM
          else am_pm = 'A';

          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = minutes; 

          need_to_update_tod = FALSE;

          //  Advance past the "init" step.  If it looks like we got here by
          //  backing up from a later programming step, we'll start out on
          //  the AM/PM part.
          if ( prog_travel_code == STEP_BACK )
               prog_substep = 2;
          else prog_substep = 1;
          }
     
     //  Substep 1 - programming time value
     //  Substep 2 - programming AM/PM value
     
     //  Strategy: The time-of-day is always programmed as a pure minutes value from 
     //  0 to 1439, which represents 0:00 to 23:59 on a 24-hour clock. However, the
     //  value is always displayed as an AM/PM value, where the time ranges from 1:00
     //  to 12:59.  When the user enters a new value from 1:00 to 12:59, the current
     //  AM/PM status is used to interpret the new entry as a 24-hour clock value.
     //  If the user enters a value from 0:00 to 0:59, or a value 13:00 or higher,
     //  then the value entered by the user is itself interpretted as a proper
     //  24-hour clock value.  In this case, the "minutes" variable is updated directly,
     //  and then the AM/PM status is updated to correspond to the new value.  However,
     //  the display will show the equivalent AM/PM value to the user.
      
     //  Legend display in left side
     if ( need_disp_update )
          {
          //  Set the Time-of-Day
          disp_prog_step_id( tk_set_time_msg, 8 );
          }

     // - - - - -  P r o g r a m   H H : M M  - - - - -
     if ( prog_substep == 1 )
          {
          //  D a t a   E n t r y 
          //  This item is programmed internally as minutes since midnight, 
          //  but is displayed to the user as HH:MM AM or PM
          de_low_limit = 0;
          de_high_limit = 24*60 - 1;        //  Minutes in a day, minus 1 = 23:59
          de_default_value = 0;
          de_disp_ptr = &main_disp.digit[8];
          de_disp_width = 4;
          do_numeric_data_entry( de_TIME_VALUE );

          //  N e w   H H : M M   V a l u e   f r o m   D a t a   E n t r y ?
          //  Did user enter a new HH:MM value?
          if ( de_got_new_value )
               {
               minutes = de_data_entry_value;
               //  Did user enter a value from 1:00 to 12:59?
               //  If so, we must interpret with associated AM/PM
               if ( (minutes >= (1*60 + 0)) && (minutes <= (12*60 + 59)) )
                    {
                    //  Convert AM/PM value to 24 Hr Clock value
                    //   12:00A to 12:59A ==> 00:00 to 00:59
                    //    1:00A to 11:59A ==> 01:00 to 11:59
                    //   12:00P to 12:59P ==> 12:00 to 12:59
                    //    1:00P to 11:59P ==> 13:00 to 23:59
                    //  First step: if "12:xx" ==> "0:xx"
                    //  Second step: if PM, add 12 hours
                    if ( minutes >= 12*60 )
                         minutes -= 12*60;
                    if ( am_pm == 'P' )
                         minutes += 12*60;
                    //  We now have a new value "minutes" in 24-hour mode                         
                    }
               else {
                    //  User entered a value in 24-hour mode.  We'll keep this
                    //  value, and update the am_pm status to match.
                    if ( minutes < 12*60 )
                         am_pm = 'A';
                    else am_pm = 'P';
                    }                    

               //  Actual time-of-day update is handled below
               need_to_update_tod = TRUE;
               de_got_new_value = FALSE;
               }

          //  D i s p l a y s
          if ( need_disp_update )
               {
               //  User just entered a bad value?
               if ( de_data_entry_step == de_REJECTING ) 
                    {
                    //  Let the data entry routine display the "reject" message
                    }
               //  Else if user is entering a new value, we need to supply Colon and 
               //  supply AM/PM.  Data entry routine displays digits entered by user.
               else if ( de_data_entry_step == de_ENTERING ) 
                    {
                    //  Data entry routine displays the numbers entered...
                    BIT_SET( main_disp.dec_pts, DIG9_COLON );
                    main_disp.digit[13] = am_pm;
                    main_disp.digit[14] = 'M';
                    }
               //  If haven't started entering a value, or just finished entering, we need
               //  to override display and show 24-hr "minutes" value as AM/PM format.
               else {
                    //  If user hasn't entered anything yet, keep "minutes" updated
                    //  to the real time clock
                    if ( de_data_entry_step <= de_UNCHANGED ) 
                         {
                         minutes = tod_ctime / 30;    //  ctime = 30 ticks/minute
                         de_orig_data_value = minutes; 
                         }
                    //  (Else if user just entered new value, "minutes" was updated above)

                    //  Update the AM/PM status to match "minutes"
                    if ( minutes >= 12*60 )
                         am_pm = 'P';   
                    else am_pm = 'A';

                    //  This routine automatically converts 24-hr value to AM/PM display
                    disp_tod_hh_mm_7dig( minutes/60, minutes%60, &main_disp.digit[8] );

                    //  If ACCEPTED or EXITING, keep the time (and colon) on steady.
                    //  If UNCHANGED, blink the time digits -- BUT LEAVE AM/PM ON STEADY!
                    //  (Only the time digits can be programmed right now.)
                    if ( (de_data_entry_step > de_ENTERING) || (blink_tmr & BLINK_2HZ) )
                         {    //  Leave time digits, add the colon
                         BIT_SET( main_disp.dec_pts, DIG9_COLON );
                         }
                    else {    //  Blink the time digits off...
                         put_ptr = &main_disp.digit[8];
                         put_text( "    " );
                         }
                    }
               }

          //  Back up to previous step?  Or on to AM/PM?  Or Exit current prog mode?
          if ( de_data_entry_step == de_EXIT )
               {
               if ( de_exit_key == UP_ARROW_KEY )
                    {
                    prog_substep = THIS_STEP_DONE;
                    prog_travel_code = STEP_BACK;
                    }
               else if ( de_exit_key == RIGHT_X_KEY )
                    {
                    prog_substep = THIS_STEP_DONE;
                    prog_travel_code = EXIT_THIS_MODE;
                    }
               else {
                    //  Advance to "edit AM/PM" step
                    prog_substep = 2;
                    }
               }     

          new_key = 0;        //  No keys passed back by this routine
          }

     // - - - - -  P r o g r a m   A M / P M  - - - - -
     else if ( prog_substep == 2 )
          {
          //  D i s p l a y s
          //  We always display "live" time here.  User can toggle AM <-> PM.
          if ( need_disp_update )
               {
               minutes = tod_ctime / 30;    //  ctime = 30 ticks/minute
               //  This routine automatically converts 24-hr value to AM/PM display
               disp_tod_hh_mm_7dig( minutes/60, minutes%60, &main_disp.digit[8] );
               BIT_SET( main_disp.dec_pts, DIG9_COLON );

               if ( blink_tmr & BLINK_2HZ )
                    {
                    BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
                    }
               else {    //  Blink Off phase: blink the AM/PM characters off
                    main_disp.digit[13] = ' ';
                    main_disp.digit[14] = ' ';
                    }
               }

          //  K e y   H a n d l e r
          //  User can use Left/Right keys to toggle AM <--> PM
          //  Note: we don't even bother with am-pm here, just toggle 24 hr values
          //  (0:00..11:59) to range (12:00..23:59), and visa-versa.
          //  The display routine will show as an AM/PM value.
          if ( new_key == 0 )
               {
               //  No new keys pressed
               }
          else if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )
               {
               if ( minutes < 12*60 )
                    {    
                    //  First half of the day toggles to second half
                    minutes += 12*60;
                    }
               else {
                    //  Else second half of the day toggles to first half
                    minutes -= 12*60;
                    }               
               //  Actual time-of-day update is handled below
               start_song( data_entry_accept_song );

               need_to_update_tod = TRUE;
               }
          
          //  Note: None of these "exit keys" need hang time because we use
          //  left and right arrow keys to change AM/PM, and the change is immediate.
          else if ( new_key == UP_ARROW_KEY )
               {
               //  Return to "edit HH:MM" step (data entry)
               de_data_entry_step = de_INIT;
               de_orig_data_value = tod_ctime / 30;    //  ctime = 30 ticks/minute
               prog_substep = 1;
               }
          else if ( new_key == RIGHT_X_KEY )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = EXIT_THIS_MODE;
               }
          else if ( (new_key == DOWN_ARROW_KEY) || (new_key == RIGHT_CHECKMARK_KEY) )
               {
               prog_substep = THIS_STEP_DONE;
               prog_travel_code = STEP_FWD;
               }     
          //  No keys passed back by this routine...
          new_key = 0;
          }

     else {    //  invalid?
          prog_substep = 0;
          }
     

     //  N e w   T O D   T i m e   V a l u e   to   S a v e ?
     //  User entered a new HH:MM, or toggled the AM/PM status
     if ( need_to_update_tod )
          {
          //  Update the time-of-day variables from the "minutes" variable
          tod_ctime = minutes*30;    //  ctime = 30 ticks/minute

          //  Update the tod_time.hour, .min, .sec value
          conv_ctime_to_hms( tod_ctime, &tod_time ); 

          //  Need to update the actual TimeKeeper chip (handled in Main)
          tod_need_to_upd_timekeeper_yn = YN_YES;           

          //  Reset the data entry flag -- we got the new value...
          need_to_update_tod = FALSE;
          }

     }



/* *********************************************************************************************

Already commented out in HC11 LOV files. cjv.

//---------------------------------------------------------------------------------------
//  t k _ p r o g _ t o d _ a m _ p m _ t i m e _ v a l u e
//
//  This routine implements KEYPAD NUMERIC ENTRY for programming the time of day.
//  All new keys are entered into the right-most display position, and all other keys
//  are shifted left.
//
//---------------------------------------------------------------------------------------

//  This version lets you toggle the AM/PM using left-right arrow keys on the same
//  step where you manually key in the new HH:MM value.  This is a little nicer than
//  the version above, where you must enter the time first, then step ahead to the
//  next phase, where you can toggle the AM/PM using the left-right arrow keys.
//  But, the McDonald's spec calls for operation as implemented above.

void tk_prog_tod_am_pm_time_value( void )
     {
     static uint16_t minutes;     //  Minutes since midnight.  New value can be entered by user.
     static uint8_t am_pm;       //  Only used if 12-Hr clock.  Ignore for 24-Hr clock.
     static uint8_t need_to_update_tod;    // True when we need to update time-of-day variables
     
     //  I n i t ? 
     if ( prog_substep == 0 )
          {
          reset_all_msg_disp();

          //  Even in AM/PM clock mode, we work with a 24-hr clock "minutes" value     
          minutes = tod_ctime / 30;     //  ctime = 30 ticks/minute
          if ( minutes >= 12*60 )
               am_pm = 'P';             //  does this correspond to AM or PM
          else am_pm = 'A';

          //  Set up for data entry / initialize
          de_data_entry_step = de_INIT;
          de_orig_data_value = minutes; 

          need_to_update_tod = FALSE;

          //  Advance past the "init" step
          prog_substep = 1;
          }
     
     //  Strategy: The time-of-day is always programmed as a pure minutes value from 
     //  0 to 1439, which represents 0:00 to 23:59 on a 24-hour clock. However, the
     //  value is always displayed as an AM/PM value, where the time ranges from 1:00
     //  to 12:59.  When the user enters a new value from 1:00 to 12:59, the current
     //  AM/PM status is used to interpret the new entry as a 24-hour clock value.
     //  If the user enters a value from 0:00 to 0:59, or a value 13:00 or higher,
     //  then the value entered by the user is itself interpretted as a proper
     //  24-hour clock value.  In this case, the "minutes" variable is updated directly,
     //  and then the AM/PM status is updated to correspond to the new value.  However,
     //  the display will show the equivalent AM/PM value to the user.
      
     //  Legend display in left side
     if ( need_disp_update )
          {
          //  Set the Time-of-Day
          disp_msg( tk_set_time_msg, &main_disp.digit[0], 8 );
          }

     //  D a t a   E n t r y 
     //  This item is programmed internally as minutes since midnight, 
     //  but is displayed to the user as HH:MM AM or PM
     de_low_limit = 0;
     de_high_limit = 24*60 - 1;        //  Minutes in a day, minus 1 = 23:59
     de_default_value = 0;
     de_disp_ptr = &main_disp.digit[8];
     de_disp_width = 4;
     do_numeric_data_entry( de_TIME_VALUE );

     //  D i s p l a y s
     if ( need_disp_update )
          {
          //  Blink the Left Arrow/Right Arrow LEDs initially, as a clue that
          //  the Left/Right buttons are used to toggle am/pm
          if ( de_data_entry_step == de_UNCHANGED )
               {
               if ( blink_tmr & BLINK_2HZ )
                    BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );
               }
          else BIT_SET( misc_leds, LEFT_ARROW_LED+RIGHT_ARROW_LED );

          //  If user is entering a new value, we need to supply Colon, 
          //  and we need to supply AM/PM.  Data entry routine displays
          //  the digits entered by the user.
          if ( de_data_entry_step == de_ENTERING )
               {
               //  Data entry routine displays the numbers entered...
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               main_disp.digit[13] = am_pm;
               main_disp.digit[14] = 'M';
               }
          //  Else if not currently entering a value, we override the data entry
          //  display and show the current, "live" clock time, in AM/PM format.
          else if ( de_data_entry_step != de_REJECTING ) 
               {
               minutes = tod_ctime / 30;    //  ctime = 30 ticks/minute
               if ( minutes >= 12*60 )
                    am_pm = 'P';   //  Grab a copy of the real-time AM/PM status
               else am_pm = 'A';
               //  This routine automatically converts 24-hr value to AM/PM display
               disp_tod_hh_mm_7dig( minutes/60, minutes%60, &main_disp.digit[8] );
               BIT_SET( main_disp.dec_pts, DIG9_COLON );
               }
          }

     //  K e y   H a n d l e r
     //  User can use Left/Right keys to toggle AM <--> PM
     //  Note: we don't even bother with am-pm here, just toggle 24 hr values
     //  (0:00..11:59) to range (12:00..23:59), and visa-versa.
     //  The display routine will show as an AM/PM value.
     if ( new_key == 0 )
          {
          //  No new keys pressed
          }
     else if ( (new_key == LEFT_ARROW_KEY) || (new_key == RIGHT_ARROW_KEY) )
          {
          if ( minutes < 12*60 )
               {    
               //  First half of the day toggles to second half
               minutes += 12*60;
               am_pm = 'P';
               }
          else {
               //  Else second half of the day toggles to first half
               minutes -= 12*60;
               am_pm = 'A';
               }               
          //  Actual time-of-day update is handled below
          need_to_update_tod = TRUE;
          new_key = 0;
          }
     else {
          do_bad_key_sound();
          new_key = 0;
          }

     //  N e w   H H : M M   V a l u e   f r o m   D a t a   E n t r y ?
     //  Did user enter a new HH:MM value?
     if ( de_got_new_value )
          {
          minutes = de_data_entry_value;
          //  Did user enter a value from 1:00 to 12:59?
          //  If so, we must interpret with associated AM/PM
          if ( (minutes >= (1*60 + 0)) && (minutes <= (12*60 + 59)) )
               {
               //  Convert AM/PM value to 24 Hr Clock value
               //   12:00A to 12:59A ==> 00:00 to 00:59
               //    1:00A to 11:59A ==> 01:00 to 11:59
               //   12:00P to 12:59P ==> 12:00 to 12:59
               //    1:00P to 11:59P ==> 13:00 to 23:59
               //  First step: if "12:xx" ==> "0:xx"
               //  Second step: if PM, add 12 hours
               if ( minutes >= 12*60 )
                    minutes -= 12*60;
               if ( am_pm == 'P' )
                    minutes += 12*60;
               //  We now have a new value "minutes" in 24-hour mode                         
               }
          else {
               //  User entered a value in 24-hour mode.  We'll keep this
               //  value, and update the am_pm status to match.
               if ( minutes < 12*60 )
                    am_pm = 'A';
               else am_pm = 'P';
               }                    

          //  Actual time-of-day update is handled below
          need_to_update_tod = TRUE;
          de_got_new_value = FALSE;
          }

     //  N e w   T O D   T i m e   V a l u e   to   S a v e ?
     //  User entered a new HH:MM, or toggled the AM/PM status
     if ( need_to_update_tod )
          {
          //  Update the time-of-day variables from the "minutes" variable
          tod_ctime = minutes*30;    //  ctime = 30 ticks/minute

          //  Update the tod_time.hour, .min, .sec value
          conv_ctime_to_hms( tod_ctime, &tod_time ); 

          //  Need to update the actual TimeKeeper chip (handled in Main)
          tod_need_to_upd_timekeeper_yn = YN_YES;           

          //  Reset the data entry flag -- we got the new value...
          need_to_update_tod = FALSE;
          }
     
     //  E x i t ?
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;
          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }


     }

**************************************************************************************** */



//---------------------------------------------------------------------------------------
//  t k _ p r o g _ s y s _ a u t o _ d s t _ a d j 
//
//  Lets the user select a new setting for Automatic Daylight Savings Adjustment.
//---------------------------------------------------------------------------------------

void tk_prog_sys_auto_dst_adj( void )
     {
	  uint16_t 			  temp_word;
  	  year_month_date_t temp_ymd;

	  //  I n i t ?
     if ( prog_substep == 0 )   
          {
          prog_id_msg_step = 0;              // Reset the Id msg stuff.
          de_data_entry_step = de_INIT;         // Set up for data entry / initialize.
          de_orig_data_value = sys2.auto_dst_adj;
          if ( de_data_entry_value > DST_MAX_VALUE )
               de_data_entry_value = DST_MAX_VALUE;
          prog_substep++;                    // Advance past the "init" step.
          }


     //  Set up the data entry limits and definitions.  For safety & reliability,
     //  do this each call here, rather than doing it just once in "init" step.
     de_low_limit = 0;
     de_high_limit = DST_MAX_VALUE;
     
     de_data_entry_option = DEO_ROLLOVER_OK; // >>> ???
     de_default_value = default_auto_dst_adj;     // UP & DOWN simult will reset to default

     //  D a t a   E n t r y
     //  Call the data entry user-io routine
     do_option_select_data_entry();

     //  N e w   V a l u e ?
     //  We'll update the tod_variables each time even a single inc or dec is made by the user
     if ( de_got_new_value )
          {
          sys2.auto_dst_adj = de_data_entry_value;
          finish_sys2_edit_and_save( 48 );          
          //  Reset the data entry flag -- we got the new value...
          de_got_new_value = FALSE;
          //  This forces timekeeper routine above to recalculate dst_begin, end dates
          last_dst_check_sec = 99;
          }

     //  U n h a n d l e d   K e y s ?
     //  If the data entry routine has return "unhandled" keys (PROG? INFO? etc.),
     //  we'll pass them on to the Prog main block below, to see if it knows what to do with them.
     if ( (new_key == NUMBER_1_KEY) || (new_key == NUMBER_2_KEY) )
          {
          //  Keys 1 and 2 allowed for push-and-hold to view DST start & end dates.
          //  Consume these keys here to avoid bad_key_sound.
          new_key = 0;
          }

     //  A l l   D o n e ?
     //  Back up to previous step?  Move ahead to next step?  Exit?
     if ( de_data_entry_step == de_EXIT )
          {
          prog_substep = THIS_STEP_DONE;

          if ( de_exit_key == UP_ARROW_KEY )
               prog_travel_code = STEP_BACK;
          else if ( de_exit_key == RIGHT_X_KEY )
               prog_travel_code = EXIT_THIS_MODE;
          else prog_travel_code = STEP_FWD;
          }     

     //  D i s p l a y s
     if ( need_disp_update ) 
          {
          BIT_SET( number_btn_leds, N1_BTN_LED+N2_BTN_LED );
          if ( key_is_pressed(NUMBER_1_KEY) || key_is_pressed(NUMBER_2_KEY) )
               {
               put_ptr = &main_disp.digit[1];

      			// While in Clock Set mode, dst start/end updated continuously.
      			// For southern hemisphere, #1 button shows "ends" and #2 button shows "begins", so time
      			// changes given in chronological order.  i.e. Australia -- 2019: ENDS APR-05   BEGINS OCT-04
      			if ( (key_is_pressed(NUMBER_1_KEY) && (dst_start_day < dst_end_day))
      				|| (key_is_pressed(NUMBER_2_KEY) && (dst_start_day > dst_end_day)) )
      			{
      				put_text("BEGINS");
      				temp_word = dst_start_day;
      			}
      			else
      			{
      				put_text("ENDS");
      				temp_word = dst_end_day;
      			}


               //  If we have a pending, unsaved change to DST, can't display dates.
               put_ptr = &main_disp.digit[9];
               if ( (sys2.auto_dst_adj == DST_OFF)
                         || (de_data_entry_value != sys2.auto_dst_adj) )
                    {
                    put_text( "XXX-XX" );
                    }
               else {
                    temp_word += days_before_year[tod_date.year];
                    conv_cdate_to_ymd( temp_word, &temp_ymd );
                    put_text( tod_month_text3[temp_ymd.month] );
                    *put_ptr++ = '-';
                    put_2dig( temp_ymd.date, ZBLANK_NO );
                    }
               }
          else {
               //  NOTE: ALL digits, leds and dec pts/colons are turned off at the
               //  top of the Main Loop.  We only need to turn ON what we want on.
               disp_prog_step_id( cs_auto_dst_adj_msg, 8 );

               // DST settings are normally 9 chars wide.  To fit into 8 chars, had to remove
               // the decimal point after the number: 1.USA/CAN --> 1USA/CAN.
               // We need to display the decimal point here using display dec pt.
               put_ptr = &main_disp.digit[8];
               put_text( getAutoDstText(de_data_entry_value) );
               main_disp.dec_pts |= DIG8_DEC_PT;
               }
          }


     }


//-----------------------------------------------------------------------------------------------------------
//  t k _ p r o g _ s y s _ b e g i n _ n e w _ d a y _ c t i m e
//
//  This routine lets the user program a new setting for the "begin new day" time value.
//-----------------------------------------------------------------------------------------------------------

void tk_prog_sys_begin_new_day_ctime( void )
{
	static uint16_t minutes;     //  Minutes since midnight.  New value can be entered by user.
   static uint8_t am_pm;       //  Only used if 12-Hr clock.  Ignore for 24-Hr clock.

	//  NOTE: Time is stored as a "twosec" value -- ie 30 ticks per second.  We'll let user program
	//  values from 12:00AM to 8:00AM.

	//  I n i t ?
	if ( prog_substep == 0 )   
	{
		prog_id_msg_step = 0;              // Reset the Id msg stuff.
		de_data_entry_step = de_INIT;         // Set up for data entry / initialize.
		
		//  Even in AM/PM clock mode, we work with a 24-hr clock "minutes" value     
		minutes = sys2.begin_new_day_ctime / 30;     //  ctime = 30 ticks/minute
		if ( minutes >= 12*60 )
			am_pm = 'P';             //  does this correspond to AM or PM
		else am_pm = 'A';
		
		// If in AM/PM mode and on first hour adjust so display shows 12:xx instead of 0:xx.
		if (((sys2.misc_options & misc_24HR_CLOCK) == 0) && (minutes < 60)) 
			de_orig_data_value = minutes + 12*60;
		else de_orig_data_value = minutes; 		

		prog_substep++;                    // Advance past the "init" step.
	}

	if (prog_substep == 1)
	{	
		//  D a t a   E n t r y
		de_low_limit = 0;
		de_high_limit = 12*60 + 59;	// 12:59.  Must accept full range; so, that 12-12:59 am can be entered.
		de_default_value = 0;
		de_disp_ptr = &main_disp.digit[8];
		de_disp_width = 4;	
		do_numeric_data_entry( de_TIME_VALUE );
		
		//  N e w   V a l u e ?
		// Special handling:  Code will accept a value of 12:00AM-12:59AM and the following code will convert
		// that value to 0-0:59.  So do_numeric routine accepts values from 0:00 to 12:59.  Since valid values
		// are from 0:00-8:00 AM, that range checking must be done here as well.
		
		if ( de_got_new_value )
		{
			if ((sys2.misc_options & misc_24HR_CLOCK) == 0) // AM/PM mode?
			{	
				// Convert times in the 12 oclock hour to 0:00 - 0:59.
				if ((de_data_entry_value >= 12*60) && (de_data_entry_value <= (12*60 + 59)))
				{
					de_data_entry_value -= 12*60;	
				}		
			}	
			
			// Valid values are 0:00 - 8:00 AM.
			if (de_data_entry_value > 8*60)
			{
				// Go to "too high" step.
				prog_substep = 2;
				prog_tmr = 24;
				do_bad_key_sound();
			}	
			else
			{
				sys2.begin_new_day_ctime = de_data_entry_value * 30;
				finish_sys2_edit_and_save( 48 );          	
			}	
		
			//  Reset the data entry flag -- we got or rejected the new value...
			de_got_new_value = FALSE;
		}		
		
		//  D i s p l a y s
		if ( need_disp_update ) 
		{
			//  NOTE: ALL digits, leds and dec pts/colons are turned off at the
			//  top of the Main Loop.  We only need to turn ON what we want on.
			disp_prog_step_id( cs_begin_new_day_twosec_msg, 8 );
			
			// If data entry routine rejects the entered value than it will take over the display with a message.
			// Otherwise, if value is ok then display colon and AM indicator.
			if (de_data_entry_step != de_REJECTING)
			{	
				BIT_SET( main_disp.dec_pts, DIG9_COLON );
			
				if ( (sys2.misc_options & misc_24HR_CLOCK) == FALSE ) // AM/PM mode?
				{
					// Show am/pm indicator.
					main_disp.digit[13] = am_pm;
					main_disp.digit[14] = 'M';
				}
			}
		}
			
		// KEY HANDLER:
		if ( de_data_entry_step == de_EXIT )
		{
			if ( de_exit_key == UP_ARROW_KEY )
			{
				prog_substep = THIS_STEP_DONE;
				prog_travel_code = STEP_BACK;
			}
			else if ( de_exit_key == RIGHT_X_KEY )
			{
				prog_substep = THIS_STEP_DONE;
				prog_travel_code = EXIT_THIS_MODE;
			}
			else // DOWN_ARROW_KEY
			{
				prog_substep = THIS_STEP_DONE;
				prog_travel_code = STEP_FWD;
			}
		}	
		new_key = 0;
	}
	else // prog_substep = 2.
	{
		if ( need_disp_update )
		{
			//  NOTE: ALL digits, leds and dec pts/colons are turned off at the
			//  top of the Main Loop.  We only need to turn ON what we want on.
			disp_prog_step_id( cs_begin_new_day_twosec_msg, 8 );

			// Display "TOO HIGH" and then exit.	
			put_ptr = &main_disp.digit[8];
			put_text( lcoded_too_high_text8[language_code] );
		}
		if (prog_tmr == 0) prog_substep = 0;
	}
}



//---------------------------------------------------------------------------------------
//  t k _ d o _ c l o c k _ s e t _ m o d e _ u s e r _ i o
//
//  This routine allows the user to set the date and time.
//---------------------------------------------------------------------------------------

void tkDoClockSetModeUserIo( void )

     {
     //  I n i t ? 
     if (prog_step == 0) 
          {
          //  Move on to the first step (introduction)
          prog_step = 1;
          prog_substep = 0;
          }


     //  A u t o - E x i t ?
     //  We will automatically exit from Clock Set mode if no key activity is observed for N seconds
     //  (typ. 2 minutes).  We'll give a few warning beeps as the timeout limit nears.  If we haven't had
     //  any keys for N seconds, this routine will call for exit by setting prog_step = EXIT_PROG_MODE.
     check_prog_auto_exit();


     //  H e a t   L E D
     if ( need_disp_update )
          upd_outps_leds();

     //  N a v i g a t i o n   L E D ' s
     if ( need_disp_update && (prog_step > 1) )
          {
          BIT_SET( misc_leds, UP_ARROW_LED+DOWN_ARROW_LED+PROG_EXIT_LED );
          }


     // ----------  N o r m a l   D l   P r o g   D i s p l a y ----------
     //  First of all, set the "logical step id number" for user display.
     //  For example, the first real parameter step below is on prog_step == 2,
     //  but the user needs to see this as "ST-1", so we'll set prog_id_num = 1.
     //  (Note: prog_id_num is used by the "disp_prog_step_id()" routine...)
     prog_id_num = prog_step - 1;       //  prog step 2  ==>  id num 1, etc.

     //  Now call the user-io handler for the current step...
     switch ( prog_step )
          {

          // ------ I N T R O D U C T I O N ------
          case 1:
               do_prog_mode_intro( cs_set_date_and_time_intro_msg );
               break;
#define CS 1

          //  Steps 2..N+1 are the actual set date and time items CS-1 to CS-N

          //  Program the DATE first, then the TIME.  Programming the date can affect the time value
          //  due to automatic Daylight Savings Time adjustments.  If we do time first, then date,
          //  we could end up changing the time the user just set without him even noticing it.
          case CS+1:
               tk_prog_tod_date_value();     //  Month-Day-Year (MM-DD-YY or DD-MM-YY)
               break;

          case CS+2:          
               if ( sys2.misc_options & misc_24HR_CLOCK )
                    tk_prog_tod_24hr_time_value();
               else tk_prog_tod_am_pm_time_value();
               break;

          //  C l o c k   M o d e :  1 2 - H r   ( A M / P M )   o r   2 4 - h r 
          //  The clock is always managed internally as a 24-hour clock (0:00..23:59 hours)
          //  but the user has the option of displaying (and programming) in AM/PM or in 24-hour mode.
          case CS+3:
               prog_sys_misc_option_opt0_or_opt1( misc_24HR_CLOCK, "12-HR", "24-HR",
                                                  cs_misc_24hr_clock_msg );
               break;

          //  D a y l i g h t   S a v i n g s   A d j u s t
          //  Select what Automatic DST adjust function is used (or auto adj turned off...)
          case CS+4:
               tk_prog_sys_auto_dst_adj();
               break;

          //  B e g i n   N e w   D a y
//          case CS+5:
//               tk_prog_sys_begin_new_day_ctime();
//               break;

          default:
               //  Else if not "EXIT" code, step is Invalid!
               if ( prog_step != EXIT_PROG_MODE )
                    prog_step = 0;     
               break;

          } // end of switch

#define FIRST_CS_PROG_STEP (CS+1)       //  prog_step of first prog date/time/day item
#define LAST_CS_PROG_STEP  (CS+4)       //  prog_step of last prog date/time/day item


     // ----  D i s p a t c h e r :   C u r r e n t   S t e p   D o n e ?  ----
     //  This code watches for a signal that the current programming step is
     //  done.  When the current step IS done, this code examines the request
     //  in the "travel_code" variable, and decides what the next "prog_step"
     //  value must be in order to meet that request. 
     if ( prog_substep == THIS_STEP_DONE )
          {
          //  Where do we go from here?
          if ( prog_travel_code == EXIT_THIS_MODE ) 
               {
               prog_step = EXIT_PROG_MODE;
               get_key();
               get_key();
               }

          else if ( prog_travel_code == STEP_BACK ) 
               {
               //  STEP BACK...
               if ( prog_step > FIRST_CS_PROG_STEP )
                    prog_step--;
               else prog_step = LAST_CS_PROG_STEP;
               }

          else {    
               //  STEP_FWD...
               if ( prog_step < LAST_CS_PROG_STEP )
                    prog_step++;
               else {
                    //  On last step: Circle around to first again? or Exit?
                    //  If this Clock Set mode was activated automatically at power up due to a bad value
                    //  in the clock or because of "need to set clock" flag in a brand new fryer, we will
                    //  exit when we step past the last item in Clock Set mode -- i.e. "one time through".
                    //  User might not know how to exit clock set mode...
                    if ( tod_req_user_set_date_and_time )
                         prog_step = EXIT_PROG_MODE;
                    //  Else normally, we circle around to the first item again.
                    else prog_step = FIRST_CS_PROG_STEP;
                    }
               }

          //  Reset the substep...
          prog_substep = 0;

          //  No "prog_step_letter" subordinate parameters in this prog mode...
          prog_step_letter = 0;
          }


     // --------------  E x i t   P r o g   M o d e ?  ----------------
     //  If prog_step == EXIT_PROG_MODE, its time to deactivate
     //  Special Program mode, due to auto-exit, or via user request.
     if ( prog_step == EXIT_PROG_MODE ) 
          {
          //  Reset the flag that indicates we got here from automatic request (invalid date at pwr up)
          tod_req_user_set_date_and_time = FALSE;

          //  Exit from this menu returns to normal operation?
          if ( prog_menu_depth > 0 )
               {
               return_to_previous_prog_mode();
               start_song( menu_exit_song );
               }
          else {    //  Back to normal operation
               prog_mode_active = 0;
               start_song( general_exit_song );
               }
          }
          
     
     }  


     
