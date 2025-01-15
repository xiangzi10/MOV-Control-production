//-------------------------------------------------------------------------------------------------
//
//													d a t a L o g . c
//
//
//-------------------------------------------------------------------------------------------------

// IAR Tools library includes
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

// CMSIS includes
//#include <stm32f20x.h>

// OpenRTOS includes
#include "FreeRTOS.h"
#include <task.h>
#include <queue.h>
#include <semphr.h>

// hcc FAT File System includes
#include "api_fat.h"

#include "LovBoard.h"

// hcc FAT File System includes
//#include "hcc/src/api/api_fat.h"
//#include "hcc/src/api/api_mdriver_mst.h"    // usb mass storage driver includes
//#include "hcc/src/api/api_mdriver_mmcsd.h"  // sdio driver includes

#include "MyDefs.h"
#include "prog.h"
#include "SysParms.h"
#include "tk_TimeKeeper.h"
#include "Analog.h"
#include "DigInp.h"
#include "ActivityLog.h"
//#include "ALogELogIo.h"
#include "OutpCtrl.h"
#include "Products.h"
#include "CookMode.h"
#include "om_OilMgmt.h"
//#include "opmOperatingMode.h"				//  Melt Mode, Cook Mode, etc.
#include "PwrOnOff.h"
#include "Errors.h"
#include "repReport.h"
#include "Rs232_public.h"
// #include "Rs485.h"
#include "Put.h"
#include "DataLog.h"
#include "DefXxxxx.h"
#include "spkrCtrl.h"
#include "FryrMode.h"
#include "dlDataLogContent.h"
#include "LegacyMain.h"

extern const song_type usb_found_song[];
extern const song_type usb_lost_song[];

const char* const dataLogOutputTo_TextPtrs[dlout_MAX_VALUE+1] =
      { "1.USB", "2.RS232", };

const char* const dataLogContent_TextPtrs[dlc_MAX_VALUE+1] =
      { "1.ACTVTY", "2.LAB", "3.SUMRPT", "4.ALGRPT" };		//  Report options 3 & 4 are not selectable


//*************************************************************************************************
//
//										 	 L O C A L   V A R I A B L E S
//
//*************************************************************************************************



// =========================  B A C K - U P   R A M   V A R I A B L E S  ==========================
//  __attribute__((section(".battBup_noinit")))


typedef struct
{
	F_FILE 			*handle;			// Pointer to the file handle (for hcc library routines)
	uint8_t			hccResult;		// Store results from hcc file system (for diagnostic display)

	uint8_t			isOpen;			// TRUE/FALSE
	uint8_t			isSaved;			// FALSE: wrote data to it that isn't flushed yet
	uint16_t			unsavedClk10Hz;// Times how long since last flush

	uint32_t			filePosn;		// Appending to file: posn indicates length of file

	char				name[dl_FILENAME_LENGTH+1];	//  Null-terminated file name

} DlFile;

DlFile  dlFile;

#define  DATALOG_AUTOFLUSH_10THS  (60*10)		// 60 seconds


//  P r e v   L o g   F i l e   N a m e
//  Remember the last "log" file we wrote to, and resume writing to the same file if the filename is still
//  compatible (i.e. still the same s/n, year and month, etc.).  If we manually print a report, we always
//  make a new "xxxx-rep.csv" file.  When the report is done, however, we'd like to resume normal logging
//  into the same file we were using before, so we'll save the previous name here and retrieve it later.
//  In general, we'll keep writing into the same log file for the whole month.
char	prevLogFileName[dl_FILENAME_LENGTH+1] __attribute__((section(".battBup_noinit")));	//  Null-terminated file name



//  L a s t   M o n d a y   R e p o r t
//  If datalogging is enabled (programmed on), and the "Monday Report" sys option is enabled,
//  then we automatically print a report every Monday morning -- just after midnight if the
//  fryer is on.  This variable remembers the date of the last automatic Monday Report we
//  printed.  If everything enabled, and today is Monday, and todays date != last report date,
//  then we begin printing a report and set the last report date = today's date.

uint16_t  lastMondayReportCDate __attribute__((section(".battBup_noinit")));


#define  MONDAY_MORNING_REPORT_TYPE (rt_REPORT_SETTINGS_AND_STATS)

#define  MONDAY_MORNING_REPORT_ACTIVITY_EVENTS (0)




// ========================  V O L A T I L E   R A M   V A R I A B L E S  =========================




//  The Data Log structure holds the status variables for the data log feature.

#define dl_TEXT_LENGTH (250)		//  Number of text chars we can write in one block

typedef struct
{
	//  State machine
	DataLogState	state;				//  Off, Opening, Logging, Shutting down, (paused?)
   uint16_t			subState;
	uint16_t			stateClk10Hz;

   //  Data Log REQUESTED mode and outputTo.  These variables show what we currently want,
	//  which might be different from the programmed sys settings.  For example, sys could
	//  have data logging turned off, and have outputTo = RS-232, but if the user activates
	//  the USB menu and prints a report, we will immediately request content=SummaryReport
	//  and outputTo = USB_FILE.
   uint8_t			shouldBeActive;	//  Data logging should now be active -- have something to do

	DataLogContent	requestedContent;	//  What type of data? Lab, Activity Log, etc.

	DataLogOutputTo                  //  Where to? RS232, RS485, USB_FILE, etc.
						requestedOutputTo;

   //  Data Log ACTIVE mode and outputTo.  This is what we are currently doing, which may or
	//  may not match the programmed settings, the requested settings, etc.
	DataLogContent	content;				//  What type of data? Lab, Activity Log, etc.

	DataLogOutputTo                  //  Where to? RS232, USB_FILE, etc.
						outputTo;

	DataLogOutputStatus              //  Closed, Initializing, No drive, etc.,
						outputStatus;  	//  "Ready" ==> Output stream is ready to use

	//  Text string to build the next line of data to be sent to the output stream
	char				text[dl_TEXT_LENGTH+1];
												//  This is the array we use to build the next "line" of data
												//  to be written.  Could be more than one line. NUL-terminated.

	uint16_t			textLength;			//  Number of chars in the text array.

	uint16_t			textItemCount;		//  Incremented each time we send another text item to the
												//  file or com buf.  ~roughly corresponds to lines of data.

	//  Timestamp (running seconds) for simple logging modes
	uint32_t			timeStamp10Hz;		// Incremented at 10 Hz by data log state machine
	uint16_t			timeStampSeconds; // Time reference -- increments once each second
	uint16_t			timeStampTrigger;	// TimeStamp when next log event is scheduled to occur

	//  Data Triggers -- what triggers the next line of data (n/a for Activity Log mode)
	uint8_t			currentHeatPressure;		//  For "LAB" mode, can trigger log record for any
	uint8_t			previousHeatPressure;	//   change in Heat or Pressure output

	//  Bit definitions for "currentHeatPressure"
	#define chp_HEAT_ON  		0x80		//  1 ==> heat/pr was on;  0 ==> heat/pr was off;
	#define chp_PRESSURE_ON  	0x40

	//  Some stuff we only do once-per-minute -- when time-of-day rolls to a new minute value
	uint8_t			todMinute;			//  Activate once-per-minute checks  (See Note 1 below)
	uint8_t			newMinuteFlag;		//  TRUE: this 10 Hz pass starts a new TOD minute

	//  Flag to indicate we need to write column labels
	uint8_t			needToWriteLabels;

	uint8_t			reportType;					// Various content choices for report activation
	uint8_t			needToDoSummaryReport;	// Report of programmed settings, operating history, etc.
	uint8_t			needToDoActivityLogReport;		// Forced dump the activity log
	uint16_t			requestedActivityLogEvents;	// How many events to dump (0 = dump all unreported)

	DataLogReportStatus					//  Not printing, Printing summary report, Printing activity log report,
						reportStatus;		//  Report completed, or Report canceled, etc.

	//  Special requests -- "don't log" flag, shutdown & restart data logger, etc.
	uint8_t 	doNotLogToThisUsb;		//  Holds off regular logging only, not manual override.  (See note 2)

	uint8_t			restartRequested;	//  TRUE: circle back to "OFF" state, restart if appropriate.
												//  This flag reset to FALSE when we return to OFF state.

	//  USB-associated items
	uint8_t			usbDriveReady;		//  TRUE ==> USB flash drive is present and ready to use
	uint8_t			usbDriveHccResult;//  Result code from hcc library for last chkvolume(usbdrive)

	uint16_t			usbUnmountTmr10Hz;//  > 0 ==> request to close files so USB drive can be removed.
												//  Counts down only after files have been closed.

	uint8_t			usbOkToRemove;		//  TRUE ==> ok for user to remove the drive (all files closed)

	uint8_t			usbManualReportOverride;
												//  TRUE ==> override programmed datalog settings (OFF, or set
												//  for RS-232, etc.) and print a report to the USB drive.
	uint8_t			paused;				//  0 - not paused, 1 - display "PAUSED!" message, 2 - paused.
} DataLog;

DataLog dataLog;

//  Note 1:  O n c e   E v e r y   M i n u t e . . .
//  We may need to check for the need to switch to a new filename when the date changes, or
//  check to see if we need to activate the Monday Morning Report, etc., but we don't need to
//  do these checks 10 times per second.  Once a minute -- when the time-of-day clock changes --
//  will be fine.  The dataLog.prevTodMinute variable remembers the time-of-day minutes value
//  the last time we performed these checks, and triggers a new check when the live tod minutes
//  jumps to a new value.


// Note 2: "DO NOT LOG TO THIS USB" FEATURE
// Particularly in Mfg situations, we don't want a fryer with data logging enabled to automatically
// start spewing datalog files to a USB drive that is inserted for testing or reflashing the control.
// Otherwise, the USB drive kept in E.A. or on the fryer assy line can end up with lots and lots of
// unneeded and unwanted log files on it.
//
// Even in the field, sometimes a drive is inserted just to reflash a unit or just to print a report
// to the drive, and we don't want regular data logging stuff to be written to it.
//
// Each time a USB drive is opened for use by this control, the control checks for the presence of a
// filed named "DoNotLog.txt" on it.  The content of the file does not matter.  In fact, the file can
// be empty.  But if a DoNotLog.txt file is found on a USB flash drive, in the root folder, the control
// will not do any automatic data logging to it -- i.e. normal lab mode or activity log logging.
//
// NOTE: This file DOES NOT affect the ability to write reports to the file when manually requested!
// You can still request a report file and it will not be blocked by the DoNotLog.txt file.

#define DONOTLOG_FILENAME ("B:/DoNotLog.txt")

//  Note 3:  The timing for this 1Hz timer is not exact, as the first decrement of the timer could occur
//  instantly after the timer is loaded with a new value.  For example, the timer could be loaded with
//  a "don't log" delay of 60 (60 seconds) but the next interrupt could occur instantly and decrement the
//  count to 59, resulting in an "don't log" delay of 59 seconds rather than 60.

//  Time values for usb "unmount" request
#define USB_PLEASE_WAIT_10THS (5*10)
#define USB_OK_TO_REMOVE_10THS (60*10)




//  D a t a   L o g   I n f o     (see header file for definition)
//  Provides an abbreviated copy of the current status of the data logging system.
//  These are only copy variables of the real thing and are useful for progress displays.
//  These variables are updated each time the data logging state machine is called.
//  The real variable are kept internal to the dataLog.c file.  Messing with these values
//  will have absolutely no affect on the real operation of the data logging system.
DataLogInfo  dataLogInfo;



//  t i m e T o C a l l D a t a L o g 1 0 H z
//  Set TRUE by interrupt 10 times per second.
//  Instructs main loop to call the "dataLogRunStateMachine10Hz()" again.
uint8_t  timeToCallDataLog10Hz;



//  DataLogResult: result of trying to write data to file buffer or comm buffer
typedef enum
{
	dlr_SUCCESS = 0,
   dlr_FAIL,

	dlr_DUMMY_LAST_VALUE       //  <-- Dummy value

} DataLogResult;

#define dlr_MAX_VALUE (dlr_DUMMY_LAST_VALUE-1)


//  Activity Log Record
//  These variables are used to read Activity Log records from the eeprom
// static alALogInfo_t ALogInfo;





//*************************************************************************************************
//
//					R O U T I N E S   D E F I N E D   I N   T H I S   M O D U L E
//
//*************************************************************************************************

//  Public routines
void dataLogPowerUpInit( void );
void dlRequestDataLogRestart( void );
void dlResetDataLogTimeStamp( void );

void dlDataLogTimerInterrupt10Hz( void );
void dlRunDataLogStateMachine10Hz( void );

void dlActivateUsbUnmount( void );
void dlCancelUsbUnmount( void );

void dlPrintReportToUsb( uint8_t reportType, uint16_t activityLogEventCount );
void dlCancelUsbReport( void );
void dlPrintReportToCurrentOutput( uint8_t reportType, uint16_t activityLogEventCount );
void dlCancelCurrentOutputReport( void );

DataLogReportStatus	dlGetReportStatus( void );
void  	dlResetReportStatus( void );



//  Private Routines
static void checkAutomaticReportActivation();
static void summarizeCurrentDataLogNeeds();

static void updateUsbDriveStatus( void );
static void updateUsbUnmountStatus10Hz( void );

static void doOffState10Hz( void );

static void doOpeningState10Hz( void );

static void doLoggingState10Hz( void );
static uint8_t usbFileNeedsShutdown( void );
static void activateNewContent( DataLogContent requestedContent );

static void doShuttingDownState10Hz( void );

static void updateDataLogPublicInfo( void );

static void tryToOpenOutput( void );
static void constructDlFileName( char * fileName, char ddChar );
static uint8_t currentDlFileNameStillOk( void );
static void tryToOpenDlFile( void );
static void tryToSendDataLogTextToOutput( void );
static int16_t getCmdCharFromInput( void );
static void tryToCloseOutput( void );
static void forceOutputClosed( void );

static uint16_t getIndexOfOldestUnloggedEvent( void );
static uint16_t getIndexOfOldestUnreportedEvent( void );

static void writeColumnLabelsToDataLogText( void );

static void writeSummaryReportItemToDataLogText( void );


//*************************************************************************************************
//
//	 									 P U B L I C   R O U T I N E S
//
//*************************************************************************************************



// ------------------------------------------------------------------------------------------------
//  d l   D a t a   L o g   P o w e r   U p   I n i t
//  Initializes the data log variables to power up default values.
//
//  Many of these initializations probably aren't strictly necessary, since the values have
//  no real purpose until data logging mode is activated, and the activation sequence itself
//  takes care of initializing as needed.
// ------------------------------------------------------------------------------------------------
void dlDataLogPowerUpInit( void )
{
	dataLog.state = dls_OFF;
	dataLog.subState = 0;
	dataLog.stateClk10Hz = 0;

	dataLog.shouldBeActive = FALSE;
	dataLog.doNotLogToThisUsb = FALSE;
	dataLog.requestedContent = default_dataLogContent;
	dataLog.requestedOutputTo = default_dataLogOutputTo;

	dataLog.content = dataLog.requestedContent;
	dataLog.outputTo = dataLog.requestedOutputTo;
	dataLog.outputStatus = dlos_CLOSED;

	dataLog.text[0] = '\0';
	dataLog.textLength = 0;
   dataLog.textItemCount = 0;

	dlResetDataLogTimeStamp();

	dataLog.currentHeatPressure = 0;
	dataLog.previousHeatPressure = 0;

	dataLog.todMinute = 99;				//  Dummy "minute" value forces action on first compare
	dataLog.newMinuteFlag = FALSE;

	dataLog.needToWriteLabels = FALSE;
	dataLog.needToDoSummaryReport = FALSE;
  	dataLog.needToDoActivityLogReport = FALSE;
   dataLog.requestedActivityLogEvents = 0;
	dataLog.reportStatus = dlrs_NOT_PRINTING_REPORT;

	dataLog.restartRequested = FALSE;

	dataLog.usbDriveReady = FALSE;
	dataLog.usbDriveHccResult = F_NO_ERROR;
	dataLog.usbUnmountTmr10Hz = 0;
	dataLog.usbOkToRemove = FALSE;
	dataLog.usbManualReportOverride = FALSE;

	dataLog.paused = 0;
	
	dlFile.isOpen = FALSE;
	dlFile.handle = 0;
	dlFile.hccResult = F_NO_ERROR;
	dlFile.isSaved = TRUE;
	//  Preserve the filename -- we might reopen it and append to it if we can
}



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
void dlRequestDataLogRestart( void )
{
	dataLog.restartRequested = TRUE;		//  See comments above
}



// ------------------------------------------------------------------------------------------------
//  d l   R e s e t   D a t a   L o g   T i m e   S t a m p
//  Resets the variables that manage the timestamp for the Lab-type data logging modes.
//  This could be called by an external routine -- for example, to reset the timestamp to 0
//  at the moment we stop a cook cycle, or recover to ready range after a cook cycle, etc.
// ------------------------------------------------------------------------------------------------
void dlResetDataLogTimeStamp( void )
{
	dataLog.timeStamp10Hz = 0;				//  Reset timestamp and first trigger to 0 seconds
	dataLog.timeStampSeconds = 0;
	dataLog.timeStampTrigger = 0;
}

// ------------------------------------------------------------------------------------------------
// d l   R e q u e s t   L a b e l s
// Request a row of labels for currently active content.
// ------------------------------------------------------------------------------------------------
void dlRequestLabels ( void )
{
	dataLog.needToWriteLabels = TRUE;	
}	

// ------------------------------------------------------------------------------------------------
//  d l   D a t a   L o g   T i m e r   I n t e r r u p t   1 0   H z
//  This routine to be called only by timer interrupt 10 times per second.  It updates timers
//  associated with the data logging system.
// ------------------------------------------------------------------------------------------------
void dlDataLogTimerInterrupt10Hz( void )
{
	static uint8_t  isrCount10Hz;				//  used to create a 1hz timebase

	//  Tell the main loop it's time to call data logging state machine again
	timeToCallDataLog10Hz = TRUE;

	//  These timers used by the data logging state machine
	dataLog.stateClk10Hz++;
	dataLog.timeStamp10Hz++;
	dlFile.unsavedClk10Hz++;

	//  Timestamp seconds: rolls over 65535 to 0 after about 18 hours 12 minutes 15 seconds.
	dataLog.timeStampSeconds = (dataLog.timeStamp10Hz / 10) & 0x0000FFFF;

	//  ONE SECOND TIMEBASE
	isrCount10Hz++;
	if ( isrCount10Hz >= 10 )
	{
		isrCount10Hz = 0;

//		dlFile.unsavedClk1Hz++;             //  Auto-flush unsaved data every X seconds
   }

}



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

void dlRunDataLogStateMachine10Hz( void )
{
	uint8_t  loopCount;

	//  Once per minute?  Some things -- like need for auto-report or new file name --
	//  we only check on once per minute.  Has time-of-day just advanced to a new minute?
	if ( tod_time.min != dataLog.todMinute )
	{
		dataLog.todMinute = tod_time.min;
		dataLog.newMinuteFlag = TRUE;			//  "New minute flag" = TRUE for just one 10Hz pass
	}
	else
	{
		dataLog.newMinuteFlag = FALSE;
	}

	//  USB DRIVE MONITORING (whether we are set to use it for logging or not).
	//  Is flash drive present and ready for use?  (sounds tones on insert or removal)
	updateUsbDriveStatus();

	//  Has user requested an unmount operation?  Is it ok to remove the drive?
	updateUsbUnmountStatus10Hz();

	//  Reports self-cancel their "need to do xxx report" flags when report is complete.
	//  If we had USB Manual Report and all needed reports are complete, reset the usb override.
	if ( dataLog.usbManualReportOverride == TRUE )
	{
		if ( (dataLog.needToDoSummaryReport == FALSE) && (dataLog.needToDoActivityLogReport == FALSE) )
		{
			dataLog.usbManualReportOverride = FALSE;
			dataLog.restartRequested = TRUE;		//  Shut down data logging, re-open w/ normal file
		}
	}

	//  Automatic Report Activation?   (i.e. automatic Monday Morning Report)
	//	 Once a minute, see if it's time to automatically activate a report of some kind
	if ( (dataLog.newMinuteFlag == TRUE) && (dataLog.content != dlc_LAB_DATA) )
	{
		checkAutomaticReportActivation();
	}

	//  Finally, determine what we SHOULD be doing right now, based on programmed settings
	//  and based on possible manual overrides (like printing a report to the USB drive),
	//  and also based on pending reset or power loss (shutdown pending ==> shut down ASAP).
	//
	//  Our current needs are summarized by the following three variables:
	//		dataLog.shouldBeActive, dataLog.requestedOutputTo, dataLog.requestedContent
	summarizeCurrentDataLogNeeds();

	//  If what we NOW want to do (above three variables) is different from what
	//  we're CURRENTLY DOING, the state machine below will respond and switch over.
	loopCount = 0;
   do
	{
		switch ( dataLog.state )									//  (See Note 1 below)
		{
			case dls_OFF:
				doOffState10Hz();
				break;

			case dls_OPENING:
				doOpeningState10Hz();
				break;

			case dls_LOGGING:
				doLoggingState10Hz();
				break;

			case dls_SHUTTING_DOWN:
				doShuttingDownState10Hz();
				break;

			default:
				dataLog.state = dls_OFF;
				dataLog.subState = 0;
		}

		loopCount++;

	} while ( (dataLog.subState == 0) && (loopCount <= 5) );		// limit number of loopbacks

   //  As we exit, update the public dataLog info record
	updateDataLogPublicInfo();
}

//  Note 1:  Normally, we make one pass through here each time we call this routine.
//  However, the "do switch{} while (subState == 0)" construct assures that if we transition
//  to a new state -- which should always reset subState to 0 -- we will go back through a
//  second time to let the *new* state initialize variables, update outputs, etc.
//  LoopCount is protection against infinite loop if something isn't right.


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
void dlActivateUsbUnmount( void )
{
	//  If usb "report override request" is active, cancel it.
	//  (so it won't resume when drive -- or a different drive -- is re-inserted)
	if ( dataLog.usbManualReportOverride == TRUE )
	{
		dlCancelUsbReport();
	}

	//  Load up the "ok to remove" opportunity timer.
	dataLog.usbUnmountTmr10Hz = USB_OK_TO_REMOVE_10THS;

	//  If file is currently open, add 3 extra seconds for initial "Please Wait".
	//  This gives time for the data to actually be written to the media before we say "OkToRemove".
	if ( dlFile.isOpen == TRUE )
	{
		dataLog.usbUnmountTmr10Hz += USB_PLEASE_WAIT_10THS;
	}

	//  Immediately update the "dataLogInfo" record as well.
	dataLogInfo.usbUnmountSecs = (dataLog.usbUnmountTmr10Hz+9) / 10;
	dataLogInfo.usbOkToRemove = dataLog.usbOkToRemove;
}



// ------------------------------------------------------------------------------------------------
//  d l   C a n c e l   U s b   U n m o u n t
//  Cancels the unmount opportunity timer.  If we are in the datalogging "OFF" state, but
//  datalogging is enabled and set for USB output, canceling this unmount timer immediately
//  lets the datalogging routines proceed to open files on the USB (if present) and begin
//  writing data to the flash drive.
// ------------------------------------------------------------------------------------------------
void dlCancelUsbUnmount( void )
{
	dataLog.usbUnmountTmr10Hz = 0;
	dataLog.usbOkToRemove = FALSE;

	//  Immediately update the "dataLogInfo" record as well.
	dataLogInfo.usbUnmountSecs = (dataLog.usbUnmountTmr10Hz+9) / 10;
	dataLogInfo.usbOkToRemove = dataLog.usbOkToRemove;
}



// ------------------------------------------------------------------------------------------------
//  d l   P r i n t   R e p o r t   T o   U S B
//  This routine initiates the indicated report to the USB drive.  This usb override request will
//  override the sys programmed settings for data logging, and will cause the state machine to
//  immediately shut down any in-progress datalogging (if != USB) and switch over to USB mode
//  and print the indicated reports.  This works even if datalogging is programmed off.  When
//  the report(s) are complete (or canceled), datalogging returns to normal programmed operation.
//  "Event count" is used ONLY if the specified report type includes an activity log report.
// ------------------------------------------------------------------------------------------------
void dlPrintReportToUsb( uint8_t reportType, uint16_t activityLogEventCount )
{
	//  If unmount was in progress, take this as a sign that user wants to cancel the unmount.
	if ( dataLog.usbUnmountTmr10Hz )
	{
		dlCancelUsbUnmount();
	}

	//  We simply set a flag that indicates that we want to print a report to USB drive.
	//  The data log state machine monitors this flag and takes care of the rest.
	dataLog.usbManualReportOverride = TRUE;
	dataLog.restartRequested = TRUE;		//  Shut down data logging, re-open w/ "report" file

	//  Even if "only" an activity log report is requested, we still do a summary report
	//  header so that we identify the fryer, software, date and time, etc.
	dataLog.needToDoSummaryReport = TRUE;
	dataLog.reportType = reportType;
	dataLog.reportStatus = dlrs_PRINTING_SUMMARY_REPORT;

	if ( repIncludesActivityLog(reportType) )
	{
		dataLog.needToDoActivityLogReport = TRUE;
		dataLog.requestedActivityLogEvents = activityLogEventCount;   // See Note 1 below
		if ( dataLog.requestedActivityLogEvents > ALOG_NUM_EE_RECS )
		{
			dataLog.requestedActivityLogEvents = ALOG_NUM_EE_RECS;
		}
	}
}

//  Note 1:  If an Activity Log report is included in the selected report type, the caller
//  can *optionally* specify the number of events to be reported (1000, 2000, 3000, etc.).
//  If an activity log report is included and the event count is 0, the report will print
//  the current "unreported events" number of events.  Normally, this is only the number
//  of events entered into the activity log since the previous activity log dump.



// ------------------------------------------------------------------------------------------------
//  d l   C a n c e l   U s b   R e p o r t
//  This routine cancels a pending or in-progress USB override report
// ------------------------------------------------------------------------------------------------
void dlCancelUsbReport( void )
{
	dataLog.usbManualReportOverride = FALSE;
	dataLog.needToDoSummaryReport = FALSE;
	dataLog.needToDoActivityLogReport = FALSE;
	dataLog.reportStatus = dlrs_REPORT_CANCELED;

	dataLog.restartRequested = TRUE;		//  Shut down report data logging, re-open w/ "regular" file

	// Leaves alogUnreportedEventsCount current value.
}



// ------------------------------------------------------------------------------------------------
//  d l   P r i n t   R e p o r t   T o   C u r r e n t   O u t p u t
//  This routine is similar to the "print report to USB" override above, except that it
//  activates a report for the currently programmed data log output (which *could* be usb)
//  and it works only if datalogging is programmed on.  If datalogging is programmed off
//  this routine has no effect -- will not automatically activate data logging.
// ------------------------------------------------------------------------------------------------
void dlPrintReportToCurrentOutput( uint8_t reportType, uint16_t activityLogEventCount )
{
	if ( sys2.dataLoggingEnabled == TRUE )
	{
		//  Even if "only" an activity log report is requested, we still do a little summary report
		//  header so that we identify the fryer, software, date and time, etc.
		dataLog.needToDoSummaryReport = TRUE;
		dataLog.reportType = reportType;
		dataLog.reportStatus = dlrs_PRINTING_SUMMARY_REPORT;

		if ( repIncludesActivityLog(reportType) )
		{
			dataLog.needToDoActivityLogReport = TRUE;
			dataLog.requestedActivityLogEvents = activityLogEventCount;   // See Note 1 above
			if ( dataLog.requestedActivityLogEvents > ALOG_NUM_EE_RECS )
			{
				dataLog.requestedActivityLogEvents = ALOG_NUM_EE_RECS;
			}
		}
	}
}



// ------------------------------------------------------------------------------------------------
//  d l   L o g   C a n c e l   C u r r e n t   O u t p u t   R e p o r t
//  This routine cancels a pending or in-progress override report.  The request flags are simply
//  reset to FALSE, regardless of the current output and whether or not data logging is on.
// ------------------------------------------------------------------------------------------------
void dlCancelCurrentOutputReport( void )
{
	dataLog.needToDoSummaryReport = FALSE;
	dataLog.needToDoActivityLogReport = FALSE;
	dataLog.reportStatus = dlrs_REPORT_CANCELED;

	// alog_unreported_events_cnt left as is.
}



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
DataLogReportStatus	dlGetReportStatus( void )
{
	DataLogReportStatus reportStatus;

	//  Do we have an internal "report complete" flag?
	//  If so, report it now -- just this one time -- then reset the flag.
	if ( dataLog.reportStatus == dlrs_REPORT_COMPLETED )
	{
		reportStatus = dlrs_REPORT_COMPLETED;            // See Note 1 below
		dataLog.reportStatus = dlrs_NOT_PRINTING_REPORT;
	}
	//  Else do we have an internal "report canceled" flag?
	//  If so, report it now -- just this one time -- then reset the flag.
	else if ( dataLog.reportStatus == dlrs_REPORT_CANCELED )
	{
		reportStatus = dlrs_REPORT_CANCELED;            // See Note 2 below
		dataLog.reportStatus = dlrs_NOT_PRINTING_REPORT;
	}
	//  Else if we are in Logging mode, simply return the current report status (maybe printing, maybe not)
	else if ( (dataLog.state == dls_LOGGING) && (dataLog.reportStatus <= dlrs_MAX_VALUE) )
	{
		reportStatus = dataLog.reportStatus;
	}
	//  Else not logging, or status invalid?  just return "not printing"...
	else
	{
		reportStatus = dlrs_NOT_PRINTING_REPORT;
	}

	return reportStatus;
}

//  Note 1:  The "report completed" status specifically does NOT check to see if the data logging
//  system is currently enabled or actively printing.  We could have just used the "usb override"
//  option to print a report to the USB drive -- even though the datalog system is programmed as
//  "disabled".  Consequently, by the time we see the "report complete" status, the data log system
//  could have already shut down and returned to the "off" state.
//
//  Note 2:  Same situation for the "canceled" status



// ------------------------------------------------------------------------------------------------
//  d l   R e s e t   R e p o r t   S t a t u s
//  Resets the system's internal "report completed" and "report canceled" flags to FALSE.
//  This simply assures that at the start of a print report user i/o screen, an old
//  "report completed" or "cancelded" flag that has never been queried by a "get status" call
//  won't trigger a new "completed" status.  It is good practice to call this at the start of
//  any such user i/o screen.
// ------------------------------------------------------------------------------------------------
void  dlResetReportStatus( void )
{
   dataLog.reportStatus = dlrs_NOT_PRINTING_REPORT;
}







//*************************************************************************************************
//
//										P R I V A T E   R O U T I N E S
//
//*************************************************************************************************


// ------------------------------------------------------------------------------------------------
//  c h e c k   A u t o m a t i c   R e p o r t   A c t i v a t i o n
//
//  Checks current conditions, current date, time, etc., to see if we need to activate an
//  automatic report.  Normally, this is the Monday Morning Report that is automatically
//  printed to the currently active data logging output on Monday mornings, just before the
//  "begin new day" time where where switch our stats accumulators from "late night Sunday"
//  to "officially Monday".  Typically this is at 3 AM, and the report is triggered about
//  10 minutes before 3 AM.
//
//  Report will print at appointed time on Monday if the control is live and datalogging
//  is active.  Otherwise, control will print report at first opportunity on Monday when control
//  is turned on and datalogging is enabled and active.  If report does not get to print on Monday,
//  it is NOT left in a "pending" state, and will NOT print on Tuesday, or Wednesday, etc.
// ------------------------------------------------------------------------------------------------

#define  A_LITTLE_BEFORE_NEW_DAY	 (10*30)		//  10 minutes before "new day" switchover
#define  A_LITTLE_AFTER_MIDNIGHT  (5*30)		//  5 minutes after midnight
															//  (ctime values ==> 30 ticks per minute)

// >>> parameter or struct pointer should be passed to this routine.  cjv.
// >>> too many references to globals!

static void checkAutomaticReportActivation()
{
	int32_t  startReportCTime;		//  Must be SIGNED 32-bit! -- can go negative during calculation

	//  Only automatic report right now is Monday Morning, just before "begin new day" time.
	//  This report triggers ONLY if data logging already active.  Will not activate if dl OFF.
	if ( (dataLog.state == dls_LOGGING)
		 && (sys2.misc_options & misc_AUTO_MONDAY_REPORT) && (tod_day_of_the_week == MONDAY)
		 && (tod_cdate != lastMondayReportCDate) && (prog_mode_active != CLOCK_SET_MODE) )
	{
		//  See if we've reached our auto-report starting time.  Normally, we print the report
		//  just before the "Begin New Day" time, when the Monday morning totals would get reset.
		startReportCTime = (int32_t)sys2.begin_new_day_ctime - A_LITTLE_BEFORE_NEW_DAY;

		//  If we backed up to just before midnight or just after, change start time to a
		//  "comfortable" just after midnight time.  Don't want filename change during report.
		//  (We wait a few minutes after midnight to assure new day's file is open, etc.)
		if ( startReportCTime < A_LITTLE_AFTER_MIDNIGHT )
		{
			startReportCTime = A_LITTLE_AFTER_MIDNIGHT;
		}

		//  If we've reached our starting time (or we're past it), activate the report!
		if ( tod_ctime >= startReportCTime )
		{
			dlPrintReportToCurrentOutput( MONDAY_MORNING_REPORT_TYPE,
												 			MONDAY_MORNING_REPORT_ACTIVITY_EVENTS );
			lastMondayReportCDate = tod_cdate;
		}
	}
}

// >>> NOTE: Should probably have a check here to not generate report until unit has
//           been installed in the field.  ie don't trigger report in Mfg Mode, etc.
//
// >>> NOTE: Auto-report could cancel/mess up a manually activated report currently in progress???
//           But only if user started a report just before the automatic report time?



// ------------------------------------------------------------------------------------------------
//  s u m m a r i z e   C u r r e n t   D a t a   L o g   N e e d s
//
//  Determine what we SHOULD be doing right now, based on programmed settings and based on
//  possible manual overrides (like printing a report to the USB drive).  Also, if a power loss
//  or reset is pending, try to immediately de-activate datalogging, close files, etc.
//
//  If what we NOW want to do is different from what we're CURRENTLY DOING, state machine will
//  switch over.
//
//  The current "needs" are summarize by the following three variables:
//		dataLog.shouldBeActive
//		dataLog.requestedOutputTo
//		dataLog.requestedContent
//
//  If "should be active" is TRUE, this routine guarantees valid values for
//			requestedOutputTo and requestedContent.
//  If "should be active" is FALSE, the req variables might be invalid or undefined.
// ------------------------------------------------------------------------------------------------
static void summarizeCurrentDataLogNeeds()
{
	//  S u m m a r i z e   C u r r e n t   R e q u e s t s
	//  Reset or power loss pending?  Shut down & close files ASAP!

	if ( (ocSystemShutdownRequested == TRUE) || (dataLog.restartRequested == TRUE) )
	{
		dataLog.shouldBeActive = FALSE;
	}
	//  Manual Report Override?  (via the USB Reports menu, even if datalogging is off)
	else if ( dataLog.usbManualReportOverride == TRUE )
	{
		dataLog.shouldBeActive = TRUE;					//  Momentary USB override to print reports
		dataLog.requestedOutputTo = dlout_USB_FILE;

		if ( dataLog.needToDoSummaryReport == TRUE )
		{
			dataLog.requestedContent = dlc_SUMMARY_REPORT;
		}
		else
		{
			dataLog.requestedContent = dlc_ACTIVITY_LOG_REPORT;
		}
	}
	// Else if we are in Mfg Mode, don't do data logging to USB.  Events still get logged into the
	// internal Activity Log, but we don't write log files to USB while in Mfg Mode.
   else if ( prog_mode_active == MFG_MODE )
	{
		dataLog.shouldBeActive = FALSE;					//  Don't write log files to USB while in Mfg.
	}
	// Else if we have a "DoNotLog.txt" file on the USB stick, we won't do *automatic* data logging to it.
	// (i.e. no log files or lab files.) Manually requesting a report will work fine: already handled above.
	else if ( (sys2.dataLogOutputTo == dlout_USB_FILE) && (dataLog.doNotLogToThisUsb == TRUE) )
	{
		dataLog.shouldBeActive = FALSE;
	}
	//  No USB *override* -- If "LAB" data, to USB drive: we stop logging if fryer is off.
	else if ((sys2.dataLogContent == dlc_LAB_DATA) && (sys2.dataLogOutputTo == dlout_USB_FILE) && 
				(bothVatsAreOff))
	{
		dataLog.shouldBeActive = FALSE;
	}
	//  No USB *override* -- see what is programmed in the sys settings
	else if ( (sys2.dataLoggingEnabled == TRUE) && (sys2.dataLogOutputTo <= dlout_MAX_VALUE) )
	{
		dataLog.shouldBeActive = TRUE;					//  Normal datalogging is programmed on
		dataLog.requestedOutputTo = sys2.dataLogOutputTo;

		if ( dataLog.needToDoSummaryReport == TRUE )	//  Could have a non-USB report override request
		{															//  (print report to RS-232, for example)
			dataLog.requestedContent = dlc_SUMMARY_REPORT;
		}
		else if ( dataLog.needToDoActivityLogReport == TRUE )
		{
			dataLog.requestedContent = dlc_ACTIVITY_LOG_REPORT;
		}
		else														//  Else do whatever content is programmed
		{
			dataLog.requestedContent = sys2.dataLogContent;
			if ( dataLog.requestedContent > dlc_MAX_PROG_VALUE )
			{
				dataLog.requestedContent = dlc_MAX_PROG_VALUE;
			}
		}
	}
	else															//  Else datalogging programmed off
	{
		dataLog.shouldBeActive = FALSE;
	}
   //  (NOTE: The above code assures VALID values for reqOutputTo and reqContent.)
}



// ------------------------------------------------------------------------------------------------
//  u p d a t e   U s b   D r i v e   S t a t u s
//  This routine monitors whether the USB flash drive is present or not.
//  This routine sounds an appropriate tone on insertion or removal of the drive.
//  "dataLog.usbDriveReady" indicates the drive is physically present and enumerated and
//  ready for use.  This status is not related in any way to the unmount sequence.  Even while
//  an unmount is in process, the drive is "ready" until it is removed.  In fact, the change
//  from "ready" to "not ready" is what signals the drive has been pulled and the unmount is
//  complete.
// ------------------------------------------------------------------------------------------------
static void updateUsbDriveStatus( void )
{
	uint16_t prevHccResult;

	uint16_t fileExistsResult;						// We'll do "get file date" to see if "DoNotLog.txt" exists.
	unsigned short fileDate, fileTime;			// Throw-away variables -- don't really care about values.

	//  Check the status of the USB flash drive
	prevHccResult = dataLog.usbDriveHccResult;
	dataLog.usbDriveHccResult = f_checkvolume( DRV_B );

	if ( dataLog.usbDriveHccResult == F_NO_ERROR )
	{
		if ( dataLog.usbDriveReady == FALSE )
		{
			alog_add_to_activity_log(0, LOG_USB_DRIVE, usb_FOUND_IT, dataLog.usbDriveHccResult );

			if ( SongIsPlaying == FALSE )
			{
				start_song( usb_found_song );
			}

			// See if "DoNotLog.txt" exists on this USB drive.  If so, no automatic logging to it.
			// "get file time date" function is probably simplest way to test if file exists.
			fileExistsResult = f_gettimedate(DONOTLOG_FILENAME, &fileTime, &fileDate);
			dataLog.doNotLogToThisUsb = (fileExistsResult == F_NO_ERROR) ? TRUE : FALSE;
		}
		dataLog.usbDriveReady = TRUE;		// drive present and ready for use
	}
	else
	{
		if ( (dataLog.usbDriveReady == TRUE) && (SongIsPlaying == FALSE) )
		{
			start_song( usb_lost_song );
		}

		if ( (dataLog.usbDriveReady == TRUE) || (dataLog.usbDriveHccResult != prevHccResult) )
		{
			alog_add_to_activity_log(0, LOG_USB_DRIVE, usb_LOST_IT, dataLog.usbDriveHccResult );
		}

		if ( dataLog.usbDriveHccResult == F_ERR_CARDREMOVED )
		{
			dataLog.usbUnmountTmr10Hz = 0;	// (drive pulled ==> unmount completed)
		}
		dataLog.usbDriveReady = FALSE;	// drive missing, or present but with problems
	}

}



// ------------------------------------------------------------------------------------------------
//  u p d a t e U s b U n m o u n t S t a t u s 1 0 H z
//  This routine takes care of managing and sequencing requests to unmount (remove) the drive.
//  The usbUnmountTmr10Hz is decremented when appropriate (after all files closed) if
//  an unmount operation is currently in progress.  The end result of this routine is to
//  continually update the value of the "usbOkToRemove" flag -- TRUE or FALSE as appropriate.
// ------------------------------------------------------------------------------------------------
static void updateUsbUnmountStatus10Hz( void )
{
	//  USB Unmount Request:  User can request opportunity to remove the USB drive.
	//	 Once USB files are closed, the opportunity timer counts down.  See Note 1 & Note 2.
	if ( (dataLog.usbUnmountTmr10Hz > 0) && (dlFile.isOpen == FALSE) )
	{
		dataLog.usbUnmountTmr10Hz--;
	}

	//  "OkToRemove" only if file currently closed & unmount tmr is: 0 < tmr < OkToRemove.
	//  See Note 2 below for details about how the "ok to remove" timing works.
	if ( (0 < dataLog.usbUnmountTmr10Hz) && (dataLog.usbUnmountTmr10Hz < USB_OK_TO_REMOVE_10THS)
			 && (dlFile.isOpen == FALSE) )
	{
		dataLog.usbOkToRemove = TRUE;
	}
	else
	{
		dataLog.usbOkToRemove = FALSE;
	}
}

//  Note 1:  UNMOUNT USB DRIVE
//  User can request opportunity to remove the USB drive.  Request causes the "unmount tmr" to be
//  loaded with an opportunity timer (i.e. 60 seconds or so).  If we are actively logging data to
//  the USB drive, this request (seeing unmountTmr > 0) instructs logging routines to immediately
//  shutdown/close files and return to the datalogging "off" state.  Once files are closed, we
//  signal "please wait" for a few seconds to make sure data is written to the media, then we
//  signal "ok to remove" and we decrement the opportunity timer.
//
//  If drive still present when unmount opportunity tmr expires, we re-activate data logging and
//  we resume logging data to the USB files.  This is intentional.  We were concerned that if the
//  user *accidentally* activated the unmount feature, or didn't understand what he was doing,
//  that the drive would be unmounted indefinitely, waiting for removal, and that we could then
//  stop logging data (for days or weeks) even though the drive was still there.
//
//  If datalogging is actively logging data to something *other* than the USB drive, then there
//  are no open files on the USB drive and the "ok to remove" flag is signaled immediately.
//  Data logging to RS-232, for example, is completely uninterrupted and unaffected
//  by the unmount request.

//  Note 2:  PLEASE WAIT...  OK TO REMOVE...
//  A 3-second "Please Wait" period is built into the top end of the unmount timer, to give time
//  for the file routines to finish writing the data to the media after the files have been closed.
//  If we want a 60-second OkToRemove period, we actually load the timer with 63 seconds.
//  Once the files are closed, the timer begins counting down from 63 seconds.  OkToRemove is
//  still held at FALSE until the timer counts down to 60 seconds, then it is set TRUE until the
//  timer counts down to 0 seconds, at which point OkToRemove is set FALSE again.



// ------------------------------------------------------------------------------------------------
//  D o   O f f   S t a t e   1 0 H z
//  This state executed at power up.  Remains in this state if the data logging feature is
//  turned off in the system settings.  Else if data logging is turned on, this state automatically
//  transitions to the "initializing" state.
// ------------------------------------------------------------------------------------------------
static void doOffState10Hz( void )
{
	//  INITIALIZE:  Did we just arrive in this state?
	if ( dataLog.subState == 0 )
	{
		dataLog.stateClk10Hz = 0;
		dataLog.subState = 1;
	}

	//  If doing a datalog "restart": we made it back to OFF state, reset the flag.
	//  If datalogging is enabled, we will reactivate it *next* time here (not this time).
	//  The code that summarizes the "shouldBeActive" status must change it back to TRUE.
	if ( dataLog.restartRequested == TRUE )
	{
		dataLog.restartRequested = FALSE;
		dlResetDataLogTimeStamp();				//  Reset timestamps to 0 for restart
	}

	//  TRANSITIONS: Time to transition to another state?
	//  (Note: "Should Be Active" gets reset to FALSE if pwr loss or system shutdown is pending)
	if ( dataLog.shouldBeActive == FALSE )
	{
		//  Stay here in "OFF" state -- no data logging activity currently requested,
		//  or a system shutdown or power loss is pending and we don't want to start anything.
		ocDataLogShutdownOk = TRUE;
	}
	else if ( (dataLog.requestedOutputTo == dlout_USB_FILE)
			&& (dataLog.usbUnmountTmr10Hz > 0) )
	{
		//  Stay here in "OFF" state.  Output = USB, but user has asked to unmount
		//  the USB drive so we need to keep files closed -- don't start anything.
	}
	else
	{
		dataLog.state = dls_OPENING;		//  ...activate the data logger, open com port or file, etc.
		dataLog.subState = 0;
	}


	//  PROCESSING: If staying here, process current state
	if ( dataLog.state == dls_OFF )
	{
		//  Nothing else to do while data logging is off?
	}

}

//  Note 1: If we want USB data logging activated, we will transition from OFF to OPENING even if
//  no USB drive is present.  This lets us go to the "try to open" state, where the outputStatus
//  can now be set to "NO DRIVE" -- indicating we are *trying* to open data logging but can't.



// ------------------------------------------------------------------------------------------------
//  D o   O p e n i n g   S t a t e   1 0 H z
//  This state attempts to open the specified output stream -- i.e. RS232, RS485, or a file on
//  a USB flash drive.  Remains in this state until the output stream is successfully opened and
//  is ready to receive data log output, at which point it transitions to the "logging" state.
//  This state transitions directly to the "shutting down" state if the programmed output stream
//  selection changes, or if an imminent power loss or system shutdown is indicated.
// ------------------------------------------------------------------------------------------------
static void doOpeningState10Hz( void )
{
	//  INITIALIZE:  Did we just arrive in this state?
	if (dataLog.subState == 0)
	{
		dataLog.stateClk10Hz = 0;
		dataLog.outputTo = dataLog.requestedOutputTo;		//  RS232?  RS485?  USB File?
		dataLog.outputStatus = dlos_INITIALIZING;

		dataLog.text[0] = '\0';				//  Show the text array as "empty" / unused
		dataLog.textItemCount = 0;

		dataLog.paused = 0;

		dataLog.subState = 1;
	}

	//  TRANSITIONS: Time to transition to another state?

	//  If data logging system no longer needed, pwr loss/reset pending*, or output destination
	//	 has changed, we need to shut down and return to OFF state.  If still active but different
	//	 output, we'll immediately re-activate data logging and try to open the other output.
	if ( (dataLog.shouldBeActive == FALSE)
			|| (dataLog.requestedOutputTo != dataLog.outputTo) )
	{
		dataLog.state = dls_SHUTTING_DOWN;		// ...begin shutting down the data logger
		dataLog.subState = 0;						//      (flush files, close files, etc.)
	}
	//  Else if USB and user asking to unmount/remove the flash drive, need to shut down --> OFF.
	//  Else if drive is not present, we *stay here* in "opening" state w/ outputStatus = No Drive.
	else if ( (dataLog.outputTo == dlout_USB_FILE) && (dataLog.usbUnmountTmr10Hz > 0) )
	{
		dataLog.state = dls_SHUTTING_DOWN;		// ...shut down, close files, etc.
		dataLog.subState = 0;
	}

	//  PROCESSING: If staying here, process current state
	if ( dataLog.state == dls_OPENING )
	{
		tryToOpenOutput();

		if ( dataLog.outputStatus == dlos_READY )
		{
			dataLog.state = dls_LOGGING;
			dataLog.subState = 0;
		}
	}

}

//  *Note: "Should Be Active" gets reset to FALSE if pwr loss or system shutdown is pending.



// ------------------------------------------------------------------------------------------------
//  D o   L o g g i n g   S t a t e   1 0 H z
//  This state is used for actively logging data to the specified outputs stream (RS232, RS485,
//  or a file on the USB flash drive).  The output stream must already be open and ready to go.
//  This state transitions to the "shutdown" state if a pending power loss or system shutdown
//  is indicated, or if the datalogging feature is turned off, or if the programmed datalog output
//  stream is changed to a different selection.
// ------------------------------------------------------------------------------------------------
static void doLoggingState10Hz( void )
{
	int16_t		cmdChar;				//  In rs-232 or rs-485: user pressed a key on PC? (-1 if no)
	uint8_t		specialTriggerRequested;
	uint16_t  	i;        			//  activity log index, 0..4999 (if 5000 slot activity log)
	uint8_t		eitherReportRequestedAtEntry;	//  On entry, is Summary or ALog report being requested?
	
	//  BASIC DATA LOGGING OPERATION:
	//  1. The dataLog.text[] array is used for constructing the next "line" of data -- which
	//     can actually be several lines of data depending on how many CR's it holds.
	//     A NUL in the first char (text[0]) indicates the text array is empty and available.
	//  2. When appropriate, and if the text array is empty, we write the next line of data into
	//     the dataLog.text[] array.  This can be triggered by a simple time delay, by a change
	//     in the heat output, by a new "unlogged" event in the Activity Log, etc.
	//  3. That line of data stays in the text[] array until the comm buffer or file buffer
	//     is able to receive it.
	//  4. Once the text[] is sent to the buffer, we reset the text array to "empty" and make
	//     it available for building the next line of data to be logged.


	//  INITIALIZE:  Did we just arrive in this state?
	if ( dataLog.subState == 0 )
	{
		dataLog.stateClk10Hz = 0;
		dataLog.content = (DataLogContent)(dlc_MAX_VALUE+1);	//  Invalid value -- forces "init new content" below

		dataLog.text[0] = '\0';					//  Reset the text array to "empty"
		dataLog.textLength = 0;
 		dataLog.textItemCount = 0;

		dlResetDataLogTimeStamp();				//  Reset timestamp and first trigger to 0 seconds
		dlFile.unsavedClk10Hz = 0;				//  Used if writing to USB file
		resetActivityLogTrackingInfo();		//  If doing Activity Log Report, reset variables
                                          //  (ALog report could be manually requested at any time)
		dataLog.paused = 0;
		dataLog.subState = 1;
	}

	//  Remember if any report flags were set when we entered here.  If so, and if no flags are set when
	//  we exit here, it must mean that we just completed the report: set report status to "completed".
	eitherReportRequestedAtEntry = dataLog.needToDoSummaryReport || dataLog.needToDoActivityLogReport;	

	
	//  TRANSITIONS: Time to transition to another state?

	//  If data logging system no longer needed, pwr loss/reset pending*, or output destination
	//	 has changed, we need to shut down and return to OFF state.  If still active but different
	//	 output, we'll immediately re-activate data logging and try to open the other output.
	if ( (dataLog.shouldBeActive == FALSE) || (dataLog.requestedOutputTo != dataLog.outputTo) )
	{
		dataLog.state = dls_SHUTTING_DOWN;		// ...begin shutting down the data logger
		dataLog.subState = 0;						//      (flush files, close files, etc.)
	}
	//  Special USB needs: Shutdown if flash drive pulled, or need to start logging to new file, etc.
	else if ( (dataLog.outputTo == dlout_USB_FILE) && (usbFileNeedsShutdown()) )
	{
		dataLog.state = dls_SHUTTING_DOWN;		// Drive issues: shut down, close file, etc.
		dataLog.subState = 0;
	}
	// >>> ELSE IF PROBLEM COMM PORT: GO TO SHUT DOWN???  OR IMMEDIATE FORCE CLOSED?


	//  PROCESSING: If staying here, process current state
	if ( dataLog.state == dls_LOGGING )
	{
		//  Key input? (i.e. rcvd a "key" or command via RS-232, etc)
		cmdChar = getCmdCharFromInput();
		if ( (cmdChar == '0') || (cmdChar == 'Z') || (cmdChar == 'z') )
		{
			dataLog.needToWriteLabels = TRUE;
			dlResetDataLogTimeStamp();				//  Reset timestamp and first trigger to 0 seconds
			dataLog.paused = 0;
		}
		else if ( (cmdChar == 'L') || (cmdChar == 'l') )
		{
			dataLog.needToWriteLabels = TRUE;
			dataLog.paused = 0;
		}
		// Make sure pause never occurs when writing to USB.
		else if (dataLog.outputTo == dlout_USB_FILE)
		{
			dataLog.paused = 0;
		}
		else if ( (cmdChar == 'P') || (cmdChar == 'p') || (cmdChar == ' ') )
		{
			// Toggle paused state.
			if (dataLog.paused == 0) dataLog.paused = 1;
			else dataLog.paused = 0;
		}
		
		//  R e q u e s t e d   C o n t e n t ?
		//  Do we have a new content request?  Different from what we were printing?
		//  If so, change over to the new content, initialize for new content as needed, etc.
		if ( dataLog.requestedContent != dataLog.content )
		{
			activateNewContent( dataLog.requestedContent );  // Activate NEW content (validated)
		}

		//  O u t p u t
		//  If we need to write column labels, do them first & try to send to output.
		//  Chances are we can then ALSO do a line of data log data during this same call here.
		if ( (dataLog.needToWriteLabels) && (dataLog.text[0] == '\0') )
		{
			writeColumnLabelsToDataLogText();
			dataLog.needToWriteLabels = FALSE;
		}

		//  If something is waiting in text string (labels? or possibly data from LAST time here),
		//	 try to send it to the output buffer.  If successful, makes the text available again.
		if ( dataLog.text[0] != '\0' )
      {
			tryToSendDataLogTextToOutput();
		}

		//  If the text string is currently empty, see if we have something to log now
		if ( dataLog.text[0] == '\0' )
		{
			if (dataLog.paused != 0)
			{
				if (dataLog.paused == 1)
				{
					// Send out PAUSED message one time.
					put_ptr = dataLog.text;
					put_text( "PAUSED!" );
					//  Finish with carriage return and linefeed
					*put_ptr++ = '\r';		//  CR
					*put_ptr++ = '\n';		//  LF
					*put_ptr = '\0';
					dataLog.textLength = put_ptr - dataLog.text;
					dataLog.paused = 2;
				}	
			}
			else
			{
				uint8_t loopCount;

				// Text is available: See if it's time to write another line of data
				switch ( dataLog.content )
				{
				case dlc_LAB_DATA:
					// Lab Data triggered by specified time interval,
					// or *optionally* can be triggered by TRUE returned from checkLabSpecialTrigger.
					specialTriggerRequested = checkLabSpecialTrigger();

					if ( dataLog.timeStampSeconds >= dataLog.timeStampTrigger )
					{
						dataLog.textLength = writeLabData(dataLog.text, dataLog.timeStamp10Hz);
						dataLog.timeStampTrigger = dataLog.timeStampSeconds + sys2.dataLogPeriodSeconds;
					}
					else if ( specialTriggerRequested )
					{
						dataLog.textLength = writeLabData(dataLog.text, dataLog.timeStamp10Hz);		// (see Note 1 below)
					}
					break;

				case dlc_ACTIVITY_LOG:
					// If any unreported events, retrieve the oldest one and log it.
					// Write up to 10 lines of Activity Log data each time here (limited to 10 *loops*).
					loopCount = 0;
					while ( (alogUnloggedEventsCount > 0) && (loopCount < 10) )
					{
						if (dataLog.text[0] == '\0')	// If datalog.text is empty (previous sent), get next line.
						{
							if (dataLog.needToWriteLabels)	// Call to "writeActivityLogItem" can set labels flag.
							{											// Could loop 10 times here, do label after 7th, etc)
								writeColumnLabelsToDataLogText();
								dataLog.needToWriteLabels = FALSE;
							}
							else
							{
								i = getIndexOfOldestUnloggedEvent();
								dataLog.textLength = writeActivityLogItem( dataLog.text, i );
								alogUnloggedEventsCount--;
							}
						}
						if (dataLog.text[0] != '\0')
						{
							tryToSendDataLogTextToOutput();
						}
						loopCount++;
					}
					break;

				case dlc_SUMMARY_REPORT:
					// Manually requested report: If any events left, retrieve the oldest one and log it.
					// Write up to 10 lines of Report data each time here (limited to 10 *loops*).
					loopCount = 0;
					while ( (dataLog.needToDoSummaryReport == TRUE) && (loopCount < 10) )
					{
						if (dataLog.text[0] == '\0')	// If datalog.text is empty (previous sent), get next line.
						{
							writeSummaryReportItemToDataLogText();
						}

						if (dataLog.text[0] != '\0')	// If something to print, show we are printing the report.
						{
							tryToSendDataLogTextToOutput();
							dataLog.reportStatus = dlrs_PRINTING_SUMMARY_REPORT;
						}
						else									// Else empty string => done, cancel the "do report" flag.
						{
							dataLog.needToDoSummaryReport = FALSE;		//  All done printing summary report
						}

						loopCount++;
					}
					break;

				case dlc_ACTIVITY_LOG_REPORT:
					// Manually requested report: If any events left, retrieve the oldest one and log it.
					// Write up to 10 lines of Activity Log data each time here (limited to 10 *loops*).
					loopCount = 0;
					while ( (alogUnreportedEventsCount > 0) && (loopCount < 10) )
					{
						if (dataLog.text[0] == '\0')	// If datalog.text is empty (previous sent), get next line.
						{
							if (dataLog.needToWriteLabels)	// Call to "writeActivityLogItem" can set labels flag.
							{											// Could loop 10 times here, do label after 7th, etc)
								writeColumnLabelsToDataLogText();
								dataLog.needToWriteLabels = FALSE;
							}
							else
							{
								i = getIndexOfOldestUnreportedEvent();
								dataLog.textLength = writeActivityLogItem(dataLog.text, i);
								alogUnreportedEventsCount--;
							}
							dataLog.reportStatus = dlrs_PRINTING_ACTIVITY_LOG;	// adding A-Log records to the report
						}
						if (dataLog.text[0] != '\0')
						{
							tryToSendDataLogTextToOutput();
						}
						loopCount++;
					}

					if (alogUnreportedEventsCount == 0)
					{
						dataLog.needToDoActivityLogReport = FALSE;			// all done printing A-Log report
					}
					break;
					
				default:
					break;
				}
			}
		}
			
		// If anything is waiting in text string, see if we can send it to the output buffer.
		// If successful, makes the dataLog.text string empty (available) again.
		if ( dataLog.text[0] != '\0' )
      {
			tryToSendDataLogTextToOutput();
		}

		// FILE ERROR?  Need a way to detect here and to bail out or retry, etc.

		// FLUSH?  If outputting to file: periodically flush the file to force actual write to media.
		//  >>> IMPROVE THIS: Monitor actual "unsaved" status, flush only if we have data.
		if ( (dataLog.outputTo == dlout_USB_FILE)
			 		&& (dlFile.unsavedClk10Hz >= DATALOG_AUTOFLUSH_10THS) )    // (probably ~10 sec)
		{
			dlFile.hccResult = f_flush( dlFile.handle );
			dlFile.unsavedClk10Hz = 0;
		}
	}

	//  On exit: if we had a report request on entry, and now we have no report requests, we must have
	//  just now completed the report: set the report status to "completed"
	if ( (eitherReportRequestedAtEntry)
		 	&& (dataLog.needToDoSummaryReport == FALSE) && (dataLog.needToDoActivityLogReport == FALSE) )
	{
		dataLog.reportStatus = dlrs_REPORT_COMPLETED;
	}

}

//  *Note: "Should Be Active" gets reset to FALSE if pwr loss or system shutdown is pending.

//  Note 1:
//  If logging LAB data only because of Ht/Pr change, don't update "timestamp trigger" value.
//  This allows regular logging intervals to continue, i.e. at time = 0, 5, 10, 15, etc.




// ------------------------------------------------------------------------------------------------
//  u s b F i l e N e e d s S h u t d o w n
//  If we are logging to a USB File, there are several situations that may require us to shut down
//  the data logging.
//
//  In some cases, the shutdown is just momentary and we will re-enable data logging almost
//  immediately.  For example, if we need to start logging into a new file name, because we have
//  just rolled to a new month, we will request a shutdown here, but once we get back to OFF mode
//  we will immediately restart data logging, with the new file name.
//
//  In other cases, the shutdown may be a longer duration.  For example, if the USB drive is
//  missing (or not functioning correctly) we need to shut down and keep datalogging off until
//  a functioning flash drive is found.  Likewise, if an "unmount" request has been made, we
//  shut down datalogging so that all files are closed before the user removes the drive.
//
//  returns:  TRUE if we need to request a shutdown of the data logging system, else FALSE
// ------------------------------------------------------------------------------------------------
static uint8_t usbFileNeedsShutdown( void )
{
	uint8_t	shutdownNeeded;

	shutdownNeeded = FALSE;

	//  Immediate shut down if drive already pulled/error
	if ( dataLog.usbDriveReady == FALSE )
	{
		shutdownNeeded = TRUE;				//  Flashdrive missing -- shut down immediately
	}

	//  "Almost immediate" shut down if user *wants* to remove (unmount) drive:
	//  We'll allow a few more items to be logged, so "remove request" itself gets saved to USB file.
	if ( dataLog.usbUnmountTmr10Hz > 0 )
	{
		if ( (dataLog.content == dlc_ACTIVITY_LOG)
				&& ((alogUnloggedEventsCount > 0) && (alogUnloggedEventsCount <= 10)) )
		{
			//  Activity logging, and only have 1..10 events left -- keep logging 1 more second
		}
		else if ( (dataLog.content == dlc_ACTIVITY_LOG_REPORT)
				&& ((alogUnreportedEventsCount > 0) && (alogUnreportedEventsCount <= 10)) )
		{
			//  Activity log report, and only have 1..10 events left -- keep logging 1 more second
		}
		else
		{
			shutdownNeeded = TRUE;			// Shut down, close files, so user can remove flashdrive
		}
	}

	//  If ACTIVITY mode: once per minute, check to see if we need to be logging to a new file name.
	//       i.e. automatically change to new file when rolling to new month, etc.
	if ( (dataLog.newMinuteFlag == TRUE) && (sys2.dataLogContent == dlc_ACTIVITY_LOG)
				&& (dataLog.usbManualReportOverride == FALSE)
				&& (currentDlFileNameStillOk() == FALSE) )						//  (See Note 1 below)
	{
		shutdownNeeded = TRUE;				// Shut down, then immed re-open with new filename
	}												// (Probably just rolled to a new month)

	return shutdownNeeded;
}

//  NOTE 1:
//  When deciding whether or not to automatically switch to a new file, we examine the
//  PROGRAMMED data content setting -- not the currently active data content option.
//  If we are set for LAB mode, the user *can* request a report to be printed.  In such a
//  situation we may momentarily be printing Activity content or Report content, but we want
//  to keep the policy that we continue logging into the same filename we started with.




// ------------------------------------------------------------------------------------------------
//  a c t i v a t e N e w C o n t e n t
//
//  Takes care of initializing, as needed, for the content specified by dataLog.content.
//  This may include initializing indices, requesting column labels to be generated, etc.
// ------------------------------------------------------------------------------------------------
static void activateNewContent( DataLogContent requestedContent )
{
	dataLog.content = requestedContent;

	if ( dataLog.content == dlc_SUMMARY_REPORT )
	{
		repInitSummaryReport( dataLog.reportType );	//  Init new Summary Report
		dataLog.textItemCount = 0;
		dataLog.needToWriteLabels = FALSE;				//  (no column labels for summary report)
	}

	else if ( dataLog.content == dlc_ACTIVITY_LOG_REPORT )
	{																		//  Else if activity log REPORT &&
		if ( dataLog.requestedActivityLogEvents != 0 )		//  and specific number of events
		{																	//  were requested, set the count
			alogUnreportedEventsCount = dataLog.requestedActivityLogEvents;
			dataLog.requestedActivityLogEvents = 0;
		}
		dataLog.needToWriteLabels = TRUE;         //  Print activity log labels
		dataLog.textItemCount = 0;
	}

	else // LAB.
	{															//  Else any other content change:
		dataLog.needToWriteLabels = TRUE;			//  at least print new column labels
		dataLog.textItemCount = 0; 
	}
}

// Note:  If dataLog.requestedActivityLogEvents = 0 then the alogUnreportedEventsCount
// value is left alone.  The alogUnreportedEventsCount is incremented as new events are
// added to the activity log.


// ------------------------------------------------------------------------------------------------
//  D o   S h u t t i n g   D o w n   S t a t e   1 0 H z
//  This state initiates and continues the "shut down" activities needed to finish logging the data
//  that has already been committed to the dataLog.text[] array and the data that is already
//  waiting in the output stream's file buffer or transmit buffer.  Once this data has been
//  successfully written or transmitted, the output stream (com port or file) is closed and this
//  state transitions to the "off" state.  If the committed output data isn't finished within a
//  certain amount of time, this state gives up and forces the output stream closed.  In such a
//  situation some of the committed data already in the various buffers may be lost.
// ------------------------------------------------------------------------------------------------

#define MAX_SHUTDOWN_DELAY_10THS (5*10)	//  Hanging here for 5+ seconds? Give up and force OFF.

static void doShuttingDownState10Hz( void )
{
	// SHUTTING DOWN:
	// We are trying to shut down the system and close the file or communications port so we can
	// transition to the OFF state.  However, we will try to still log the data already committed
	// to the dataLog text[] string or already waiting in the comm or file buffer.  If such data
	// still is not written after a certain time, we will give up and FORCE the transition to OFF.


	// INITIALIZE:  Did we just arrive in this state?
	if (dataLog.subState == 0)
	{
		dataLog.stateClk10Hz = 0;		//  We use clk to time "max wait for shutdown"
		dataLog.subState = 1;
	}

	// PROCESSING:
	// If something still waiting in local text string, see if we can send it to the output buffer.
	// If successful, resets dataLog.text to empty (available) again.
	if ( dataLog.text[0] != '\0' )
	{
		tryToSendDataLogTextToOutput();
	}

   //  If nothing waiting in local text string, try to close the output file or comm link
	//  as soon as all the data we've sent to it has been written or has been transmitted.
	if ( dataLog.text[0] == '\0' )
	{
   	tryToCloseOutput();
	}

	//  TRANSITIONS: Time to transition to another state?
	if ( dataLog.outputStatus == dlos_CLOSED )
	{
		dataLog.state = dls_OFF;
		dataLog.subState = 0;
	}
	else if ( dataLog.stateClk10Hz >= MAX_SHUTDOWN_DELAY_10THS )
	{
		forceOutputClosed();
		dataLog.state = dls_OFF;
		dataLog.subState = 0;
	}

}


// ------------------------------------------------------------------------------------------------
//  u p d a t e   D a t a   L o g   P u b l i c   I n f o
//  Updates the public "dataLogInfo" structure with info taken from the private data structures and variables 
//  that are used to run the actual data log features.  These variables are normally used only for diagnostic
//  displays, though they may be used for other purposes as well.
//
//  To avoid repeated, redundant copying of the filename from the dataLog struct to the public dataLogInfo
//  struct, the public filename text is changed directly by the file open routine.  Once the file is opened,
//  the filename won't change further -- at least until we close it and circle around and open a new file.
// ------------------------------------------------------------------------------------------------
static void updateDataLogPublicInfo( void )
{
	//  Copy data log state info into the public "dataLogInfo" variables.
	//  These variables let a progress display routine show the status of the data log system and
	//  what it is currently doing, without risking the exposure of the "real" state variables.
	dataLogInfo.state = dataLog.state;
	dataLogInfo.subState = dataLog.subState;
	dataLogInfo.outputTo = dataLog.outputTo;
	dataLogInfo.outputStatus = dataLog.outputStatus;
	dataLogInfo.content = dataLog.content;

	//  USB flashdrive status
	dataLogInfo.usbDriveReady = dataLog.usbDriveReady;
	dataLogInfo.usbDriveHccResult = dataLog.usbDriveHccResult;

	//  UnmountTmrSecs is ROUNDED UP version of UnmountTmr10ths!  Simplifies display routines.
	//  TimerSecs start at 60, won't decr to 59 until we reach 59.0, etc.  (See Note 1 below)
	dataLogInfo.usbUnmountSecs = (dataLog.usbUnmountTmr10Hz+9) / 10;
	dataLogInfo.usbOkToRemove = dataLog.usbOkToRemove;
	dataLogInfo.usbManualReportOverride = dataLog.usbManualReportOverride;

	//  Note: dataLogInfo.textSnapshot[] is updated whenever we write into dataLog.text[];

	//  File info updated only if we are doing USB file output
	if ( dataLog.outputTo == dlout_USB_FILE )
	{
		//  Note: "dataLogInfo.fileName" is updated directly by tryToOpenDlFile() when we open (or try to open)
		//  the datalog file.  Once the file is opened, the name won't change, so no need to keep copying
		//  the same filename text from the dataLog struct to the the public dataLogInfo struct, over and over.
		//			memcpy( dataLogInfo.fileName, dlFile.name, sizeof(dataLogInfo.fileName) );
		
		dataLogInfo.isOpen = dlFile.isOpen;
	   dataLogInfo.filePosn = dlFile.filePosn;
  		dataLogInfo.hccFileResult = dlFile.hccResult;
  		dataLogInfo.hccFileHandle = (uint32_t)dlFile.handle;	// Copy pointer address as a simple number
	}

}

//  Note 1: UNMOUNT TIMER AS SECONDS
//  UnmountTmrSecs is ROUNDED UP version of UnmountTmr10ths!  This simplifies display routines.
//  By adding '9' (i.e. 9/10ths) before truncated division, the timer loaded with 600 10ths will
//  show 60 seconds for a full second before dropping to 59 seconds.  At the bottom end, the count
//  will show 1 second remaining until the timer 10ths actually hit 0 (i.e. 0.0).
//
//  	60.0 .. 59.1  ==>  60 secs;
//		59.0 .. 58.1  ==>  59 secs;
// 	 2.0 ..  1.1  ==>   2 secs;
//  	 1.0 ..  0.1  ==>   1 secs;
//     0.0          ==>   0 secs;


// ------------------------------------------------------------------------------------------------
//  T r y   T o   O p e n   O u t p u t
//  This routine attempts to open the data log output stream as specified by the already
//  established dataLog.outputTo value.  (This routine DOES NOT monitor sys2.dataLogOutputTo.)
//  If the output stream is successfully opened, the dataLog.outputReady status is changed to TRUE.
// ------------------------------------------------------------------------------------------------
static void tryToOpenOutput( void )
{
	if ( dataLog.outputTo == dlout_RS232 )
	{
		rs232OpenComPort();				//  >>> Eventually should send BAUD, DATA BITS, PARITY, STOP
		dataLog.outputStatus = dlos_READY;
	}
	else if ( dataLog.outputTo == dlout_USB_FILE )
	{
		tryToOpenDlFile();	//  If successful, sets dataLog.outputStatus to dlos_READY,
	}								//  else outputStatus = dlos_NO_DRIVE or dlos_FILE_ERROR, etc.
	else 	// invalid "output to" setting?
	{
		dataLog.outputStatus = dlos_INVALID_OUTPUT_TO;
	}
}



// ------------------------------------------------------------------------------------------------
//  C o n s t r u c t   D L   F i l e   N a m e
//  Create the appropriate filename for the datalog file, in the char array passed here.
//  This could be the actual filename, or could be a "trial" filename to see if it's time
//  for us to shut down and re-open with a new filename (date changed, s/n changed, etc.)
//
//  "ddChar" = 0 ==> install the actual day of the month & hours-minutes into the filename.
//           = '*' (example) ==> install '*' chars in place of the actual day value.
//					(any char other than 0 can be used to request dummy chars for day/time)
//
//  The day of the month characters in the filename indicate the date that the file was created.
//  Normal, non-LAB operation of the datalog file is to keep using the same file as before,
//  day after day, as long as everything matches (serial number, year, month, ".csv") EXCEPT for
//  the date (day of the month) and time chars.  Typically, we change to a new filename only if
//  the serial number, the year, or the month changes, or if the old file is no longer found.
//
//  For example, file "AE1301015-1306-01-0815.csv" created on Jun 1, 2013, at 8:15 in the morning.
//  On June 2, we keep using the old file because it is still the same fryer, same year, and same
//  month.  On June 3, we keep using the old file, etc.  We'll keep using the old file -- as long
//  as we can open it -- until the month rolls over to 1307.
//
//  The option to specify dummy chars for the DD date chars in the filename is a convenience
//  to let us create a trial filename purely for testing for a match to everything else.
//  We can create a test filename with *'s for the day & time digits, then compare that test
//  filename to the existing filename: if everything other than the *'s match, we'll keep using
//  the old filename -- at least if the old file is still there and we can open it.
// ------------------------------------------------------------------------------------------------
static void constructDlFileName( char * fileName, char ddChar )
{
   char		c;
	uint8_t  i;

	//  Typical filename format:  "BH1801017-C2-200916-1526-log.csv"

	//  BH 18 01 017 - C2 - 20 09 16 - 15 26 -log.csv
	//	  (spaces added for clarity)			 	Serial Number = Prefix "BH", YY, MM, SEQ,
	//														followed by control position C1..C5
	//														followed by today's year, month, day
	//														followed by hhmm file was created,
	//														followed by "rep" (report) or "lab" or "log"
	//													 	followed by .csv "Comma Separated Values" extension

	put_ptr = &fileName[0];

	//  Filename always starts with Fryer Serial Number
	for ( i = 0; i < FRYER_SERIAL_NUMBER_CHARS; i++ )
	{
		//  Copy serial number chars into the filename -- but only if char is valid alpha, digit,
		//  '+', '-', etc.  Don't include if blank, '.', or anything that might mess up filename.
		c = sys1.fryer_serial_num[i];
		if ( isalnum(c) || (c == '-') || (c == '+') || (c == '#') )
		{
			*put_ptr++ = c;
		}
   }

	// Now add the control position "-C2", etc.  Position should be 1..5, but use actual number 0..255.
	put_text("-C");
	put_xdig(sys2.my_ctrl_posn_id);

	//  Now add a separating '-', followed by YYMMDD-HHMM, then "-rep" or "-log", etc, then ".csv"
	*put_ptr++ = '-';
	put_2dig( tod_date.year, ZBLANK_NO );
	put_2dig( tod_date.month, ZBLANK_NO );

	if ( ddChar == 0 )			//  ddChar = 0 ==> install REAL day/time digits into the filename.
	{
		put_2dig( tod_date.date, ZBLANK_NO );
		*put_ptr++ = '-';
		put_2dig( tod_time.hour, ZBLANK_NO );
		put_2dig( tod_time.min, ZBLANK_NO );
	}
	else								//  ddChar != 0 ==> install DUMMY day/time chars into the filename.
	{
		put_text( "**-****" );	//  For example, "**-****" wildcard chars for later comparison.
	}

	//  If we doing a manual "Print Report to USB" operation, add "-rep".  (See Note 2)
	if ( dataLog.usbManualReportOverride == TRUE )
	{
		put_text( "-rep" );
	}
	//  If programmed for LAB mode, we add "-lab" (See Note 3)
	else if ( sys2.dataLogContent == dlc_LAB_DATA )
	{
		put_text( "-lab" );
	}
	//  If programmed for ACTIVITY LOG mode, we add "-log" (See Note 3)
	else if ( sys2.dataLogContent == dlc_ACTIVITY_LOG )
	{
		put_text( "-log" );
	}

	//  Finish up with the file extension
	put_text( ".csv" );

	*put_ptr++ = '\0';
}

//  Note 1: Fryer Serial Number could be standard PR YYMM SEQ format (9 digits, no blanks),
//  but it could also be an EXP-017 or EXP-1234 type of number (trailing blanks), or it could
//  even be a "Custom" serial number -- where almost any printable text char could appear.

//  Note 2: For manually initiated "Print Report to USB", we want to create a special "rep"
//  (report) file, with the YYMMDD-HHMM that it was printed.  The code that activates the
//  report requests a "datalog restart", so we close the current file (Activity? Lab?) and
//  re-open here, where we will create a unique report file name.  At end of report, we request
//  another "datalog restart", which brings us back here *without* the USB override request,
//  so we open the normal datalogging file, as appropriate.

//  Note 3: In LAB mode, we stop logging when turned off, and create a new file each time the
//  fryer is turned on again and we start logging again.  We purposely start a new file each
//  time we start logging data -- we don't try to open a previous file.  Only exception is if we
//  do on-off-on within the same exact minute: we'll reopen the same -HHMM file and append to it.


// ------------------------------------------------------------------------------------------------
//  c u r r e n t   D L   F i l e n a m e   S t i l l   O k
//
//  This routine uses the current serial number, year/month, etc., and creates an up-to-date
//  "test" filename, then compares that to what is being used for the current datalog filename.
//  If the existing filename still works, TRUE is returned; else FALSE is returned to indicate
//  that we need to create a new file with a new, up-to-date filename.
//
//  For example, if the filename format includes YYMM (year and month), and we just rolled to a
//  new month, this routine will return FALSE.  In general, the proper response (by the caller)
//  is to shut down the data logging system, which will close the current file, then let the
//  data logging system restart itself, which will cause it to open a new file with the new,
//  desired filename.
// ------------------------------------------------------------------------------------------------
static uint8_t currentDlFileNameStillOk( void )
{
	char	testFileName[dl_FILENAME_LENGTH+1];	//  Null-terminated file name
	enum	 { STILL_CHECKING, MATCH_FAILED, MATCH_PASSED } status;
	uint8_t	i;

	//  If currently programming date and time: can't evaluate, return TRUE (old name ok).
	//  We don't want to keep creating new files as user scrolls through year, month, date.
	if ( prog_mode_active == CLOCK_SET_MODE )
	{
		return TRUE;		//  Keep using old filename, at least until the dust settles on new date
	}
	else
	{
		//  For Activity mode: we try to use same file, day after day, for the entire month.
		//  Construct a new, up-to-date filename, except with *'s for day of the month.
		//	 If everything other than *'s  matches, we're good!  (Same serial num, year, month, etc.)
		constructDlFileName( testFileName, '*' );

	   //  Compare the new filename to the one we're currently using (or used last time).
		status = STILL_CHECKING;
		i = 0;
		do
		{
			//  All chars have to match except for '*' dummy date chars in the test filename.
			if ( (testFileName[i] != dlFile.name[i]) && (testFileName[i] != '*') )
			{
				status = MATCH_FAILED;
			}
         //  Keep comparing chars up to AND INCLUDING the null terminator of the test filename.
			//  If we get this far: we got a match!  we're done		(See Note1 below)
			else if ( testFileName[i] == '\0' )
			{
				status = MATCH_PASSED;
			}
			//  Else still more chars to compare
			else
			{
				i++;
			}
		} while ( status == STILL_CHECKING );



		if ( status == MATCH_PASSED )
		{
			return TRUE;	//  Everything except date chars matched exactly
		}
		else
		{
			return FALSE;  //  Something didn't match: new month? new s/n? junk data in old filename?
		}
	}
}

//  Note 1: We compare the two filenames INCLUDING the NUL terminator of the new filename.
//  This assures the two filenames are exactly the same length.  Without the comparing the NUL
//  character, the old filename could match (so far) but could be longer or could have had
//  its NUL character wiped out somehow.  If old filename had a NUL character earlier in the
//  string (shorter than new string), we would have bailed out there with a mismatch.



// ------------------------------------------------------------------------------------------------
//  T r y   T o   O p e n  D L   F i l e
//  Open or create the datalog file.  If file already exists, it is opened for append.
//  If file does not already exist, it is created as an empty file.
//
//  This routine updates the value of dataLog.outputStatus, setting it to dlos_READY,
//  dlos_NO_DRIVE, dlos_FILE_ERROR, etc.  Other items in the dlFile structure are updated as well.
//
//  If the file is successfully opened, the datalog.outputStatus is set to dlos_READY and
//  the file is ready for writing (via the hcc file handle in dlFile.handle).
// ------------------------------------------------------------------------------------------------
static void tryToOpenDlFile( void )
{
	unsigned char attr;	//  We'll use "get attributes" as a test for whether old file still exists

	//  File should not be open already!  If we think it is, try to close it.
	if ( (dlFile.isOpen == TRUE) && (dlFile.handle != 0) )
	{
		dlFile.hccResult = f_close( dlFile.handle );
	}
	dlFile.isOpen = FALSE;

	//  Is USB drive present?
	//	 We just checked the status of the USB drive via updateUsbDriveStatus() before coming here.
	if ( dataLog.usbDriveReady == TRUE )
	{
		//  Drive *IS* present -- try to open a file
		dataLog.outputStatus = dlos_OPENING_FILE;


// >>> need check on change drive error!!! cjv.

		f_chdrive( DRV_B );			//  select DRV_B (USB flash drive) -- need this before file open



		dlFile.hccResult = f_chdir( "/" );			//  For now, work in the root directory
		if ( dlFile.hccResult == F_NO_ERROR )
		{
			//  Normal Activity Log Mode only: See if old filename we used last time is still good
			//  (same s/n, same year, same month).  If so, try to open that file and append to it.
			if ( (sys2.dataLogContent == dlc_ACTIVITY_LOG) && (dataLog.usbManualReportOverride == FALSE) )
			{
				//  Copy the saved "log" filename into the dlFile struct, then see if it is still ok to use.
				memcpy( dlFile.name, prevLogFileName, sizeof(dlFile.name) );
				if ( currentDlFileNameStillOk() )
				{
					
					// >>> Could use this:
					// dlFile.handle = f_open( dlFile.name, "a+" );
					// Because a+ will open file if it exists or create and open if it does not.
					
					
					
					dlFile.hccResult = f_getattr( dlFile.name, &attr ); //  Is old file out there?
					if ( dlFile.hccResult == F_NO_ERROR )
					{
						//  Old file apparently exists: try to open it
						dlFile.handle = f_open( dlFile.name, "a" );  // 'a' = open for append
						if ( dlFile.handle != 0 )							//  Got a file handle ==> SUCCESS!
						{
							dlFile.isOpen = TRUE;                     //  Else if fail, "isOpen" left FALSE
							dlFile.filePosn = f_tell(dlFile.handle);
							dataLog.outputStatus = dlos_READY;
						}
						
						
						// >>> need error handling here???  cjv.
						
					}
				}
			}

			//  If we didn't open the old file above, create a *new* filename and open it.
			//  Either old name is obsolete, or name ok but file is missing (not on this flash drive).
			if ( dlFile.isOpen == FALSE )
			{
				constructDlFileName( dlFile.name, 0 );		// 0 ==> put real date/time digits into filename

// >>> cjv:  Should use a+ in this instance to create a file:
// >>>		 dlFile.handle = f_open( dlFile.name, "a+" );

				dlFile.handle = f_open( dlFile.name, "a" );	// 'a' = write/append, start at end of file.
																			// If file doesn't exist, it is created.
				if ( dlFile.handle != 0 )
				{
					dlFile.isOpen = TRUE; 							//  Got a file handle ==> SUCCESS!
					dlFile.filePosn = f_tell(dlFile.handle);
					dataLog.outputStatus = dlos_READY;
				}
				else
				{
					dlFile.hccResult = f_getlasterror();		// find out why hcc can't open file for us
					dataLog.outputStatus = dlos_CANT_OPEN_FILE;
				}
			}
		}
		else
		{
			dataLog.outputStatus = dlos_FILE_ERROR;   //  Unexpected file system error from f_chdir
		}
   }
	else		//  i.e. usbDriveReady == FALSE
	{
		dlFile.hccResult = dataLog.usbDriveHccResult;
		if ( dataLog.usbDriveHccResult == F_ERR_CARDREMOVED )
		{
			dataLog.outputStatus = dlos_NO_DRIVE;		//  Not an "error", but no USB flashdrive present
		}
		else if ( dataLog.usbDriveHccResult != F_NO_ERROR )
		{
			dataLog.outputStatus = dlos_FILE_ERROR;   //  Unexpected file system error
		}
	}

	//  Copy the filename we are trying to work with into the "public info" structure.  Once the file
	//  is opened and we advance to logging, the name won't change, so we don't need to keep copying it.
	//  If the filename *does* need to change, we have to close the old file and open the new one.
	memcpy( dataLogInfo.fileName, dlFile.name, sizeof(dataLogInfo.fileName) );

	//  If we successfully opened the file, and this is a normal "log" file -- remember the name.
	//  We'll try to re-use the same log file each time we re-activate logging mode (for entire month).
	if ( (dataLog.outputStatus == dlos_READY)
			&& (sys2.dataLogContent == dlc_ACTIVITY_LOG) && (dataLog.usbManualReportOverride == FALSE) )
		memcpy( prevLogFileName, dlFile.name, sizeof(prevLogFileName) );	
	
}



// ------------------------------------------------------------------------------------------------
//  T r y   T o   S e n d   D a t a   L o g   T e x t   T o   O u t p u t
//  Attempts to send the dataLog.text string to the output buffer / transmit buffer of the
//  already opened data log output stream.
//
//  This is an all or nothing proposition: if the output stream cannot accept the entire text
//  string, then it doesn't take any of it and the text and length are left unchanged.
//  Otherwise, if the entire text string is successfully sent to the ouput stream, then
//  dataLog.text[0] is reset to '\0' and dataLog.textLength is reset to 0.
// ------------------------------------------------------------------------------------------------
static void tryToSendDataLogTextToOutput( void )
{
	int16_t result;

	switch ( dataLog.outputTo )
	{
		case dlout_RS232:					// If room, put this text into RS232 transmit buffer
			result = rs232TryToSend( dataLog.text, dataLog.textLength );
			break;

		case dlout_USB_FILE:				//  Try to write this text to the flash drive file
			result = f_write( dataLog.text, 1, dataLog.textLength, dlFile.handle );	//  Note 1 below

			//  Return value is the number of items written: did it write all we asked it to?
			if ( result == dataLog.textLength )
			{
				dlFile.hccResult = F_NO_ERROR;
				dlFile.filePosn = f_tell(dlFile.handle);		//  Update file position/length
				result = 0;
			}
			else
			{
				dlFile.hccResult = f_getlasterror();	// find out why hcc can't write all data
				result = -1;
			}
			break;

		default:								// invalid stream?
			result = -1;
			break;
	}

	//  If we succeeded, take a snapshot of what we wrote, then reset the dataLog.text[] array
	if ( result == 0 )
	{
		dataLog.textItemCount++;

		//  Keep a "snapshot" copy of what we're writing -- just for status displays.
		//  Snapshot is NOT null-terminated -- need to pad with blanks if < 16 chars.
		memcpy( dataLogInfo.snapshotText16, dataLog.text, 16 );
		if ( dataLog.textLength < 16 )
		{
			memset( &dataLogInfo.snapshotText16[dataLog.textLength], ' ', 16-dataLog.textLength );
		}
		dataLogInfo.textItemCount = dataLog.textItemCount;

		//  Reset the dataLog.text array to show it is empty (available) again
		dataLog.text[0] = '\0';
		dataLog.textLength = 0;
	}
}

//  Note 1: In f_write() command, the '1' parameter is size of data items.  We're writing bytes.



// ------------------------------------------------------------------------------------------------
//  G e t   C m d   C h a r   F r o m   I n p u t
//  See if the current "output" stream (RS-232, RS-485) has sent us a command code -- i.e. has
//  the user pressed a key on the PC?  Or if connected to an intelligent data capture program
//  on the PC: has it sent us some command character?
// ------------------------------------------------------------------------------------------------
static int16_t getCmdCharFromInput(void)
{
	int16_t	cmdChar;			//  Must be signed int; returns -1 if no chars in rcv buffer

	//  Time to force the output file or comm link closed, even if unsent data exists.
	switch ( dataLog.outputTo )
	{
		case dlout_RS232:						// If room, put this text into transmit buffer
			cmdChar = rs232GetCharFromRxBuf();
			break;

		case dlout_USB_FILE:					//  Try to write this text to the file
			cmdChar = -1;
			break;

		default:		//  Invalid output setting?
			cmdChar = -1;
	}

	return cmdChar;

}



// ------------------------------------------------------------------------------------------------
//  T r y   T o   C l o s e   O u t p u t
//  The routine tries to close the data log output stream, but does so only if we've been able to
//  send all the characters already committed to the output stream's transmit/write buffer.
//  If all the characters have successfully been transmitted or written to the file, the output
//  status is changed to "CLOSED".  Otherwise, it retains its previous status (probably READY).
// ------------------------------------------------------------------------------------------------
static void tryToCloseOutput( void )
{
	uint16_t  charCount;

	switch ( dataLog.outputTo )
	{
		case dlout_RS232:						// See if all RS232 characters have been transmitted
			charCount = rs232GetTxBufCharCount();
			if ( (charCount == 0) && (rs232GetTxState() == rs232_TX_IDLE) )
			{
				rs232CloseComPort();
				dataLog.outputStatus = dlos_CLOSED;
			}
			break;

		case dlout_USB_FILE:					// Flush the file to assure all chars are committed to media
			dlFile.hccResult = f_close( dlFile.handle );
			dlFile.isOpen = FALSE;
			dlFile.handle = 0;

			dataLog.outputStatus = dlos_CLOSED;
			break;

		default:		//  Invalid output setting?
			dataLog.outputStatus = dlos_CLOSED;
	}
}




// ------------------------------------------------------------------------------------------------
//  F o r c e   O u t p u t   C l o s e d
//  The output stream was unable to close down in the time we allowed for it, so now we are
//  forcing the ouput stream closed.
// ------------------------------------------------------------------------------------------------
static void forceOutputClosed(void)
{
	//  Time to force the output file or comm link closed, even if unsent data exists.
	switch ( dataLog.outputTo )
	{
		case dlout_RS232:
			rs232CloseComPort();
			dataLog.outputStatus = dlos_CLOSED;
			break;

		case dlout_USB_FILE:
			dlFile.hccResult = f_close( dlFile.handle );
			dlFile.isOpen = FALSE;
			dlFile.handle = 0;
			dataLog.outputStatus = dlos_CLOSED;
			break;

		default:		//  Invalid output setting?
			dataLog.outputStatus = dlos_CLOSED;
	}

}



// ------------------------------------------------------------------------------------------------
//  G e t   I n d e x   O f   O l d e s t   U n l o g g e d   E v e n t
//  Returns the Activity Log Index of the oldest unLOGGED event in the Activity Log, based
//  on the current "alog_end_rec_num" and the current "alog_unlogged_events_cnt".
// ------------------------------------------------------------------------------------------------
static uint16_t getIndexOfOldestUnloggedEvent( void )
{
	int32_t  i;			//  <== Must be SIGNED because calculation might go negative momentarily

	//  Caller should have already confirmed we have at least one unlogged activity log event.
	//  This function returns the index of the *oldest* unlogged activity log event.

	//  We have "N" unlogged events in the Activity Log.  "end_rec_num" is the most recently
	//  *entered* item in Activity Log -- newest entry.  Back up (N-1) records before that.
   i = alog_end_rec_num - (alogUnloggedEventsCount-1);

	//  If index went negative, we need to wrap around to high end of array
   if ( i < 0 )
	{
		i += ALOG_NUM_EE_RECS;
	}

	return i;
}



// ------------------------------------------------------------------------------------------------
//  G e t   I n d e x   O f   O l d e s t   U n r e p o r t e d   E v e n t
//  Returns the Activity Log Index of the oldest unreported event in the Activity Log, based
//  on the current "alog_end_rec_num" and the current "alog_unreported_events_cnt".
// ------------------------------------------------------------------------------------------------
static uint16_t getIndexOfOldestUnreportedEvent( void )
{
	int32_t  i;			//  <== Must be SIGNED because calculation might go negative momentarily

	//  Caller should have already confirmed we have at least one unreported activity log event.
	//  This function returns the index of the *oldest* unreported activity log event.

	//  We have "N" unreported events in the Activity Log.  "end_rec_num" is the most recently
	//  *logged* item in Activity Log -- newest entry.  Back up (N-1) records before that.
   i = alog_end_rec_num - (alogUnreportedEventsCount-1);

	//  If index went negative, we need to wrap around to high end of array
   if ( i < 0 )
	{
		i += ALOG_NUM_EE_RECS;
	}

	return i;
}



// ------------------------------------------------------------------------------------------------
//  w r i t e C o l u m n L a b e l s T o D a t a L o g T e x t
//  Writes the column LABELS to the dataLog.text[] char array, adds CR/LF and NUL terminator,
//  then finally updates the value of dataLog.textLength.  Labels are written as comma-separated
//  values, but may contain trailing blanks designed to assist in properly spacing the columns
//  when the file is loaded into MS Excel.
// ------------------------------------------------------------------------------------------------
static void writeColumnLabelsToDataLogText(void)
{
	switch ( dataLog.content )
	{
		case dlc_LAB_DATA:
			dataLog.textLength = writeLabDataLabels(dataLog.text);
			break;

		case dlc_ACTIVITY_LOG:
		case dlc_ACTIVITY_LOG_REPORT:
			dataLog.textLength = writeActivityLogLabels(dataLog.text);
			break;

		case dlc_DUMMY_LAST_VALUE:
			break;

		default:
			break;
	}
}




// ************************************************************************************************
//
//                A C T I V I T Y   L O G   R E P O R T I N G   R O U T I N E S
//
// ************************************************************************************************







// ************************************************************************************************
//
//	                 		S u m m a r y   R e p o r t   R o u t i n e s
//
// ************************************************************************************************

//  The Summary Report is the long report that lists software and unit ID's (unit type, unit
//  serial number, software version, etc.), product settings, other programmable settings,
//  operating stats (power ups, running hours, etc.), error log, etc.
//
//  A Summary Report is printed every Monday morning (id data logging is enabled), and can also
//  be manually initiated.

//  w r i t e S u m m a r y R e p o r t I t e m T o D a t a L o g T e x t
//  Writes the next report item to the dataLog.text[] string and sets the dataLog.textLength
//  appropriately.  When the report is complete, this routine returns to the caller without
//  writing anything to the dataLog.text[] array.  If caller sees dataLog.text[0] still == '/0'
//  on return, the caller knows that the report is complete.
static void writeSummaryReportItemToDataLogText( void )
{
	//  See if "report" routine has anything more to write.  If it has anything more to report
	//  it will write it at the indicated text array and will return the number of chars that
	//  it wrote there.  If it writes 0 characters there, the report is done.
	//  (Note: routine adds a terminating NUL, but this DOES NOT show up in the char cnt)

	dataLog.textLength = repWriteNextReportItem( dataLog.text );
}



// =================================================================================================
//
//            O N L Y   D O C U M E N T A T I O N   B E L O W   T H I S   L I N E !
//
//       N O   C O D E   O R   D E C L A R A T I O N S   B E Y O N D   T H I S   P O I N T !
//
// =================================================================================================


// >>> I SUSPECT THESE COMMENTS MAY BE OUTDATED

//  #DATALOG STATE
//  The data logging feature operates as a four-state state machine: OFF, OPENING, LOGGING,
//  and SHUTTING_DOWN.  The data log state machine routine should *always* be called from the
//  main loop, whether the datalog feature is currently turned on or off.  The state machine
//  itself will monitor the programmed sys settings and will activate or deactivate itself as
//  needed, based on the sys2.dataLogOutput setting.
//
//	 OFF
//  No data logging activity in progress.
//
//  OPENING
//  The data logging feature has been activated, but it is not actually logging any data yet.
//  During this time, it may be trying to open a file on a USB flash drive, or it might be
//  initializing RS232 or RS485 communications, etc.  Can stay in this state for a very long
//  time (indefinitely).  For example, if output is set for USB_FILE, and there is no flash
//  drive plugged in, this state keeps moniting the USB status, waiting for a flash drive to
//  be inserted.
//
//  LOGGING
//  Output stream has been established, and the feature is actively logging data (as needed).
//  If set for timed logging, it would be writing a new line of data every X seconds.  If set for
//  Activity Log mode, it might not actually write anything for fairly long periods at a time,
//  until another event is logged into the Activity Log again.  But during the "LOGGING" state,
//  the system is ready to write more data to an already established output stream.
//
//  SHUTTING DOWN
//  The system is in the process of shutting down the current data logging activity. The system
//  might remain in this "shutting down" state until currently committed data (already in a buffer,
//  for example) has been written or transmitted and the file has been closed.  Optionally, the
//  shutdown state might immediately discontinue logging, etc.
//
//  Shutdown is activated by setting the "requestShutdown" flag in the datalog structure.  This
//  causes the data log state machine to transition to the SHUTTING_DOWN state, and eventually to
//  the OFF state.
//
//  Any change in the data logger's output stream -- to a different stream or even just to a
//  different filename -- requires shutting down the current data logging and then -- after
//  reaching the OFF state -- restarting it with the new stream or new filename.
//
//  Once a shutdown is initiated, it runs to completion (to the OFF state).  Canceling the
//  shutdown request flag will not avoid the shutdown activity.  However, if datalogging is still
//  desired, it should restart automatically once the state machine returns to OFF.
//
//
//  #REQUESTING "SHUTTING DOWN" STATE
//  Transitioning to the Shutting Down state initiates the chain of events that will take the
//  data log state machine to the OFF state.  This transition is performed by the state machine
//  itself, when it recognizes that the sys settings now have data logging disabled, or now have
//  logging set for a different output (RS232, RS485, USB_FILE) or for a different filename
//  (as when we have just rolled over to a new day or a new month, etc., and should start logging
//  into a new file).
//
//  For example, assume the state machine is currently logging data into a file "2012-11-13.CSV",
//  and the date has just rolled over to the 14th.  The state machine itself will notice this,
//  and will ask the system to shut down (momentarily) by transitionning to the SHUTTING_DOWN state,
//  where the current file is closed after data already in the file buffer is written to the file.
//  Then the state machine transitions to OFF and the "requestShutDown" flag is reset to FALSE.
//
//  However, since the data logging feature as a whole is still enabled, the OFF state will
//  immediately reactivate data logging, this time with the new filename.  As long as everything
//  is operating normally, there should be no loss of data during this automatic shutdown and
//  restart event.
//
//  Likewise, if the shutdown request was initiated due to a change in the output stream, once the
//  state machine returns to the OFF state, it will immediately re-activate -- this time with the
//  newly specified output stream.
//



