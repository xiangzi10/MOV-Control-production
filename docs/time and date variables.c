// User defined data types
//
typedef struct
{
  uint16_t year;
  uint16_t dom;
  uint8_t month;
  uint8_t dow;
  uint8_t hour;
  uint8_t minutes;
  uint8_t seconds;
} RTCDAT;



//  D a t e   a n d   T i m e 
//  These data structures are used to compress data storage and also to allow direct comparison, addition,
//  and subtaction operations on dates and times.

//  y e a r _ m o n t h _ d a t e _ t
//  The "year_month_day_t" data structure simply establishes a standard structure for storing a date.
//  A single byte "year" value (00..99) is IMPLICITLY a year 2000..2099!  Historical dates earlier than
//  Jan 1, 2000 are NOT supported.

typedef struct {
     uint8_t      year;          //  Year 00..99, which implicitly represents 2000..2099
     uint8_t      month;         //  Month, 1..12 (January..December)
     uint8_t      date;          //  Day of the month -- 1..31
     }  year_month_date_t;

//  h o u r _ m i n _ s e c _ t
//  The "hour_min_sec_t" data structure establishes a standard structure for storing a time.
//  The time is ALWAYS stored in 24-hour format!
typedef struct {
     uint8_t      hour;          //  Hours 0..23 since midnight, in 24-hour mode
     uint8_t      min;           //  Minutes, 0..59
     uint8_t      sec;           //  Seconds, 0..59
     }  hour_min_sec_t;
	  
uint8_t tod_values_are_dst;         //  TRUE ==> tod_xxx values reflect Daylight Saving Time	  