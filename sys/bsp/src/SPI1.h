/*
// SPI1.h                               (c) 2012 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - BSP
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//
//
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.08.31: Started
//
//
// ***************************************************************************
*/

#ifndef SPI1_H
#define SPI1_H

// macros
//
#define SPI1_TX_INT_ENABLE    SPI1->CR2 |= BIT7		// BIT7 = SPI_CR2_TXEIE.
#define SPI1_TX_INT_DISABLE   SPI1->CR2 &= ~BIT7
#define SPI1_RX_INT_ENABLE    SPI1->CR2 |= BIT6		// BIT6 = SPI_CR2_RXNEIE.
#define SPI1_RX_INT_DISABLE   SPI1->CR2 &= ~BIT6

#define MAX_IO_BUFS           2

// Variables:

// Function prototypes:

// extern void SPI1_RxISR(void);
// extern uint8_t SPI1PutChar(uint8_t);
// extern void SPI1PutBytes(uint8_t *);
// extern uint16_t SPI1GetChar(void);
// extern void SPI1GetBytes(uint8_t *);
extern void InitSPI1(void);



#endif






