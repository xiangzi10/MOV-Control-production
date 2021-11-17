/***************************************************************************
 *
 *            Copyright (c) 2011-2014 by HCC Embedded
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
#ifndef _API_MDRIVER_MMCSD_H_
#define _API_MDRIVER_MMCSD_H_

#include "api_mdriver.h"

#include "../version/ver_mdriver_mmcsd.h"
#if VER_MDRIVER_MMCSD_MAJOR != 2 || VER_MDRIVER_MMCSD_MINOR != 11
 #error Incompatible MDRIVER_MMCSD version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

extern F_DRIVER * mmcsd_initfunc ( unsigned long driver_param );

#define MMCSD_ERR_NOTPLUGGED     -1    /* for high level */

#define MMCSD_NO_ERROR           0
#define MMCSD_ERR_NOTINITIALIZED 101
#define MMCSD_ERR_INIT           102
#define MMCSD_ERR_CMD            103
#define MMCSD_ERR_STARTBIT       104
#define MMCSD_ERR_BUSY           105
#define MMCSD_ERR_CRC            106
#define MMCSD_ERR_WRITE          107
#define MMCSD_ERR_WRITEPROTECT   108
#define MMCSD_ERR_NOTAVAILABLE   109


#ifdef __cplusplus
}
#endif

#endif /* _API_MDRIVER_MMCSD_H_ */

