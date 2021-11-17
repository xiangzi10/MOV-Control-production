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
#include "../oal_event.h"
#include "../oal_task.h"
#include <FreeRTOS.h>
#include <queue.h>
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
** oal_event_create
**
** Create event.
**
** Input/Output: p_event - pointer to event
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_create ( oal_event_t * p_event )
{
  oal_ret_t  rc = OAL_SUCCESS;

  *p_event = xQueueCreate( 1, sizeof( oal_event_flags_t ) );
  if ( *p_event == 0 )
  {
    rc = OAL_ERR_RESOURCE;
  }

  return rc;
}
#endif


/*
** oal_event_delete
**
** Delete event.
**
** Input: p_event - pointer to event
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_delete ( oal_event_t * p_event )
{
  vQueueDelete( *p_event );
  return OAL_SUCCESS;
}
#endif


/*
** oal_event_clear
**
** Clear evebt flags in an event group.
**
** Input: p_event - pointter to event
**        cflags  - flags to clear
**        task_id - task ID (may not be required)
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_clear ( oal_event_t * p_event, oal_event_flags_t cflags, oal_task_id_t task_id )
{
  oal_ret_t          rc = OAL_SUCCESS;
  oal_event_flags_t  aflags;

  (void)task_id;
  if ( xQueueReceive( *p_event, &aflags, 0 ) == pdTRUE )
  {
    cflags &= aflags;
    aflags ^= cflags;
    
    if ( xQueueSendToBack( *p_event, &aflags, 0 ) != pdTRUE )
    {
      rc = OAL_ERROR;
    }
  }

  return rc;
}
#endif


/*
** oal_event_get
**
** Get event.
**
** Input: p_event - pointer to event
**        wflags - wait for these flags
**        timeout - timeout (OAL_WAIT_FOREVER/..)
** Output: sflags - set flags
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_get ( oal_event_t * p_event, oal_event_flags_t wflags, oal_event_flags_t * sflags, oal_event_timeout_t timeout )
{
  oal_event_flags_t  aflags;
  oal_ret_t          rc = OAL_ERR_TIMEOUT;

  if ( timeout != OAL_WAIT_FOREVER )
  {
    timeout /= OAL_TICK_RATE;
    if ( timeout == 0 )
    {
      timeout = 1;
    }
  }

  while ( rc != OAL_SUCCESS && xQueueReceive( *p_event, &aflags, timeout ) == pdTRUE )
  {
    if ( aflags & wflags )
    {
      *sflags = aflags & wflags;
      rc = OAL_SUCCESS;
    }
  }

  return rc;
} /* oal_event_get */
#endif /* if OAL_EVENT_SUPPORTED */


/*
** oal_event_set
**
** Set event.
**
** Input: p_event - pointer to event
**        flags - flags to set
**        task_id - task ID (may not be required)
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_set ( oal_event_t * p_event, oal_event_flags_t flags, oal_task_id_t task_id )
{
  oal_ret_t          rc = OAL_SUCCESS;
  oal_event_flags_t  aflags;

  (void)task_id;
  if ( xQueueReceive( *p_event, &aflags, 0 ) == pdTRUE )
  {
    flags |= aflags;
  }

  if ( xQueueSendToBack( *p_event, &flags, 0 ) != pdTRUE )
  {
    rc = OAL_ERROR;
  }

  return rc;
} /* oal_event_set */
#endif /* if OAL_EVENT_SUPPORTED */


/*
** oal_event_set_int
**
** Set event from interrupt.
**
** Input: p_event - pointer to event
**        flags - flags to set
**        task_id - task ID (may not be required)
** Return: OAL_*
*/
#if OAL_EVENT_SUPPORTED
oal_ret_t oal_event_set_int ( oal_event_t * p_event, oal_event_flags_t flags,  oal_task_id_t task_id )
{
  oal_ret_t          rc = OAL_SUCCESS;
  oal_event_flags_t  aflags;
  portBASE_TYPE      xTaskWoken;

  (void)task_id;
  xTaskWoken = pdFALSE;
  if ( xQueueReceiveFromISR( *p_event, &aflags, &xTaskWoken ) == pdTRUE )
  {
    flags |= aflags;
  }

  xTaskWoken = pdFALSE;
  if ( xQueueSendToBackFromISR( *p_event, &flags, &xTaskWoken ) != pdTRUE )
  {
    rc = OAL_ERROR;
  }

  portEND_SWITCHING_ISR( xTaskWoken );

  return rc;
} /* oal_event_set_int */
#endif /* if OAL_EVENT_SUPPORTED */

