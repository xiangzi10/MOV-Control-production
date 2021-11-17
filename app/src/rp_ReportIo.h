/* *********************************************************************** */
/*                                                                         */
/*                     r p _ R e p o r t I o . H                         */
/*                                                                         */
/* *********************************************************************** */

// #define FILE_rp_ReportIo_H
    
#ifndef RP_REPORTIO_H
#define RP_REPORTIO_H

//  P r i n t i n g   R e p o r t s
//  Reports are handled as a special "override" of the normal data communications or datalogging operations.
//  There is a COM_REPORT protocol setting, but it is not a normal selection to the user.
//  Instead, we have a "print_report_now()" routine that can be called to activate the REPORT protocol.
//  The report protocol is a self-running state machine.  When the report is complete the normal communications
//  settings are restored by the report state machine: if data logging was active before the report was printed,
//  it will be re-activated again when the printing is finished.

extern uint8_t  rp_report_type;

//#define  REPORT_NORMAL     0            //  Just settings and stats
#define  REPORT_ALL        1            //  Settings and stats, plus all slots of Activity Log

#define  NUM_REPORT_TYPES  2
#define  MAX_REPORT_TYPE  (NUM_REPORT_TYPES-1)


//  r p _ r e p o r t _ i t e m _ c n t
//  This count is incremented with each item we print.  Since most items print one line of text,
//  it is *almost* a line counter, but not actually.  The main use of this count is simply as a
//  progress indicator on the front panel display while a print operation is in progress.
extern uint16_t  rp_report_item_cnt;

extern const char rp_report_type_text8[NUM_REPORT_TYPES][9];


     
// #pragma function=banked

/*-----------------------------------------------------------------------------------------------------------
 *  R e p o r t   r o u t i n e s
 *
 *  These routines implement the "Report" message send and receive functions.
 *
 *---------------------------------------------------------------------------------------------------------*/


//---------------------------------------------------------------------------------------
//  r p _ s t a r t _ r e p o r t _ a p p l i c a t i o n
//
//  This routine initializes all necessary variables for activation of the "report" 
//  communications application.
//---------------------------------------------------------------------------------------
void rp_start_report_application( void );


//---------------------------------------------------------------------------------------
//  r p _ s t o p _ r e p o r t _ a p p l i c a t i o n
//
//  This routine takes care of any clean-up or shut down operations for the "report" 
//  communications application.
//---------------------------------------------------------------------------------------
void rp_stop_report_application( void );


//---------------------------------------------------------------------------------------
//  r p _ p r i n t _ r e p o r t _ n o w
//
//  This routine activates the "report" comm application and begin printing the report.
//  If some other comm application is presently active, it will be discontinued.
//---------------------------------------------------------------------------------------
void rp_print_report_now( uint8_t req_report_type );


//-----------------------------------------------------------------------------------------------------------
//  r p _ c a n c e l _ r e p o r t _ n o w
//
//  This routine will immediately discard the contents of the transmit buffer, add a "canceled" message,
//  then transition to the "REP_WAIT_ALL_SENT" state.  When all of the "canceled" message has been sent,
//  the normal report state machine will de-activate the report protocol and re-activate the previous
//  communications operations as indicated by the programmed sys settings.
//-----------------------------------------------------------------------------------------------------------
void rp_cancel_report_now( void );


//-----------------------------------------------------------------------------------------------------------
//  r p _ s h o w _ r e p o r t _ s t a t u s
//
//  This routine is called from Info Mode to report the present status of the report communications.
//  This rtn should be called ONLY if (com_sys_enabled_yn == YN_YES) and (com_protocol == COM_REPORT).
//-----------------------------------------------------------------------------------------------------------
void rp_show_report_status( void );


//---------------------------------------------------------------------------------------
//  r p _ c a l l _ r e p o r t _ a p p l i c a t i o n
//
//  This routine should be called each pass through the main loop if the "Report"
//  communications application is presently active.
//---------------------------------------------------------------------------------------
void rp_call_report_application( void );


// #pragma function=default

#endif // RP_REPORTIO_H

/*  end of file  */


