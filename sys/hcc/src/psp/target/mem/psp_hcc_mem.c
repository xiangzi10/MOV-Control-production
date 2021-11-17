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
#include "../../include/psp_types.h"
#include "../../../api/api_hcc_mem.h"
#include "../../../config/config_hcc_mem.h"
#include "psp_hcc_mem.h"

#include "../../../version/ver_hcc_mem.h"
#if VER_HCC_MEM_MAJOR != 1
 #error Incompatible HCC_MEM version number!
#endif
#include "../../../version/ver_psp.h"
#ifndef PSP_STM32F207_STM3220GEVAL_FREERTOS_IAR
 #error Incompatible PSP!
#endif
#include "../../../version/ver_psp_hcc_mem.h"
#if VER_PSP_HCC_MEM_MAJOR != 2 || VER_PSP_HCC_MEM_MINOR != 1
 #error Incompatible PSP_HCC_MEM version number!
#endif


/* statically allocate default buffer */
/* pragma could be used to align the memory area */
#if HCC_MEM_DEFAULT_BUF_SIZE
static uint8_t   default_buffer[HCC_MEM_DEFAULT_BUF_SIZE]  __attribute__ ((aligned (HCC_MEM_BUF_ALIGN)));
static uint8_t * pg_default_buf = NULL;
#endif


/* statically allocate buffer in case the buffer can be placed to an uncached area */
/* pragma could be used to align the memory area */
#if HCC_MEM_ALLOW_DATA_CACHE
 #warning Please note that size of uncached_buffer[] can be decresed if it can
 #warning be aligned to HCC_MEM_BUF_ALIGN using a pragma directive.
 #warning Please also make sure the buffer resides in an uncached region.
static uint8_t   uncached_buffer[HCC_MEM_UNCACHED_BUF_SIZE + HCC_MEM_BUF_ALIGN - 1];
static uint8_t * pg_uncached_buf = NULL;
#endif


/*
** Allocate a memory area for the required size depending on
** the memory type.
** In case uncached area is requested and MMU provides an uncached
** virtual area then after statically/dynamically allocating the area
** the uncached address needs to be returned.
**
** Input:
**   b_uncached - TRUE if uncached area is requested
**   size - size to allocate
**   align - requested alignment of the buffer
**
** Outpu:
**   pp_buf - Pointer to buffer
**
** Return:
**   HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
int hcc_mem_buf_alloc ( uint8_t b_uncached, uint32_t size, uint32_t align, uint8_t * * pp_buf )
{
  int  rc;

#if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE
  uint8_t * p_tmp;
#endif

  rc      = HCC_MEM_ERROR;
  *pp_buf = NULL;

#if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE
  if ( align == 0u )
  {
    align = 4u;  /* Set default alignment to 4 bytes */
  }

 #if HCC_MEM_DEFAULT_BUF_SIZE
  if ( ( b_uncached == FALSE )
      && ( pg_default_buf == NULL ) )
  {
    p_tmp = (uint8_t *)( ( (uintptr_t)default_buffer + ( align - 1 ) ) & ~( (uintptr_t)align - 1 ) );
    if ( ( (uint32_t)( (uintptr_t)p_tmp - (uintptr_t)default_buffer ) + size ) <= sizeof( default_buffer ) )
    {
      pg_default_buf = p_tmp;
      *pp_buf        = p_tmp;
      rc             = HCC_MEM_SUCCESS;
    }
  }

 #endif

 #if HCC_MEM_ALLOW_DATA_CACHE
  if ( ( b_uncached == TRUE )
      && ( pg_uncached_buf == NULL ) )
  {
    p_tmp = (uint8_t *)( ( (uintptr_t)uncached_buffer + ( align - 1 ) ) & ~( (uintptr_t)align - 1 ) );
    if ( ( (uint32_t)( (uintptr_t)p_tmp - (uintptr_t)uncached_buffer ) + size ) <= sizeof( uncached_buffer ) )
    {
      pg_uncached_buf = p_tmp;
      *pp_buf         = p_tmp;
      rc              = HCC_MEM_SUCCESS;
    }
  }

 #endif
#else /* if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE */
  HCC_UNUSED_ARG( b_uncached );
  HCC_UNUSED_ARG( size );
  HCC_UNUSED_ARG( align );
#endif /* if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE */
  return rc;
} /* hcc_mem_buf_alloc */



/*
** Free previously allocated buffer depending on the memory handle
**
** Input:
**   b_uncached - Boolen to indicate uncached area
**   p_buf - pointer to buffer to free
**
** Return:
**   HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
int hcc_mem_buf_free ( uint8_t b_uncached, uint8_t * p_buf )
{
  int  rc;

  rc = HCC_MEM_ERROR;

#if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE

 #if HCC_MEM_DEFAULT_BUF_SIZE
  if ( ( b_uncached == FALSE )
      && ( p_buf == pg_default_buf ) )
  {
    pg_default_buf = NULL;
    rc = HCC_MEM_SUCCESS;
  }

 #endif

 #if HCC_MEM_ALLOW_DATA_CACHE
  if ( ( b_uncached == TRUE )
      && ( p_buf == pg_uncached_buf ) )
  {
    pg_uncached_buf = NULL;
    rc = HCC_MEM_SUCCESS;
  }

 #endif
#else /* if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE */
  HCC_UNUSED_ARG( b_uncached );
  HCC_UNUSED_ARG( p_buf );
#endif /* if HCC_MEM_DEFAULT_BUF_SIZE || HCC_MEM_ALLOW_DATA_CACHE */

  return rc;
} /* hcc_mem_buf_free */



/*
** Get the physical address of an uncached address
** If the uncached address is the physical address then the
** the same address needs to be returned.
**
** Input:
**   addr - uncached address
**
** Return:
**   physical address (or original if addr is not uncached)
*/
#if HCC_MEM_ALLOW_DATA_CACHE
void * hcc_mem_phy_addr ( void * addr )
{
  return addr;
}
#endif


/*
** Get the uncached address of a physical address
** If the physical address is the uncached address then the
** the same address needs to be returned.
**
** Input:
**   addr - physical address
**
** Return:
**   uncached address (or original if addr is not physical)
*/
#if HCC_MEM_ALLOW_DATA_CACHE
void * hcc_mem_uncached_addr ( void * addr )
{
  return addr;
}
#endif



/*
** Flush cache.
**
** This function should only return success if the buffer
** was successfully flushed.
**
** Input:
**   addr - start address
**   size - size to flush
** Return:
**   HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
#if HCC_MEM_ALLOW_DATA_CACHE
int hcc_mem_flush_cache ( void * addr, uint32_t size )
{
  (void)addr;
  (void)size;
  return HCC_MEM_ERROR;
}
#endif



/*
** Invalidate cache
**
** This function should only return success if the buffer
** is aligned to cache line and size is exact multiple of
** cache line size and buffer was successfully invalidated.
**
** Input:
**   addr - start address
**   size - size to invalidate
** Return:
**   HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
#if HCC_MEM_ALLOW_DATA_CACHE
int hcc_mem_invalidate_cache ( void * addr, uint32_t size )
{
  (void)addr;
  (void)size;
  return HCC_MEM_ERROR;
}
#endif
