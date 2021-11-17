/*
//  USART.H                           (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F207IGH6 Z
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.2
//
// ***************************************************************************
//
//  Purpose:
//
//  Constant declarations for use with USART.C
//
// ***************************************************************************
*/

// returned by USxGetChar() when called with an empty Rx buffer
#define BUF_EMPTY         (uint16_t) 0x0100


// BAUD RATEs and USARTx_BRR register values
//
// The formula given in the user`s guide for baudrate calculation is
//  BAUD Rate (BR) = (Fck/(16*USARTDIV)). Fck is the frequency of the
// USART clock souce (APBx Prescaler Output Frequency)
//
// This formula is transposed to solve for USARTDIV which is the
// value needed to write into the USARTx_BRR register and is
// USARTDIV = ((Fck/BR)/16). The result of this formula will contain an
// whole integer portion and a fractional portion. The whole integer
// portion is to be left shifted by 4 bits and then added with the fractional
// portion divided by .0625 and rounded if necessary.
//
// Example: calculate USARTDIV for a BR of 38,400 for USART1
//
//                Fck     BR
// USARTDIV = ((36000000/38400)/16) = 58.59375
// .59375/.0625 = 9.5 rounded = 10. So USARTDIV is ((58 << 4) + 10) for the
// desired baud rate (BR) of 38400 as long as Fck (APB2 Frq) = 36MHz


// USART BRR Register USARTDIV Constants
// BAUD Rates for APBx CLK @ 18MHz
#define BR_2400_APB_CLK_18MHZ     ((468 << 4) + 12)
#define BR_9600_APB_CLK_18MHZ     ((117 << 4) + 3)
#define BR_19200_APB_CLK_18MHZ    ((58 << 4) + 10)
#define BR_38400_APB_CLK_18MHZ    ((29 << 4) + 5)
#define BR_57600_APB_CLK_18MHZ    ((19 << 4) + 9)
#define BR_115200_APB_CLK_18MHZ   ((9 << 4) + 12)
// BAUD Rates for APBx CLK @ 36MHz
#define BR_2400_APB_CLK_36MHZ     ((937 << 4) + 8)
#define BR_9600_APB_CLK_36MHZ     ((234 << 4) + 6)
#define BR_19200_APB_CLK_36MHZ    ((117 << 4) + 3)
#define BR_38400_APB_CLK_36MHZ    ((58 << 4) + 10)
#define BR_57600_APB_CLK_36MHZ    ((39 << 4) + 1)
#define BR_115200_APB_CLK_36MHZ   ((19 << 4) + 9)




