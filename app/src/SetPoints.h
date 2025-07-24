/*
 * SetPoints.h
 *
 *  Created on: Jun 16, 2014
 *      Author: Greg Smith
 */

#ifndef SETPOINTS_H_
#define SETPOINTS_H_

#include "xmlParse.h"

extern uint16_t msgTmr16ths;

void usbInfoMenuHandler(void);
void initSetPointMgr(void);
void displayCRC(void);


#endif /* SETPOINTS_H_ */