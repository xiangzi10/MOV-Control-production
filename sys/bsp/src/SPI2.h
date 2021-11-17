/*
// SPI2.h                               (c) 2012 Henny Penny Corp. - Eaton, OH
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

// macros
//
#define SPI2_TX_INT_ENABLE    SPI2->CR2 |= BIT7
#define SPI2_TX_INT_DISABLE   SPI2->CR2 &= ~BIT7
#define SPI2_RX_INT_ENABLE    SPI2->CR2 |= BIT6
#define SPI2_RX_INT_DISABLE   SPI2->CR2 &= ~BIT6
#define MAX_SPI_DISP_BUFS     11


// User defined data types
//



// Module function prototypes made external for the application
//
extern uint8_t SPI2PutWchar(uint16_t);
extern void SPI2PutString(uint8_t *, uint8_t);
extern void InitSPI2(void);



// Module variables made external for the application
//
extern uint8_t spi2_txbuf_count;
extern uint8_t spi2_active;




