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

extern XmlNodeInfo const eexNodeInfoTable[];
extern XmlNodeId const eexMaxNodeId;

extern char fileData[FILE_DATA_SZ+1];
#if 0


//extern uint8_t dl_step;

extern char *FileDataPtr;


extern uint16_t filePosn;

//extern uint8_t FileNotFound;

extern uint8_t XmlProcessIndex;

extern int16_t ProcessNumber;

extern uint8_t ul_product_index;

extern uint16_t XmlProcessErrorCnt;

extern uint8_t  gotCheckSumFromData;
extern XmlCrc   checkSumFromData;
extern uint8_t  isModelSectionTagFound;
extern char settings_version_from_data[SETTINGS_VERSION_SIZE];
extern uint8_t  got_settings_version_from_data;


// The FileData[] array is used for parsing the xml file:
// read N bytes from the file into the FileData[] array,
// then examine characters one at a time via the FileDataPtr
// and build the next xml item (tag, value, etc.).


extern uint8_t numberError;

extern uint8_t rangeError;

extern uint8_t productError;
#endif

uint32_t write_setpoints_info(char *buffer, FN_FILE *fileSetPoints);

void resetXmlTagTracking(void);
uint8_t getIsModelTagFound(void);
// void writeSetPointsInit(void);  // Used if file chunking is needed.  cjv.


#endif //READWRITESETPTS_H

/*  end of file  */
