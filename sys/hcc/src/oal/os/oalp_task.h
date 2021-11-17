/***************************************************************************
 *
 *            Copyright (c) 2010-2016 by HCC Embedded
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
#ifndef _OALP_TASK_H
#define _OALP_TASK_H

#include <FreeRTOS.h>
#include <task.h>

#include "../../version/ver_oal_os.h"
#if VER_OAL_FREERTOS_MAJOR != 2 || VER_OAL_FREERTOS_MINOR != 4
 #error Incompatible OAL_FREERTOS version number!
#endif
#include "../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2 || VER_OAL_MINOR < 2
 #error Incompatible OAL version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 495 S : MISRA-C:2004 6.3: Typedef name has no size indication. */
/*LDRA_INSPECTED 495 S*/
typedef xTaskHandle    oal_task_id_t;
/* 495 S : MISRA-C:2004 6.3: Typedef name has no size indication. */
/*LDRA_INSPECTED 495 S*/
typedef oal_task_id_t  oal_task_t;

/* 79 S : MISRA-C:2004 19.4: Macro contains unacceptable items */
/*LDRA_INSPECTED 79 S*/
#define OAL_TASK_FN( fn ) void( fn ) (void * param)
#define OAL_TASK_PRE (void)param

#ifdef __cplusplus
}
#endif

#endif /* ifndef _OALP_TASK_H */

