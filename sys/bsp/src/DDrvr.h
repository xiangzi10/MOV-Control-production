// **********************************************************************************************************
//
//                              D D r v r . h
//
//  This file supplies the display driver updating routines.  
//  These routines convert the high level display information (ASCII codes) 
//
// **********************************************************************************************************

/*      A l p h a   D i s p l a y   S e g m e n t   M a s k s

 *  The following definitions give the bit masks for specific segments in the
 *  14-segment alphanumeric displays.  These values must be updated to match
 *  the actual connection order on the Target system display board.
 *
 *  N O T E :  
 *  The Seg_x masks defined below are 16-bit masks RIGHT-JUSTIFIED, 
 *  so that the top two bits are unused, and the 14 segment bits are 
 *  mapped to the segments as indicated.
 *
 *  */


/*  N o t e :  Segments occupy bottom 14 bits:  00xxxxxx xxxxxxxx  */

/*
// Pin assignments on segment driver chip (* see below):

#define SEG14_J	0x2000
#define SEG14_N   0x1000
#define SEG14_M   0x0800
#define SEG14_K   0x0400
#define SEG14_D   0x0200
#define SEG14_H   0x0100
#define SEG14_G   0x0080	
#define SEG14_E   0x0040
#define SEG14_P   0x0020
#define SEG14_A   0x0010
#define SEG14_F   0x0008
#define SEG14_L   0x0004
#define SEG14_C   0x0002
#define SEG14_B   0x0001
*/

// * Since the display driver chip requires the high byte of the data before the low byte
// and stores data in little endian, swap the high and low byte here to make the display
// driver code more efficient.

#define SEG14_P   0x8000	//b7
#define SEG14_E   0x4000	//b6
#define SEG14_N   0x2000	//b5
#define SEG14_A   0x1000	//b4
#define SEG14_F   0x0800	//b3
#define SEG14_K   0x0400	//b2
#define SEG14_C   0x0200	//b1
#define SEG14_B   0x0100	//b0

#define SEG14_H	0x0020	//b13
#define SEG14_M   0x0010	//b12
#define SEG14_L   0x0008	//b11
#define SEG14_J   0x0004	//b10
#define SEG14_D   0x0002	//b9
#define SEG14_G   0x0001	//b8







// The ascii table returns word values.  The decimal point is in b14 of the driver data.
// However, by the time the dp is handled the data is broken up into high and low bytes.
// So, if working with a word the dp mask would have been 0x4000; however, the ddrvr code only
// uses the high byte.  Therefore 0x40 is used.  
// #define SEG14_DP	0x40 
// Likewise the top bit (b15) of the word is used to turn on an led; but, applied as the top bit of a byte.
// #define LED_ON_BIT 0x80

// This bit field is used to modularize the display driver code.
// Make sure bit field values and above segments match.

typedef struct 
{
	uint16_t H:1;		// b8		* Driver bit order.
	uint16_t D:1;		// b9
	uint16_t K:1;		// b10
	uint16_t M:1;		// b11
	uint16_t N:1;		// b12
	uint16_t J:1;		// b13
	uint16_t DP:1;	   // b14
	uint16_t LED:1;	// b15
	uint16_t B:1;		// b0 
	uint16_t C:1;		// b1
	uint16_t L:1;		// b2
	uint16_t F:1;		// b3
	uint16_t A:1;		// b4
	uint16_t P:1;		// b5
	uint16_t E:1;		// b6
	uint16_t G:1;		// b7
} DDrvrData;
// * Data transfer is done with MSB sent out first (big endian); so, do swap in struct. 


 

// Bank Driver bits.
// Strobe the 16 character display by turning on (setting high) the bank bits:
// UL5891 Bank Driver Output Assignments
#define DDRVR_BANK_2_6 	(b2+b6)	// Digits 0, 4, 8, 12.
#define DDRVR_BANK_0_4	(b0+b4)	// Digits 1, 5, 9, 13.
#define DDRVR_BANK_1_5	(b1+b5)	// Digits 2, 6, 10, 14.
#define DDRVR_BANK_3_7	(b3+b7)	// Digits 3, 7, 11, 15.

// The display driver buffer page value is either 0 or 1.  There are two buffer pages, the one that can be updated
// and the one that is currently being displayed (its contents can be clocked out the SPI).
extern uint8_t DDrvrBufPage;


//  F u n c t i o n   P r o t o t y p e s

// #pragma function=banked

// void upd_ddrvr_bufs( uint8_t interrupt_ctrl_allowed );

// void UpdateDisplayDriverBuffers ( void ); 

//void UpdateDisplayDriverBuffers ( Display * display, uint16_t * numberButtonLeds, uint16_t * miscLEDs);

void UpdateDisplayDriverBuffers ( Display * display, uint32_t leds, uint8_t moreLeds);

void strobeAndUpdateDisplayDrvrs(void);

// #pragma function=default



/*  end of file  */
                              

