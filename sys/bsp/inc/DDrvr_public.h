// DDrvr_public.h

#ifndef DDRVR_PUBLIC_H 
#define DDRVR_PUBLIC_H

/*
// C8000 BSP
typedef struct 
{
	uint16_t	LED11A1:1;			// LED11A1			b8	* Driver bit order.
	uint16_t	LED53:1;				// LED53				b9
	uint16_t	LED58:1;				// LED58				b10
	uint16_t	LED34:1;				// LED34				b11
	uint16_t	LED37:1;				// LED37				b12
	uint16_t	LED43:1;    		// LED43				b13
	uint16_t	LED54:1;				// LED54				b14
	uint16_t	LED50:1;				// LED50				b15
	uint16_t	LED44:1;				// LED44 			b0
	uint16_t	LED49:1;				// LED49				b1
	uint16_t	LED55:1;				// LED55				b2
	uint16_t	GREENBARLED:1;		// Green Bar 1		b3
	uint16_t	YELLOWBARLED:1;	// Green Bar 2		b4
	uint16_t	:1;					// NC					b5
	uint16_t	:1;					// NC					b6
	uint16_t	LED59:1;				// LED59				b7
} LEDDrvrData1;
// * Data transfer is done with MSB sent out first (big endian); so, do swap in struct. 

typedef struct 
{
	uint16_t	LED23:1;				// LED23          b8 * Driver bit order.
	uint16_t	LED20:1;				// LED20          b9
	uint16_t	LED16:1;				// LED16          b10
	uint16_t	LED26:1;				// LED26          b11
	uint16_t	LED38:1;				// LED38          b12
	uint16_t	LED35:1;				// LED35          b13
	uint16_t	LED30:1;				// LED30          b14
	uint16_t	LED28:1;				// LED28			   b15
	uint16_t	LED18:1;				// LED18				b0
	uint16_t	LED11:1;				// LED11          b1
	uint16_t	LED2A1:1;			// LED2A1         b2
	uint16_t	LED3:1;				// LED3           b3
	uint16_t	LED1:1;				// LED1           b4
	uint16_t	LED2:1;				// LED2           b5
	uint16_t	LED7:1;				// LED7           b6
	uint16_t	LED14:1;				// LED14          b7
} LEDDrvrData2;
// * Data transfer is done with MSB sent out first (big endian); so, do swap in struct.
*/

// LOV BSP:

typedef struct 
{
	uint16_t	LED18:1;				// LED18  			b8	* Driver bit order.
	uint16_t	LED20:1;				// LED20				b9
	uint16_t	LED22:1;				// LED22				b10
	uint16_t	LED24:1;				// LED24				b11
	uint16_t	:1;					// NC   				b12
	uint16_t	:1;    				// NC   				b13
	uint16_t	LED27:1;				// LED27				b14
	uint16_t	LED28:1;				// LED28				b15
	uint16_t	LED26:1;				// LED26 			b0
	uint16_t	LED17:1;				// LED17				b1
	uint16_t	LED19:1;				// LED19				b2
	uint16_t	LED15:1;				// LED15				b3
	uint16_t	LED13:1;				// LED13				b4
	uint16_t	LED23:1;				// LED23				b5
	uint16_t	LED11:1;				// LED11				b6
	uint16_t	:1;					// NC   				b7
} LEDDrvrData1;
// * Data transfer is done with MSB sent out first (big endian); so, do swap in struct. 

typedef struct 
{
	uint16_t	:1;					// NC          	b8 * Driver bit order.
	uint16_t	:1;					// NC          	b9
	uint16_t	:1;					// NC          	b10
	uint16_t	:1;					// NC          	b11
	uint16_t	:1;					// NC          	b12
	uint16_t	:1;					// NC          	b13
	uint16_t	LED16:1;				// LED16          b14
	uint16_t	LED14:1;				// LED14			   b15
	uint16_t	LED7:1;				// LED7 				b0
	uint16_t	LED2:1;				// LED2           b1
	uint16_t	LED4:1;				// LED4           b2
	uint16_t	LED5:1;				// LED5           b3
	uint16_t	LED6:1;				// LED6           b4
	uint16_t	LED9:1;				// LED9           b5
	uint16_t	LED12:1;				// LED12          b6
	uint16_t	LED8:1;				// LED8           b7
} LEDDrvrData2;
// * Data transfer is done with MSB sent out first (big endian); so, do swap in struct.

#define LED1  BIT0
#define LED3  BIT1
#define LED21 BIT2
#define LED25 BIT3

// Display decimal points and digit struct:

#define NUM_MAIN_DIGITS 16

typedef struct 
{
	uint16_t	dec_pts;            			//  decimal points / colons for DIG0..DIG15

   char     digit[NUM_MAIN_DIGITS];    //  ie digit[0]..digit[15]

   char     overrun_check;      			//  Extra digit -- set to 0 at pwr up init.

} Display;

void UpdateDisplayDriverBuffers ( Display * display, uint32_t leds, uint8_t moreLeds);
void strobeAndUpdateDisplayDrvrs(void);

#endif // DDRVR_PUBLIC_H

