//-------------------------------------------------------------------------------------------------
//
//												r e p R e p o r t . h
//
//-------------------------------------------------------------------------------------------------

#ifndef REPREPORT_H
#define REPREPORT_H


//  G e n e r a l   R e p o r t   C h o i c e s

#define  rt_REPORT_NORMAL              0
#define  rt_REPORT_SETTINGS            1
#define  rt_REPORT_STATS               2
#define  rt_REPORT_SETTINGS_AND_STATS  3
#define  rt_REPORT_ACTIVITY_LOG        4
#define  rt_REPORT_ALL                 5
#define  rt_NUM_REPORT_TYPES           6
#define  rt_MAX_REPORT_TYPE  (rt_NUM_REPORT_TYPES-1)

#define  rt_DEFAULT_REPORT_TYPE	(rt_REPORT_NORMAL)	//  starting point on manual report screen

extern const char repReportTypeText7[rt_NUM_REPORT_TYPES][8];


// *************************************************************************************************
//
//								A P P L I C A T I O N   R O U T I N E S
//
// *************************************************************************************************

//  r e p   I n i t   S u m m a r y   R e p o r t
//	 Initializes the state machine and related variables for the start of printing a Summary Report.
void repInitSummaryReport( uint16_t requestedReportType );


//  r e p   I n c l u d e s   A c t i v i t y   L o g
//  Examines the report type passed here and returns TRUE or FALSE to identify whether or not
//  the specified report is supposed to include a dump of activity log items.
uint8_t repIncludesActivityLog( uint16_t requestedReportType );


//  r e p   W r i t e   N e x t   R e p o r t   I t e m
//  Each time this routine is called, it prints another line of Summary Report data into the text
//  array pointed to by cPtr.  That "line" of data can actually result in more than one line
//  in the output, but generally it is a single line of data, and possibly one or two extra
//  blank lines.  Once the report is complete, further calls to this routine will return an
//  empty text and indicate that 0 characters were printed.  This is how the caller recognizes
//  that the report is complete.
//
//  returns: Number of chars printed to cPtr, but NOT including the NUL terminator.
//           (return value is like a "string length" value -- doesn't include the NUL)
uint16_t repWriteNextReportItem( char* cPtr );


#endif

// end of file
