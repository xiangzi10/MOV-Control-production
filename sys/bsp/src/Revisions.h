/*
//  Revisions.h                       (c) Henny Penny Corp. - Eaton, OH - 2011
// ***************************************************************************
//
//  Project:   Tiger Control - ARM - Bootloader
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain: IAR Electronic Workbench for ARM, 6.2
//
// ***************************************************************************
//
//  Purpose:
//
//  Provide documentation for the Tiger Controller software revisions. Also
//  provide system and setup information
//
// ***************************************************************************
*/


/*                ***   System Clock Module Setup   ***                       */

// v000.000.001, 2011.9.21
//
// Actual clock module initialization is performed by "void SetSysClock(void)"
// in file "system_stm32f20x.c" of CMSIS. The outline below provides a quick
// reference as to which bus a peripheral module resides on and its clock feed
// frequency from the clock module.
//
//
// HSE XTAL:            25MHz
//
// HCLK:                72MHz
//    @ AHB Bus
//        # AHB1
//            * GPIO A - I
//            * CRC Generator
//            * DMAs 1 & 2
//            * ETHERNET MAC
//            * USB OTG HS
//        # AHB2
//            * DCMI Camera Interface
//            * CRYP Cryptographic Module
//            * HASH Module
//            * RNG  Random Number Generator
//            * USB OTG FS
//        # AHB3
//            * FSMC Flexible Static Memory Controller
//    @ Memory
//        # SRAM
//        # FLASH
//
// Cortex System Timer:  9MHz
//
// FCLK:                72MHz
//    @ Cortex M3 Core
//
// APB1 Peripheral CLK: 18MHz
//    @ WWDG  Window Watchdog
//    @ SPIs 2 & 3
//    @ USARTs 2 - 5
//    @ 12Cs 1 - 3
//    @ CANs 1 & 2
//    @ PWR Power Interface Module
//    @ DACs 1 & 2
//
// APB1 Timer CLK:      36MHz
//    @ TIMERSs 2 - 7
//    @ TIMERSs 12 - 14
//
// APB2 Peripheral CLK: 36MHz
//    @ USARTs 1 & 6
//    @ ADCs 1 - 3
//    @ SDIO
//    @ SPI1
//    @ SYSCFG System Configuration Controller
//
// APB2 Timer CLK:      72MHz
//    @ TIMERSs 1 & 8 - 11











