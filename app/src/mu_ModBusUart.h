// **************************************************************************************
//
//                         m u _ M o d B u s U a r t . H
//
//  This file defines the routines and variables that provide the ModBus network
//  communications capabilities.
// **************************************************************************************

#define FILE_mu_ModBusUart_H



//  Port & Register Defines for communications...

#define BAUD_9600  0x04       //  9600 baud when using 10MHz oscillator
#define BAUD_4800  0x05       //  4800 baud when using 10MHz oscillator
#define BAUD_2400  0x06       //  2400 baud when using 10MHz oscillator
#define BAUD_1200  0x07       //  1200 baud when using 10MHz oscillator 

#define BAUD_INIT  BAUD_9600

#define MODBUS_BAUD_INIT  BAUD_9600


#define SCCR1_INIT  0x00      //  8-bit data, wake-up on idle line

#define SCCR2_SCI_OFF  0x00      //  All interrupts off, normal operation


#define SCCR2_RIE_TE_RE       (bRIE+bTE+bRE)

#define SCCR2_TIE_RIE_TE_RE   (bTIE+bRIE+bTE+bRE)

#define SCCR2_TCIE_RIE_TE_RE  (bTCIE+bRIE+bTE+bRE)


//  Timer Output Compare #3 is used for timing functions.  Basically, we want the timer
//  to generate a delay that corresponds to 3.5 character periods, at 9600 BAUD.

//  TCNT_HZ indicates how many clock counts we get in one second.  
//  At 9600 BAUD, we have 960 character periods per second (start bit, 8 data, stop bit).
//  "TCNT_HZ / 960" is number of clock ticks per character, and we want 3.5 of these.

// #define  TOC3_3pt5_CHAR_PERIOD ((unsigned int)(3.5*TCNT_HZ/960))

//  >>> Modification
//  Gateway & PC can't assure continuous stream of characters -- might get gaps in msg.
//  We will allow a MUCH BIGGER gap than 3.5 chars, so that we don't give up in the
//  middle of a good message just because gap in message.  However, we also end up
//  wasting time before servicing a message.
#define  TOC3_3pt5_CHAR_PERIOD ((uint16_t)(10.0*TCNT_HZ/960))




// #pragma function=non_banked

//---------------------------------------------------------------------------------------
//  m u _ d o _ m o d b u s _ u a r t _ i o 
//
//  This routine handles the uart transmit and receive functions when operating in 
//  MODBUS mode.  The low-level xmit/rcv routines send or receive entire packets.
//---------------------------------------------------------------------------------------
void mu_do_modbus_uart_io( void );



// #pragma function=default




/*  end of file  */


