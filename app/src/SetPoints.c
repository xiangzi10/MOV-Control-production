/*
 * SetPoints.c
 *
 *  Created on: Jun 12, 2014
 *      Author: gsmith
 */

#include <stdint.h>

#include "MyDefs.h"

#include "api_fat.h"
#include "dataLog.h"
#include "DcProg.h"
#include "Defxxxxx.h"
#include "Display.h"
#include "Display_public.h"
//#include "HpCommonDefs.h"
#include "KeyInp.h"
#include "Msgs.h"
#include "Prog.h"
#include "Put.h"
#include "XmlTagHandlers.h"
#include "SetPoints.h"
//#include "Songs.h"
//#include "Strings.h"
#include "SpkrCtrl.h"
#include "TaskSetPointTransferMgr.h"
#include "xmlParse.h"


#define TWO_SEC_16THS (2 * 16)
#define SIX_SEC_16THS (6 * 16)
#define EIGHT_SEC_16THS (8 * 16)

#define TEN_SEC_8THS (10 * 8)

enum UsbInfoMenuStep
{
	USB_INFO_INIT = 0,
	USB_INFO_TITLE,
	USB_INFO_REPORTS,
	USB_INFO_UPLOAD_SET_POINTS,
	USB_INFO_UNMOUNT_DRIVE,
	USB_INFO_DOWNLOAD_SET_POINTS,
	USB_INFO_SHOW_CRC,
	NUM_USBINFOMENUSTEP
};

enum UsbMsgId
{
	USB_MSG_NONE = 0,
	USB_MSG_DISK_NOT_FOUND,
	USB_MSG_FILE_NOT_FOUND,
	USB_MSG_SUCCESS,
	USB_MSG_XML_ERROR,
	USB_MSG_OK_TO_REMOVE,
	USB_MSG_DISK_IN_USE,
	USB_MSG_MODEL_NOT_FOUND,
	NUM_USBMSGID
};

static uint32_t const CFA_CRC_SEED = 0xCFA0CFA0;      //  (This works only because C, F, and A are also hex digits)

static enum UsbMsgId message;	// What message/info should be display to user.
uint16_t msgTmr16ths;	// Length of time message should be displayed to user in 1/16 sec.

void readSetPoints(void);
void writeSetPoints(void);
uint8_t showSpecialSetPointStatusMessage(void);


/*-------------------------------------------------------------------------------------------------
 *  u s b I n f o M e n u H a n d l e r
 *
 *  Routine to handle upload and downloading set points to the controller.  Also allows user to
 *  print reports and unmount the USB drive, as is available in Data Comm programming.
 *
 *-------------------------------------------------------------------------------------------------*/
void usbInfoMenuHandler(void)
{
	static uint8_t infoModeProgSubstep;
	static uint8_t previousSubstep = 0;
	static uint16_t crcDelay = 0;
	DataLogReportStatus printingStatus = dlrs_NOT_PRINTING_REPORT;
	
	//  I n i t ?
	if (prog_substep == 0)
	{
		//  reset the message display
		prog_id_msg_step = 0;
		prog_tmr = 32;

		infoModeProgSubstep = 0;
//GJS Restore this line when done debugging:		prog_substep++;

//GJS Remove following line when done debugging:
//		prog_substep = 3;

//GJS		dcrep_substep = 0;  // set up for reports
//		v2_msg_code = 0;
//GJS		xmlStatus = xsc_OK;
		prog_substep++;
	}

	if (need_disp_update)
	{	
		//  Up and Down buttons used to navigate the Last Load items
		if ( prog_substep > (USB_INFO_INIT+1) ) BIT_SET( misc_leds, UP_ARROW_LED );
		if ( prog_substep < (NUM_USBINFOMENUSTEP-2) ) BIT_SET( misc_leds, DOWN_ARROW_LED );
		if ( prog_substep == USB_INFO_SHOW_CRC ) BIT_SET( misc_leds, DOWN_ARROW_LED );
		
		//BIT_SET(misc_leds, DOWN_ARROW_LED + UP_ARROW_LED);
	}

	if (prog_substep == USB_INFO_UNMOUNT_DRIVE)  // Unmount disk
	{
	
		prog_substep = infoModeProgSubstep;

		handleUSBUnmount();

		infoModeProgSubstep = prog_substep;
		prog_substep = USB_INFO_UNMOUNT_DRIVE;
	}

	else if (prog_substep == USB_INFO_REPORTS)  //Report stuff
	{
		//BIT_SET(misc_leds, DOWN_ARROW_LED + UP_ARROW_LED);

		prog_substep = infoModeProgSubstep;

		printingStatus = do_info_mode_report_user_io(PRINT_REPORT_TO_USB);
		
		// Check for Unmount step.
		if (printingStatus == dlrs_REPORT_COMPLETED)
		{
			infoModeProgSubstep = 0;
			prog_substep = USB_INFO_UNMOUNT_DRIVE;
		}
		else 
		{
			infoModeProgSubstep = prog_substep;
			prog_substep = USB_INFO_REPORTS;
		}	
	}
		
	//  D I S P L A Y S
	else if (need_disp_update)
	{
		//BIT_SET(misc_leds, LEFT_ARROW_LED + RIGHT_ARROW_LED);
		//  NOTE:  ALL leds and decimal points are turned OFF at the top of the Main Loop.
		//         We only need to turn on whatever leds/dec pts we actively want on.
		if (prog_substep == USB_INFO_TITLE)
		{
			//  Display info step id
			disp_info_step_id();
			//BIT_SET(misc_leds, DOWN_ARROW_LED);
			put_ptr = &main_disp.digit[3];
			put_text("USB  SUPPORT");
		}

		else if (prog_substep == USB_INFO_UPLOAD_SET_POINTS) //Reading new set points from USB drive
		{
			//BIT_SET(misc_leds, DOWN_ARROW_LED + UP_ARROW_LED);

			if ( !showSpecialSetPointStatusMessage() )
			{
				if (blink_tmr & BLINK_2HZ)
				{
					BIT_SET( misc_leds, RIGHT_TMR1_BTN_LED );
				}

				//put_ptr = &main_disp.digit[0];
				put_text("READ SP FROM USB");
			}

			// Reset infoModeProgSubstep so it will be ready when moving to other steps that might need it.
			infoModeProgSubstep = 0;
		}
		
		else if (prog_substep == USB_INFO_DOWNLOAD_SET_POINTS)  //Saving current setpoints to USB
		{
			//BIT_SET(misc_leds, DOWN_ARROW_LED + UP_ARROW_LED);

			if ( !showSpecialSetPointStatusMessage() )
			{
				if (blink_tmr & BLINK_2HZ)
				{
					BIT_SET(misc_leds, RIGHT_TMR1_BTN_LED);
				}

				//put_ptr = &main_disp.digit[0];
				put_text("SAVE SP TO USB");
			}

			// Reset infoModeProgSubstep so it will be ready when moving to other steps that might need it.
			infoModeProgSubstep = 0;
		}
		else if (prog_substep == USB_INFO_SHOW_CRC)
		{
			displayCRC();

			if (--crcDelay == 0)
			{
				prog_substep = previousSubstep;
				// Reset infoModeProgSubstep so it will be ready when moving to other steps that might need it.
				infoModeProgSubstep = 0;
			}
		}
		//  Else invalid substep
		else
		{
			prog_substep = 0;
		}
	}

	//  K E Y   H A N D L E R
	//  Now see what new key (if any) was pressed.
//	key = prog_substep == USB_INFO_REPORTS ? prog_unhandled_key : get_key();
//	key = prog_substep == USB_INFO_REPORTS ? key : get_key();
//	if ( (prog_substep != USB_INFO_REPORTS) && (prog_substep != USB_INFO_UNMOUNT_DRIVE) )
//	{
		if (new_key == 0)
		{
			// Do nothing, no key pressed

		}
		else if (new_key == DOWN_ARROW_KEY)
		{
			if (prog_substep < NUM_USBINFOMENUSTEP - 2) // Skip the show CRC step. This is only set manually.
			{
				prog_substep++;
			}
			else if (prog_substep == USB_INFO_SHOW_CRC) 
			{
				// If we're on show CRC step, go back to the top.
				prog_substep = USB_INFO_INIT;
			}
			else
			{
				do_bad_key_sound();
			}
			new_key = 0;
		}
		else if(new_key == UP_ARROW_KEY)
		{
			if (prog_substep == USB_INFO_SHOW_CRC)
			{
				// If we're displaying a crc, go back to init when done.
				prog_substep = USB_INFO_INIT;
			}
			else if (prog_substep > USB_INFO_INIT + 1)
			{
				prog_substep--;
			}
			else
			{
				do_bad_key_sound();
			}

			new_key = 0;
		}
		else if(new_key == RIGHT_TMR1_KEY)
		{
			if (prog_substep == USB_INFO_UPLOAD_SET_POINTS)
			{
				if (isSetPointMgrBusy())
				{
					do_bad_key_sound();
					message = USB_MSG_DISK_IN_USE;
					msgTmr16ths = TWO_SEC_16THS;
				}
				else
				{
					readSetPoints();
				}
				new_key = 0;
			}
			else if (prog_substep == USB_INFO_DOWNLOAD_SET_POINTS)
			{
				if (isSetPointMgrBusy())
				{
					do_bad_key_sound();
					message = USB_MSG_DISK_IN_USE;
					msgTmr16ths = TWO_SEC_16THS;
				}
				else
				{
					writeSetPoints();
				}
				new_key = 0;
			}
		}
		else if (new_key == NUMBER_10_KEY)
		{
			crcDelay = TEN_SEC_8THS;  
			previousSubstep = prog_substep;
			prog_substep = USB_INFO_SHOW_CRC;
		}
		else
		{
			//  Last Product button is press-and-hold
			if (new_key == last_prod_key)
			{
				if (prog_substep != 1)
				{
					do_bad_key_sound();
				}
			}
			//  Else some other key?  Might be "global" key (FWD, BACK, TEMP, etc)
			//  Pass key back to Tech main loop to see if it knows what to do...
//			else if ( (prog_substep != USB_INFO_REPORTS) && (prog_substep != USB_INFO_UNMOUNT_DRIVE) )
//			{
//				prog_unhandled_key = new_key;
//			}
//			else	// USB_INFO_REPORTS & UNMOUNT_DRIVE have their own key handling, so zero out the unhandled
//					// key here.
//			{
//				prog_unhandled_key = 0;
//			}
		}  // end of switch statement
//	}
}



uint8_t showSpecialSetPointStatusMessage(void)
{
	static uint8_t jumpToUnmount = FALSE;	// Flag to go to unmount step after current message.
	struct SetPointMgrStatus status;	// This holds the status of the "set points state machine."
	uint8_t displayedSpecialMessage = TRUE;	// Lets caller know if a special status message was
															// displayed or not so that it can display a standard
															// message, if desired.

	status = getSetPointMgrStatus();

	if (status.hasChanged)
	{
		jumpToUnmount = TRUE;

		if (message == USB_MSG_NONE)
		{
			if (status.state == STATE_XML_ERROR)
			{
				message = USB_MSG_XML_ERROR;
				msgTmr16ths = EIGHT_SEC_16THS;
			}
			else if (status.state == STATE_SUCCESS)
			{
				if ( (getLastActionState() == MANAGER_READING) && (getIsModelTagFound() == FALSE) )
				{
					message = USB_MSG_MODEL_NOT_FOUND;
					msgTmr16ths = SIX_SEC_16THS;
				}
				else
				{
					message = USB_MSG_SUCCESS;
					msgTmr16ths = TWO_SEC_16THS;
				}
			}
		}
	}

	put_ptr = main_disp.digit;

	if (isSetPointMgrBusy())
	{
/*GJS This status was if the manager was writing set points or was trying to open a file.  Is this still
 * needed?  Can you try to read/upload when you're writing/downloading?  If so, need to add back in some
 * handling/display for that.
		if ((status.statusMgr == < DOS_READING_SETPOINTS_FILE)
		      || (co_active_comm_interface != CI_VDRIVE2_UPLOAD))
		{
			put_text("  PLEASEWAIT");
		}
		else */
		if (status.state == STATE_VALIDATING)
		{
			put_text("VALIDAT-ING");
		}
		else if (status.state == STATE_INIT)
		{
			put_text("INITIAL-IZING");
		}
		else
		{
			put_text("PROCESS-ING");
		}

		put_ptr = &main_disp.digit[12];
		put_text("L");
		put_xdig(xmlGetLineNumber());
	}
	else
	{

	if (msgTmr16ths == 0)
	{
		// If last message was SUCCESS message then jump to unmount.
		if ( jumpToUnmount && (message == USB_MSG_SUCCESS))
		{
			prog_substep = USB_INFO_UNMOUNT_DRIVE;  //when done go to UNMOUNT step
			jumpToUnmount = FALSE;	
		}	
		else 
		{	
			message = USB_MSG_NONE;
			displayedSpecialMessage = FALSE;
		}	
	}
	
	if (message != USB_MSG_NONE)
	{
		switch (message)
		{
		case USB_MSG_DISK_IN_USE:
			put_text("DISK IN USE");
			break;

		case USB_MSG_XML_ERROR:
			if (blink_tmr & BLINK_2SEC)
			{
				put_text("L");
				put_xdig(xmlGetLineNumber());
				put_ptr = &main_disp.digit[5];
				xmlCopyItemText(put_ptr, 11);
			}
			else
			{
//				put_ptr = main_disp.digit;
				xmlCopyStatusText(put_ptr, 16);
			}
			break;

		case USB_MSG_SUCCESS:
			put_text("SUCCESS SUCCESS");

/*
			if ( jumpToUnmount && (msgTmr16ths == 0) )
			{
				//GJS Need to figure out how to make this happen after msgTmr has timed out.
				prog_substep = USB_INFO_UNMOUNT_DRIVE;  //when done go to UNMOUNT step

				jumpToUnmount = FALSE;
			}
*/
			break;

		case USB_MSG_MODEL_NOT_FOUND:
			put_text("NO DATA FOUND"); // Split screen.  "FOUND" is on next screen.
			break;

		default:
			put_text("UNKNOWN ERROR"); // Split screen.  "ERROR" is on next screen.
			break;
		}
	}
	else if (isSetPointMgrErrored())
	{
//GJS This section should probably just set the 'message' flag.  The actual message handling should happen below in the 'switch (message)' part.
		if (status.hcc != F_NO_ERROR)
		{
			if (msgTmr16ths > 0)
			{	
				displayedSpecialMessage = TRUE;
				put_ptr = main_disp.digit;

				switch (status.hcc)
				{
				case F_ERR_NOTFORMATTED:
					put_text("NOT FORM-ATTED"); // Split screen.  "-ATTED" is on next screen.
					break;

				case F_ERR_CARDREMOVED:
					put_text("DISK NOTFOUND"); // Split screen.  "FOUND" is on next screen.
					break;

				case F_ERR_NOTFOUND:
					put_text("FILE NOTFOUND"); // Split screen.  "FOUND" is on next screen.
					break;

				default:
					put_text("USBFAULT  H-");	//  "h" for "HCC" -- Don't want this to look like an Error Code
					put_2dig(status.hcc, ZBLANK_NO);
					break;
				}
			}	

			if (status.hasChanged)
			{
				do_bad_key_sound();
				msgTmr16ths = TWO_SEC_16THS;
			}
		}
	}
	else
	{
		displayedSpecialMessage = FALSE;

/*GJS 18-Nov-2014
		if (blink_tmr & BLINK_2HZ)
		{
			BIT_SET(misc_leds, RIGHT_TIMER_BTN_LED);
		}

		put_text("READ SP FROM USB");
*/
	}
	}
	return displayedSpecialMessage;
}


//GJS This needs to move out of this file, probably.
#define SET_POINTS_DOWNLOAD_FILENAME	"HPOF-MOV.XML"

// This is a list of all of the valid XML file names that the Set Point Manager will look for when trying
// to open an XML file for reading in set points.  This list can be of any length, but must terminate
// with a NULL to mark the end of the list.
// The first name in the list is used as the file name that will be created when writing the set points
// out to the USB device.

// The first file listed in this table is chosen as the name of the file when writing to USB.
// Otherwise, these names are looked for when reading files from USB.  If the file in index 0 is found,
// then that file's contents are read in.  If it is not found then search for the second file in index 1.

static char const * const fileNames[] =
{
	SET_POINTS_DOWNLOAD_FILENAME,		// (Control -> USB) file.
	"HPOF#MOV.XML",						// Corporate???
	NULL
};


/*-------------------------------------------------------------------------------------------------------
 *	Kicks off the process to read all the set points from a file on the USB drive.
 *
 *
 *	returns		none
 *-----------------------------------------------------------------------------------------------------*/
void readSetPoints(void)
{
	// Sam: I don't understand what this line is trying to accomplish.
	// fileNames is a constant array of strings (of type const char *)
	// if (fileNames)
	// Sam: Replaced with:
	if ( (char *) fileNames != NULL )
	{
		resetXmlTagTracking();
	}

	readSetPointsFile(fileNames);
}


/*-------------------------------------------------------------------------------------------------------
 *	Kicks off the process to write all the set points out to a file on the USB drive.
 *
 *
 *	returns		none
 *-----------------------------------------------------------------------------------------------------*/
void writeSetPoints(void)
{
	// Sam: I don't understand what this line is trying to accomplish.
	// fileNames is a constant array of strings (of type const char *)
	// if (fileNames)
	// Sam: Replaced with:
	if ( (char *) fileNames != NULL)
	{
		writeSetPointsFile(fileNames);
	}
}


/*-------------------------------------------------------------------------------------------------------
 *	Launches the set point manager task with the options given in the function.  The options need to be
 *	set at design-time.
 *
 *	returns		void
 *-----------------------------------------------------------------------------------------------------*/
void initSetPointMgr(void)
{
	// >>>CONFIG Software engineer needs to set these struct values when designing the code.
	struct SetPointMgrOptions options =
	{
		.crcSeed = CFA_CRC_SEED,
		.nodeInfoTable = &movNodeInfoTable,
		.nodeInfoMaxIndex = movMaxNodeId,
		.fileBufferSize = FILE_DATA_SZ,
		.fileBuf = fileData
	};

	setPointTransferManagerInit(&options);
}

/***
 * @brief Display the calculated CRC value
 * 
 * This function will display the calculated CRC value on the display as long as 
 * the crc value is greater than zero. If the crc value is zero, then the display
 * will show "READ FIRST" to indicate that the user must first read the file before
 * the CRC can be calculated.
 */
void displayCRC(void)
{
	uint32_t crc = xmlGetCalculatedCrc();
	put_ptr = &main_disp.digit[0];
	put_text("CRC - ");

	// Note: CRC will be zero if no data has been read in yet. User must first attempt
	// to read the file before the CRC will be calculated.
	crc > 0 ? put_xdig32(crc) : put_text("  RD FIRST"); 
}
/*  end of file  */
