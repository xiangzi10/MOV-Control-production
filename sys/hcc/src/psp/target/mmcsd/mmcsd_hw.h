/***************************************************************************
 *
 *            Copyright (c) 2011-2014 by HCC Embedded
 *
 * This software is copyrighted by and is the sole property of
 * HCC.  All rights, title, ownership, or other interests
 * in the software remain the property of HCC.  This
 * software may only be used in accordance with the corresponding
 * license agreement.  Any unauthorized use, duplication, transmission,
 * distribution, or disclosure of this software is expressly forbidden.
 *
 * This Copyright notice may not be removed or modified without prior
 * written consent of HCC.
 *
 * HCC reserves the right to modify this software without notice.
 *
 * HCC Embedded
 * Budapest 1133
 * Vaci ut 76
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/
#ifndef _MMCSD_HW_H
#define _MMCSD_HW_H

#include "../include/hcc_stm32f20x_regs.h"

#include "../../../version/ver_psp_mmcsd_hw.h"
#if VER_PSP_MMCSD_HW_MAJOR != 3 || VER_PSP_MMCSD_HW_MINOR != 0
 #error Incompatible MMCSD_HW version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Which DMA stream / channel (depends on hw implementation) to use. */
#define MMCSD_DMA_ID           3

/* A secondary ID to define stream.channel. Needed on STM32F2xx. */
#define MMCSD_DMA_ID_SECONDARY 4

/* CCLK in KHz */
#define MMCSD_CCLK_KHZ         48000ul


int mmcsd_hw_init ( void );
int mmcsd_hw_delete ( void );
void mmcsd_hw_power ( int on );
int mmcsd_hw_get_cd ( void );
int mmcsd_hw_get_wp ( void );
void mmcsd_hw_drive_cmd ( uint32_t uid, uint32_t push_pull );


#ifdef __cplusplus
}
#endif

#endif /* ifndef _MMCSD_HW_H */

