// ************************************************************************************************
//
//                            A c t i v i t y L o g I o. h
//
//  This file provides routines for outputting Activity Log and Error Log info
// ************************************************************************************************

#ifndef ACTIVITYLOGIO_H
#define ACTIVITYLOGIO_H


//  G l o b a l   V a r i a b l e s
//  For efficiency, the routines that create text descriptions of Activity Log
//  and Error Log messages will use these global variables.  The caller will
//  copy the desired code, subcode1, and subcode2 values into these variables,
//  call the appropriate routine, and the results will appear in the log_x_msgs.
extern int16_t  aio_log_x_code;
extern int16_t  aio_log_x_subcode1;
extern int16_t  aio_log_x_subcode2;

extern uint8_t  aio_log_x_deg_symbol;      //  Can't use CHAR_DEG for external outputs

//  The A-LOG display format has room for 8 chars in each sequence of the display.
//  NOTE: These arrays ARE NOT used as NUL-terminated strings!!! 
//        But an "empty" (unused) string WILL have a NUL character in byte[0].
extern char  aio_log_x_msg1[8];
extern char  aio_log_x_msg2[8];     //  NOTE: These are NOT null-terminated strings!
extern char  aio_log_x_msg3[8];



// -----------------------------------------------------------------------------------------------------
//  F u n c t i o n   P r o t o t y p e s
// -----------------------------------------------------------------------------------------------------

// -----------------------------------------------------------------------------------------------------
//  put_text_prog_mode()
//
//  Puts an 8-char description of the indicated program mode at the put_ptr location & advances ptr.
// -----------------------------------------------------------------------------------------------------
void put_text_prog_mode(uint8_t prog_mode);


// --------------------------------------------------------------------------------------
//  a i o _ g e t _ l o g _ x _ e r r _ c o d e _ m s g s _ 1 _ t o _ 3
//
//  This routine examines the current value of "aio_log_x_code", "aio_log_x_subcode1",
//  and "aio_log_x_subcode1", and constructs the appropriate Error Log display messages
//  in the aio_log_x_msg1, msg2, and msg3 text arrays. 
// --------------------------------------------------------------------------------------
void aio_get_log_x_err_code_msgs_1_to_3( void ); 
                                       


// --------------------------------------------------------------------------------------
//  a i o _ g e t _ l o g _ x _ a c t i v i t y _ c o d e _ m s g s _ 1 _ t o _ 3
//
//  This routine examines the current value of "aio_log_x_code", "aio_log_x_subcode1",
//  and "aio_log_x_subcode1", and constructs the appropriate Error Log display messages
//  in the aio_log_x_msg1, msg2, and msg3 text arrays. 
// --------------------------------------------------------------------------------------
void aio_get_log_x_activity_code_msgs_1_to_3( void ); 
                                       


// --------------------------------------------------------------------------------------
//  s h o w _ a c t i v i t y _ l o g _ i n f o
//
//  This routine handles all the display and navigation needed to view the Activity Log
//  info on the control's display panel.
// --------------------------------------------------------------------------------------
void show_activity_log_info( void );


#endif // ACTIVITYLOGIO_H

/*  end of file  */


