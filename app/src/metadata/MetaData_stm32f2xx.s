/*
//  MetaData_stm32f2xx.s                (c) 2013 Henny Penny Corp. - Eaton, OH
// ***************************************************************************
//
//  Project:   Chick-fil-A - ARM Application
//  Author:    Harold Ritter, Henny Penny Corporation
//  Processor: ST Micro, STM32F205ZGT7
//  Language:  C
//
//  Tool Chain
//  History:   Atollic TrueSTUDIO for ARM
//					Version:		4.1.0 Pro
//					Build id:	20130624-1221
//
// ***************************************************************************
//
//  DESCRIPTION/USAGE:
//
//  Fills the Metadata area with FF for use with the Meta Data Embedder
//	 software. If this is not done the compiler fills this open space with
//  zeros. The PC program "Metadata Embedder" expects this space to be
//  filled with FF.
//
// ***************************************************************************
//
// REVISIONS:
//
//    HLR - 2012.09.10: Initial release
//
//
// ***************************************************************************
*/
    
	.syntax unified
	.cpu cortex-m3
	.fpu softvfp
	.thumb


   .section  .metadata,"a",%progbits

	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff, 0xffffffff
	.4byte	0xffffffff, 0xffffffff, 0xffffffff

    




