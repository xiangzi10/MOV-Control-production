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
#ifndef _CONFIG_USB_HOST_H
#define _CONFIG_USB_HOST_H


#include "../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif

#define USBH_PMGR_TASK_STACK_SIZE     1024
#define USBH_PMGR_REQ_TASK_STACK_SIZE 1024

#define USBH_MAX_HOST_CONTROLLERS     1         /* max. no. host controllers */
#define USBH_MAX_CLASS_DRIVERS        2    /* max. no. class drivers */	// Was 2.  Only need Mass Storage Class, but will leave an extra just in case.
#define USBH_MAX_EXT_HUBS             0    /* max. no. external hubs */	// Was 2.  Not supporting external hubs.
#define USBH_MAX_PORTS                3    /* max. no. ports */	// Was 10.  Only need 1 now, but leave extra for future use.
#define USBH_MAX_INTERFACE_PER_DEVICE 2         /* max. no. interfaces on a device */

#define USBH_TIMEOUT_CHECK_INTERVAL   10        /* check interval for transfer timeouts */
                                                /* 0 means timeout handling is disabled */

#define USBH_CFG_DESC_BUF_SIZE        128       /* buffer size where to read config descriptor */
                                                /* needs to be set to max. EP0 packet size + */
                                                /* max. single descriptor size within the config */
                                                /* descriptor - 128 should always be enough */

#endif /* ifndef _CONFIG_USB_HOST_H */

