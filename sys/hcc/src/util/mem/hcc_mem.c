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
#include "../../psp/include/psp_types.h"
#include "../../psp/include/psp_string.h"
#include "../../oal/oal_mutex.h"
#include "../../config/config_hcc_mem.h"
#include "hcc_mem.h"
#include "../../psp/target/mem/psp_hcc_mem.h"


#include "../../version/ver_hcc_mem.h"
#if VER_HCC_MEM_MAJOR != 1 || VER_HCC_MEM_MINOR != 21
 #error Incompatible HCC_MEM version number!
#endif
#if HCC_MEM_ALLOW_DATA_CACHE
 #include "../../version/ver_psp_hcc_mem.h"
 #if VER_PSP_HCC_MEM_MAJOR != 2
  #error Incompatible PSP_HCC_MEM version number!
 #endif
#endif
#include "../../version/ver_oal.h"
#if VER_OAL_MAJOR != 2
 #error Incompatible OAL version number!
#endif
#include "../../version/ver_psp_string.h"
#if VER_PSP_STRING_MAJOR != 1
 #error Incompatible PSP_STRING version number!
#endif


/****************************************************************************************

    HCC memory management module.

    Description:

      The aim of this module is to provide functions for different memory management
      requirements. Lock/unlock provides functionality to get a temporary memory
      area for DMA transfers, this can be required when the HW wants to DMA data
      to/from a buffer that is cached or needs to be in a specific memory area. In this
      case lock will provide a memory area from the required buffer pool of less than
      or equal to the requested size, when the operation is finished unlock will free
      the temporary buffer and copy data to the original memory (if needed).
      Alloc/free is similar to malloc and free but works from the same memory pool
      and it is possible to request a specific alignment of the buffer.

      The module can operate on several buffer pools, each buffer has a unique memory
      handle that has to be passed as a parameter to the functions.

      There is a default buffer (HCC_MEM_DEFAULT) available for every module, this way
      all modules can always call the same functions and depending on the environment
      a different memory handle can be used to identify the correct memory pool.
      Alternatively an uncached buffer can exist (HCC_MEM_UNCACHED) if
      HCC_MEM_ALLOW_DATA_CACHE is set, in this case the PSP layer has to provide
      the address of this buffer. HCC_MEM_DYNAMIC_BUFFERS no. extra buffers can be
      available, these can be used to add areas for dedicated processes.

      The memory will be split into blocks, one block will always be of size 2^x,
      there will be maximum 32 blocks. One block will be divided into
      HCC_MEM_PAGE_PER_BLOCK number of pages. The memory pool is divided into
      two areas: alloc/free and lock/unlock. Allocation area will start at
      HCC_MEM_LOCK_BLOCKS.

****************************************************************************************/

#if ( HCC_MEM_PAGE_PER_BLOCK & ( HCC_MEM_PAGE_PER_BLOCK - 1 ) )
 #error HCC_MEM_PAGE_PER_BLOCK must be power of 2!
#endif

#if HCC_MEM_PAGE_PER_BLOCK > 32
 #error HCC_MEM_PAGE_PER_BLOCK should maximum be 32!
#endif

#if HCC_MEM_MAX_LOCK_COUNT > 254
 #error HCC_MEM_MAX_LOCK_COUNT cannot exceed 254
#endif

#if ( HCC_MEM_LOCK_BLOCKS * HCC_MEM_PAGE_PER_BLOCK ) > 65534
 #error ( HCC_MEM_LOCK_BLOCKS * HCC_MEM_PAGE_PER_BLOCK ) cannot exceed 65534!
#endif

#if HCC_MEM_DEFAULT_BUF_SIZE
 #define HCC_MEM_DEFAULT_COUNT  1
#else
 #define HCC_MEM_DEFAULT_COUNT  0
#endif

#if HCC_MEM_ALLOW_DATA_CACHE && HCC_MEM_UNCACHED_BUF_SIZE
 #define HCC_MEM_UNCACHED_COUNT 1
#else
 #define HCC_MEM_UNCACHED_COUNT 0
#endif

/* 1 default buffer + uncached buffer (0 or 1) + dynamic buffer(s) */
#define HCC_MEM_COUNT           HCC_MEM_DEFAULT_COUNT + HCC_MEM_UNCACHED_COUNT + HCC_MEM_DYNAMIC_BUFFERS

#if HCC_MEM_COUNT

 #if HCC_MEM_DEFAULT_BUF_SIZE
static uint8_t * pg_hcc_default_buf;
 #endif

 #if HCC_MEM_ALLOW_DATA_CACHE
static uint8_t * pg_hcc_uncached_buf;
 #endif

/* index in buf_dsc for the specified page */
 #define PAGE_IDX( page )         (uint16_t)( ( page ) >> 5 )

/* page bit position */
 #define PAGE_BIT_POS( page )     (uint8_t)( ( page ) & 31 )

/* bit mask for a page */
 #define PAGE_BIT( page )         ( 1u << PAGE_BIT_POS( page ) )

/* index in buf_dsc for the specified block */
 #define BLOCK_PAGE_IDX( block )  PAGE_IDX( ( block ) << ( p_buf_dsc->ppb_sh ) )

/* bit mask for a block */
 #define BLOCK_PAGE_MASK( block ) ( ( ( 1u << HCC_MEM_PAGE_PER_BLOCK ) - 1 ) << ( ( block & ( ( 32 >> p_buf_dsc->ppb_sh ) - 1 ) ) << ( p_buf_dsc->ppb_sh ) ) )

/* check if block is fully used based on page map */
 #define BLOCK_USED( block )      ( ( p_buf_dsc->u_page_map[BLOCK_PAGE_IDX( block )] & BLOCK_PAGE_MASK( block ) ) == BLOCK_PAGE_MASK( block ) )

/* page physical address */
 #define PAGE_ADDR( page )        ( p_buf_dsc->buf + ( (uintptr_t)page << ( p_buf_dsc->page_sh ) ) )

/* page number based on address */
 #define PAGE_NUM( addr )         (uint16_t)( ( ( (uintptr_t)addr ) - (uintptr_t)p_buf_dsc->buf ) >> ( p_buf_dsc->page_sh ) )

/* Index and position of a bit in a 32bit array */
 #define BIT_IDX( x )             ( ( x ) >> 5 )
 #define BIT_POS( x )             ( ( x ) & 31 )

 #define PAGE_TO_LOCK_DSC_POS_INVALID UINT8_MAX

typedef struct
{
  uint8_t * optr;     /* original pointer */
  uint16_t  sp;       /* start page */
  uint16_t  ep;       /* end page */
  uint8_t   release;  /* need to release - unlock called from interrupt context while buffer is accessed */
  uint8_t   used;     /* set if the netry is used */
} t_hcc_lock_dsc;

typedef struct
{
  oal_mutex_t       mutex;              /* mutex for this buffer */

  uint8_t         * buf;                /* buffer start pointer */

  uint8_t           page_sh;           /* 1<<page_sh  = page size */
  uint8_t           ppb_sh;            /* 1<<ppb_sh = page per block */
  uint16_t          page_count;        /* no. valid pages */
  uint16_t          alloc_page_count;  /* no. of alloc pages */

  uint32_t          u_page_map[HCC_MEM_PAGE_PER_BLOCK];  /* used page map */
  uint32_t          ae_page_map[HCC_MEM_PAGE_PER_BLOCK]; /* alloc end page map */

  uint8_t           allow_lock;         /* allow lock/unlock for this buffer */
  volatile uint8_t  allow_int;          /* allow buffer operations from interrupt - for unlock*/

  uint8_t           lock_release_req;   /* lock release request - increased from interrupt */
  uint8_t           lock_release_done;  /* lock release done - increased when entry released */

  uint8_t           page_to_lock_dsc_pos[HCC_MEM_LOCK_BLOCKS * HCC_MEM_PAGE_PER_BLOCK];  /* page to lock descriptor position */
  t_hcc_lock_dsc    lock_dsc[HCC_MEM_MAX_LOCK_COUNT];                                    /* lock descriptors */
} t_hcc_buf_dsc;

static t_hcc_buf_dsc  hcc_buf_dsc[HCC_MEM_COUNT];


/*
** _hcc_get_buf_dsc
**
** Get pointer to buffer descriptor from the memory handle
**
** Input: memory handle
** Return: NULL -error / otherwise pointer to buffer descriptor
*/
static t_hcc_buf_dsc * _hcc_get_buf_dsc ( t_hcc_mem_hdl mem_hdl )
{
  t_hcc_buf_dsc * rc;

  rc = NULL;

  if ( mem_hdl == HCC_MEM_DEFAULT )
  {
 #if HCC_MEM_DEFAULT_BUF_SIZE
    rc = hcc_buf_dsc;
 #else
    rc = NULL;
 #endif
  }

  if ( mem_hdl == HCC_MEM_UNCACHED )
  {
 #if HCC_MEM_ALLOW_DATA_CACHE && HCC_MEM_UNCACHED_BUF_SIZE
  #if HCC_MEM_DEFAULT_BUF_SIZE
    rc = hcc_buf_dsc + 1;
  #else
    rc = hcc_buf_dsc;
  #endif
 #else
    rc = NULL;
 #endif
  }

  if ( ( rc == NULL ) && ( mem_hdl < HCC_MEM_COUNT ) )
  {
    rc =  hcc_buf_dsc + mem_hdl;
  }

  return rc;
} /* _hcc_get_buf_dsc */


/*
** _hcc_check_free_pages
**
** Check if pages are all empty between sp (start page) and ep (end page).
**
** Input: p_buf_dsc - buffer descriptor
**        sp - start page
**        ep -end page
** Output: fup - first used page, set if the area is not full empty
** Return: 1-not empty, 0-all empty
*/
static int _hcc_check_free_pages ( t_hcc_buf_dsc * p_buf_dsc, uint16_t sp, uint16_t ep, uint16_t * fup )
{
  uint32_t  mask;
  uint16_t  aidx, eidx;
  uint8_t   tsp, tep;

  aidx = PAGE_IDX( sp );
  eidx = PAGE_IDX( ep );
  tsp = PAGE_BIT_POS( sp );
  tep = PAGE_BIT_POS( ep );

  if ( ( aidx < HCC_MEM_PAGE_PER_BLOCK ) && ( eidx < HCC_MEM_PAGE_PER_BLOCK ) )
  {
    do
    {
      mask = ~( ( 1u << tsp ) - 1 );                     /* calculate sp mask */
      if ( aidx == eidx )
      {
        mask &= ( ( 1u << (uint8_t)( tep + 1 ) ) - 1 ); /* involve ep if actual index==end index */
      }

      if ( p_buf_dsc->u_page_map[aidx] & mask )
      {
        while ( ( p_buf_dsc->u_page_map[aidx] & ( 1u << tsp ) ) == 0 )
        {
          ++tsp;
        }

        *fup = (uint16_t)( tsp + ( aidx << 5 ) );
        return 1;
      }

      tsp = 0;
    }
    while ( aidx++ < eidx );
  }

  return 0;
} /* _hcc_check_free_pages */



/*
** _hcc_mark_pages
**
** Set/reset pages and blocks from sp (start page) to ep (end page)
**
** Input: p_buf_dsc - buffer descriptor
**        sp - start page
**        ep - end page
**        set - 1-set / 0-reset
*/
static void _hcc_mark_pages ( t_hcc_buf_dsc * p_buf_dsc, uint16_t sp, uint16_t ep, uint8_t set )
{
  uint32_t  mask;
  uint8_t   tsp, tep;
  uint16_t  aidx, eidx;

  aidx = PAGE_IDX( sp );
  eidx = PAGE_IDX( ep );
  tsp = PAGE_BIT_POS( sp );
  tep = PAGE_BIT_POS( ep );

  if ( ( aidx < HCC_MEM_PAGE_PER_BLOCK ) && ( eidx < HCC_MEM_PAGE_PER_BLOCK ) )
  {
    /* set/reset pages */
    do
    {
      mask = ~( ( 1u << tsp ) - 1 );                    /* calculate sp mask */
      if ( aidx == eidx )
      {
        mask &= ( ( 1u << (uint8_t)( tep + 1 ) ) - 1 ); /* involve ep if actual index==end index */
      }

      if ( set )
      {
        p_buf_dsc->u_page_map[aidx] |= mask;
      }
      else
      {
        p_buf_dsc->u_page_map[aidx] &= ~mask;
      }

      tsp = 0;
    }
    while ( aidx++ < eidx );
  }
} /* _hcc_mark_pages */


/*
** _hcc_set_lock_dsc
**
** Set an entry in lock_dsc array.
**
** Input: p_buf_dsc - pointer to the buffer descriptor
**        sp - start page
**        ep - end page
**        optr - original pointer
** Return: HCC_MEM_SUCCESS / HCC_MEM_ERROR
*/
static int _hcc_set_lock_dsc ( t_hcc_buf_dsc * p_buf_dsc, uint16_t sp, uint16_t ep, void * optr )
{
  int              rc;
  t_hcc_lock_dsc * p_lock_dsc;
  uint8_t          pos;
  uint16_t         lock_dsc_pos;

  rc = HCC_MEM_ERROR;
  for ( pos = 0u ; pos < HCC_MEM_MAX_LOCK_COUNT ; pos++ )
  {
    p_lock_dsc = &( p_buf_dsc->lock_dsc[pos] );
    if ( p_lock_dsc->used == 0u )
    {
      p_lock_dsc->used = 1u;
      p_lock_dsc->optr = optr;
      p_lock_dsc->sp = sp;
      p_lock_dsc->ep = ep;
      p_lock_dsc->release = 0u;
      lock_dsc_pos = sp - ( p_buf_dsc->alloc_page_count );

      p_buf_dsc->page_to_lock_dsc_pos[lock_dsc_pos] = pos;

      _hcc_mark_pages( p_buf_dsc, sp, ep, 1 );

      rc = HCC_MEM_SUCCESS;

      break;
    }
  }

  return rc;
} /* _hcc_set_lock_dsc */


/*
** _hcc_clear_lock_dsc
**
** Clear an entry in lock_dsc array.
**
** Input: p_buf_dsc - buffer descriptor
**        p_lock_dsc - pointer to lock descriptor
*/
static void _hcc_clear_lock_dsc ( t_hcc_buf_dsc * p_buf_dsc, t_hcc_lock_dsc * p_lock_dsc )
{
  uint16_t  lock_dsc_pos;

  _hcc_mark_pages( p_buf_dsc, p_lock_dsc->sp, p_lock_dsc->ep, 0 );
  lock_dsc_pos = ( p_lock_dsc->sp ) - ( p_buf_dsc->alloc_page_count );
  p_buf_dsc->page_to_lock_dsc_pos[lock_dsc_pos] = PAGE_TO_LOCK_DSC_POS_INVALID;
  p_lock_dsc->used = 0u;
}


/*
** _hcc_lock_access
**
** Lock access to common variables of a buffer
**
** Input: p_buf_dsc - buffer descriptor
** Return: HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
static int _hcc_lock_access ( t_hcc_buf_dsc * p_buf_dsc )
{
  int  rc = HCC_MEM_SUCCESS;

  if ( oal_mutex_get( &p_buf_dsc->mutex ) == OAL_SUCCESS )
  {
    p_buf_dsc->allow_int = 0;

    if ( p_buf_dsc->lock_release_done != p_buf_dsc->lock_release_req )
    {
      t_hcc_lock_dsc * p_lock_dsc;
      uint8_t          pos;

      for ( pos = 0u ; pos < HCC_MEM_MAX_LOCK_COUNT ; pos++ )
      {
        p_lock_dsc = p_buf_dsc->lock_dsc + pos;
        if ( ( p_lock_dsc->used != 0u ) && ( p_lock_dsc->release != 0u ) )
        {
          _hcc_clear_lock_dsc( p_buf_dsc, p_lock_dsc );
          if ( ++p_buf_dsc->lock_release_done == p_buf_dsc->lock_release_req )
          {
            break;
          }
        }
      }
    }
  }
  else
  {
    rc = HCC_MEM_ERROR;
  }

  return rc;
} /* _hcc_lock_access */



/*
** _hcc_unlock_access
**
** Unlock access for buffer common variables.
**
** Input: p_buf_dsc - buffer descriptor
*/
static void _hcc_unlock_access ( t_hcc_buf_dsc * p_buf_dsc )
{
  p_buf_dsc->allow_int = 1;
  (void)oal_mutex_put( &p_buf_dsc->mutex );
}


/*
** _hcc_mem_lock_get_area
**
** Get a lock area for the request size
**
** Input: p_buf_dsc - buffer descriptor
**        rsize     - requested size
** Output: p_sp - where to write the start position
**         p_ep - where to write the end position
** Return: HCC_MEM_SUCCESS if area found, HCC_MEM_ERROR if not
*/
static int _hcc_mem_lock_get_area ( t_hcc_buf_dsc * p_buf_dsc
                                   , uint32_t rsize
                                   , uint16_t * p_sp
                                   , uint16_t * p_ep )
{
  int           rc;              /* return code */
  uint16_t      sp, ep, fup, np; /* start, end, first used, no. pages */
  uint16_t      msp, mep, mnp;   /* max. size start, end and no. pages */
  uint16_t      tnp;
  unsigned int  idx;
  uint8_t       bit;

  rc = HCC_MEM_ERROR;

  if ( rsize > ( HCC_MEM_MAX_LOCK_PAGES * ( 1u << ( p_buf_dsc->page_sh ) ) ) )
  {
    rsize = HCC_MEM_MAX_LOCK_PAGES * ( 1u << ( p_buf_dsc->page_sh ) );
  }

  msp = 0;
  mep = 0;
  mnp = 0;
  np = (uint16_t)( ( rsize + ( 1u << p_buf_dsc->page_sh ) - 1 ) >> ( p_buf_dsc->page_sh ) );
  for ( sp = p_buf_dsc->alloc_page_count ; sp < p_buf_dsc->page_count ; sp++ )
  {
    idx = PAGE_IDX( sp );
    bit = PAGE_BIT( sp );
    if ( ( p_buf_dsc->u_page_map[idx] & bit ) == 0 )
    {
      ep = (uint16_t)( sp + np - 1 );
      if ( ep >= p_buf_dsc->page_count )
      {
        ep = (uint16_t)( p_buf_dsc->page_count - 1 );
        np = (uint16_t)( ep - sp + 1 );
      }

      if ( _hcc_check_free_pages( p_buf_dsc, sp, ep, &fup ) == 0 )
      {
        if ( mnp < np )
        {
          mnp = np;
          msp = sp;
          mep = ep;
        }

        break;
      }
      else
      {
        tnp = (uint16_t)( fup - sp );
        if ( tnp > mnp )
        {
          mnp = tnp;
          msp = sp;
          mep = (uint16_t)( fup - 1 );
        }

        sp = fup;
      }
    }
  }

  if ( mnp )
  {
    *p_sp = msp;
    *p_ep = mep;
    rc = HCC_MEM_SUCCESS;
  }

  return rc;
} /* _hcc_mem_lock_get_area */



/*
** hcc_mem_lock_tr
**
** Try to allocate a temporary buffer ofor a transfer.
** If cache flush or invalidate is not possible for the original buffer (described by p_buf_dsc)
** then try to allocate a temporary buffer which succeeds if the request size fits in the available
** area or if exact match is not required and the available space is multiple of packet size.
**
** Input: mem_hdl   - memory handle
**        p_trb_dsc - pointer to the transfer buffer descriptor
**        force     - force to get buffer even if it is located in the memory pointed by mem_hdl
** Output: pp_lptr  - where to write the locked buffer pointer
**         p_lsize  - where to write the locked buffer size
** Return: HCC_MEM_SUCCESS or HCC_MEM_ERROR
*/
int hcc_mem_lock_tr ( t_hcc_mem_hdl mem_hdl, t_hcc_mem_trb_dsc * p_trb_dsc, uint8_t * * pp_lptr, uint32_t * p_lsize, int force )
{
  int             rc;
  t_hcc_buf_dsc * p_buf_dsc;
  uint32_t        lsize;
  uint16_t        sp, ep;

  rc = HCC_MEM_ERROR;

  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( force == 0 )
    {
      /* The original buffer is already in the memory area defined by the memory handle. */
      if ( ( ( (uint8_t *)( p_trb_dsc->p_buf ) >= p_buf_dsc->buf )
            && ( (uint8_t *)( p_trb_dsc->p_buf ) < ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->page_count ) << ( p_buf_dsc->page_sh ) ) ) ) )
          || ( p_trb_dsc->size == 0u ) )
      {
        *pp_lptr = p_trb_dsc->p_buf;
        *p_lsize = p_trb_dsc->size;
        rc = HCC_MEM_SUCCESS;
      }

 #if HCC_MEM_ALLOW_DATA_CACHE
      else if ( mem_hdl == HCC_MEM_UNCACHED )
      {
        if ( ( ( p_trb_dsc->dir ) & ( HCC_MEM_DIR_UNKNOWN | HCC_MEM_DIR_TX ) ) != 0 )
        {
          if ( hcc_mem_flush_cache( p_trb_dsc->p_buf, p_trb_dsc->size ) != HCC_MEM_SUCCESS )
          {
            force = 1;
          }
        }

        if ( ( ( p_trb_dsc->dir ) & ( HCC_MEM_DIR_UNKNOWN | HCC_MEM_DIR_RX ) ) != 0 )
        {
          if ( hcc_mem_invalidate_cache( p_trb_dsc->p_buf, p_trb_dsc->size ) != HCC_MEM_SUCCESS )
          {
            force = 1;
          }
        }

        /* flush and/or invalidate was successful, the original buffer can be used */
        /* for the transfer. */
        if ( force == 0 )
        {
          *pp_lptr = p_trb_dsc->p_buf;
          *p_lsize = p_trb_dsc->size;
          rc = HCC_MEM_SUCCESS;
        }
      }
 #endif /* if HCC_MEM_ALLOW_DATA_CACHE */
      else
      {
        force = 1;
      }
    }

    if ( force && p_buf_dsc->allow_lock )
    {
      if ( _hcc_lock_access( p_buf_dsc ) == HCC_MEM_SUCCESS )
      {
        if ( _hcc_mem_lock_get_area( p_buf_dsc, p_trb_dsc->size, &sp, &ep ) == HCC_MEM_SUCCESS )
        {
          lsize = (uint32_t)( ( ep - sp + 1 ) << p_buf_dsc->page_sh );

          /* if requested size fits in lock size then try to lock and return with success */
          if ( lsize >= ( p_trb_dsc->size ) )
          {
            if ( _hcc_set_lock_dsc( p_buf_dsc, sp, ep, p_trb_dsc->p_buf ) == HCC_MEM_SUCCESS )
            {
              *pp_lptr  = p_buf_dsc->buf + ( sp << p_buf_dsc->page_sh );
              *p_lsize = p_trb_dsc->size;
              rc = HCC_MEM_SUCCESS;
            }
          }
          else
          {
            if ( p_trb_dsc->b_match == 0u )  /* locked area can be smaller than requested */
            {
              /* align lock size to packet size */
              if ( ( ( p_trb_dsc->psize  ) & ( ( p_trb_dsc->psize ) - 1u ) ) == 0u )
              {
                lsize &= ~( ( p_trb_dsc->psize ) - 1u );
              }
              else
              {
                lsize -= ( lsize % ( p_trb_dsc->psize ) );
              }

              if ( lsize > 0u )  /* transfer can be done, lock size is not zero */
              {
                if ( _hcc_set_lock_dsc( p_buf_dsc, sp, ep, p_trb_dsc->p_buf ) == HCC_MEM_SUCCESS )
                {
                  *pp_lptr = p_buf_dsc->buf + ( sp << p_buf_dsc->page_sh );
                  *p_lsize = lsize;
                  rc = HCC_MEM_SUCCESS;
                }
              }
            }
          }
        }

        _hcc_unlock_access( p_buf_dsc );
      }
    }
  }

  return rc;
} /* hcc_mem_lock_tr */



/*
** hcc_mem_lock
**
** Try to allocate a temporary buffer of desired size, if the original pointer 'ptr' is in the range
** of the buffer 'mem_hdl' then only do it if force is set. If no space is available for the whole
** area then only allocate part of it, the allocated size is reported in 'lsize'.
**
** Input: mem_hdl - memory handle
**        ptr - buffer pointer
**        rsize - requested size
**        force - force to get buffer even if it is located in the memory pointed by mem_hdl
** Output: lsize - locked size
** Return: new pointer
*/
void * hcc_mem_lock ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t rsize, uint32_t * lsize, int force )
{
  t_hcc_buf_dsc * p_buf_dsc;
  void          * rc;
  uint32_t        _lsize;
  uint16_t        sp, ep;

  rc = NULL;
  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( force == 0 )
    {
      if ( ( ( (uint8_t *)ptr >= p_buf_dsc->buf )
            && ( (uint8_t *)ptr < ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->page_count ) << ( p_buf_dsc->page_sh ) ) ) ) )
          || ( rsize == 0u ) )
      {
        rc = ptr;
        *lsize = rsize;
      }

 #if HCC_MEM_ALLOW_DATA_CACHE
      else if ( mem_hdl == HCC_MEM_UNCACHED )
      {
        if ( ( hcc_mem_flush_cache( ptr, rsize ) == HCC_MEM_SUCCESS )
            && ( hcc_mem_invalidate_cache( ptr, rsize ) == HCC_MEM_SUCCESS ) )
        {
          rc = ptr;
          *lsize = rsize;
        }
        else
        {
          force = 1;
        }
      }
 #endif
      else
      {
        force = 1;
      }
    }

    if ( force && p_buf_dsc->allow_lock )
    {
      if ( _hcc_lock_access( p_buf_dsc ) == HCC_MEM_SUCCESS )
      {
        if ( _hcc_mem_lock_get_area( p_buf_dsc, rsize, &sp, &ep ) == HCC_MEM_SUCCESS )
        {
          if ( _hcc_set_lock_dsc( p_buf_dsc, sp, ep, ptr ) == HCC_MEM_SUCCESS )
          {
            _lsize = (uint32_t)( ( ep - sp + 1 ) << p_buf_dsc->page_sh );
            *lsize = ( _lsize < rsize ) ? _lsize : rsize;        /* set locked size */
            rc = p_buf_dsc->buf + ( sp << p_buf_dsc->page_sh );  /* set return code */
          }
        }

        _hcc_unlock_access( p_buf_dsc );
      }
    }
  }

  return rc;
} /* hcc_mem_lock */



/*
** hcc_mem_unlock
**
** Release the memory (if used)
**
** Input: ptr - buffer pointer
**        size - size
*/
void hcc_mem_unlock ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t size )
{
  t_hcc_buf_dsc  * p_buf_dsc;
  t_hcc_lock_dsc * p_lock_dsc;
  uint16_t         lock_dsc_pos;
  uint8_t          pos;

  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( ( (uint8_t *)ptr >= ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->alloc_page_count ) << ( p_buf_dsc->page_sh ) ) ) )
        && ( (uint8_t *)ptr < ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->page_count ) << ( p_buf_dsc->page_sh ) ) ) ) )
    {
      if ( _hcc_lock_access( p_buf_dsc ) == HCC_MEM_SUCCESS )
      {
        lock_dsc_pos = PAGE_NUM( ptr ) - ( p_buf_dsc->alloc_page_count );
        pos = p_buf_dsc->page_to_lock_dsc_pos[lock_dsc_pos];
        if ( pos != PAGE_TO_LOCK_DSC_POS_INVALID )
        {
          p_lock_dsc = &( p_buf_dsc->lock_dsc[pos] );

          if ( size )
          {
            psp_memcpy( p_lock_dsc->optr, ptr, size );
          }

          _hcc_clear_lock_dsc( p_buf_dsc, p_lock_dsc );
        }

        _hcc_unlock_access( p_buf_dsc );
      }
    }
  }
} /* hcc_mem_unlock */



/*
** hcc_mem_unlock_int
**
** Release the memory (if used), this function can be called from interrupt context.
**
** Input: ptr - buffer pointer
**        size - size
*/
void hcc_mem_unlock_int ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t size )
{
  t_hcc_buf_dsc  * p_buf_dsc;
  t_hcc_lock_dsc * p_lock_dsc;
  uint16_t         lock_dsc_pos;
  uint8_t          pos;

  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( ( (uint8_t *)ptr >= ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->alloc_page_count ) << ( p_buf_dsc->page_sh ) ) ) )
        && ( (uint8_t *)ptr < ( ( p_buf_dsc->buf ) + ( ( p_buf_dsc->page_count ) << ( p_buf_dsc->page_sh ) ) ) ) )
    {
      lock_dsc_pos = PAGE_NUM( ptr ) - ( p_buf_dsc->alloc_page_count );
      pos = p_buf_dsc->page_to_lock_dsc_pos[lock_dsc_pos];
      if ( pos != PAGE_TO_LOCK_DSC_POS_INVALID )
      {
        p_lock_dsc = &( p_buf_dsc->lock_dsc[pos] );

        if ( size )
        {
          psp_memcpy( p_lock_dsc->optr, ptr, size );
        }

        if ( p_buf_dsc->allow_int )                     /* if interrupt is allowed to free pages */
        {
          p_buf_dsc->allow_int = 0;                     /* disable interrupt access - for possible nested interrupts */
          _hcc_clear_lock_dsc( p_buf_dsc, p_lock_dsc ); /* clear pages and lock_dsc entry */
          p_buf_dsc->allow_int = 1;                     /* allow interrupt access */
        }
        else                              /* interrupt not allowed to access common variables */
        {
          p_lock_dsc->release = 1;        /* set release flag for lock_dsc entry */
          ++p_buf_dsc->lock_release_req;  /* increase relese request counter */
        }
      }
    }
  }
} /* hcc_mem_unlock_int */



/*
** hcc_mem_alloc
**
** Allocate a piece of memory.
** Searching for free space priorities:
**   1) Exact match
**   2) Smalles exact multiple
**   3) largest non multiple area
**
** Input: mem_hdl - memory handle
**        size - size of the requested buffer
**        align - buffer needs to be aligned to
** Return: NULL - failed / otherwise pointer to the buffer
*/
void * hcc_mem_alloc ( t_hcc_mem_hdl mem_hdl, uint32_t size, uint32_t align )
{
  void          * rc = NULL;
  t_hcc_buf_dsc * p_buf_dsc;

  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( _hcc_lock_access( p_buf_dsc ) == HCC_MEM_SUCCESS )
    {
      uint16_t      sp, ep, np, m;
      uint16_t      csp, cnp, asp, aep, anp;
      uint16_t      fup, rp;
      unsigned int  idx;
      uint8_t       bit;
      int           _rc;

      sp = 0;
      ep = 0;
      np = 0;
      m = 0;
      rp = (uint16_t)( ( size + ( 1u << p_buf_dsc->page_sh ) - 1 ) >> p_buf_dsc->page_sh );
      for ( csp = 0u ; csp < p_buf_dsc->alloc_page_count ; csp++ )
      {
        idx = PAGE_IDX( csp );
        bit = PAGE_BIT( csp );
        if ( ( p_buf_dsc->u_page_map[idx] & bit ) == 0 )
        {
          if ( align )
          {
            uint8_t * csp_addr;
            csp_addr = PAGE_ADDR( csp );
            rc = (uint8_t *)( ( (uintptr_t)csp_addr + (uintptr_t)align - 1 ) & ~( (uintptr_t)align - 1 ) );
            asp = PAGE_NUM( rc );
            aep = PAGE_NUM( rc + size - 1 );
          }
          else
          {
            asp = csp;
            aep = (uint16_t)( asp + rp - 1 );
          }

          if ( aep >= ( p_buf_dsc->alloc_page_count ) )
          {
            np = 0;
            csp = p_buf_dsc->alloc_page_count;
          }
          else
          {
            anp = (uint16_t)( aep - asp + 1 );

            _rc = _hcc_check_free_pages( p_buf_dsc, asp, (uint16_t)( p_buf_dsc->alloc_page_count - 1 ), &fup );
            if ( _rc == 0 )
            {
              fup = p_buf_dsc->alloc_page_count;
            }

            cnp = (uint16_t)( fup - asp );
            if ( cnp >= anp )                     /* enough space for allocation */
            {
              if ( ( csp == asp ) && ( cnp == anp ) )       /* exact match found */
              {
                sp = asp;
                ep = aep;
                np = anp;
                break;                        /* no need to search for another slot */
              }
              else
              {
                if ( ( csp == asp ) && ( ( cnp % anp ) == 0 ) ) /* exact multiple of required pages found */
                {
                  if ( ( m == 0 ) || ( m && ( cnp < np ) ) ) /* use this one if multiple was not found earlier or */
                  {                                          /* the area found now is smaller than the earlier one */
                    m = 1;
                    sp = asp;
                    ep = aep;
                    np = cnp;
                  }
                }
                else
                {
                  if ( ( m == 0 ) && ( np < cnp ) ) /* use this area if exact multiple not found yet and */
                  {                                 /* the area is larger than before */
                    sp = asp;
                    ep = aep;
                    np = cnp;
                  }
                }
              }
            }

            csp = fup;
          }
        }
      }

      if ( np )
      {
        _hcc_mark_pages( p_buf_dsc, sp, ep, 1 );                       /* mark pages as used */
        p_buf_dsc->ae_page_map[PAGE_IDX( ep )] |= PAGE_BIT( ep );      /* set end alloc position in page map */
        if ( rc == NULL )
        {
          rc = PAGE_ADDR( sp );                                 /* set start address if not set before due to alignment */
        }
      }
      else
      {
        rc = NULL;
      }

      _hcc_unlock_access( p_buf_dsc );
    }
  }

  return rc;
} /* hcc_mem_alloc */


/*
** hcc_mem_free
**
** Free memory
**
** Input: mem_hdl - memory handle
**        ptr - pointer to the buffer
*/
void hcc_mem_free ( t_hcc_mem_hdl mem_hdl, void * ptr )
{
  t_hcc_buf_dsc * p_buf_dsc;

  p_buf_dsc = _hcc_get_buf_dsc( mem_hdl );
  if ( p_buf_dsc )
  {
    if ( _hcc_lock_access( p_buf_dsc ) == HCC_MEM_SUCCESS )
    {
      uint16_t      sp, ep;
      unsigned int  idx;
      uint8_t       bit;

      sp = ep = (uint16_t)( ( (uintptr_t)ptr - (uintptr_t)p_buf_dsc->buf ) >> ( p_buf_dsc->page_sh ) );
      idx = PAGE_IDX( ep );                                     /* start page map index */
      bit = PAGE_BIT_POS( ep );
      while ( ( ( p_buf_dsc->ae_page_map[idx] & ( 1u << bit ) ) == 0 ) && ( idx < HCC_MEM_PAGE_PER_BLOCK ) )
      {
        if ( ++bit == 32 )
        {
          ++idx;
          bit = 0;
        }

        ++ep;
      }

      if ( idx < HCC_MEM_PAGE_PER_BLOCK )
      {
        _hcc_mark_pages( p_buf_dsc, sp, ep, 0 );                    /* clear used flags */
        p_buf_dsc->ae_page_map[idx] &= ~PAGE_BIT( ep );             /* free start and end alloc position in page map */
      }

      _hcc_unlock_access( p_buf_dsc );
    }
  }
} /* hcc_mem_free */



/*
** hcc_mem_get_hdl
**
** Get memory handle based on the memory address
**
** Input: addr - buffer address
** Return: memory handle or NULL if not available
*/
t_hcc_mem_hdl hcc_mem_get_hdl ( void * addr )
{
  t_hcc_mem_hdl  i;

  for ( i = 0 ; i < HCC_MEM_COUNT && hcc_buf_dsc[i].buf != addr ; i++ )
  {
  }

  if ( i < HCC_MEM_COUNT )
  {
    return i;
  }

  return HCC_MEM_INVALID;
}



/*
** hcc_mem_add
**
** Add a memory region to alloc/lock from.
**
** Input: addr - address of the area
**        size - size of the buffer
**        allow_loc - lock/unlock allowed
** Return: memory handle or NULL if failed
*/
t_hcc_mem_hdl hcc_mem_add ( void * addr, uint32_t size, uint8_t allow_lock )
{
  t_hcc_mem_hdl   i;
  t_hcc_mem_hdl   rc;
  t_hcc_buf_dsc * p_hcc_buf_dsc;
  uint32_t        tmp;
  uint32_t        page_size;
  uint16_t        page_count;
  uint16_t        block_count;
  uint16_t        pos;
  uint8_t         psh;
  uint8_t         ppbsh;

  rc = HCC_MEM_INVALID;

  for ( i = 0 ; i < HCC_MEM_COUNT && hcc_buf_dsc[i].buf && hcc_buf_dsc[i].buf != addr ; i++ )
  {
  }

  if ( i < HCC_MEM_COUNT )
  {
    if ( hcc_buf_dsc[i].buf == NULL )
    {
      p_hcc_buf_dsc = hcc_buf_dsc + i;
      tmp = HCC_MEM_PAGE_PER_BLOCK;
      for ( ppbsh = 0 ; ( tmp & 1 ) == 0 ; tmp >>= 1, ppbsh++ )
      {
        /* get shift for HCC_MEM_PAGE_PER_BLOCK */
      }

      page_size = ( size >> (uint8_t)( 5 + ppbsh ) );  /* calculate initial page size */
      if ( ( page_size << (uint8_t)( 5 + ppbsh ) ) < size )
      {
        page_size <<= 1u;
      }

      if ( page_size )
      {
        tmp = page_size;
        for ( psh = 31 ; ( tmp & ( 1ul << 31 ) ) == 0 ; tmp <<= 1, psh-- )
        {
          /* get shift for page_size */
        }

        if ( page_size & ( page_size - 1 ) )
        {
          ++psh;                                      /* if page_size is not power of 2 then increase shift - bigger page size */
        }

        page_count = (uint16_t)( size >> psh );       /* no. pages */
        page_count &= ~( ( 1u << ppbsh ) - 1 );       /* align no. pages to pages/block */
        block_count = (uint16_t)( page_count >> ppbsh );

        p_hcc_buf_dsc->buf = addr;
        p_hcc_buf_dsc->page_sh = psh;
        p_hcc_buf_dsc->ppb_sh = ppbsh;
        p_hcc_buf_dsc->page_count = page_count;
        p_hcc_buf_dsc->alloc_page_count = page_count;
        if ( allow_lock )
        {
          p_hcc_buf_dsc->alloc_page_count -= (uint16_t)( HCC_MEM_LOCK_BLOCKS << ppbsh );
        }

        psp_memset( p_hcc_buf_dsc->u_page_map, 0, sizeof( p_hcc_buf_dsc->u_page_map ) );
        if ( block_count != 32 )                      /* mark unused blocks/pages as used, so this area will be */
        {                                             /* excluded by alloc and lock */
          _hcc_mark_pages( p_hcc_buf_dsc, page_count, ( 32 * HCC_MEM_PAGE_PER_BLOCK ) - 1, 1 );
        }

        psp_memset( p_hcc_buf_dsc->ae_page_map, 0, sizeof( p_hcc_buf_dsc->ae_page_map ) );
        p_hcc_buf_dsc->allow_lock = allow_lock;
        p_hcc_buf_dsc->allow_int = 1;
        p_hcc_buf_dsc->lock_release_req = 0;
        p_hcc_buf_dsc->lock_release_done = 0;
        psp_memset( p_hcc_buf_dsc->lock_dsc, 0, sizeof( p_hcc_buf_dsc->lock_dsc ) );

        for ( pos = 0u ; pos < ( HCC_MEM_LOCK_BLOCKS * HCC_MEM_PAGE_PER_BLOCK ) ; pos++ )
        {
          p_hcc_buf_dsc->page_to_lock_dsc_pos[pos] = PAGE_TO_LOCK_DSC_POS_INVALID;
        }

        rc = (t_hcc_mem_hdl)( p_hcc_buf_dsc - hcc_buf_dsc );
      }
    }
    else
    {
      rc = i;
    }
  }

  return rc;
} /* hcc_mem_add */

#endif /* if HCC_MEM_COUNT */


/*
** Initialize buffer handling system
*/
int hcc_mem_init ( void )
{
#if HCC_MEM_COUNT
  int            ret_val;
  t_hcc_mem_hdl  mem_hdl;

  ret_val = HCC_MEM_SUCCESS;

  psp_memset( hcc_buf_dsc, 0, sizeof( hcc_buf_dsc ) );

  for ( mem_hdl = 0u
       ; ( mem_hdl < HCC_MEM_COUNT ) && ( ret_val == HCC_MEM_SUCCESS )
       ; mem_hdl++ )
  {
    if ( oal_mutex_create( &( hcc_buf_dsc[mem_hdl].mutex ) ) != OAL_SUCCESS )
    {
      while ( mem_hdl )
      {
        (void)oal_mutex_delete( &( hcc_buf_dsc[mem_hdl - 1u].mutex ) );
        --mem_hdl;
      }

      ret_val = HCC_MEM_ERROR;
    }
  }

 #if HCC_MEM_DEFAULT_BUF_SIZE
  if ( ret_val == HCC_MEM_SUCCESS )
  {
    pg_hcc_default_buf = NULL;
    ret_val = hcc_mem_buf_alloc( FALSE, HCC_MEM_DEFAULT_BUF_SIZE, HCC_MEM_BUF_ALIGN, &pg_hcc_default_buf );
  }

  if ( ret_val == HCC_MEM_SUCCESS )
  {
    if ( pg_hcc_default_buf )
    {
      mem_hdl = hcc_mem_add( pg_hcc_default_buf, HCC_MEM_DEFAULT_BUF_SIZE, HCC_MEM_ALLOW_DEFAULT_BUF_LOCK );
      if ( mem_hdl == HCC_MEM_INVALID )
      {
        ret_val = HCC_MEM_ERROR;
      }
    }
    else
    {
      ret_val = HCC_MEM_ERROR;
    }
  }

 #endif /* if HCC_MEM_DEFAULT_BUF_SIZE */

 #if HCC_MEM_ALLOW_DATA_CACHE
  if ( ret_val == HCC_MEM_SUCCESS )
  {
    pg_hcc_uncached_buf = NULL;
    ret_val = hcc_mem_buf_alloc( TRUE, HCC_MEM_UNCACHED_BUF_SIZE, HCC_MEM_BUF_ALIGN, &pg_hcc_uncached_buf );
  }

  if ( ret_val == HCC_MEM_SUCCESS )
  {
    if ( pg_hcc_uncached_buf )
    {
      mem_hdl = hcc_mem_add( pg_hcc_uncached_buf, HCC_MEM_UNCACHED_BUF_SIZE, HCC_MEM_ALLOW_UNCACHED_BUF_LOCK );
      if ( mem_hdl == HCC_MEM_INVALID )
      {
        ret_val = HCC_MEM_ERROR;
      }
    }
    else
    {
      ret_val = HCC_MEM_ERROR;
    }
  }

 #endif /* if HCC_MEM_ALLOW_DATA_CACHE */

  return ret_val;

#else /* if HCC_MEM_COUNT */

  return HCC_MEM_SUCCESS;

#endif  /* if HCC_MEM_COUNT */
} /* hcc_mem_init */


/*
** Start buffer handling system
** Empty function, present for compatibility reasons
*/
int hcc_mem_start ( void )
{
  return HCC_MEM_SUCCESS;
}


/*
** Stop buffer handling system
** Empty function, present for compatibility reasons
*/
int hcc_mem_stop ( void )
{
  return HCC_MEM_SUCCESS;
}


/*
** Destroy buffer handling system
*/
int hcc_mem_delete ( void )
{
#if HCC_MEM_COUNT
  int            ret_val;
  t_hcc_mem_hdl  mem_hdl;

  ret_val = HCC_MEM_SUCCESS;

  for ( mem_hdl = 0u
       ; ( mem_hdl < HCC_MEM_COUNT )
       ; mem_hdl++ )
  {
    if ( oal_mutex_delete( &( hcc_buf_dsc[mem_hdl].mutex ) ) != OAL_SUCCESS )
    {
      ret_val = HCC_MEM_ERROR;
    }
  }

 #if HCC_MEM_DEFAULT_BUF_SIZE
  (void)hcc_mem_buf_free( FALSE, pg_hcc_default_buf );
 #endif
 #if HCC_MEM_ALLOW_DATA_CACHE
  (void)hcc_mem_buf_free( TRUE, pg_hcc_uncached_buf );
 #endif

  return ret_val;

#else /* if HCC_MEM_COUNT */

  return HCC_MEM_SUCCESS;

#endif /* if HCC_MEM_COUNT */
} /* hcc_mem_delete */

