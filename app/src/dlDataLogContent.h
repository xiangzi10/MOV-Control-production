/* *********************************************************************** */
/*                                                                         */
/*           d l _ D a t a L o g C o n t e n t . H                         */
/*                                                                         */
/*  This file supplies the Data Log variables and defines.                 */
/* *********************************************************************** */

#ifndef DL_DATALOGCONTENT_H
#define DL_DATALOGCONTENT_H

/*  d a t a _ l o g _ t i m e _ r e f _ s e c s
 *  While the "data_logging_on_flag" == YES, the main loop will call the "call_data_logger()" routine
 *  once each second.
 *
 *  The upcount clock here will be reset to 0 at the start of data logging, and 
 *  then will be incremented at each call to the data logger mgr.  This value essentially will indicate
 *  seconds since the start of data logging.
 *
 *  This "seconds since start of logging" value is generally used as the timestamp for data items,
 *  even if we are logging by "temperature change" or some other trigger condition
 *  than simple "timed auto" data logging.  */
// extern uint16_t  datalog_time_ref_secs;

// DATALOG_MAX_PERIOD_SECS is the max value for datalog_next_trigger_secs:
#define DATALOG_MAX_PERIOD_SECS  60

void writeTimeStamp1DecPlace( uint32_t timeStamp10Hz );
uint16_t writeLabDataLabels( char *destPtr );
uint16_t writeActivityLogLabels( char *destPtr );
void resetActivityLogTrackingInfo( void );
uint16_t writeLabData( char* destPtr, uint32_t timeStamp10Hz );
uint16_t writeActivityLogItem( char* destPtr, uint16_t i );
uint8_t checkLabSpecialTrigger(void);

#endif // DL_DATALOGCONTENT_H