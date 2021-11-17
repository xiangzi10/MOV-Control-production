/***************************************************************************
 *
 *            Copyright (c) 2003-2014 by HCC Embedded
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
#include <stdint.h>
#include <stddef.h>
#include "../../../config/config_oal.h"
#include "../../../config/config_oal_os.h"
#include "../../../oal/oal_isr.h"
#include "psp_isr.h"
#include <stm32f2xx_conf.h>

#include "../../../version/ver_psp.h"
#ifndef PSP_STM32F207_STM3220GEVAL_FREERTOS_IAR
 #error Incompatible PSP!
#endif
#include "../../../version/ver_psp_isr.h"
#if VER_PSP_ISR_MAJOR != 1 || VER_PSP_ISR_MINOR != 1
 #error Incompatible PSP_ISR version number!
#endif
#include "../../../version/ver_oal_os.h"
#if VER_OAL_FREERTOS_MAJOR != 2 || VER_OAL_FREERTOS_MINOR != 4
 #error Incompatible OAL_FREERTOS version number!
#endif
#include "../../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2 || VER_OAL_MINOR != 3
 #error Incompatible OAL version number!
#endif

NVIC_InitTypeDef  NVIC_InitStructure_OTG_FS;
NVIC_InitTypeDef  NVIC_InitStructure_OTG_HS;

void              ( * otg_fs_isr )( void ) = ( void ( * )( void ) ) 0;
void              ( * otg_hs_isr )( void ) = ( void ( * )( void ) ) 0;

void OTG_FS_IRQHandler ( void )
{
  if ( otg_fs_isr )
  {
    otg_fs_isr();
  }
}

void OTG_HS_IRQHandler ( void )
{
  if ( otg_hs_isr )
  {
    otg_hs_isr();
  }
}


/*
** psp_isr_install
**
** Install ISR.
**
** Input: isr_dsc - ISR descriptor
** Output: isr_id - ISR ID
** Return: OAL_*
*/
int psp_isr_install ( const oal_isr_dsc_t * isr_dsc, oal_isr_id_t * isr_id )
{
  int  retval;

  retval = OAL_SUCCESS;

  if ( isr_dsc->id == OTG_FS_IRQn )
  {
    otg_fs_isr = isr_dsc->fn;
  }
  else if ( isr_dsc->id == OTG_HS_IRQn )
  {
    otg_hs_isr = isr_dsc->fn;
  }
  else
  {
    retval = OAL_ERROR;
  }

  if ( retval == OAL_SUCCESS )
  {
    /* Set interrupt priority */
    NVIC_SetPriority( (IRQn_Type)isr_dsc->id, isr_dsc->pri );
    *isr_id = isr_dsc->id;
  }

  return retval;
} /* psp_isr_install */


/*
** psp_isr_delete
**
** Delete ISR.
**
** Input: isr_id - ISR ID
** Return: OAL_*
*/
int psp_isr_delete ( oal_isr_id_t isr_id )
{
  int  retval;

  retval = psp_isr_disable( isr_id );
  if ( retval == OAL_SUCCESS )
  {
    if ( isr_id == OTG_FS_IRQn )
    {
      otg_fs_isr = NULL;
    }
    else if ( isr_id == OTG_HS_IRQn )
    {
      otg_hs_isr = NULL;
    }
  }
  else
  {
    retval = OAL_ERROR;
  }

  return retval;
} /* psp_isr_delete */




/*
** psp_isr_enable
**
** Enable ISR.
**
** Input: isr_id - ISR ID
** Return: OAL_*
*/
int psp_isr_enable ( oal_isr_id_t isr_id )
{
  int  retval;

  retval = OAL_ERROR;
  if ( ( isr_id == OTG_FS_IRQn )
      || ( isr_id == OTG_HS_IRQn ) )
  {
    NVIC_EnableIRQ( (IRQn_Type)isr_id );
    retval = OAL_SUCCESS;
  }

  return retval;
} /* psp_isr_enable */


/*
** psp_isr_disable
**
** Disable ISR.
**
** Input: isr_id - ISR ID
** Return: OAL_*
*/
int psp_isr_disable ( oal_isr_id_t isr_id )
{
  int  retval;

  retval = OAL_ERROR;
  if ( ( isr_id == OTG_FS_IRQn )
      || ( isr_id == OTG_HS_IRQn ) )
  {
    NVIC_DisableIRQ( (IRQn_Type)isr_id );
    retval = OAL_SUCCESS;
  }

  return retval;
} /* psp_isr_disable */


/*
** psp_int_enable
**
** Enable global interrupts.
**
** Return: OAL_*
*/
#if OAL_ISR_SUPPORTED
int psp_int_enable ( void )
{
  __enable_irq();

  return OAL_SUCCESS;
}
#endif


/*
** psp_int_disable
**
** Disable global interrupts
**
** Return: OAL_*
*/
#if OAL_ISR_SUPPORTED
int psp_int_disable ( void )
{
  __disable_irq();

  return OAL_SUCCESS;
}
#endif

