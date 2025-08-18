/********************************************************************************************************
 *	TaskSetPointTransferMgr.h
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
 *	
 *
 *******************************************************************************************************/


#ifndef TASKSETPOINTTRANSFERMGR_H_
#define TASKSETPOINTTRANSFERMGR_H_

#include "xmlParse.h"


enum SetPointMgrState
{
	STATE_INIT = 0,
	STATE_IDLE,
	STATE_READING,
	STATE_VALIDATING,
	STATE_PROCESS_DATA,
	STATE_FINISHING,
	STATE_SUCCESS,
	STATE_HCC_ERROR,
	STATE_XML_ERROR,

	STATE_WRITING,

	NUM_SETPOINTMGRSTATE
};

enum SetPointTransferMgrAction
{
	MANAGER_IDLE = 0,
	MANAGER_READING,
	MANAGER_WRITING,
	NUM_SETPOINTTRANSFERMGRACTION
};


struct SetPointMgrStatus
{
	enum SetPointMgrState state;
	long hcc;	// Type is 'long' because HCC documentation indicates most functions return long.
	XmlStatus xml;

	uint8_t hasChanged;	// Used to indicate if status has changed since last read of statuses.
};

struct SetPointMgrOptions
{
	XmlCrc const crcSeed;
	XmlNodeInfo const (*nodeInfoTable)[];
	XmlNodeId const nodeInfoMaxIndex;
	uint16_t fileBufferSize;
	char *fileBuf;
};

// Function prototypes:
void setPointTransferManagerInit(struct SetPointMgrOptions *options);
void readSetPointsFile(char const * const names[]);
void writeSetPointsFile(char const * const names[]);
struct SetPointMgrStatus getSetPointMgrStatus(void);
uint8_t isSetPointMgrBusy(void);
uint8_t isSetPointMgrErrored(void);
enum SetPointTransferMgrAction getLastActionState(void);

#endif // TASKSETPOINTTRANSFERMGR_H_
