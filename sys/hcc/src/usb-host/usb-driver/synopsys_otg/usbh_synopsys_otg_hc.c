/***************************************************************************
 *
 *            Copyright (c) 2011-2015 by HCC Embedded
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
#include "../../../config/config_usbh_synopsys_otg.h"
#include "../../../oal/oal_isr.h"
#include "../common/usbh_hc.h"
#include "usbh_synopsys_otg_hc.h"
#include "usbh_synopsys_otg.h"
#include "usbh_synopsys_otg_hub.h"

#include "../../../psp/target/isr/psp_isr.h"

#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif
#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3
 #error Incompatible USB_HOST version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif

const oal_isr_dsc_t  synopsys_uh_hc_isr_dsc[] =
{
#if (SYNOPSYS_UH_FS_USED)
  {SYNOPSYS_UH_HOST_ISR_ID_FS, SYNOPSYS_UH_HOST_INT_PRIO_FS, synopsys_uh_isr_handler_fs },
#endif
#if (SYNOPSYS_UH_HS_USED)
  {SYNOPSYS_UH_HOST_ISR_ID_HS, SYNOPSYS_UH_HOST_INT_PRIO_HS, synopsys_uh_isr_handler_hs }
#endif
};


static const t_usbh_drv  synopsys_uh_drv =
{
  synopsys_uh_get_mem_hdl
  , synopsys_uh_init, synopsys_uh_start, synopsys_uh_stop, synopsys_uh_delete
  , synopsys_uh_get_frame_number
  , synopsys_uh_add_ep, synopsys_uh_del_daddr, synopsys_uh_clear_toggle, synopsys_uh_set_ep0_hub_inf, synopsys_uh_get_ep_inf
  , synopsys_uh_transfer_start, synopsys_uh_transfer_stop, usbh_synopsys_uh_transfer_task
};

static const t_usbh_root_hub  synopsys_uh_root_hub =
{
  synopsys_uh_hub_scan, synopsys_uh_hub_port_reset, synopsys_uh_hub_port_disable
  , synopsys_uh_hub_suspend, synopsys_uh_hub_resume, NULL
};

static const t_usbh_hc  _synopsys_uh_hc =
{
  &synopsys_uh_drv
  , &synopsys_uh_root_hub
};

void * const  usbh_synopsys_otg_hc = (void *)&_synopsys_uh_hc;


