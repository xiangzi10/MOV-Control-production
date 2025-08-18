// ***********************************************************************
//
//                              D c P r o g . h
//
//  This file provides "Data Log Program" (configuration) mode.
// ***********************************************************************

#ifndef DCPROG_H			//  include guard
#define DCPROG_H

#include "dataLog.h"

//  F u n c t i o n   P r o t o t y p e s

void do_dc_prog_mode_user_io( void );
DataLogReportStatus do_info_mode_report_user_io( int printToOption );
void handleUSBUnmount( void );

#define PRINT_REPORT_TO_CURRENT_OUTPUT 0
#define PRINT_REPORT_TO_USB 1
#define  CI_MAX_VALUE    1

#endif // DCPROG_H

/*  end of file  */
