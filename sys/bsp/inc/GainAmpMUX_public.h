// GainAmpMUX_public.h

#ifndef GAINAMPMUX_PUBLIC_H
#define GAINAMPMUX_PUBLIC_H

// Application defines:

#define NUM_OF_MUX_CHANNELS				8

// MUX channel inputs:
#define RTD_LEFT_TMP_MUX_CHANNEL     	5    //  tmp input for left split vat
#define RTD_LEFT_LEVEL1_MUX_CHANNEL  	7    //  oil-level rtd for left split vat
#define RTD_LEFT_LEVEL2_MUX_CHANNEL  	1    //  oil-level rtd for left split vat

#define RTD_RIGHT_TMP_MUX_CHANNEL    	6    //  tmp input for full vat, or for right split vat
#define RTD_RIGHT_LEVEL1_MUX_CHANNEL 	2    //  oil-level rtd for left split vat
#define RTD_RIGHT_LEVEL2_MUX_CHANNEL 	3    //  oil-level rtd for left split vat

#define RTD_LEFT_FPS_MUX_CHANNEL			8
#define RTD_RIGHT_FPS_MUX_CHANNEL		9

// Return values from chooseMUXChannelAndGain.
#define CHANNEL_OUT_OF_RANGE 	1
#define GAIN_OUT_OF_RANGE		2
#define BAD_PARAMETERS			3

uint8_t chooseMUXChannelAndGain ( uint8_t channel, uint8_t gain);
			
#define DEFAULT_GAIN	10


// >>> For debugging.  cjv.
extern uint8_t	data[2];


#endif // GAINAMPMUX_PUBLIC_H