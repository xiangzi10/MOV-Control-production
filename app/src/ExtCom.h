/* *********************************************************************** */
/*                                                                         */
/*                           E x t - C o m . H                             */
/*                                                                         */
/*  This file defines the routines and variables that provide external     */
/*  communications capabilities -- ie cabled or infra-red communications   */
/*  links between the control and a PC or printer, etc.                    */
/*                                                                         */
/* *********************************************************************** */



// #pragma  memory=dataseg(ExtCom_Ram)

// *********************************************************************************************************
// ************************  H I G H   L E V E L   A C C E S S   V A R I A B L E S  ************************
// *********************************************************************************************************

//  These variables are generally used for the communications "application" code -- i.e. the routines that
//  perform datalogging or report generation, etc.  Different protocols may use the variables in very
//  different ways -- or might ignore some variables altogether.



//  c o _ a c t i v e _ c o m m _ i n t e r f a c e
//  The "active" interface indicates which communications interface, if any, is active.
//  The assign values are the same as for the sys.comm_interface variable 
//  (i.e. CI_OFF, CI_RS232, CI_MEMORY_CARD, CI_HPNET).
//  The "active" interface routines must continually monitor the "requested interface"
//  variable (below), and must automatically shut down when a different interface is
//  being requested.
extern uint8_t co_active_comm_interface;
//  (See sysparms.h for values)

//  c o _ r e q _ c o m m _ i n t e r f a c e
//  The "requested" interface is what we would really like to have active right at this
//  very moment.  If an override is requested by a user io routine, that is what we want.
//  Otherwise, we want whatever is programmed in the sys.comm_interface setting.  If the
//  active interface is different from the desired interface, the active interface will
//  need to shut down before we can activate the "requested" interface.
extern uint8_t co_req_comm_interface;


//  M e m o r y   C a r d   A u t o d e t e c t
//  If we are set for LonWorks/Modbus interface, but we have not received any data for
//  X seconds, then we will momentarily switch over to MMC mode and see if we happen
//  to have an MMC module and card installed.  If so, we'll operate in MMC mode for
//  as long as we continue to detect the MMC card.  Otherwise, if we try for X seconds
//  to detect an MMC card and fail to detect one, we'll switch back to LonWorks/Modbus
//  mode.  This toggling back and forth will continue until we successfully operate in
//  one mode or the other.

extern uint8_t co_try_memory_card_detect_secs;  //  > 0  ==>  override LonWorks setting and
                                             //   spend X seconds trying to detect MMC card



//  c o _ a c t i v e _ c o m m _ a p p l i c a t i o n 
//  This specifies a currently *active* communications "application".  We can only manage
//  one "data stream" application at a time:  CAPP_DATALOG, CAPP_REPORT, CAPP_LOAD, 
//  CAPP_SAVE.  Otherwise, the application should be set to CAPP_OFF.
//
//  Note that there is no "req comm application" or "user io req application" mechanism
//  in place, and no "shutdown" process when changing applications.  Whatever application
//  identifier is stored in "active comm app" is run.  That application runs until it
//  deactivates itself, or until some other application is assigned to "active comm app".
//  If no application is running, and sys.datalog_format_code != OFF, then the Main Loop
//  will automatically activate the datalogging application.  If datalogging is running
//  and sys.datalog_format_code = OFF, then Main Loop will automatically stop datalog.
extern uint8_t  co_active_comm_application;
#define CAPP_OFF         0
#define CAPP_DATALOG     1
#define CAPP_REPORT      2
#define CAPP_LOAD        3
#define CAPP_SAVE        4

#define CAPP_MAX_VALUE   2    //  Load and Save not implemented yet





//  c o m m _ x m i t _ d a t a
//  The "xmit data" variable is NOT used by the low-level communications routines, and instead
//  may optionally be used by the communications application code.  In datalog mode or report
//  mode, for example, the comm_xmit_data.byte[] array can be used to construct the next "line"
//  of data -- which can actually be more than one line long.
//
//  NOTE: It is up to the application to determine whether or not the associated "byte_cnt"
//  variable is maintained, and whether or not the data is a NUL-terminated string.  Any code
//  accessing this variable must clearly understand how the data structure is being used.
//  In most text situations, it is desireable to do both: use "byte_cnt" and NUL-termination.
//  In most binary data situations, only the "byte_cnt" can be relied upon, since the data
//  itself could contain 0 (NUL) characters.

#define COMM_XMIT_DATA_SZ  (250)

typedef struct 
{

     
// >>> byte_cnt should be uint32_t because ARM addresses are 32 bit.
// >>> One instance of calculating byte_cnt is a subtraction of two addresses.
// >>> If data typed changed then all references (functions, calculations, etc.)
// >>> would need to be checked before substitution of data type.
  
  
	int16_t   byte_cnt;               	//  Number of data bytes to be copied into xmit buffer

   char  byte[COMM_XMIT_DATA_SZ];   //  Data bytes being prepared for transmission
     
} comm_xmit_data_type;

extern comm_xmit_data_type  comm_xmit_data;


//  c o m m _ r c v d _ d a t a
//  The "rcvd data" variables are NOT used by the low-level communications routines.  Instead,
//  communications applications may optionally use the "rcvd data" structure to reconstruct
//  commands or messages which are retrieved one byte at a time from the comm_rcv_buf.
//
//  NOTE: It is up to the application to determine whether or not the associated "byte_cnt"
//  variable is maintained, and whether or not the data is a NUL-terminated string.  Any code
//  accessing this variable must clearly understand how the data structure is being used.
//  In most text situations, it is desireable to do both: use "byte_cnt" and NUL-termination.
//  In most binary data situations, only the "byte_cnt" can be relied upon, since the data
//  itself could contain 0 (NUL) characters.


// #define COMM_RCVD_DATA_SZ  (100)
// 
// typedef struct {
// 
//      int16_t   byte_cnt;                    //  Number of data bytes copied from the rcv buffer
// 
//      uint8_t  byte[COMM_RCVD_DATA_SZ];     //  Should be NUL-terminated for debug convenience
//      
// } comm_rcvd_data_type;
// 
// extern comm_rcvd_data_type  comm_rcvd_data;






// *********************************************************************************************************
// *************************  L O W   L E V E L   A C C E S S   V A R I A B L E S  *************************
// *********************************************************************************************************


//  c o m m _ x m i t _ b u f
//  This RAM buffer is used to hold transmit data by the currently active communications system.
//
//  In simple RS232 operation, the ISR-driven communications routines fetch successive characters
//  from this buffer and write them to the serial com data register for transmission to the 
//  communications link.  Other communication modes may use this buffer in other ways.
//
//  The buffer is always operated as a circular buffer, where data may be put into the buffer
//  (via the "in ptr") by the application routines, at the same time data is being transmitted
//  (via the "out ptr") by the ISR communications routine.

#define  COMM_XMIT_BUF_SIZE  (500)
#define  COMM_XMIT_BUF_MAX_INDEX  (COMM_XMIT_BUF_SIZE-1)

typedef struct {

     uint8_t      *in_ptr;       //  Points to where the *next* char should be placed into the data[].
                              //  To put char into buffer:  *in_ptr = char;  in_ptr++;  byte_cnt++;

     uint8_t      *out_ptr;      //  Points to the *next* char to be transmitted from the xmit data[].
                              //  To get char out of buffer: char = *out_ptr; out_ptr++; byte_cnt--;

     int16_t       byte_cnt;      //  Indicates how many bytes are in xmit buf waiting to be transmitted.
                              //  While we could calculate this value from the "in ptr" and "out ptr"
                              //  values, it seems better to simply manage cnt each time chars are
                              //  put into the buffer by the communications application code,
                              //  or taken out and transmitted by the low-level ISR routines.

     uint8_t      byte[COMM_XMIT_BUF_SIZE];     //  The actual data buffer array

} comm_xmit_buf_type;


extern comm_xmit_buf_type  comm_xmit_buf;  




//  c o m m _ r c v _ b u f
//  This RAM buffer is used to hold received data by the currently active communications system.
//
//  In simple RS232 operation, the ISR-driven communications routines fetch successive characters
//  from the hardware rcv register and place them into this buffer.  Other communication modes
//  may use this buffer in other ways.
//
//  The buffer is always operated as a circular buffer, where received data may be put into the 
//  buffer (via the "in ptr") by the low level ISR routines, at the same time data is being 
//  retrieved (via the "out ptr") by the communications application routine.

#define  COMM_RCV_BUF_SIZE  (200)
#define  COMM_RCV_BUF_MAX_INDEX  (COMM_RCV_BUF_SIZE-1)

typedef struct {

     uint8_t      *in_ptr;       //  Points to where the *next* char should be placed into data[].
                              //  To put char into buffer:  *in_ptr = char;  in_ptr++;  byte_cnt++;

     uint8_t      *out_ptr;      //  Points to the *next* char to be retrieved from the rcv buf data[].
                              //  To get char out of buffer: char = *out_ptr; out_ptr++; byte_cnt--;

     int16_t       byte_cnt;      //  Indicates how many bytes are in xmit buf waiting to be transmitted.
                              //  While we could calculate this value from the "in ptr" and "out ptr"
                              //  values, it seems better to simply manage cnt each time chars are
                              //  put into the buffer by the communications application code,
                              //  or taken out and transmitted by the low-level ISR routines.

     uint8_t      overrun;       //  This flag will be set TRUE by the low-level received routines when
                              //  a character is received and there is no room in the rcv buffer.
                              //  The response to this flag is up to the application.

     uint8_t      byte[COMM_RCV_BUF_SIZE];     //  The actual data buffer array

} comm_rcv_buf_type;


extern comm_rcv_buf_type  comm_rcv_buf;  



//  C o m m u n i c a t i o n s   S t a t s
//  These variables are used to track the performance and error rates of the communications system.
extern uint16_t  comm_bytes_sent_cnt;
extern uint16_t  comm_bytes_rcvd_cnt;
extern uint16_t  comm_framing_error_cnt;
extern uint16_t  comm_noise_flag_cnt;
extern uint16_t  comm_overrun_cnt;
extern uint16_t  comm_collision_cnt;    // Only used for RS-485 "Collision Detection"

//  The following clock counts the seconds since a byte has been received.
//  It is incremented at 1 hz by a timer interrupt, and is reset to 0 every time
//  we receive a byte from the current communications system.  This is NOT necessarily
//  implemented by all communications systems/UARTs.
//
//  For example, this is used when we are set for LonWorks (Modbus) operation.  If
//  we don't receive anything for a certain time, we'll automatically switch over to
//  MMC mode to see if it looks like there is an MMC plugged on instead.
extern uint8_t  comm_secs_since_byte_rcvd;      //  Up to 255 seconds = 4+ minutes


// #pragma memory = default

/* +++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++ */




// #pragma function=non_banked

/*---------------------------------------------------------------------------------------
*  p u _ i n i t _ c o m m                       (called before timer interrupts enabled)
*
*  This function performs pwr-up initialization of the communications system.
*  The communications system is NOT enabled for use until it is "enabled".
*  
*--------------------------------------------------------------------------------------*/
void pu_init0_comm( void );



//-----------------------------------------------------------------------------------------------------------
//  c o m m _ r e s e t _ r c v _ b u f
//
//  This routine will immediately clear (discard) the contents of the receive buffer.  The in and out
//  pointers will be reset to the start of the buffer, and the byte cnt will be reset to 0.
//
//-----------------------------------------------------------------------------------------------------------
void comm_reset_rcv_buf( void );


//-------------------------------------------------------------------------------------------------
//  c o m m _ r c v _ b u f _ a v a i l a b l e _ c n t
//
//  This function returns the number of available (empty) bytes in the comm_rcv_buf receive
//  buffer.  The value is calculated by taking the total size of the buffer, minus the number of 
//  data bytes already in the buffer.  If the variable tracking the number of data bytes in the
//  buffer has somehow been corrupted and shows N > buffer size, this routine could return a
//  negative number.
//-------------------------------------------------------------------------------------------------
int16_t comm_rcv_buf_available_cnt( void );


//-----------------------------------------------------------------------------------------------------------
//  c o m m _ g e t _ b y t e _ r c v _ b u f
//
//  This routine retrieves the next byte from the receive buffer, which is operated as a circular
//  buffer.
//
//  The caller should first verify that there is at least one bute in the receive buffer to fetch
//  by checking the value of "comm_rcv_buf.byte_cnt".  If > 0, caller can call this routine to 
//  retrieve the next byte from the receive buffer.
//  
//  NOTE: For efficiency, this routine DOES NOT verify there is a character in the buffer before
//  retrieving a character, bumping the pointer, and decrementing the buffer's byte count!
//  The Caller is responsible for checking that BEFORE calling this routine!
//-----------------------------------------------------------------------------------------------------------
uint8_t comm_get_byte_rcv_buf( void );




//-----------------------------------------------------------------------------------------------------------
//  c o m m _ r e s e t _ x m i t _ b u f
//
//  This routine will immediately clear (discard) the contents of the transmit buffer.  The in and out
//  pointers will be reset to the start of the buffer, and the byte cnt will be reset to 0.
//
//  This routine does not directly affect the xmit state machine.  However, if the 232 transmit machine
//  is currently in transmit mode, it will return itself to IDLE at the next xmit interrupt, when it sees
//  there are no more characters to transmit.
//-----------------------------------------------------------------------------------------------------------
void comm_reset_xmit_buf( void );


//-------------------------------------------------------------------------------------------------
//  c o m m _ x m i t _ b u f _ a v a i l a b l e _ c n t
//
//  This function returns the number of available (empty) bytes in the comm_xmit_buf transmit
//  buffer.  The value is calculated by taking the total size of the buffer, minus the number of 
//  data bytes already in the buffer.  If the variable tracking the number of data bytes in the
//  buffer has somehow been corrupted and shows N > buffer size, this routine could return a
//  negative number.
//-------------------------------------------------------------------------------------------------
int16_t comm_xmit_buf_available_cnt( void );


//-------------------------------------------------------------------------------------------------
//  c o m m _ p u t _ b y t e _ x m i t _ b u f
//
//  This routine puts another byte into the xmit buffer (operated as a circular buffer).
//
//  The caller should first verify that there are empty bytes avaiable in the transmit buffer by
//  confirming that "comm_xmit_buf.available_cnt >= 1".  If so, caller can call this routine to
//  feed another byte into the transmit buffer.
//
//  RS232: The call to this routine will assure the transmission process commences as soon as
//  possible (or as soon as XOFF delay expires, if currently blocked.)  No other call is required.
//-------------------------------------------------------------------------------------------------
void comm_put_byte_xmit_buf( char xmit_char );


//-------------------------------------------------------------------------------------------------
//  c o m m _ p u t _ t e x t _ x m i t _ b u f
//
//  This routine puts a NUL-terminated text string into the xmit buffer, which is operated as a
//  a circular buffer.  The copying is based solely on NUL-termination -- NOT on a byte_cnt.
//
//  The caller should first verify that there are enough bytes avaiable in the transmit buffer by
//  confirming "comm_xmit_buf_available_cnt()" is at least as big as the length of the string to be
//  transmitted.  If so, caller can call this routine to feed X more bytes into the transmit buffer.
//
//  NOTE: For efficiency, this routine DOES NOT verify there is room in the buffer before adding
//  each character!  Caller is responsible for checking that BEFORE calling this routine!
//
//  RS232: The call to this routine will assure the transmission process commences as soon as
//  possible (or as soon as XOFF delay expires, if currently blocked.)  No other call is required.
//-------------------------------------------------------------------------------------------------
void comm_put_text_xmit_buf( char *xmit_text_ptr );



//-----------------------------------------------------------------------------------------------------------
//  c o m m _ g e t _ b y t e _ x m i t _ b u f
//
//  NOTE: This is an unusual request -- to get the next character from the TRANSMIT buffer.
//  This routine is mainly implemented to support the "Com Recorder" feature, which captures data
//  normally sent to the RS-232 port and instead writes it into an MMC Memory Card.
//
//  This routine retrieves the next byte from the TRANSMIT buffer when the current communications system is 
//  operating the comm_xmit_buf.data[] as a circular buffer (i.e. not a packet receive buffer).
//
//  The caller should first verify that there are bytes in the receive buffer to fetch by checking the
//  value of "comm_xmit_buf.byte_cnt".  If > 0, caller can call this routine to retrieve the next byte.
//-----------------------------------------------------------------------------------------------------------
uint8_t comm_get_byte_xmit_buf( void );


//---------------------------------------------------------------------------------------
//  c o m m _ t r y _ t o _ p u t _ x m i t _ d a t a _ i n t o _ x m i t _ b u f
//
//  The normal procedure for RS-232/MMC communication is to create the next line
//  (or lines) of data in the xmit_data array, then -- when there is room available --
//  copy the text info from the xmit_data array into the xmit_buf transmit buffer.
//
//  This routine checks to see if there is any data in the xmit_data structure.  If so,
//  and there is room for this data in the xmit buffer, then the xmit_data text is put
//  into the xmit buffer, and the xmit_data structure is reset to the empty state.
// 
//---------------------------------------------------------------------------------------
void comm_try_to_put_xmit_data_into_xmit_buf( void );



//-------------------------------------------------------------------------------------------------
//  c o m m _ r e s e t _ s t a t s _ a n d _ b u f f e r s 
//
//  This function resets the communications stats and resets all buffers to "empty" status.
//
//  NOTE: This routine DOES NOT disable interrupts when resetting the stats and buffers.  This 
//  routine should only be called before the communications system has been enabled, or when the
//  caller has already disabled interrupts.
//-------------------------------------------------------------------------------------------------
void comm_reset_stats_and_buffers( void );




//-------------------------------------------------------------------------------------------------
//  c o m m _ c h e c k _ u a r t _ i o
//
//  Note: This routine is called by the "check_critical_interrupts()" routine. >>> cjv needed???
//
//  The code called here would normally be invoked by the SCI interrupt handler.  However, since
//  other routines can end up keeping interrupts disabled for a "significant" time (while updating
//  display drivers and interfacing with the serial eeprom), we need to make these xmit & rcv
//  operations available for "polled" mode operation.  (That is, if we receive a character, we
//  cannot wait for the SCI interrupt routine to kick in to handle it because interrupts may be
//  disabled for so long that a second character will come in and trash the first one.)
//-------------------------------------------------------------------------------------------------
void comm_check_uart_io( void );


//-------------------------------------------------------------------------------------------------
//  S C I _ i n t e r r u p t
//
//  This is the routine called when a Serial Communications Interrupt (SCI) occurs.
//
//  The code here should exactly match the code in the "com_do_low_level_xmit_rcv()" routine above.
//-------------------------------------------------------------------------------------------------
// interrupt void SCI_interrupt( void );  >>> Use ARM interrupts - cjv


// #pragma function=default




/*  end of file  */


