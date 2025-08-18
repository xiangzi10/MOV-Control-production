/* *********************************************************************** */
/*                                                                         */
/*           d l _ D a t a L o g C o n t e n t . H                         */
/*                                                                         */
/*  This file supplies the Data Log variables and defines.                 */
/* *********************************************************************** */

#ifndef DL_DATALOGCONTENT_H
#define DL_DATALOGCONTENT_H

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