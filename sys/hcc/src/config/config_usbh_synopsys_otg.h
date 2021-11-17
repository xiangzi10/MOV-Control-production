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
#ifndef _CONFIG_USBH_SYNOPSYS_OTG_H
#define _CONFIG_USBH_SYNOPSYS_OTG_H

#include "../version/ver_usbh_synopsys_otg.h"
#include "FreeRTOSConfig.h"

#if VER_USBH_SYNOPSYS_OTG_MAJOR != 3 || VER_USBH_SYNOPSYS_OTG_MINOR != 8
 #error Incompatible USBH_SYNOPSYS_OTG version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------ */
/* COMMON CONFIG PARAMETERS */
/* ------------------------ */
#define SYNOPSYS_UH_TRANSFER_TASK_STACK_SIZE 1024

// >>>CONFIG original: Was 8 devices; 20 end points.  06-Jul-2016 GJS.
#define MAX_DEVICE                           3   /* maximum number of devices supported */
#define MAX_EP                               8  /* max. number of bulk and interrupt endpoints */
// >>>CONFIG END

// >>>CONFIG Was set to 0 in old HCC, but 1 seems a better choice.  06-Jul-2016 GJS.
#define ONE_NAK_PER_FRAME                    1   /* allow only one NAK for an endpoint in a frame */

// >>>CONFIG original: Was 10 for each.  06-Jul-2016 GJS.
#define MAX_NP_TRANSFERS                     10
#define MAX_ISO_TRANSFERS                    10
#define MAX_INT_TRANSFERS                    10
// >>>CONFIG END

//>>>CONFIG Original was using HS port; we need FS port.  06-Jul-2016 GJS.
// Additionally, enabled the FS reset check, since we've had problems with that in the past.
#define SYNOPSYS_UH_FS_USED                  1  /* OTG_FS used */
#define SYNOPSYS_UH_HS_USED                  0  /* OTG_HS used */

#define SYNOPSYS_UH_CHECK_FS_RESET           0  /* ports using the core's internal FS transceiver may */
                                                /* fail resetting a port a LS device is connected to  */
                                                /* properly. Set this to 1 if the connection of LS    */
                                                /* devices is not recognized trustworthily.           */
// >>>CONFIG END
  
/* ------------------------ */
/* OTG_FS CONFIG PARAMETERS */
/* ------------------------ */

#define SYNOPSYS_UH_BASE_ADDRESS_FS  0x50000000
#define SYNOPSYS_UH_HOST_ISR_ID_FS   67
#define SYNOPSYS_UH_HOST_INT_PRIO_FS ( configLIBRARY_KERNEL_INTERRUPT_PRIORITY )

/* ------------------------ */
/* OTG_HS CONFIG PARAMETERS */
/* ------------------------ */

//>>>CONFIG Original was using HS port; we need to force the FS port.  06-Jul-2016 GJS.
#define FORCE_FSLS_ON_HS             1               /* set this to non-zero value to force host
                                                        to operate in FS/LS-only mode even if the
                                                        used port is capable of HS and the attached
                                                        device is HS */
// >>>CONFIG END

#define USE_INTERNAL_FS_PHY          0               /* set this in case OTG_HS port is used
                                                        with its internal FS PHY (no external ULPI
                                                        is present) */

#define SYNOPSYS_UH_BASE_ADDRESS_HS  0x40040000
#define SYNOPSYS_UH_HOST_ISR_ID_HS   77
#define SYNOPSYS_UH_HOST_INT_PRIO_HS ( configLIBRARY_KERNEL_INTERRUPT_PRIORITY )

#ifdef __cplusplus
}
#endif

#endif /* ifndef _CONFIG_USBH_SYNOPSYS_OTG_H */


