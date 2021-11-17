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
 * Vaci Ut 76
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
#include "oal_task.h"
#include "oal_mutex.h"
#include "../psp/include/psp_types.h"
#include "../config/config_oal.h"

#include "../version/ver_oal.h"
#if VER_OAL_MAJOR != 2 || VER_OAL_MINOR != 3
 #error Incompatible OAL version number!
#endif

#if OAL_TASK_SUPPORTED
 #define TASK_ID_UNUSED 0

static uint8_t      b_oal_task_initialized = FALSE;
static oal_mutex_t  oal_task_mutex;
#endif


/*
** oal_task_m_dsc_init
**
** Initialize task descriptor.
** This function shall be called prior to using oal_task_m_create() function.
**
** Input: oal_task_dsc - task descriptor
** Return: OAL_*
*/
#if OAL_TASK_SUPPORTED
oal_ret_t oal_task_m_dsc_init ( const oal_task_m_dsc_t * task_dsc )
{
  oal_ret_t  rc;
  uint32_t   idx;

  rc = OAL_ERROR;

  if ( b_oal_task_initialized == FALSE )
  {
    rc = oal_mutex_create( &oal_task_mutex );
    if ( rc == OAL_SUCCESS )
    {
      b_oal_task_initialized = TRUE;
    }
  }

  if ( b_oal_task_initialized == TRUE )
  {
    oal_mutex_get( &oal_task_mutex );

    for ( idx = 0 ; idx < task_dsc->task_count ; idx++ )
    {
      task_dsc->p_ids[idx] = (oal_task_id_t)0;
      task_dsc->pb_ids_used[idx] = FALSE;
    }

    oal_mutex_put( &oal_task_mutex );

    rc = OAL_SUCCESS;
  }

  return rc;
} /* oal_task_m_dsc_init */
#endif /* if OAL_TASK_SUPPORTED */


/*
** oal_task_m_create
**
** Create one instance of a task.
** Task's descriptor shall be created with OAL_TASK_M_DSC and initialized with
** oal_task_m_dsc_init() prior to using this function.
** The created task shall be deleted using oal_task_m_delete().
**
** Input: p_task - pointer to the task
**        oal_task_dsc - task descriptor
**        task_index - task's index (it shall be less than 'count' in OAL_TASK_M_DSC)
** Output: task_id - created task ID
** Return: OAL_*
*/
#if OAL_TASK_SUPPORTED
oal_ret_t oal_task_m_create ( oal_task_t * p_task, const oal_task_m_dsc_t * task_dsc, oal_task_index_t task_index, oal_task_id_t * task_id )
{
  oal_ret_t       rc = OAL_ERR_RESOURCE;
  oal_task_dsc_t  dsc;

  if ( ( b_oal_task_initialized != FALSE )
      && ( task_index < task_dsc->task_count ) )
  {
    oal_mutex_get( &oal_task_mutex );

    if ( task_dsc->pb_ids_used[task_index] == FALSE )
    {
      /* Copy descriptor and create task */
      dsc.name = task_dsc->name;
      dsc.entry = task_dsc->entry;
      dsc.priority = task_dsc->priority;
      dsc.stack_size = task_dsc->stack_size;
 #if OAL_STATIC_TASK_STACK
      dsc.stack_ptr = &task_dsc->stack_ptr[task_index * task_dsc->stack_size / 4];
 #endif

      rc = oal_task_create( p_task, &dsc, task_id );

      if ( rc == OAL_SUCCESS )
      {
        task_dsc->p_ids[task_index] = *task_id;
        task_dsc->pb_ids_used[task_index] = TRUE;
      }
    }

    oal_mutex_put( &oal_task_mutex );
  }

  return rc;
} /* oal_task_m_create */
#endif /* if OAL_TASK_SUPPORTED */


/*
** oal_task_m_delete
**
** Delete a task created with oal_task_m_create().
**
** Input: p_task - pointer to the task
**        oal_task_dsc - task descriptor
**        task_id - created task ID
** Return: OAL_*
*/
#if OAL_TASK_SUPPORTED
oal_ret_t oal_task_m_delete ( oal_task_t * p_task, const oal_task_m_dsc_t * task_dsc, oal_task_id_t task_id )
{
  oal_ret_t  rc;
  uint32_t   idx;

  rc = OAL_ERR_RESOURCE;

  if ( b_oal_task_initialized == TRUE )
  {
    rc = oal_task_delete( p_task );

    if ( rc == OAL_SUCCESS )
    {
      rc = OAL_ERROR;

      oal_mutex_get( &oal_task_mutex );

      for ( idx = 0 ; idx < task_dsc->task_count ; idx++ )
      {
        if ( task_dsc->p_ids[idx] == task_id )
        {
          task_dsc->p_ids[idx] = (oal_task_id_t)0;
          task_dsc->pb_ids_used[idx] = FALSE;
          rc = OAL_SUCCESS;
          break;
        }
      }

      oal_mutex_put( &oal_task_mutex );
    }
  }

  return rc;
} /* oal_task_m_delete */
#endif /* if OAL_TASK_SUPPORTED */


/*
** oal_task_m_get_index
**
** Get index of task created with oal_task_m_create().
**
** Input: task_dsc - task descriptor
**        task_id - created task ID
** Return: task's index if found. Otherwise TASK_INDEX_INVALID.
*/
#if OAL_TASK_SUPPORTED
oal_task_index_t oal_task_m_get_index ( const oal_task_m_dsc_t * task_dsc, oal_task_id_t task_id )
{
  oal_task_index_t  task_index;
  uint32_t          idx;

  task_index = TASK_INDEX_INVALID;

  if ( b_oal_task_initialized == TRUE )
  {
    oal_mutex_get( &oal_task_mutex );
    for ( idx = 0 ; idx < task_dsc->task_count ; idx++ )
    {
      if ( ( task_dsc->p_ids[idx] == task_id ) && ( task_dsc->pb_ids_used[idx] == TRUE ) )
      {
        task_index = idx;
        break;
      }
    }

    oal_mutex_put( &oal_task_mutex );
  }

  return task_index;
} /* oal_task_m_get_index */
#endif /* if OAL_TASK_SUPPORTED */
