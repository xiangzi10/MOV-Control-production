/***************************************************************************
 *
 *            Copyright (c) 2010-2014 by HCC Embedded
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
#ifndef _USBH_HC_H
#define _USBH_HC_H

#include "../../../psp/include/psp_types.h"
#include "../../../util/mem/hcc_mem.h"
#include "usb_host.h"
#include "usbh_hdl.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/************************** Root HUB functions **************************/
typedef int ( * t_usbh_base_fn )( t_usbh_unit_id unit );
typedef int ( * t_usbh_root_hub_scan_fn )( t_usbh_unit_id unit, t_hub_scan_inf * hsi, uint8_t * hsi_cnt );
typedef int ( * t_usbh_root_hub_reset_fn )( t_usbh_unit_id unit, uint8_t port, uint8_t * speed );
typedef int ( * t_usbh_root_hub_fn )( t_usbh_unit_id unit, uint8_t port );
typedef int ( * t_usbh_root_hub_test_fn )( t_usbh_unit_id unit, uint8_t port, t_usbh_test_mode mode );


/*************************** Host Controller ****************************/

/* Driver functions */
typedef struct
{
  t_hcc_mem_hdl ( * get_mem_hdl )( t_usbh_unit_id unit );

  t_usbh_base_fn  init;
  t_usbh_base_fn  start;
  t_usbh_base_fn  stop;
  t_usbh_base_fn delete;

  int ( * get_frame_number )( t_usbh_unit_id unit, uint32_t * frame );

  int ( * add_ep )( t_usbh_unit_id unit, t_usbh_ep_inf * ep_inf, t_usbh_ep_hub_inf * ep_hub_inf, uint16_t * d_ep_hdl );
  int ( * del_daddr )( t_usbh_unit_id unit, uint8_t daddr );
  int ( * clear_toggle )( t_usbh_unit_id unit, uint16_t ep_handle );
  int ( * set_ep0_hub_inf )( t_usbh_unit_id unit, uint16_t ep0_handle, t_usbh_ep_hub_inf * hub_inf );
  int ( * get_ep_inf )( t_usbh_unit_id unit, uint16_t ep_handle, t_usbh_ep_inf * ep_inf );

  int ( * transfer_start )( t_usbh_transfer * uht );
  int ( * transfer_stop )( t_usbh_transfer * uht, int rc );
  void ( * transfer_task )( t_usbh_unit_id unit );
} t_usbh_drv;


/* root HUB functions */
typedef struct
{
  t_usbh_root_hub_scan_fn   scan;    /* scan for device status change */
  t_usbh_root_hub_reset_fn  reset;   /* reset HUB port */
  t_usbh_root_hub_fn        disable; /* disable HUB port */
  t_usbh_root_hub_fn        suspend; /* suspend HUB port */
  t_usbh_root_hub_fn        resume;  /* resume HUB port */
  t_usbh_root_hub_test_fn   test;    /* set test mode of a HUB port */
} t_usbh_root_hub;


/* Host controller functions */
typedef struct
{
  const t_usbh_drv      * drv;
  const t_usbh_root_hub * hub;
} t_usbh_hc;


#ifdef __cplusplus
}
#endif

#endif /* ifndef _USBH_HC_H */

