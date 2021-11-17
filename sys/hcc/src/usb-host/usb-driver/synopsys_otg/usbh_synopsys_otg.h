/***************************************************************************
 *
 *            Copyright (c) 2009-2015 by HCC Embedded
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

#ifndef _SYNOPSYS_OTG_H
#define _SYNOPSYS_OTG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "../../../oal/oal_task.h"
#include "../../../oal/oal_isr.h"
#include "../../../config/config_usbh_synopsys_otg.h"
#include "../common/usb_host.h"

#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif

#if ( SYNOPSYS_UH_FS_USED && SYNOPSYS_UH_HS_USED )
 #define SYNOPSYS_UH_IDX_FS   0
 #define SYNOPSYS_UH_IDX_HS   1
 #define SYNOPSYS_UH_HC_COUNT 2
#elif ( SYNOPSYS_UH_FS_USED )
 #define SYNOPSYS_UH_IDX_FS   0
 #define SYNOPSYS_UH_HC_COUNT 1
#elif ( SYNOPSYS_UH_HS_USED )
 #define SYNOPSYS_UH_IDX_HS   0
 #define SYNOPSYS_UH_HC_COUNT 1
#else
 #error "either SYNOPSYS_UH_FS_USED or SYNOPSYS_UH_HS_USED or both of them must be defined as non-zero!"
#endif

/* non periodic transfers can only be scheduled if at least NP_FT_REMAIN clock cycles are left in the frame */
/* this is required because if a non-periodic transfer doesn't fit in the current frame and will be executed in */
/* the next frame then all periodic transfers scheduled for the next frame will generate frame overrun error */
#define NP_FT_REMAIN_HS_HS   0x1000       /* High-speed port, high-speed device */
#define NP_FT_REMAIN_HS_FSLS 0x4000       /* HS port, FS/LS device */
#define NP_FT_REMAIN_FSLS_FS 0x2000       /* FS/LS port, FS device */
#define NP_FT_REMAIN_FSLS_LS 0x200        /* FS/LS port, LS device */

extern uint32_t  np_ft_remain[];

int synopsys_reset_core ( t_usbh_unit_id unit );

int synopsys_uh_init ( t_usbh_unit_id unit );
int synopsys_uh_start ( t_usbh_unit_id unit );
int synopsys_uh_stop ( t_usbh_unit_id unit );

int synopsys_uh_add_ep ( t_usbh_unit_id unit, t_usbh_ep_inf * ep_inf, t_usbh_ep_hub_inf * ep_hub_inf, uint16_t * d_ep_hdl );
int synopsys_uh_del_daddr ( t_usbh_unit_id unit, uint8_t daddr );
int synopsys_uh_clear_toggle ( t_usbh_unit_id unit, uint16_t ep_handle );

int synopsys_uh_transfer_start ( t_usbh_transfer * uht );
int synopsys_uh_transfer_stop ( t_usbh_transfer * uht, int rc );
int synopsys_uh_transfer_status ( t_usbh_transfer * uht );

int synopsys_uh_set_ep0_hub_inf ( t_usbh_unit_id unit, uint16_t ep0_handle, t_usbh_ep_hub_inf * hub_inf );
void synopsys_uh_delay ( t_usbh_unit_id unit, uint32_t ms );
int synopsys_uh_get_ep_inf ( t_usbh_unit_id unit, uint16_t ep_handle, t_usbh_ep_inf * ep_inf );
int synopsys_uh_get_frame_number ( t_usbh_unit_id unit, uint32_t * frame );
int synopsys_uh_delete ( t_usbh_unit_id unit );
void usbh_synopsys_uh_transfer_task ( t_usbh_unit_id unit );

t_hcc_mem_hdl synopsys_uh_get_mem_hdl ( t_usbh_unit_id unit );

#if (SYNOPSYS_UH_FS_USED)
OAL_TASK_FN( synopsys_uh_transfer_task_fs );
#endif

#if (SYNOPSYS_UH_HS_USED)
OAL_TASK_FN( synopsys_uh_transfer_task_hs );
#endif

OAL_ISR_FN( synopsys_uh_isr_handler_fs );
OAL_ISR_FN( synopsys_uh_isr_handler_hs );

#define BASE ( synopsys_base_addr[unit] )

extern const uint32_t  synopsys_base_addr[];

#ifdef __cplusplus
}
#endif

#endif /* ifndef _SYNOPSYS_OTG_H */


