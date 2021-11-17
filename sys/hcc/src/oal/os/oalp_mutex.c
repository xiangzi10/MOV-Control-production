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
#include <stddef.h>
#include <stdint.h>
#include "../oal_mutex.h"
#include <FreeRTOS.h>
#include <semphr.h>
#include "../../config/config_oal.h"

#include "../../version/ver_oal_os.h"
#if VER_OAL_FREERTOS_MAJOR != 2 || VER_OAL_FREERTOS_MINOR != 4
 #error Incompatible OAL_FREERTOS version number!
#endif
#include "../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2 || VER_OAL_MINOR < 2
 #error Incompatible OAL version number!
#endif


/*
** oal_mutex_create
**
** Create mutex.
**
** Input/Output: p_mutex - pointer to mutex
** Return: OAL_*
*/
#if OAL_MUTEX_SUPPORTED
oal_ret_t oal_mutex_create ( oal_mutex_t * p_mutex )
{
  oal_ret_t  rc = OAL_SUCCESS;

  *p_mutex = xSemaphoreCreateMutex();
  if ( *p_mutex == 0 )
  {
    rc = OAL_ERR_RESOURCE;
  }

  return rc;
}
#endif


/*
** oal_mutex_delete
**
** Delete mutex.
**
** Input: p_mutex - pointer to mutex
** Return: OAL_*
*/
#if OAL_MUTEX_SUPPORTED
oal_ret_t oal_mutex_delete ( oal_mutex_t * p_mutex )
{
  vQueueDelete( *p_mutex );
  return OAL_SUCCESS;
}
#endif


/*
** oal_mutex_get
**
** Get mutex.
**
** Input: p_mutex - pointer to mutex
** Return: OAL_*
*/
#if OAL_MUTEX_SUPPORTED
oal_ret_t oal_mutex_get ( oal_mutex_t * p_mutex )
{
  oal_ret_t  rc = OAL_SUCCESS;

  if  ( xSemaphoreTake( *p_mutex, portMAX_DELAY ) != pdTRUE )
  {
    rc = OAL_ERROR;
  }

  return rc;
}
#endif


/*
** oal_mutex_put
**
** Put mutex.
**
** Input: p_mutex - pointer to mutex
** Return: OAL_*
*/
#if OAL_MUTEX_SUPPORTED
oal_ret_t oal_mutex_put ( oal_mutex_t * p_mutex )
{
  oal_ret_t  rc = OAL_SUCCESS;

  if  ( xSemaphoreGive( *p_mutex ) != pdTRUE )
  {
    rc = OAL_ERROR;
  }

  return rc;
}
#endif

