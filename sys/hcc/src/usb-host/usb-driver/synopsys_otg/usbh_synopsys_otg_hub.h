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
#ifndef _SYNOPSYS_OTG_HUB_H
#define _SYNOPSYS_OTG_HUB_H

#include "../common/usb_host.h"
#include "../../../config/config_usbh_synopsys_otg.h"

#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define CSTATE_DISCONN        0u
#define CSTATE_CONN           1u
#define CSTATE_SUSP           2u
#define CSTATE_RESTART        3u
#define CSTATE_RESTART_END    4u
#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
 #define CSTATE_FORCE_DISCONN 5u
#endif

extern uint8_t  cstate[];

int synopsys_uh_hub_port_reset ( t_usbh_unit_id unit, uint8_t port, uint8_t * speed );
int synopsys_uh_hub_port_disable ( t_usbh_unit_id unit, uint8_t port );
int synopsys_uh_hub_scan ( t_usbh_unit_id unit, t_hub_scan_inf * hsi, uint8_t * hsi_cnt );
int synopsys_uh_hub_init ( t_usbh_unit_id unit );
int synopsys_uh_hub_start ( t_usbh_unit_id unit );
#if OAL_INTERRUPT_ENABLE
void synopsys_uh_hub_it_enable ( t_usbh_unit_id unit );
void synopsys_uh_hub_it_disable ( t_usbh_unit_id unit );
#endif
int synopsys_uh_hub_stop ( t_usbh_unit_id unit );
int synopsys_uh_hub_delete ( t_usbh_unit_id unit );
int synopsys_uh_hub_suspend ( t_usbh_unit_id unit, uint8_t port );
int synopsys_uh_hub_resume ( t_usbh_unit_id unit, uint8_t port );

void synopsys_uh_hub_isr ( t_usbh_unit_id unit );
int synopsys_uh_connected ( t_usbh_unit_id unit );

void synopsys_reset ( t_usbh_unit_id unit );

#ifdef __cplusplus
}
#endif

#endif /* ifndef _SYNOPSYS_OTG_HUB_H */

