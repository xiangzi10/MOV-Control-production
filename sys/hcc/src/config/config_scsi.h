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
#ifndef _CONFIG_SCSI_H
#define _CONFIG_SCSI_H

#include "../version/ver_usbh_mst.h"
#if VER_USBH_MST_MAJOR != 3 || VER_USBH_MST_MINOR != 7
 #error Incompatible USBH_MST version number!
#endif

#define SCSI_MAX_UNITS                1
#define SCSI_MAX_LUN                  2
// >>>CONFIG Original value was 0, but old HCC had 1.  GJS 06-July-2016
#define SCSI_SUPPORT_REMOVABLE_DEVICE 1
// >>>CONFIG End.

#define RETRY_COUNT                   20
#define RETRY_WAIT_MS                 100

#endif


