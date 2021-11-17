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
#ifndef _USBH_SYNOPSYS_OTG_HC_H
#define _USBH_SYNOPSYS_OTG_HC_H

#include <stdint.h>
#include "../../../oal/oal_isr.h"
#include "../../../version/ver_usbh_synopsys_otg.h"
#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern const oal_isr_dsc_t  synopsys_uh_hc_isr_dsc[];

#ifdef __cplusplus
}
#endif

#endif /* ifndef _USBH_SYNOPSYS_OTG_HC_H */


