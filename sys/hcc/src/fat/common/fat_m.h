/***************************************************************************
 *
 *            Copyright (c) 2003-2016 by HCC Embedded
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
#ifndef _FAT_M_H_
#define _FAT_M_H_


#include "../../config/config_fat.h"

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif

#if FN_CAPI_USED
 #include "../../capi/common/fw_multi.h"
#else

 #include "../../oal/oal_task.h"
 #include "../../version/ver_oal.h"

 #if VER_OAL_MAJOR != 2
  #error "VER_OAL_MAJOR invalid"
 #endif

 #if USE_MALLOC || ( FN_MAXTASK != 1 ) || ( OAL_TASK_POLL_MODE == 0 )

  #include "../../oal/oal_mutex.h"

  #ifdef __cplusplus
extern "C" {
  #endif

  #define F_MUTEX_TYPE oal_mutex_t
  #define F_MUTEX_CREATE( pmutex ) oal_mutex_create( pmutex )
  #define F_MUTEX_DELETE( pmutex ) oal_mutex_delete( pmutex )
  #define F_MUTEX_GET( pmutex )    oal_mutex_get( pmutex )
  #define F_MUTEX_PUT( pmutex )    oal_mutex_put( pmutex )

  #define F_TASKID_TYPE oal_task_id_t
  #define F_GETTASK_ID()           oal_task_get_id()

  #ifdef __cplusplus
}
  #endif


 #else /* #if USE_MALLOC || ( FN_MAXTASK != 1 ) */

  #include <stdint.h>

  #ifdef __cplusplus
extern "C" {
  #endif

  #define F_MUTEX_TYPE uint32_t
  #define F_MUTEX_CREATE( pmutex ) ( 0 )
  #define F_MUTEX_DELETE( pmutex ) ( 0 )
  #define F_MUTEX_GET( pmutex )    ( 0 )
  #define F_MUTEX_PUT( pmutex )    ( 0 )

  #define F_TASKID_TYPE uint32_t
  #define F_GETTASK_ID()           ( 1u )

  #ifdef __cplusplus
}
  #endif

 #endif /* #elif USE_MALLOC || ( FN_MAXTASK != 1 ) */

#endif /* #elif !FN_CAPI_USED */

#ifdef __cplusplus
extern "C" {
#endif

FN_FILE * fm_open_pos ( const char * filename, const char * mode, const F_POS * p_pos );

#ifdef __cplusplus
}
#endif


/****************************************************************************
 *
 * end of fat_m.h
 *
 ***************************************************************************/

#endif /* _FAT_M_H_ */

