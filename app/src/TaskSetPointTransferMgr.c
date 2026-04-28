/********************************************************************************************************
 *	TaskSetPointTransferMgr.c
 *
 *	NOTICE:  All information contained herein is, and remains the property of Henny Penny.  The
 *	intellectual and technical concepts contained herein are proprietary to Henny Penny and may be covered
 *	by U.S. and Foreign Patents, patents in process, and are protected by trade secret or copyright law.
 *	Dissemination of this information or reproduction of this material, in whole or in part, is strictly
 *	forbidden unless prior written permission is obtained from Henny Penny.
 *	Copyright © 2014 Henny Penny Corporation, Eaton, OH 45320, USA.  All Rights Reserved.
 *
 ********************************************************************************************************
 *
 *	DESCRIPTION/USAGE:
 *
 *	Task to control reading and writing XML-based set point files from and to, respectively, a USB drive.
 *
 *******************************************************************************************************/

#include <stdint.h>

#include "MyDefs.h"

#include "api_fat.h"
#include "fat.h"
#include "FreeRTOSConfig.h"
#include "FreeRTOS.h"
#include "task.h"
#include "TaskSetPointTransferMgr.h"
#include "xmlParse.h"
#include "XmlTagHandlers.h"


enum FileActionState
{
	FILE_INIT = 0,
	FILE_TRANSFER_DATA,
	FILE_PROCESS_DATA,
	FILE_FINISH,
	NUM_FILEACTIONSTATE
};

static TaskHandle_t handleSetPointMgrTask;	// FreeRTOS handle for this task.
static char const * const *fileNames;	// Array of file names to use when reading set points into controller.
//static struct SetPointMgrStatus lastReadSetPointMgrStatus;
static enum FileActionState setPointActionSubstate;
static XmlCrc seed;
static XmlNodeInfo const (*nodeTable)[];
static XmlNodeId nodeIndexMax;
static uint16_t bufferSize;	// Size of the buffer to read the file into.
static char *fileBuffer;
//static XmlNodeId tagModel;
static enum SetPointTransferMgrAction action;

// Fall-back defaults if passed-in options are not good.
static XmlCrc const seedDefault = 0xDEADBEEF;
static XmlNodeInfo const nodeTableDefault[] = { {0} }; // Added [] and {} around 0.  >>> cjv.
static XmlNodeId const nodeIndexMaxDefault = 0;
static char fileBufferDefault;
static uint16_t const bufferSizeDefault = sizeof(fileBufferDefault);

#define FILE_NAME_LIST_INDEX_MAX (255)	// Used to cap maximum number of file names to parse through if
													// NULL is not found in the list.

// Set Point Transfer (upload/download) Manager Task
#define SET_POINT_MGR_TASK_STACKSIZE	(configMINIMAL_STACK_SIZE + 512)
#define SET_POINT_MGR_TASK_PRIORITY		(tskIDLE_PRIORITY + 2)
static void setPointTransferManagerTask(void *pvParameters);
static void managerSleep(F_FILE ** fileHandle);

static void initSetPointMgrStatus(struct SetPointMgrStatus *status);
static void setSetPointMgrStatusState(enum SetPointMgrState newState);
static void setSetPointMgrStatusHcc(long hccStatus);
static void setSetPointMgrStatusXml(XmlStatus xmlStatus);



/*-------------------------------------------------------------------------------------------------------
 *	Initializes the Set Point Transfer Manager Task.  It uses a list of filenames pointed to by fileNames
 *	to iterate through and look for files to read for uploading set points into the controller.
 *
 *	returns		void
 *-----------------------------------------------------------------------------------------------------*/
void setPointTransferManagerInit(struct SetPointMgrOptions *options)
{
	static struct SetPointMgrStatus setPointMgrStatus;

    // The result value can only be one of two values for xTaskCreate on FreeRTOS v9.0.0:
    // pdPASS: (1) - task created successfully.
    // errCOULD_NOT_ALLOCATE_REQUIRED_MEMORY: (-1) - task not created.
    // The definitions can be found in sys\FreeRTOS v9.0.0\Source\include\projdefs.h.
    volatile long result = 0;

	setPointMgrStatus.hcc = F_NO_ERROR;
	setPointMgrStatus.xml = xsc_OK;
	setPointMgrStatus.state = STATE_IDLE;
	setPointMgrStatus.hasChanged = FALSE;

	initSetPointMgrStatus(&setPointMgrStatus);

	setPointActionSubstate = FILE_INIT;
	action = MANAGER_IDLE;

	//Check that passed in options are valid.  If not, use defaults.
	seed = (options->crcSeed == 0) ? seedDefault : options->crcSeed;
	//nodeTable = (options->nodeInfoTable == NULL) ? &nodeTableDefault : options->nodeInfoTable;
	if (options->nodeInfoTable == NULL)
	{
		nodeTable = &nodeTableDefault;
		nodeIndexMax = nodeIndexMaxDefault;
	}
	else
	{
		nodeTable = options->nodeInfoTable;
	}
	nodeIndexMax = (options->nodeInfoMaxIndex == 0) ? nodeIndexMaxDefault : options->nodeInfoMaxIndex;
	bufferSize = (options->fileBufferSize == 0) ? bufferSizeDefault : options->fileBufferSize;
	fileBuffer = (options->fileBuf == NULL) ? &fileBufferDefault : options->fileBuf;

	// Start the Set Points Upload/Download Manager task.
	// This task runs only when needed and then goes back to sleep.
	result = xTaskCreate(setPointTransferManagerTask,	// function implementing the task
								"SetPoint_Mgr",					// ASCII task identifier
								SET_POINT_MGR_TASK_STACKSIZE,	// task stack size
								NULL,									// task parameters pointer
								SET_POINT_MGR_TASK_PRIORITY,	// task priority
								&handleSetPointMgrTask);		// task handle

    if (result != pdPASS)
    {
        // TO DO:  Log that Set Points Manager task was not created.
    }
}

static void setPointTransferManagerTask(void *pvParameters)
{
	static F_FILE *fileSetPoints = NULL;
	static uint16_t fileSize;
	static uint16_t transferBytesCnt;
	static uint8_t readFilePass;	// denotes which pass (CRC or Processing) of reading the data from the
											// USB drive for WRITING new set points to the controller
	uint8_t fileIndex;	// Index through the list of file names to search for valid XML data.
	uint8_t fileFound;	// Status flag to indicate when file from the list of names is found.
//	long result;	// The result/status of HCC (FAT) library calls.

	setSetPointMgrStatusHcc(f_enterFS());
	setSetPointMgrStatusHcc(f_chdrive(DRV_B));	// Set to drive B:, the USB drive.

	while (TRUE)
	{
		switch (action)
		{
		case MANAGER_READING:
			if (fileNames != NULL)	//GJS Probably need to handle this better.  WRitten this way for now for debugging.
			{
				switch (setPointActionSubstate)
				{
				case FILE_INIT:	// Init XML state machine and open the file for reading.
					setSetPointMgrStatusState(STATE_READING);
					setSetPointMgrStatusHcc(F_NO_ERROR);

					// If the set points file is not already open, try to open it.
					if (fileSetPoints == NULL)
					{
						setSetPointMgrStatusHcc(F_ERR_NOTFOUND);	/* This error code is "artificial," in that
																					this code puts this error here, instead of
																					the HCC driver.  When the file is not
																					found, HCC returns 0, which normally means
																					"success."  But we know that the real
																					failure if we get here is that the file
																					could not be opened.  There could be many
																					causes, but "not found" is the most
																					common and that's what is put here.*/

						fileIndex = 0;
						fileFound = FALSE;

						while ( (fileNames[fileIndex] != NULL) && (fileFound == FALSE)
								&& (fileIndex < FILE_NAME_LIST_INDEX_MAX) )
						{
							fileSetPoints = f_open(fileNames[fileIndex], FILE_OPEN_MODE_READ_ONLY);

							// Check that the file opened and get the file size.  If not opened, loop to try the
							//	next filename.
							if (fileSetPoints != NULL)
							{	// Opened OK.
								fileFound = TRUE;
								fileSize = f_filelength(fileNames[fileIndex]);
								setSetPointMgrStatusHcc(F_NO_ERROR);
							}
							else
							{	// File not found, so loop to next in list.
								++fileIndex;
							}
						}
					}
					else	// Seek to the beginning.
					{
						setSetPointMgrStatusHcc(f_seek(fileSetPoints, 0, F_SEEK_SET));
					}

					if (fileSetPoints != NULL)
					{
						if (readFilePass == 1)
						{
							// first pass is for validating the data, checksum, etc.
							xmlInitProcessing(xpc_VALIDATE, seed, nodeTable, nodeIndexMax);
							setSetPointMgrStatusState(STATE_VALIDATING);
						}
						else	// second pass is for actually updating the settings we read in
						{
							xmlInitProcessing(xpc_UPDATE, seed, nodeTable, nodeIndexMax);
						}

						setPointActionSubstate = FILE_TRANSFER_DATA;
					}
					else
					{
						//GJS All files failed to open and need to handle the failure here
						setSetPointMgrStatusHcc(F_ERR_NOTFOUND);	/* This error code is "artificial," in that
																					this code puts this error here, instead of
																					the HCC driver.  When the file is not
																					found, HCC returns 0, which normally means
																					"success."  But we know that the real
																					failure if we get here is that the file
																					could not be opened.  There could be many
																					causes, but "not found" is the most
																					common and that's what is put here.*/
						setSetPointMgrStatusState(STATE_HCC_ERROR);
						managerSleep(&fileSetPoints);
					}
					break;

				case FILE_TRANSFER_DATA:	// Read data.
					transferBytesCnt = fileSize - f_tell(fileSetPoints);
					if (transferBytesCnt >= bufferSize)
					{
						transferBytesCnt = bufferSize;
					}

					f_read(fileBuffer, sizeof(char), transferBytesCnt, fileSetPoints);

					setPointActionSubstate = FILE_PROCESS_DATA;
					break;

				case FILE_PROCESS_DATA:	//Process data.
					//  Process the data in the block we just read in from the file.
					//  First pass is validation only.  Second pass will update settings.
					setSetPointMgrStatusXml(xmlProcessData(fileBuffer));

					if ( (f_tell(fileSetPoints) < fileSize) && (getSetPointMgrStatus().xml == xsc_OK) )
					{
						setPointActionSubstate = FILE_TRANSFER_DATA;   //we need to circle around to get more data
					}
					else
					{
						if (getSetPointMgrStatus().xml == xsc_OK)
						{
							//  Hit the end of the file -- finish the xml processing
							setSetPointMgrStatusXml(xmlFinishProcessing());
						}

						if ((readFilePass == 1) && (getSetPointMgrStatus().xml == xsc_OK))
						{
							readFilePass = 2;
							setPointActionSubstate = FILE_INIT;
						}
						else
						{
							setPointActionSubstate = FILE_FINISH;  //else were done, shutdown
						}
					}
					break;

				case FILE_FINISH:	//Set point UL complete; Return to vdrive logging.
					setPointActionSubstate = FILE_INIT;

					if (getSetPointMgrStatus().xml == xsc_OK)
					{
						setSetPointMgrStatusState(STATE_SUCCESS);
						setSetPointMgrStatusXml(xsc_OK);
						setSetPointMgrStatusHcc(F_NO_ERROR);
		//				v2_msg_tmr = 3 * 16;
		//				start_song(good_event_song);
					}
					else //error in crc or processing
					{
		//GJS The status should probably not be changed here, as it will be set above.  Need to check on this.
						setSetPointMgrStatusState(STATE_XML_ERROR);
		//				v2_msg_tmr = 10 * 16;
		//				start_song(bad_key_song);
					}

					managerSleep(&fileSetPoints);
					break;

				default:
					managerSleep(&fileSetPoints);
					break;
				}
			}
			else	// File names are NULL, so wait here until first call with good names.
			{
				managerSleep(&fileSetPoints);
			}
			break;


		case MANAGER_WRITING:
			switch (setPointActionSubstate)
			{
			case FILE_INIT:	// Init XML state machine and open the file for writing.
				setSetPointMgrStatusState(STATE_WRITING);
				setSetPointMgrStatusHcc(F_NO_ERROR);

				// If the set points file is not already open, try to open it.
				if (fileSetPoints == NULL)
				{
/*GJS Does this fileNames[] part need to be more generic to allow it to loop through all possible
 * choices until NULL is reached?  Right now, it just takes the specific case of using the first
 * file name in the list.  In either case, the '0' should probably be replaced with a const.  (Or the
 * whole section should be rewritten to work in a different way.)
 */
					setSetPointMgrStatusHcc(F_ERR_NOTFOUND);	/* This error code is "artificial," in that
																				this code puts this error here, instead of
																				the HCC driver.  When the file is not
																				found, HCC returns 0, which normally means
																				"success."  But we know that the real
																				failure if we get here is that the file
																				could not be opened.  There could be many
																				causes, but "not found" is the most
																				common and that's what is put here.*/

					if (fileNames[0] == NULL)
					{	// If the first file name is invalid, don't try to open it and just set an error.
						setSetPointMgrStatusHcc(F_ERR_INVALIDNAME);
					}
					else
					{
						fileSetPoints = f_open(fileNames[0], FILE_OPEN_MODE_WRITE_ONLY);

						if (fileSetPoints != NULL)
						{
							setSetPointMgrStatusHcc(F_NO_ERROR);
						}
						else
						{	// If opening the file failed, flag an "unknown" error because we don't know why it
							// failed to open.
							//GJS I believe this is a function to get the error code, which would be much better
							// here.  I just haven't looked it up yet.
							setSetPointMgrStatusHcc(F_ERR_UNKNOWN);
						}
					}
	/*GJS  END the fileNames[] part. */
				}
				else	// Seek to the beginning.
				{
//									setPointMgrStatus.hcc = f_seek(fileSetPoints, 0, F_SEEK_SET);
				}

				if (fileSetPoints != NULL)
				{
					//  After we write each block of data to the file data buffer, we'll send it
					//  to the xml processor so it will calculate the crc for us as we go.
					//  When we need to write the CRC value to the file, it's ready to go.
					xmlInitProcessing(xpc_CRC_ONLY, seed, nodeTable, nodeIndexMax);

					//writeSetPointsInit();

					setPointActionSubstate = FILE_TRANSFER_DATA;
				}
				else
				{
					//GJS All files failed to open and need to handle the failure here
					setSetPointMgrStatusHcc(F_ERR_NOTFOUND);	/* This error code is "artificial," in that
																					this code puts this error here, instead of
																					the HCC driver.  When the file is not
																					found, HCC returns 0, which normally means
																					"success."  But we know that the real
																					failure if we get here is that the file
																					could not be opened.  There could be many
																					causes, but "not found" is the most
																					common and that's what is put here.*/
					setSetPointMgrStatusState(STATE_HCC_ERROR);
					managerSleep(&fileSetPoints);
				}
				break;

			case FILE_TRANSFER_DATA:

				write_setpoints_info(fileBuffer, fileSetPoints);
				setPointActionSubstate = FILE_FINISH;  // done, shutdown
				
				// >>> Set xml parser status to OK to get going.  cjv.
				// >>> Might have reason while writing where parser status is not
				// >>> OK.
				setSetPointMgrStatusXml(xsc_OK);
				
/*
				transferBytesCnt = write_setpoints_info(fileBuffer);

				if (transferBytesCnt > 0)
				{
					//  Pass data ptr to the xml routine so it can add to the checksum
					setSetPointMgrStatusXml(xmlProcessData(fileBuffer));

					//GJS Need to do something with return value of f_write to ensure write was successful.
					f_write(fileBuffer, sizeof(char), transferBytesCnt, fileSetPoints);
				}
				else
				{
					setPointActionSubstate = FILE_FINISH;  //else were done, shutdown
				}
*/				
			break;

			case FILE_FINISH:	//Set point DL complete.
				setPointActionSubstate = FILE_INIT;

				if (getSetPointMgrStatus().xml == xsc_OK)
				{
					setSetPointMgrStatusState(STATE_SUCCESS);
					setSetPointMgrStatusXml(xsc_OK);
					setSetPointMgrStatusHcc(F_NO_ERROR);
	//				v2_msg_tmr = 3 * 16;
	//				start_song(good_event_song);
				}
				else //error in crc or processing
				{
	//GJS The status should probably not be changed here, as it will be set above.  Need to check on this.
					setSetPointMgrStatusState(STATE_XML_ERROR);
	//				v2_msg_tmr = 10 * 16;
	//				start_song(bad_key_song);
				}

				managerSleep(&fileSetPoints);
				break;

			default:
				break;
			}
			break;

		default:
			managerSleep(&fileSetPoints);
			break;
		}
	}
}


/*-------------------------------------------------------------------------------------------------------
 *	Causes the Set Point Manager Task to clean up and suspend itself.  Usually done when finished with a
 *	task, but can also happen upon an error condition.
 *
 *
 *	returns		none
 *-----------------------------------------------------------------------------------------------------*/
void managerSleep(F_FILE ** fileHandle)
{
	f_close(*fileHandle);	// Close the open file.
	*fileHandle = NULL;	// Clear the file handle.

//	action = MANAGER_IDLE;	// Set Manager to an idle state so it can wake up ready to go.

	vTaskSuspend(NULL);
}


/*-------------------------------------------------------------------------------------------------------
 *	Launches (resumes) the set point manager task to start reading set points out of a file on the USB
 *	drive.  It uses a caller-defined list of filenames to search for an appropriate file to open and
 *	import.
 *
 *	names			An array of pointers to chars (strings) that contain all the list of file names that
 *					should be used to try to read a file from the file system.  (String pointers may point to
 *					const/literal values or to variables.)
 *					The final value in the table must be NULL.
 *	returns		void
 *-----------------------------------------------------------------------------------------------------*/
void readSetPointsFile(char const * const names[])
{
	//TODO Should probably return a status if the task resumed properly or not.
	//TODO Should verify that reading/uploading of set points is allowed so as not to clobber another running operation.
	if (names != NULL)
	{
		fileNames = names;

		action = MANAGER_READING;
		vTaskResume(handleSetPointMgrTask);
	}
}


/*-------------------------------------------------------------------------------------------------------
 *	Launches (resumes) the set point manager task to start writing set points out to a file on the USB
 *	drive.  It uses a caller-defined list of filenames to search for an appropriate file to open to
 *	export to settings.
 *
 *	names			An array of pointers to chars (strings) that contain all the list of file names that
 *					should be used to try to write a file to the file system.  (String pointers may point to
 *					const/literal values or to variables.)
 *					The final value in the table must be NULL.
 *	returns		void
 *-----------------------------------------------------------------------------------------------------*/
void writeSetPointsFile(char const * const names[])
{
	//TODO Should probably return a status if the task resumed properly or not.
	//TODO Should verify that reading/uploading of set points is allowed so as not to clobber another running operation.
	if (names != NULL)
	{
		fileNames = names;

		action = MANAGER_WRITING;
		vTaskResume(handleSetPointMgrTask);
	}
}


enum SetPointTransferMgrAction getLastActionState(void)
{
	return action;
}


static struct SetPointMgrStatus *mgrStatus;

static void initSetPointMgrStatus(struct SetPointMgrStatus *status)
{
	mgrStatus = status;
}

/*-------------------------------------------------------------------------------------------------------
 *
 *
 *
 *	returns		Copy of struct SetPointMgrStatus that holds the status of the Set Points Manager task.
 *-----------------------------------------------------------------------------------------------------*/
struct SetPointMgrStatus getSetPointMgrStatus(void)
{
	struct SetPointMgrStatus status = *mgrStatus;

	mgrStatus->hasChanged = FALSE;

/*
	setPointMgrStatus.hasChanged = FALSE;

	if (setPointMgrStatus.hcc != lastReadSetPointMgrStatus.hcc)
	{
		lastReadSetPointMgrStatus.hcc = setPointMgrStatus.hcc;
		setPointMgrStatus.hasChanged = TRUE;
	}

	if (setPointMgrStatus.state != lastReadSetPointMgrStatus.state)
	{
		lastReadSetPointMgrStatus.state = setPointMgrStatus.state;
		setPointMgrStatus.hasChanged = TRUE;
	}

	if (setPointMgrStatus.xml != lastReadSetPointMgrStatus.xml)
	{
		lastReadSetPointMgrStatus.xml = setPointMgrStatus.xml;
		setPointMgrStatus.hasChanged = TRUE;
	}


#if 0	// Don't think statuses should be cleared here.  Use hasStatusChanged flag instead.


	// Clear out the HCC error once it's read.  (The other two statuses need to be persistent.)
	//GJS Is persistence true?  Or should XML error be cleared, too?
	setPointMgrStatus.hcc = F_NO_ERROR;
	setPointMgrStatus.xml = xsc_OK;
	if (setPointMgrStatus.state == STATE_)
	{
		setPointMgrStatus.state = ;
	}

#endif

	return setPointMgrStatus;
*/

	return status;
}

uint8_t isSetPointMgrBusy(void)
{
	if (mgrStatus->state == STATE_FINISHING
			|| mgrStatus->state == STATE_VALIDATING
			|| mgrStatus->state == STATE_INIT
			|| mgrStatus->state == STATE_PROCESS_DATA
			|| mgrStatus->state == STATE_READING
			|| mgrStatus->state == STATE_WRITING)
	{
		return TRUE;
	}
	else
	{
		return FALSE;
	}
}

uint8_t isSetPointMgrErrored(void)
{
	if (mgrStatus->hcc != F_NO_ERROR
			|| mgrStatus->xml != xsc_OK
			|| mgrStatus->state == STATE_XML_ERROR)
		{
			return TRUE;
		}
		else
		{
			return FALSE;
		}
}

static void setSetPointMgrStatusState(enum SetPointMgrState newState)
{
	if (newState != mgrStatus->state)
	{
		mgrStatus->state = newState;
		mgrStatus->hasChanged = TRUE;
	}
}

static void setSetPointMgrStatusHcc(long hccStatus)
{
	if (hccStatus != mgrStatus->hcc)
	{
		mgrStatus->hcc = hccStatus;
		mgrStatus->hasChanged = TRUE;
	}
}

static void setSetPointMgrStatusXml(XmlStatus xmlStatus)
{
	if (xmlStatus != mgrStatus->xml)
	{
		mgrStatus->xml = xmlStatus;
		mgrStatus->hasChanged = TRUE;
	}
}

