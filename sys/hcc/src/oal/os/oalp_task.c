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
#include "../oal_task.h"
#include <FreeRTOS.h>
#include <task.h>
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
** oal_task_create
**
** Create a task.
**
** Input: p_task - pointer to the task
**        oal_task_dsc - task descriptor
** Output: task_id - created task ID
** Return: OAL_*
*/
#if OAL_TASK_SUPPORTED
oal_ret_t oal_task_create ( oal_task_t * p_task, const oal_task_dsc_t * task_dsc, oal_task_id_t * task_id )
{
  oal_ret_t  rc = OAL_ERR_RESOURCE;

  if ( xTaskCreate( (pdTASK_CODE)task_dsc->entry, (const portCHAR *)task_dsc->name
                   , task_dsc->stack_size / sizeof( portSTACK_TYPE )
                   , NULL, task_dsc->priority, task_id ) == pdPASS )
  {
    *p_task = *task_id;
    rc = OAL_SUCCESS;
  }

  return rc;
}
#endif


/*
** oal_task_delete
**
** Delete the caller task.
**
** Input: p_task - pointer to the task
** Return: OAL_*
*/
#if OAL_TASK_SUPPORTED
oal_ret_t oal_task_delete ( oal_task_t * p_task )
{
  vTaskDelete( *p_task );
  return OAL_SUCCESS;
}
#endif


/*
** oal_task_yield
**
** Yield current task
*/
#if OAL_TASK_SUPPORTED
void oal_task_yield ( void )
{
}
#endif


/*
** oal_task_get_id
**
** Get task ID.
**
** Return: Task ID
*/
#if OAL_TASK_GET_ID_SUPPORTED
oal_task_id_t oal_task_get_id ( void )
{
  return xTaskGetCurrentTaskHandle();
}
#endif


/*
** oal_task_sleep
**
** Suspends the caller task for 'ms' milliseconds
**
** Input: ms - milliseconds to sleep
*/
#if OAL_TASK_SLEEP_SUPPORTED
void oal_task_sleep ( uint32_t ms )
{
  ms /= OAL_TICK_RATE;
  if ( ms == 0 )
  {
    ms = 1;
  }

  vTaskDelay( ms );
}
#endif


