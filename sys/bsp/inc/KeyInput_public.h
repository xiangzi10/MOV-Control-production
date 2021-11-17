// KeyInput_public.h

#ifndef KEY_INPUT_PUBLIC_H
#define KEY_INPUT_PUBLIC_H

// The GetNewKeyCodeBitsSample function returns the value of 24 different keys on various ports into
// one 32 bit value.  0 - key not pressed, 1 - key pressed.
//
// C8000 board:
// The switch values are returned in the following bit order:
// b0 - SW18
// b1 - SW17
// b2 - SW9
// b3 - SW8
// b4 - SW14
// b5 - SW12
// b6 - SW24
// b7 - SW16
// b8 - SW20
// b9 - SW19
// b10 - SW13
// b11 - SW7
// b12 - SW21
// b13 - SW22
// b14 - SW23
// b15 - SW15
// b16 - SW6
// b17 - SW5
// b18 - SW4
// b19 - SW3
// b20 - SW2
// b21 - SW11
// b22 - SW1
// b23 - SW10
// b24 - 0
// b25 - 0
// b26 - 0
// b27 - 0
// b28 - 0
// b29 - 0
// b30 - 0
// b31 - 0

// These masks are used by the application routine to look for key presses
// in the returned value from GetNewKeyCodeBitsSample.

/*
// Switch Masks for C8000 board:
#define SWITCH_1_MASK 	0x00400000
#define SWITCH_2_MASK 	0x00100000
#define SWITCH_3_MASK 	0x00080000
#define SWITCH_4_MASK 	0x00040000
#define SWITCH_5_MASK 	0x00020000
#define SWITCH_6_MASK 	0x00010000
#define SWITCH_7_MASK 	0x00000800
#define SWITCH_8_MASK 	0x00000008
#define SWITCH_9_MASK 	0x00000004
#define SWITCH_10_MASK 	0x00800000
#define SWITCH_11_MASK 	0x00200000
#define SWITCH_12_MASK 	0x00000020
#define SWITCH_13_MASK 	0x00000400
#define SWITCH_14_MASK 	0x00000010
#define SWITCH_15_MASK 	0x00008000
#define SWITCH_16_MASK 	0x00000080
#define SWITCH_17_MASK 	0x00000002
#define SWITCH_18_MASK 	0x00000001
#define SWITCH_19_MASK 	0x00000200
#define SWITCH_20_MASK 	0x00000100
#define SWITCH_21_MASK 	0x00001000
#define SWITCH_22_MASK 	0x00002000
#define SWITCH_23_MASK 	0x00004000
#define SWITCH_24_MASK 	0x00000040
*/

// Switch Masks for LOV board:
#define SWITCH_1_MASK 	0x00010000
#define SWITCH_2_MASK 	0x00000800
#define SWITCH_3_MASK 	0x00040000
#define SWITCH_4_MASK 	0x00080000
#define SWITCH_5_MASK 	0x00020000
#define SWITCH_6_MASK 	0x00100000
#define SWITCH_7_MASK 	0x00000004
#define SWITCH_8_MASK 	0x00400000
#define SWITCH_9_MASK 	0x00004000
#define SWITCH_10_MASK 	0x00800000
#define SWITCH_11_MASK 	0x00008000
#define SWITCH_12_MASK 	0x00200000
#define SWITCH_13_MASK 	0x00000040
#define SWITCH_14_MASK 	0x00001000
#define SWITCH_15_MASK 	0x00002000
#define SWITCH_16_MASK 	0x00000200
#define SWITCH_17_MASK 	0x00000020
#define SWITCH_18_MASK 	0x00000400
#define SWITCH_19_MASK 	0x00000100
#define SWITCH_20_MASK 	0x00000080

// Available for expansion, keys that don't exist yet.
#define SWITCH_21_MASK 	0x00000000
#define SWITCH_22_MASK 	0x00000000
#define SWITCH_23_MASK 	0x00000000
#define SWITCH_24_MASK 	0x00000000
#define SWITCH_25_MASK 	0x00000000
#define SWITCH_26_MASK 	0x00000000
#define SWITCH_27_MASK 	0x00000000
#define SWITCH_28_MASK 	0x00000000
#define SWITCH_29_MASK 	0x00000000
#define SWITCH_30_MASK 	0x00000000
#define SWITCH_31_MASK 	0x00000000
#define SWITCH_32_MASK 	0x00000000

// Fill unused slots with the following:
#define NO_SWITCH_MASK  0x00000000

// ---------------------------------------------------------------------------------
// GetNewKeyCodeBitsSample
//
// This BSP routine is responsible for reading in all the available switches on 
// all the available hardware ports.  Each switch is read into a unique bit in 
// the 32 bit SwitchSample variable.  The order of the bits is defined in KeyInput.h.
// 24 unique switch readings are returned by this routine.  32 unique switch readings
// are possible if any additional switches are added to the hardware.
// ---------------------------------------------------------------------------------

uint32_t GetNewKeyCodeBitsSample( void );

#endif // KEY_INPUT_PUBLIC_H