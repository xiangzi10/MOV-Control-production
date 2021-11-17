// ---------------------------------------------------------------------------------
// KeyInput.h.
// ---------------------------------------------------------------------------------

// (Key) Switch input port masks


// C8000:

// PortB switch inputs: b12,SW7; b9,SW19; b8,SW20; b7,SW16; b5,SW13
//#define PORTB_SWITCH_MASK     0x13A0	// 0001 0011 1010 0000

// PortD switch inputs: b15,SW10; b14,SW1; b13,SW11; b12,SW2; b11,SW3; b10,SW4;
// b9,SW5; b8,SW6.
//#define PORTD_SWITCH_MASK     0xFF00	// 1111 1111 0000 0000

// PortE switch inputs: b13,SW22; b12,SW21; b1,SW17; b0,SW18.
//#define PORTE_SWITCH_MASK     0x3003	// 0011 0000 0000 0011

// PortF switch inputs: b5,SW24; b4,SW12; b3,SW14.
//#define PORTF_SWITCH_MASK     0x0038	// 0000 0000 0011 1000

// PortG switch inputs: b15,SW15; b14,SW23; b3,SW8; b2,SW9.
//#define PORTG_SWITCH_MASK     0xC00C	// 1100 0000 0000 1100


// LOV:

// PortB switch inputs: b12,SW2; b9,SW16; b8,SW19; b7,SW20; b5,SW18
#define PORTB_SWITCH_MASK     0x13A0	// 0001 0011 1010 0000

// PortD switch inputs: b15,SW10; b14,SW8; b13,SW12; b12,SW6; b11,SW4; b10,SW3;
// b9,SW5; b8,SW1.
#define PORTD_SWITCH_MASK     0xFF00	// 1111 1111 0000 0000

// PortE switch inputs: b13,SW15; b12,SW14.
#define PORTE_SWITCH_MASK     0x3000	// 0011 0000 0000 0000

// PortF switch inputs: b5,SW13; b4,SW17.
#define PORTF_SWITCH_MASK     0x0030	// 0000 0000 0011 0000

// PortG switch inputs: b15,SW11; b14,SW9; b2,SW7.
#define PORTG_SWITCH_MASK     0xC004	// 1100 0000 0000 0100



// ---------------------------------------------------------------------------------
// GetNewKeyCodeBitsSample
//
// This BSP routine is responsible for reading in all the available switches on 
// all the available hardware ports.  Each switch is read into a unique bit in 
// the 32 bit SwitchSample variable.  The order of the bits is defined in KeyInput.h.
// 24 unique switch readings are returned by this routine.  32 unique switch readings
// are possible if any additional switches are added to the hardware.
// ---------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------
// uint32_t GetNewKeyCodeBitsSample( void )
//
// This function returns the value of 24 different keys on various ports into
// one 32 bit value.  0 - key not pressed, 1 - key pressed.
//
// The switch values are returned in the following bit order:
//      C8000		LOV
// b0 - SW18		NC
// b1 - SW17		NC
// b2 - SW9			SW7
// b3 - SW8			NC
// b4 - SW14		NC
// b5 - SW12		SW17
// b6 - SW24		SW13
// b7 - SW16		SW20
// b8 - SW20		SW19
// b9 - SW19		SW16
// b10 - SW13		SW18
// b11 - SW7		SW2
// b12 - SW21		SW14
// b13 - SW22		SW15
// b14 - SW23		SW9
// b15 - SW15		SW11
// b16 - SW6		SW1
// b17 - SW5		SW5
// b18 - SW4		SW3
// b19 - SW3		SW4
// b20 - SW2		SW6
// b21 - SW11		SW12
// b22 - SW1		SW8
// b23 - SW10		SW10
// b24 - 0
// b25 - 0
// b26 - 0
// b27 - 0
// b28 - 0
// b29 - 0
// b30 - 0
// b31 - 0
//
// ---------------------------------------------------------------------------------

// Function prototypes:

void InitKeyPorts (void);



