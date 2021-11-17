/***************************************************************************
 *
 *            Copyright (c) 2006-2014 by HCC Embedded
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
#ifndef _USBH_UTILS_H
#define _USBH_UTILS_H

#include "../../../psp/include/psp_types.h"
#include "../../../oal/oal_event.h"
#include "usbh_hdl.h"
#include "usbh_desc.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif


void usbh_fill_setup_packet ( uint8_t * dst, uint8_t dir, uint8_t type, uint8_t recipient, uint8_t req, uint16_t val, uint16_t ndx, uint16_t len );

int usbh_clear_stall ( t_usbh_ep_hdl ep0_hdl, t_usbh_ep_hdl ep_hdl );
int usbh_rwkup_enable ( t_usbh_ep_hdl ep0_hdl );
int usbh_rwkup_disable ( t_usbh_ep_hdl ep0_hdl );
int usbh_test_mode_enable ( t_usbh_ep_hdl ep0_hdl, t_usbh_test_mode mode );
int usbh_get_dev_dsc ( t_usbh_ep_hdl ep0_hdl, t_usbh_dev_dsc * res );
int usbh_get_cfg_dsc ( t_usbh_ep_hdl ep0_hdl, uint8_t ndx, t_usbh_cfg_dsc * res );
uint8_t * usbh_get_next_cfg_dsc ( void );
int usbh_get_string_dsc ( t_usbh_ep_hdl ep0_hdl, uint16_t idx, uint16_t lang_id, uint8_t * str, uint16_t mlen );
int usbh_set_config ( t_usbh_ep_hdl ep0_hdl, uint8_t cfg );
int usbh_set_address ( t_usbh_ep_hdl ep0_hdl, uint8_t daddr );
int usbh_set_alt_ifc ( t_usbh_ep_hdl ep0_hdl, uint8_t ifc, uint8_t alt );
int usbh_get_ep0_max_packet_size ( t_usbh_ep_hdl ep0_hdl, uint16_t * psize );

void usbh_get_ifc_dsc ( uint8_t * dsc, t_usbh_ifc_dsc * res );
void usbh_get_ep_dsc ( uint8_t * dsc, t_usbh_ep_dsc * res );


#ifdef __cplusplus
}
#endif

#endif /* ifndef _USBH_UTILS_H */

