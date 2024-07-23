//-------------------------------------------------------------------------------------------------
//
//													d a t a L o g . h
//
//
//-------------------------------------------------------------------------------------------------

#ifndef DATALOG_H			//  include guard
#define DATALOG_H



#define dl_FILENAME_LENGTH (50)	// path and filename for datalog file (50+nul)



//  Data Log Output identifies where the output data goes:
//  Transmit out an RS232 or RS485 serial port?  Write to a file on a USB flash drive?
typedef enum
{
	dlout_USB_FILE = 0,
   dlout_RS232,

	dlout_DUMMY_LAST_VALUE      	//  <-- Dummy value

} DataLogOutputTo;

#define dlout_MAX_VALUE (dlout_DUMMY_LAST_VALUE-1)

//  Array of text items to match above definitions
extern const char* const dataLogOutputTo_TextPtrs[dlout_MAX_VALUE+1];



//  DataLogContent identifies the type of data content we are transmitting/recording.
typedef enum
{
	dlc_ACTIVITY_LOG = 0,		//  Only these first 2 are available as programmable settings
	dlc_LAB_DATA,

#define dlc_MAX_PROG_VALUE (dlc_LAB_DATA)

	dlc_SUMMARY_REPORT,			//  Report is an "on demand" option -- one time through

	dlc_ACTIVITY_LOG_REPORT,	//  A-Log Report is an "on demand" option -- one time through

	dlc_DUMMY_LAST_VALUE       //  <-- Dummy value

} DataLogContent;


#define dlc_MAX_VALUE (dlc_DUMMY_LAST_VALUE-1)

//  Array of text items to match above definitions
extern const char* const dataLogContent_TextPtrs[dlc_MAX_VALUE+1];


//  DataLogState gives the overall, big-picture status of the datalogging feature.
//  When changing outputs (RS232 to USB FILE, for example) the data logger is completely
//  shut down to the OFF state, then restarts fresh with the new output stream.
//  When changing modes (LAB to ACTIVITY LOG), no shutdown is required -- simply start
//  logging the newly requested data format.
typedef enum
{
	dls_OFF = 0,					//  Data logging not active
	dls_OPENING,					//  Not yet ready: Opening file or output stream, etc.
	dls_LOGGING,					//  On and ready to log data
	dls_SHUTTING_DOWN,			//  Shutting down: flushing buffers, closing output stream, etc.

	dls_DUMMY_LAST_VALUE       //  <-- Dummy value

} DataLogState;

#define dls_MAX_VALUE (dls_DUMMY_LAST_VALUE-1)



//  Data Log Output Status identifies the status/usability of the output stream
typedef enum
{
   dlos_CLOSED = 0,				//  File or comm link is closed / turned off, etc.

	dlos_INITIALIZING,
										//  For FILE-based output streams:
	dlos_NO_DRIVE,					//  i.e. USB -- no flash drive installed
	dlos_OPENING_FILE,			//  creating or opening the file
	dlos_CANT_OPEN_FILE,			//  can't open file (hcc doesn't give us a reason)
	dlos_FILE_ERROR,				//  other error (unformatted drive, FAT error, etc.)

	dlos_COM_PORT_ERROR,			//  generic problem with com port

	dlos_INVALID_OUTPUT_TO,		//  invalid value for "output to" setting

	dlos_READY,						//  file or comm link is ready to use

	dlos_DUMMY_LAST_VALUE      //  <-- Dummy value

} DataLogOutputStatus;

#define dlos_MAX_VALUE (dlos_DUMMY_LAST_VALUE-1)


//  DataLogReportStatus is used to report the status of report generation to the outside world.
//  This helps to coordinate displays and user-io when the user requests a report.  The application can
//  query the report status at any time -- whether or not a report is printing -- by calling the
//  dlGetReportStatus() function.  The "completed" and "canceled" statuses are transient and are reported
//  only once: when the report finishes, at the next call the dlGetReportStatus() the "completed" status
//  is returned, and at that instant the status is changed back to "not printing".
typedef enum
{
	dlrs_NOT_PRINTING_REPORT = 0,
	dlrs_PRINTING_SUMMARY_REPORT,
	dlrs_PRINTING_ACTIVITY_LOG,
	dlrs_REPORT_COMPLETED,
	dlrs_REPORT_CANCELED,

	dlrs_DUMMY_LAST_VALUE      //  <-- Dummy value

} DataLogReportStatus;

#define dlrs_MAX_VALUE (dlrs_DUMMY_LAST_VALUE-1)


//  D a t a   L o g   I n f o
//  Provides an abbreviated copy of the current status of the data logging system.
//  These are only copy variables of the real thing and are useful for progress displays.
//  The real variable are kept internal to the dataLog.c file.  Messing with these values
//  will have absolutely no affect on the real operation of the data logging system.

//  NOTE: This data is NOT updated automatically!
//		    Caller must call "dlUpdateDataLogPublicInfo()" to refresh these variables.

typedef struct
{
	//  State machine
	DataLogState	state;				//  Off, Opening, Logging, Shutting down
   uint16_t			subState;


	//  Data output -- what is it actually doing right now
	DataLogContent	content;				//  What type of data? Lab, Activity Log, etc.

	DataLogOutputTo                  //  Where to? RS232, RS485, USB_FILE, etc.
						outputTo;

	DataLogOutputStatus              //  Closed, Initializing, No drive, etc.,
						outputStatus;  	//  "Ready" ==> Output stream is ready to use

	//  USB-associated items
	uint8_t			usbDriveReady;		//  TRUE ==> USB flash drive is present and ready to use
	uint8_t			usbDriveHccResult;//  Result code from hcc library for last chkvolume(usbdrive)

	uint8_t			usbUnmountSecs;	//  > 0 ==> request to close files so USB drive can be removed.
												//  NOTE: This is ROUNDED UP seconds version of the 10hz tmr.

	uint8_t			usbOkToRemove;		//  TRUE ==> ok for user to remove the drive (all files closed)

	uint8_t			usbManualReportOverride;
												//  TRUE ==> override programmed datalog settings (OFF, or set
												//  for RS-232, etc.) and print a report to the USB drive.


	//  Filename and status updated only if set for "file" output
	char				fileName[dl_FILENAME_LENGTH+1];
	uint8_t			isOpen;				//  TRUE/FALSE
   uint32_t			filePosn;			//  We append to end of file.  Posn = file length.

  	uint32_t			hccFileHandle;		//  Actual handle is a *pointer* (address)
	uint8_t			hccFileResult;		//  Results from hcc file system (for diagnostic display)

	//  Activity -- what have we been writing
	char				snapshotText16[16];
												//  Short copy of the last data written to dataLog output.
												//  This text is blank padded but is NOT null-terminated!

	uint16_t			textItemCount;		//  Incremented each time we send another text item to the
												//  file or com buf.  ~roughly corresponds to lines of data.
} DataLogInfo;

extern DataLogInfo  dataLogInfo;


//  Set TRUE by interrupt 10 times per second.
//  Instructs main loop to call the "dataLogRunStateMachine10Hz()" again.
extern uint8_t  timeToCallDataLog10Hz;





// *************************************************************************************************
//
//								A P P L I C A T I O N   R O U T I N E S
//
// *************************************************************************************************


// ------------------------------------------------------------------------------------------------
//  d l   D a t a   L o g   P o w e r   U p   I n i t
//  Initializes the data log variables to power up default values.
//
//  Many of these initializations probably aren't strictly necessary, since the values have
//  no real purpose until data logging mode is activated, and the activation sequence itself
//  takes care of initializing as needed.
// ------------------------------------------------------------------------------------------------
void dlDataLogPowerUpInit( void );



// ------------------------------------------------------------------------------------------------
//  d l   R e q u e s t   D a t a   L o g   R e s t a r t
//  Calling this routine causes the dataLog state machine to shutdown and momentarily transition
//  to the OFF state, then immediately reactivate datalogging if it is programmed to be on.
//  This is a way to close and re-open USB files, for example, or to re-initialize the UART
//  parameters and registers, if needed.  It would be appropriate to call this routine for a
//  SOFT power off to on transition, to give the appearance of re-initializing the data logging
//  system without actually re-initializing every aspect of it.
//
//  This routine activates the "dataLog.restartRequested" flag by setting it TRUE.  This, in turn,
//  results in the "shouldBeActive" flag being set FALSE for as long as restartRequested == TRUE.
//  If we are logging data, or even just getting started, the state machine will see the
//  shouldBeActive flag == FALSE and will shutdown and return to the datalog OFF state.  Once
//  we are in the OFF state, the restartRequested flag will be reset to FALSE.  If datalogging is
//  set to be on, it will almost immediately reactivate through the normal means.
// ------------------------------------------------------------------------------------------------
void dlRequestDataLogRestart( void );



// ------------------------------------------------------------------------------------------------
//  d l   R e s e t   D a t a   L o g   T i m e   S t a m p
//  Resets the variables that manage the timestamp for the Lab-type data logging modes.
//  This could be called by an external routine -- for example, to reset the timestamp to 0
//  at the moment we stop a cook cycle, or recover to ready range after a cook cycle, etc.
// ------------------------------------------------------------------------------------------------
void dlResetDataLogTimeStamp( void );



// ------------------------------------------------------------------------------------------------
// d l   R e q u e s t   L a b e l s
// Request a row of labels for currently active content.
// ------------------------------------------------------------------------------------------------
void dlRequestLabels ( void );


// ------------------------------------------------------------------------------------------------
//  d l   D a t a   L o g   T i m e r   I n t e r r u p t   1 0   H z
//  This routine to be called only by timer interrupt 10 times per second.  It updates timers
//  associated with the data logging system.
// ------------------------------------------------------------------------------------------------
void dlDataLogTimerInterrupt10Hz( void );


// ------------------------------------------------------------------------------------------------
//  d l   R u n   D a t a   L o g   S t a t e   M a c h i n e   1 0 H z
//  This routine runs the entire data logging system.  It should always be called 10 times per
//  second from the main loop, whether or not the data logging feature is turned on.
//
//  This routine will handle monitoring the on/off status of data logging, as well as the
//  programmed output stream (RS232, RS485, or a file on the USB flash drive) and will
//  automatically activate and de-activate data logging features as needed.  By continuing to
//  call this routine even after data logging is toggled off, we assure that we can do an orderly
//  shutdown of the system, properly close files, etc.
//
//  On exit, the public dataLogInfo record is updated.
// ------------------------------------------------------------------------------------------------
void dlRunDataLogStateMachine10Hz( void );



// ------------------------------------------------------------------------------------------------
//  d l   A c t i v a t e   U s b   U n m o u n t
//  Activates the USB unmount timer, which in turn tells the data logging routines that we want
//  to remove the USB flash drive.  If the data logging routines are actively using the USB drive
//  for output, the state machine will immediately close files and return to the "off" state.
//
//  When all USB files closed, the datalogging main block sets the "usbOkToRemove" flag.
//  The ok to remove flag is set only for a specified time.  If the drive is not removed
//  within this time period, the unmount request is canceled and data logging resumes.
//
//  NOTE: If datalogging is active but is NOT using the USB -- logging to RS-232, for example --
//  then datalogging is not interrupted or affected in any way.  The datalogging main block
//  immediately indicates it is ok to remove the USB (because it is not even in use), but the
//  logging to the RS-232 continues without any interruption.
// ------------------------------------------------------------------------------------------------
void dlActivateUsbUnmount( void );



// ------------------------------------------------------------------------------------------------
//  d l   C a n c e l   U s b   U n m o u n t
//  Cancels the unmount opportunity timer.  If we are in the datalogging "OFF" state, but
//  datalogging is enabled and set for USB output, canceling this unmount timer immediately
//  lets the datalogging routines proceed to open files on the USB (if present) and begin
//  writing data to the flash drive.
// ------------------------------------------------------------------------------------------------
void dlCancelUsbUnmount( void );



// ------------------------------------------------------------------------------------------------
//  d l   P r i n t   R e p o r t   T o   U S B
//  This routine initiates the indicated report to the USB drive.  This usb override request will
//  override the sys programmed settings for data logging, and will cause the state machine to
//  immediately shut down any in-progress datalogging (if != USB) and switch over to USB mode
//  and print the indicated reports.  This works even if datalogging is programmed off.  When
//  the report(s) are complete (or canceled), datalogging returns to normal programmed operation.
//  "Event count" is used ONLY if the specified report type includes an activity log report.
// ------------------------------------------------------------------------------------------------
void dlPrintReportToUsb( uint8_t reportType, uint16_t activityLogEventCount );



// ------------------------------------------------------------------------------------------------
//  d l   C a n c e l   U s b   R e p o r t
//  This routine cancels a pending or in-progress USB override report
// ------------------------------------------------------------------------------------------------
void dlCancelUsbReport( void );



// ------------------------------------------------------------------------------------------------
//  d l   P r i n t   R e p o r t   T o   C u r r e n t   O u t p u t
//  This routine is similar to the "print report to USB" override above, except that it
//  activates a report for the currently programmed data log output (which *could* be usb)
//  and it works only if datalogging is programmed on.  If datalogging is programmed off
//  this routine has no effect -- will not automatically activate data logging.
// ------------------------------------------------------------------------------------------------
void dlPrintReportToCurrentOutput( uint8_t reportType, uint16_t activityLogEventCount );



// ------------------------------------------------------------------------------------------------
//  d l   C a n c e l   C u r r e n t   O u t p u t   R e p o r t
//  This routine cancels a pending or in-progress override report.  The request flags are simply
//  reset to FALSE, regardless of the current output and whether or not data logging is on.
// ------------------------------------------------------------------------------------------------
void dlCancelCurrentOutputReport( void );



// ------------------------------------------------------------------------------------------------
//  d l   G e t   R e p o r t   S t a t u s
//  Returns a status value indicating whether or not the datalog system is currently printing a
//  report.  This function exists mainly to assist in user-io status displays in situations where
//  the user is presented options to print a report.
//
//  If the system had been printing a report, and the report has since been completed, the
//  "report completed" status is returned ONE TIME, then the internal report completed flag
//  is automatically reset to FALSE again.  To display a sustained "complete" message, the
//  caller must latch the one-shot "report completed" status and implement its own timed message
//  state and display.
//
//  Likewise, if the system had been printing a report and the user canceled, it, a ONE TIME
//  "report canceled" status is returned.
//
//  If the system is actively printing a summary report right now, the "printing summary report"
//  status is returned.  The dataLogInfo.textItemCount can be used as a progress indicator.
//
//  If the system is actively printing activity log data -- whether due to a report request that
//  includes activity log info, or due to a programmed setting to print activity log data -- the
//  "printing activity log" status is returned.  The "alog_unreported_events_count" can be used
//  as a progress indicator, showing how many events are left to print.
//
//  Otherwise, a "not printing report" status is returned.  This might indicate that the system
//  is printing normal lab type data, or that it is set for activity log but there are currently
//  no unreported events to print, or that the data log system is turned off, or perhaps it is
//  enabled but is presently unable to log data because no USB drive present, etc.
// ------------------------------------------------------------------------------------------------

DataLogReportStatus	dlGetReportStatus( void );

// ------------------------------------------------------------------------------------------------
//  d l   R e s e t   R e p o r t   S t a t u s
//  Resets the system's internal "report completed" and "report canceled" flags to FALSE.
//  This simply assures that at the start of a print report user i/o screen, an old
//  "report completed" or "cancelded" flag that has never been queried by a "get status" call
//  won't trigger a new "completed" status.  It is good practice to call this at the start of
//  any such user i/o screen.
// ------------------------------------------------------------------------------------------------

void  dlResetReportStatus( void );



#endif   // include guard
