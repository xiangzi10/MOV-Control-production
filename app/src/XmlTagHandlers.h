/* *********************************************************************** */
/*                                                                         */
/*                           r e a d W r i t e S e t p t s . H             */
/*                                                                         */
/*  This file supplies the Setpoints variables and defines.                 */
/* *********************************************************************** */

#ifndef READWRITESETPTS_H
#define READWRITESETPTS_H

#include <stdint.h>

#include "SysParms.h"
#include "xmlParse.h"


//   V A R I A B L E   D E C L A R A T I O N S 
#define DL_FINISHED 99
#define FILE_DATA_SZ 200

extern XmlNodeInfo const movNodeInfoTable[];
extern XmlNodeId const movMaxNodeId;

extern char fileData[FILE_DATA_SZ+1];

uint32_t write_setpoints_info(char *buffer, FN_FILE *fileSetPoints);

void resetXmlTagTracking(void);
uint8_t getIsModelTagFound(void);
// void writeSetPointsInit(void);  // Used if file chunking is needed.  cjv.


#endif //READWRITESETPTS_H


/*  end of file  */