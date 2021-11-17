// RTC_public.h

#ifndef RTC_PUBLIC_H
#define RTC_PUBLIC_H

//#define BASE_YEAR  (uint16_t) 2000  // must be added to year fields of RTC->DR

typedef struct // name, i.e. myStruct
{
  uint16_t year;
  uint16_t dom;
  uint8_t month;
  uint8_t dow;
  uint8_t hour;
  uint8_t minutes;
  uint8_t seconds;
} Date;

extern Date date_time;

extern const char months[12][10];
extern const char days[7][10];

void GetRTC(Date *);       // reads the rtc data from the rtc, currently doesn't care about DST.
									// uses date_time structure.

void GetDateAndTime(year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST);

#define DST_DONT_CARE 0xFF
void SetTheRTC( year_month_date_t *date, hour_min_sec_t *time, uint8_t *valuesAreDST );

#endif // RTC_PUBLIC_H