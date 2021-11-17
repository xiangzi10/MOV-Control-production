/***************************************************************************
 *
 *            Copyright (c) 2003-2015 by HCC Embedded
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
#ifndef _PSP_USBH_SYNOPSYS_OTG_H
#define _PSP_USBH_SYNOPSYS_OTG_H

#include "../include/hcc_stm32f2xx_regs.h"
#include "../../../usb-host/usb-driver/synopsys_otg/usbh_synopsys_otg.h"

#include "../../../version/ver_psp_usbh_synopsys_otg.h"
#if VER_PSP_USBH_SYNOPSYS_OTG_MAJOR != 5 || VER_PSP_USBH_SYNOPSYS_OTG_MINOR != 2
 #error Incompatible PSP_USBH_SYNOPSYS_OTG version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif


#define RX_FIFO_SIZE_HS    ( 0x400 / 4 )
#define NP_TX_FIFO_SIZE_HS ( 0x400 / 4 )
#define P_TX_FIFO_SIZE_HS  ( 0x800 / 4 )

#define RX_FIFO_SIZE_FS    ( 0x100 / 4 )
#define NP_TX_FIFO_SIZE_FS ( 0x180 / 4 )
#define P_TX_FIFO_SIZE_FS  ( 0x280 / 4 )


int synopsys_uh_hw_init ( t_usbh_unit_id unit );
int synopsys_uh_hw_delete ( t_usbh_unit_id unit );
void synopsys_uh_hw_reset_start ( t_usbh_unit_id unit );
void synopsys_uh_hw_reset_end ( t_usbh_unit_id unit );
int synopsys_uh_hw_start ( t_usbh_unit_id unit );
int synopsys_uh_hw_stop ( t_usbh_unit_id unit );
void synopsys_uh_hw_suspend ( t_usbh_unit_id unit );
void synopsys_uh_hw_resume ( t_usbh_unit_id unit );
int synopsys_uh_hw_state ( t_usbh_unit_id unit );
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
uint16_t synopsys_uh_hw_get_ms ( t_usbh_unit_id unit );
#endif

#ifdef __cplusplus
}
#endif

#endif /* ifndef _PSP_USBH_SYNOPSYS_OTG_H */

