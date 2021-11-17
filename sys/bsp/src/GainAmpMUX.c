// GainAmpMUX.c

// --------------------------------------------------------------------------------------
// Programmable gain amp with mux:
// This project is using the TI PGA117 which is a scope gain version of this part.
// The scope gain part has the following possible gains: 1,2,5,10,20,50,100, and 200.
// There is a binary gain part in the same family (which we are NOT using) that has
// the following possible gains: 1,2,4,8,16,32,64, and 128.
// --------------------------------------------------------------------------------------

#include <stdint.h>
#include "LovBoard.h"

// CMSIS includes
#include <stm32f2xx.h>

// application includes
#include "GainAmpMUX_public.h"
#include "SPI1_public.h"

// Function prototypes:
uint8_t chooseMUXChannelAndGain ( uint8_t channel, uint8_t gain);

// Amplification:
#define UNITY_GAIN	0x00
#define GAIN_2X		0x10
#define GAIN_5X		0x20
#define GAIN_10X		0x30
#define GAIN_20X		0x40
#define GAIN_50X		0x50
#define GAIN_100X		0x60
#define GAIN_200X		0x70

// Mux channels:
#define MUX_CHANNEL_0	0x00
#define MUX_CHANNEL_1	0x01
#define MUX_CHANNEL_2	0x02
#define MUX_CHANNEL_3	0x03
#define MUX_CHANNEL_4	0x04
#define MUX_CHANNEL_5	0x05
#define MUX_CHANNEL_6	0x06
#define MUX_CHANNEL_7	0x07
#define MUX_CHANNEL_8	0x08
#define MUX_CHANNEL_9	0x09

// Mux test channels:
// Vcal is channel 0, since this design has no connection to channel 0
// these test channels have no purpose for this design.  They could be
// used on other designs with Vcal connected to channel 0.  Current
// design has a Vref of 5 volts.
#define MUX_CHANNEL_GND				0x0C
#define MUX_CHANNEL_PNT9_OF_VCAL	0x0D
#define MUX_CHANNEL_PNT1_OF_VCAL	0x0E
#define MUX_CHANNEL_VREF			0x0F

// NOTE: Channel commands 0x0A, 0x0B are not used.  0x0B is factory reserved. 

// SPI commands (16 bit commands) for Amp/Mux:
#define  READ_PREVIOUS_COMMAND		0x6A00

// The write command is: Command (b15-b8): Gain (b7-b4): Channel (b3-b0).
#define  WRITE_COMMAND					0x2A // For PGA117.
//#define  WRITE_CFG_CHAN0_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_0) 
//#define  WRITE_CFG_CHAN1_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_1) 
//#define  WRITE_CFG_CHAN2_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_2) 
//#define  WRITE_CFG_CHAN3_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_3) 
//#define  WRITE_CFG_CHAN4_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_4) 
//#define  WRITE_CFG_CHAN5_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_5) 
//#define  WRITE_CFG_CHAN6_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_6) 
//#define  WRITE_CFG_CHAN7_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_7) 
//#define  WRITE_CFG_CHAN8_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_8) 
//#define  WRITE_CFG_CHAN9_COMMAND		(WRITE_COMMAND + GAIN_10X + MUX_CHANNEL_9) 

#define	NOP_WRITE_COMMAND				0x0000	// Used to push return data through part. 
#define	SHUTDOWN_DISABLE_COMMAND	0xE100	// A valid write or this command will clear shutdown mode.
#define 	SHUTDOWN_ENABLE_COMMAND		0xE1F1	// Enter shutdown mode.

// Port pin defines.
#define 	GAIN_AMP_CS	BIT7	// PF7


uint8_t	data[2];


// ------------------------------

// Moved to GainAmpMUX_public.h.
//#define CHANNEL_OUT_OF_RANGE 	1
//#define GAIN_OUT_OF_RANGE		2
//#define BAD_PARAMETERS			3

uint8_t chooseMUXChannelAndGain ( uint8_t channel, uint8_t gain)
{
	uint8_t	status;

	status = 0;
	
	// Range check channel.  Valid value are 0-9 and C-F.
	// For now this code will only support 0-9. 					>>> cjv.
	if (channel > 9) 
	{
		status = CHANNEL_OUT_OF_RANGE;
		channel = 0;	// Ch0 or Vcal.  NC on this design.
	}
		
	// Convert gain request.
	if (gain > 200) 
	{
		status += GAIN_OUT_OF_RANGE;
		gain = UNITY_GAIN; // No gain if out of range.
	}	
	else if (gain == 200) gain = GAIN_200X;
	else if (gain >= 100) gain = GAIN_100X;
	else if (gain >= 50) gain = GAIN_50X;
	else if (gain >= 20) gain = GAIN_20X;
	else if (gain >= 10) gain = GAIN_10X;
	else if (gain >= 5) gain = GAIN_5X;
	else if (gain >= 2) gain = GAIN_2X;
	else gain = UNITY_GAIN; 

	// Chip select amp (low).
	GPIOF->BSRRH =  GAIN_AMP_CS;	// set the output low.
	
	// Send out 16 bits, msb first.
	data[0] = WRITE_COMMAND;	
	data[1] = (gain + channel);	
	SPI1SendData( &data[0], 2);
//	SPI1SendData( data, 2);
	
	// Deselect amp (high).
	GPIOF->BSRRL = GAIN_AMP_CS;  	// set the output high.

	return (status);
}	