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
#include "fat.h"
#include "fat_m.h"
#include "fat_common.h"


/****************************************************************************
 *
 *   definitions for debug version
 *
 ***************************************************************************/

#include "../../psp/include/psp_endianness.h"
#include "../../psp/include/psp_rand.h"
#include "../../psp/include/psp_rtc.h"
#include "../../psp/include/psp_string.h"
#include "../../psp/include/psp_alloc.h"

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif

#include "../../version/ver_psp_alloc.h"
#if VER_PSP_ALLOC_MAJOR != 1
 #error Incompatible PSP_ALLOC version number!
#endif

#if HCC_UNICODE && F_SHIFT_JIS_SUPPORT
 #include "fat_shjis.h"
#endif


/****************************************************************************
 *
 * variables and definitions
 *
 ***************************************************************************/

#if F_FILE_CHANGED_EVENT && ( !FN_CAPI_USED )
extern F_FILE_CHANGED_EVENTFUNC  f_filechangedevent;
#endif


/* structure for holding configuration settings for each volume */
#if USE_MALLOC && ( FATCACHE_ENABLE || F_DIRCACHE )
extern F_CACHE_CONFIG  fat_cache_sectors[];
#endif


/* structure for sector and cluster definitions for FAT32 */
typedef struct
{
  unsigned long  max_sectors;
  unsigned char  sector_per_cluster;
} t_FAT32_CS;

/* Defines the number of sectors per cluster on a sector number basis */
static const t_FAT32_CS  FAT32_CS[] =
{
  { 0x00020000, 1 }     /* ->64MB */
  , { 0x00040000, 2 }   /* ->128MB */
  , { 0x00080000, 4 }   /* ->256MB */
  , { 0x01000000, 8 }   /* ->8GB */
  , { 0x02000000, 16 }  /* ->16GB */
  , { 0x0ffffff0, 32 }  /* -> ... */
};



#if !USE_MALLOC
 #include "fat_init.h"

static FN_FILESYSTEM  f_filesystem;
static uint8_t        filesystem_buffer[SZ_FILESYSTEM_BUFFER];
#endif /* #if !USE_MALLOC */

FN_FILESYSTEM * p_filesystem = NULL;

#if USE_MALLOC || ( FAT_MAXTASK != 1 ) || ( OAL_TASK_POLL_MODE == 0 )
F_MUTEX_TYPE  g_fatmutex;
#endif

#if USE_MALLOC
uint8_t * p_sector_buf = NULL;
#endif

F_FORMAT_PROGRESS_FUNC  f_format_progress;

#if F_FILE_CHANGED_EVENT && ( !FN_CAPI_USED )
F_FILE_CHANGED_EVENTFUNC  f_filechangedevent;
#endif

#if HCC_UNICODE
F_ASCII_TO_UNICODE_FUNC  f_ascii_to_unicode;
F_UNICODE_TO_ASCII_FUNC  f_unicode_to_ascii;
#endif

#if ( !FN_CAPI_USED )
 #if USE_MALLOC
F_MULTI * g_multi;                      /* for multi-task access */
 #else
F_MULTI   g_multi[FN_MAXTASK];          /* for multi-task access */
 #endif
#endif


/****************************************************************************
 *
 * function prototypes
 *
 ***************************************************************************/
#if NONSAFEFAT
static int _f_abortwrite ( F_VOLUME * vi, FN_FILEINT * f );
#endif

#if SAFEFAT
static int _f_checkwritecluster ( F_VOLUME * vi, FN_FILEINT * f );
#endif

#if ( F_MAXSEEKPOS && NONSAFEFAT )
static void _fn_updateseekpos ( FN_FILEINT * f, F_VOLUME * vi );
#endif


/****************************************************************************
 *
 * function definitions
 *
 ***************************************************************************/


#if USE_MALLOC


/****************************************************************************
 *
 * int fn_init ( void )
 *
 * fn_init() will allocate space for the global variables
 *
 * INPUTS
 *  n/a
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_init ( void )
{
  int  ret;

  ret = F_ERR_INITFUNC;

  /* we're going to allocate an F_MULTI structure for each task in f_enterFS() */
  g_multi = NULL;

  f_format_progress = NULL;

 #if F_FILE_CHANGED_EVENT
  f_filechangedevent = NULL;
 #endif

 #if HCC_UNICODE
  #if F_SHIFT_JIS_SUPPORT
  f_ascii_to_unicode = shjis_to_unicode;
  f_unicode_to_ascii = unicode_to_shjis;
  #else
  f_ascii_to_unicode = NULL;
  f_unicode_to_ascii = NULL;
  #endif
 #endif

  if ( p_filesystem == NULL )
  {
    ret = F_NO_ERROR;
    if ( F_MUTEX_CREATE( &g_fatmutex ) )
    {
      ret = F_ERR_INITFUNC;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    p_filesystem = (FN_FILESYSTEM *)psp_malloc( sizeof( FN_FILESYSTEM ) );
    if ( p_filesystem == NULL )
    {
      (void)F_MUTEX_DELETE( &g_fatmutex );
      ret = F_ERR_ALLOCATION;
    }
  } /* if ( ret == F_NO_ERROR ) */

  if ( ret == F_NO_ERROR )
  {
    /* reset filesystem and volumes and files */
    (void)psp_memset( p_filesystem, 0, sizeof( FN_FILESYSTEM ) );

    if ( F_MUTEX_CREATE( &p_filesystem->g_resfile_mutex ) )
    {
      (void)psp_free( p_filesystem );
      (void)F_MUTEX_DELETE( &g_fatmutex );
      p_filesystem = NULL;
      ret = F_ERR_INITFUNC;
    }
  } /* if ( ret == F_NO_ERROR ) */

  if ( ret == F_NO_ERROR )
  {
    p_filesystem->p_file_table = (FN_FILE_TABLE *)psp_malloc( N_FILES_INIT * sizeof( FN_FILE_TABLE ) );
    if ( p_filesystem->p_file_table != NULL )
    {
      psp_memset( p_filesystem->p_file_table, 0, N_FILES_INIT * sizeof( FN_FILE_TABLE ) );
    }
    else
    {
      (void)F_MUTEX_DELETE( &p_filesystem->g_resfile_mutex );
      (void)psp_free( p_filesystem );
      (void)F_MUTEX_DELETE( &g_fatmutex );
      p_filesystem = NULL;
      ret = F_ERR_INITFUNC;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( F_MUTEX_CREATE( &p_filesystem->g_vol_mutex ) )
    {
      (void)psp_free( p_filesystem->p_file_table );
      (void)F_MUTEX_DELETE( &p_filesystem->g_resfile_mutex );
      (void)psp_free( p_filesystem );
      (void)F_MUTEX_DELETE( &g_fatmutex );
      p_filesystem = NULL;
      ret = F_ERR_INITFUNC;
    }
  } /* if ( ret == F_NO_ERROR ) */

  if ( ret == F_NO_ERROR )
  {
    p_filesystem->max_volumes = 0;
    p_filesystem->max_files = N_FILES_INIT;
    p_filesystem->p_volumes = NULL;
  } /* if ( ret == F_NO_ERROR ) */

 #if ( !USE_TASK_SEPARATED_CWD )
  if ( ret == F_NO_ERROR )
  {
  #if ( !FN_CAPI_USED )
    p_filesystem->f_curdrive = FN_CURRDRIVE;
  #else
    p_filesystem->f_curdrive = 0;
  #endif
  } /* if( ret == F_NO_ERROR ) */

 #endif /* elif USE_TASK_SEPARATED_CWD */

  return ret;
} /* fn_init */


#else /* #if USE_MALLOC */


/****************************************************************************
 *
 * fn_init
 *
 * initialize fat file system, this function must be called at startup
 *
 * INPUTS
 *  Nothing - this function will be used if USE_MALLOC == 0
 *  Global variables will be allocated during compile time.
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_init ( void )
{
  int        ret;
  uint8_t  * p_buf;
  uint32_t   i;
  F_VOLUME * p_vi;

  ret = F_NO_ERROR;
  f_format_progress = NULL;

 #if F_FILE_CHANGED_EVENT
  f_filechangedevent = NULL;
 #endif

 #if HCC_UNICODE
  #if F_SHIFT_JIS_SUPPORT
  f_ascii_to_unicode = shjis_to_unicode;
  f_unicode_to_ascii = unicode_to_shjis;
  #else
  f_ascii_to_unicode = NULL;
  f_unicode_to_ascii = NULL;
  #endif
 #endif

  p_filesystem = &f_filesystem;
  (void)psp_memset( p_filesystem, 0, sizeof( FN_FILESYSTEM ) );   /* reset filesystem */

 #if ( !FN_CAPI_USED )
  (void)psp_memset( g_multi, 0, sizeof( g_multi ) );
 #endif

  if ( F_MUTEX_CREATE( &g_fatmutex ) )
  {
    ret = F_ERR_ALLOCATION;
  }

  if ( F_MUTEX_CREATE( &p_filesystem->g_resfile_mutex ) )
  {
    (void)F_MUTEX_DELETE( &g_fatmutex );
    ret = F_ERR_INITFUNC;
  }

 #if ( !USE_TASK_SEPARATED_CWD )
  if ( ret == F_NO_ERROR )
  {
  #if ( !FN_CAPI_USED )
    p_filesystem->f_curdrive = FN_CURRDRIVE;
  #else
    p_filesystem->f_curdrive = 0;
  #endif
  }

 #endif

  p_buf = filesystem_buffer;
  p_vi = &f_filesystem.volumes[0];

 #if FAT_MAXVOLUME >= 1
  p_vi->sz_max_sector = F_SZ_MAX_SECTOR1;
  #if FATCACHE_ENABLE
  p_vi->n_fatcache_blocks = F_N_FATCACHE_BLOCKS1;
  p_vi->n_fatcache_readahead = F_N_FATCACHE_READAHEAD1;
  p_vi->sz_fatcache = F_N_FATCACHE_BLOCKS1 * F_N_FATCACHE_READAHEAD1;
  #endif
  #if F_DIRCACHE
  p_vi->n_dircache_sectors = F_N_DIRCACHE_SECTORS1;
  #endif
  #if SAFEFAT && F_CLUSTERBUFFER
  p_vi->safe.n_dbuffer_secs = F_N_CLUSTERBUFFER1;
  p_vi->safe.sz_dbuffer = F_N_CLUSTERBUFFER1 * F_SZ_MAX_SECTOR1;
  #endif
 #endif /* #if FAT_MAXVOLUME >= 1 */

 #if FAT_MAXVOLUME >= 2
  p_vi = &p_vi[1];
  p_vi->sz_max_sector = F_SZ_MAX_SECTOR2;
  #if FATCACHE_ENABLE
  p_vi->n_fatcache_blocks = F_N_FATCACHE_BLOCKS2;
  p_vi->n_fatcache_readahead = F_N_FATCACHE_READAHEAD2;
  p_vi->sz_fatcache = F_N_FATCACHE_BLOCKS2 * F_N_FATCACHE_READAHEAD2;
  #endif
  #if F_DIRCACHE
  p_vi->n_dircache_sectors = F_N_DIRCACHE_SECTORS2;
  #endif
  #if SAFEFAT && F_CLUSTERBUFFER
  p_vi->safe.n_dbuffer_secs = F_N_CLUSTERBUFFER2;
  p_vi->safe.sz_dbuffer = F_N_CLUSTERBUFFER2 * F_SZ_MAX_SECTOR2;
  #endif
 #endif /* #if FAT_MAXVOLUME >= 2 */

 #if FAT_MAXVOLUME >= 3
  p_vi = &p_vi[1];
  p_vi->sz_max_sector = F_SZ_MAX_SECTOR3;
  #if FATCACHE_ENABLE
  p_vi->n_fatcache_blocks = F_N_FATCACHE_BLOCKS3;
  p_vi->n_fatcache_readahead = F_N_FATCACHE_READAHEAD3;
  p_vi->sz_fatcache = F_N_FATCACHE_BLOCKS3 * F_N_FATCACHE_READAHEAD3;
  #endif
  #if F_DIRCACHE
  p_vi->n_dircache_sectors = F_N_DIRCACHE_SECTORS3;
  #endif
  #if SAFEFAT && F_CLUSTERBUFFER
  p_vi->safe.n_dbuffer_secs = F_N_CLUSTERBUFFER3;
  p_vi->safe.sz_dbuffer = F_N_CLUSTERBUFFER3 * F_SZ_MAX_SECTOR3;
  #endif
 #endif /* #if FAT_MAXVOLUME >= 3 */

 #if FAT_MAXVOLUME >= 4
  p_vi = &p_vi[1];
  p_vi->sz_max_sector = F_SZ_MAX_SECTOR4;
  #if FATCACHE_ENABLE
  p_vi->n_fatcache_blocks = F_N_FATCACHE_BLOCKS4;
  p_vi->n_fatcache_readahead = F_N_FATCACHE_READAHEAD4;
  p_vi->sz_fatcache = F_N_FATCACHE_BLOCKS4 * F_N_FATCACHE_READAHEAD4;
  #endif
  #if F_DIRCACHE
  p_vi->n_dircache_sectors = F_N_DIRCACHE_SECTORS4;
  #endif
  #if SAFEFAT && F_CLUSTERBUFFER
  p_vi->safe.n_dbuffer_secs = F_N_CLUSTERBUFFER4;
  p_vi->safe.sz_dbuffer = F_N_CLUSTERBUFFER4 * F_SZ_MAX_SECTOR4;
  #endif
 #endif /* #if FAT_MAXVOLUME >= 4 */

  p_vi = &f_filesystem.volumes[0];
  for ( i = 0u ; i < FAT_MAXVOLUME ; i++ )
  {
 #if FATCACHE_ENABLE
    p_vi->fatcache.data = (unsigned char *)p_buf;
    p_buf = &p_buf[p_vi->sz_fatcache * p_vi->sz_max_sector];

    p_vi->fatcache.dsc = (t_CacheDsc *)p_buf;
    p_buf = &p_buf[sizeof( t_CacheDsc ) * p_vi->sz_fatcache * ( p_vi->sz_max_sector / F_DEF_SECTOR_SIZE )];
 #else
    p_vi->fat = (unsigned char *)p_buf;
    p_buf = &p_buf[p_vi->sz_max_sector];
 #endif /* #elif FATCACHE_ENABLE */

 #if F_DIRCACHE
    p_vi->dircache = (unsigned char *)p_buf;
    p_buf = &p_buf[p_vi->n_dircache_sectors * p_vi->sz_max_sector];
 #endif

 #if SAFEFAT
    p_vi->safe.p_dbuffer = p_buf;
  #if F_CLUSTERBUFFER
    p_buf = &p_buf[p_vi->safe.sz_dbuffer];
  #else
    p_buf = &p_buf[p_vi->sz_max_sector];
  #endif

    p_vi->safe.p_cmdbuffer = p_buf;
    p_buf = &p_buf[p_vi->sz_max_sector];

    p_vi->safe.p_direntry = p_buf;
    p_buf = &p_buf[p_vi->sz_max_sector];
 #endif

    p_vi->direntry = (unsigned char *)p_buf;
    p_buf = &p_buf[p_vi->sz_max_sector];

    p_vi->sectorbuffer = (unsigned char *)p_buf;
    p_buf = &p_buf[p_vi->sz_max_sector];

    p_vi = &p_vi[1];
  } /* for i in 0 .. FAT_MAXVOLUME */

  /* sanity check - may fail only if T_CACHE_DSC_SIZE is less than sizeof( t_CacheDsc ) */
  if ( (uintptr_t)( p_buf - filesystem_buffer ) > sizeof( filesystem_buffer ) )
  {
    ret = F_ERR_ALLOCATION;
  }

  return ret;
} /* fn_init */

#endif /* #elif USE_MALLOC */


/****************************************************************************
 *
 * fn_start
 *
 * Does nothing, implemented only for compatibility
 *
 * RETURNS
 *
 * F_NO_ERROR
 *
 ***************************************************************************/
int fn_start ( void )
{
  return F_NO_ERROR;
}


/****************************************************************************
 *
 * fn_stop
 *
 * Does nothing, implemented only for compatibility
 *
 * RETURNS
 *
 * F_NO_ERROR
 *
 ***************************************************************************/
int fn_stop ( void )
{
  return F_NO_ERROR;
}


#if USE_MALLOC


/****************************************************************************
 *
 * fsn_delete
 *
 * Frees up allocated heap. Volumes must have been already deleted when fsn_delete
 * is called.
 *
 * RETURNS
 *
 * F_NO_ERROR on success
 * or F_ERR_BUSY when any of the volumes wasn't deleted yet
 *
 ***************************************************************************/
int fsn_delete ( void )
{
  int       ret;
  F_MULTI * p_multi_free;
  F_MULTI * p_multi_free_next;

 #if USE_TASK_SEPARATED_CWD
  F_MULTI_VOLS * p_vols_free;
  F_MULTI_VOLS * p_vols_free_next;
 #endif

  ret = F_NO_ERROR;
  (void)F_MUTEX_GET( &g_fatmutex );
  if ( p_filesystem != NULL )
  {
    /* 1st we check if all the volumes are unmounted */
    if ( p_filesystem->p_volumes != NULL )
    {
      ret = F_ERR_BUSY;
      (void)F_MUTEX_PUT( &g_fatmutex );
    }
    else
    {
      p_multi_free = g_multi;
      while ( p_multi_free != NULL )
      {
 #if USE_TASK_SEPARATED_CWD
        p_vols_free = p_multi_free->f_vols;
        while ( p_vols_free != NULL )
        {
          p_vols_free_next = p_vols_free->p_next;
          psp_free( p_vols_free );
          p_vols_free = p_vols_free_next;
        }

 #endif /* USE_TASK_SEPARATED_CWD */
        p_multi_free_next = p_multi_free->p_next;
        psp_free( p_multi_free );
        p_multi_free = p_multi_free_next;
      }

      g_multi = NULL;

      if ( p_filesystem->p_partition_buffer != NULL )
      {
        psp_free( p_filesystem->p_partition_buffer );
      }

      if ( p_filesystem->res_files != NULL )
      {
        psp_free( p_filesystem->res_files );
      }

      (void)F_MUTEX_DELETE( &p_filesystem->g_resfile_mutex );
      (void)F_MUTEX_DELETE( &p_filesystem->g_vol_mutex );

      psp_free( p_filesystem->p_file_table );
      psp_free( p_filesystem );
      p_filesystem = NULL;

      (void)F_MUTEX_PUT( &g_fatmutex );
      (void)F_MUTEX_DELETE( &g_fatmutex );
    } /* if( ret == F_NO_ERROR ) */
  }   /* if( p_filesystem != NULL ) */


  /* in case p_filesystem was NULL we don't need to give back g_fatmutex,
   * because it has already been deleted by the other fsn_delete() instance
   * running parallelly */

  return ret;
} /* fsn_delete */


#else /* USE_MALLOC */


/****************************************************************************
 *
 * fsn_delete
 *
 * Frees up allocated resources. Volumes must have been already deleted when
 * fsn_delete is called.
 *
 * RETURNS
 *
 * F_NO_ERROR on success
 * or F_ERR_BUSY when any of the volumes wasn't deleted yet
 *
 ***************************************************************************/
int fsn_delete ( void )
{
  int       ret;
  uint32_t  i;

  ret = F_NO_ERROR;
  (void)F_MUTEX_GET( &g_fatmutex );

  for ( i = 0u ; i < FN_MAXVOLUME ; i++ )
  {
    if ( p_filesystem->volumes[i].state != F_STATE_NONE )
    {
      ret = F_ERR_BUSY;
      (void)F_MUTEX_PUT( &g_fatmutex );
      break;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    (void)F_MUTEX_DELETE( &p_filesystem->g_resfile_mutex );
    (void)F_MUTEX_PUT( &g_fatmutex );
    (void)F_MUTEX_DELETE( &g_fatmutex );
  }

  return ret;
} /* fsn_delete */

#endif /* #else USE_MALLOC */


/****************************************************************************
 *
 * _f_get16bitl
 *
 * get a word 16bit number from a memory (FAT uses LITTLE ENDIAN mode always)
 *
 * INPUTS
 *
 * ptr - pointer where data is
 *
 * RETURNS
 *
 * word number
 *
 ***************************************************************************/
unsigned short _f_get16bitl ( void * ptr )
{
  return PSP_RD_LE16( (uint8_t *)ptr );
}


/****************************************************************************
 *
 * _f_set16bitl
 *
 * set a word 16bit number into a memory (FAT uses LITTLE ENDIAN mode always)
 *
 * INPUTS
 *
 * ptr - where to store data
 * num - 16 bit number to store
 *
 ***************************************************************************/
void _f_set16bitl ( void * ptr, unsigned short num )
{
  PSP_WR_LE16( (uint8_t *)ptr, num );
}


/****************************************************************************
 *
 * _f_get32bitl
 *
 * get a long 32bit number from a memory (FAT uses LITTLE ENDIAN mode always)
 *
 * INPUTS
 *
 * ptr - pointer where data is
 *
 * RETURNS
 *
 * long number
 *
 ***************************************************************************/
unsigned long _f_get32bitl ( void * ptr )
{
  return PSP_RD_LE32( (uint8_t *)ptr );
}


/****************************************************************************
 *
 * _f_set32bitl
 *
 * set a long 32bit number into a memory (FAT uses LITTLE ENDIAN mode always)
 *
 * INPUTS
 *
 * ptr - where to store data
 * num - 32 bit number to store
 *
 ***************************************************************************/
void _f_set32bitl ( void * ptr, unsigned long num )
{
  PSP_WR_LE32( (uint8_t *)ptr, num );
}


/****************************************************************************
 *
 * _get8bit
 *
 * get characters from memory
 *
 * INPUTS
 *
 * array - where to store read data
 * num - number of characters
 * ptr - where to read from
 *
 * RETURNS
 *
 * read pointer new position
 *
 ***************************************************************************/
static unsigned char * _get8bit ( unsigned char * array, long num, unsigned char * ptr )
{
  if ( !array )
  {
    return ptr + num;
  }

  while ( num-- )
  {
    *array++ = *ptr++;
  }

  return ptr;
}


/****************************************************************************
 *
 * _get16bitl
 *
 * get a 16bit number from memory
 *
 * INPUTS
 *
 * num - pointer where to store 16 bit read number
 * ptr - where to get the value from
 *
 * RETURNS
 *
 * read pointer new position
 *
 ***************************************************************************/
static unsigned char * _get16bitl ( unsigned short * num, unsigned char * ptr )
{
  *num = _f_get16bitl( ptr );

  /* because on Intel sizeof(unsigned short)==2 (DSP checked) */
  return ptr + 2;
}


/****************************************************************************
 *
 * _get32bitl
 *
 * get a 32bit number from memory with little endian
 *
 * INPUTS
 *
 * num - pointer where to store 32 bit read number
 * ptr - where to get the value from
 *
 * RETURNS
 *
 * read pointer new position
 *
 ***************************************************************************/
static unsigned char * _get32bitl ( unsigned long * num, unsigned char * ptr )
{
  *num = _f_get32bitl( ptr );

  /* because on Intel sizeof(unsigned long)==4 (DSP checked) */
  return ptr + 4;
}


/****************************************************************************
 *
 * _set8bitzero
 *
 * fills with zero charater to memory
 *
 * INPUTS
 *
 * num - number of characters
 * ptr - where to store data
 *
 * RETURNS
 *
 * last write position
 *
 ***************************************************************************/
static unsigned char * _set8bitzero ( long num, unsigned char * ptr )
{
  while ( num-- )
  {
    *ptr++ = 0;
  }

  return ptr;
}


/****************************************************************************
 *
 * _set8bit
 *
 * copy a charater string to memory
 *
 * INPUTS
 *
 * array - original code what to copy
 * num - number of characters
 * ptr - where to store data
 *
 * RETURNS
 *
 * last write position
 *
 ***************************************************************************/
static unsigned char * _set8bit ( const unsigned char * array, long num, unsigned char * ptr )
{
  if ( !array )
  {
    return _set8bitzero( num, ptr );
  }

  while ( num-- )
  {
    *ptr++ = *array++;
  }

  return ptr;
}


/****************************************************************************
 *
 * _set16bitl
 *
 * store a 16bit word into memory with little endian
 *
 * INPUTS
 *
 * num - 16bit number to store
 * ptr - where to store data
 *
 * RETURNS
 *
 * last write position
 *
 ***************************************************************************/
static unsigned char * _set16bitl ( unsigned short num, unsigned char * ptr )
{
  _f_set16bitl( ptr, num );

  /* because on Intel sizeof(unsigned short)==2 (DSP checked) */
  return ptr + 2;
}


/****************************************************************************
 *
 * _set32bitl
 *
 * store a 32bit long number into memory
 *
 * INPUTS
 *
 * num - 32bit number to store
 * ptr - where to store data
 *
 * RETURNS
 *
 * last write position
 *
 ***************************************************************************/
static unsigned char * _set32bitl ( unsigned long num, unsigned char * ptr )
{
  _f_set32bitl( ptr, num );

  /* because on Intel sizeof(unsigned long)==4 (DSP checked) */
  return ptr + 4;
}


/****************************************************************************
 *
 * _f_setcardremoved
 *
 * sets all volume which is used a driver into F_STATE_NEED_MOUNT state
 *
 * INPUTS
 *
 * driver - driver which is used by driver
 *
 ***************************************************************************/
static void _f_setcardremoved ( F_DRIVER * driver )
{
#if USE_MALLOC

  F_VOLUME * p_vi;

  (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );
  p_vi = p_filesystem->p_volumes;
  while ( p_vi != NULL )
  {
    if ( p_vi->driver == driver )
    {
      p_vi->state = F_STATE_NEEDMOUNT;      /* card has been removed; */
    }

    p_vi = p_vi->p_next;
  }

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

#else /* #if USE_MALLOC */

  int  vcou;

  /* set mount state to all partition */
  for ( vcou = 0 ; vcou < FN_MAXVOLUME ; vcou++ )
  {
    F_VOLUME * vi = &p_filesystem->volumes[vcou];

    if ( vi->state )
    {
      if ( vi->driver == driver )
      {
        vi->state = F_STATE_NEEDMOUNT;       /* card has been removed; */
      }
    }
  }

#endif /* #else USE_MALLOC */
} /* _f_setcardremoved */


/****************************************************************************
 *
 * _f_checkstatus
 *
 * checking a volume driver status, if media is removed or has been changed
 *
 * INPUTS
 *
 * vi - volume pointer
 * pstatus - pointer to a status variable to retreive current status
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_checkstatus ( F_VOLUME * vi, long * pstatus )
{
  /* reset status */
  if ( pstatus )
  {
    *pstatus = 0;
  }

  /* check if driver is existed */
  if ( vi->driver )
  {
    /* check wether getstatus function is exist */
    if ( vi->driver->getstatus )
    {
      long  status = vi->driver->getstatus( vi->driver );

      /* store it */
      if ( pstatus )
      {
        *pstatus = status;
      }

      /* check write protect flasg */
      if ( status & F_ST_WRPROTECT )
      {
        if ( vi->state == F_STATE_WORKING )
        {
          /* set write protect mode */
          vi->state = F_STATE_WORKING_WP;
        }
      }

      /* checking if missing or removed (changed) */
      if ( status & ( F_ST_MISSING | F_ST_CHANGED ) )
      {
        _f_setcardremoved( vi->driver );
        if ( status & F_ST_MISSING )
        {
          return F_ERR_CARDREMOVED;
        }
        else
        {
          return F_ERR_CARDCHANGED;
        }
      }
    }
  }

  return F_NO_ERROR;
} /* _f_checkstatus */


/****************************************************************************
 *
 * _f_ioctl
 *
 * pass i/o controll function to driver
 *
 * INPUTS
 *
 * vi - volume info
 * msg - message to send
 * iparam - structure input parameter for the message
 * oparam - structure output parameter for the message
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_ioctl ( F_VOLUME * vi, unsigned long msg, void * iparam, void * oparam )
{
  F_DRIVER * driver = vi->driver;

  if ( driver )
  {
    if ( driver->ioctl )
    {
      if ( !driver->ioctl( driver, msg, iparam, oparam ) )
      {
        return F_NO_ERROR;
      }
    }
  }

  return F_ERR_NOTAVAILABLE;
}


/****************************************************************************
 *
 * _f_ioctl_endofdelete
 *
 * it calls driver's io ctrl function to signal end of delete function
 *
 * INPUTS
 *
 * vi - volume info
 *
 * RETURNS
 *
 * 0 if successful, or driver doesn't support IOCTL calls
 * error code otherwise
 *
 ***************************************************************************/
int _f_ioctl_endofdelete ( F_VOLUME * vi )
{
  F_DRIVER * driver;
  int        ret;

  ret = F_ERR_NOTAVAILABLE;
  driver = vi->driver;
  if ( driver )
  {
    ret = F_NO_ERROR;
    if ( driver->ioctl )
    {
      if ( driver->ioctl( driver, F_IOCTL_MSG_ENDOFDELETE, 0, 0 ) != 0 )
      {
        ret = F_ERR_ONDRIVE;
      }
    }
  }

  return ret;
} /* _f_ioctl_endofdelete */


/****************************************************************************
 *
 * _f_ioctl_multiplesectorerase
 *
 * execute an ioctl function which erases multiple sectors with buffer content
 *
 * INPUTS
 *
 * vi - volume info
 * sector - start sector
 * sectorcou - number of sectors
 * buffer - one sector buffer data for erasing
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_ioctl_multiplesectorerase ( F_VOLUME * vi, unsigned long sector, unsigned long sectorcou, void * buffer )
{
  ST_IOCTL_MULTIPLESECTORERASE  param;

  param.start_sector = sector;
  param.sector_num = sectorcou;
  param.one_sector_databuffer = buffer;

  return _f_ioctl( vi, F_IOCTL_MSG_MULTIPLESECTORERASE, &param, 0 );
}


/****************************************************************************
 *
 * _f_drvgetphy
 *
 * get physical information about a drive
 *
 * INPUTS
 *
 * driver - driver to get whom
 * phy - where to store information
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_drvgetphy ( F_DRIVER * driver, F_PHY * phy )
{
  int   ret;
  long  status;

  /* check driver 1st */
  if ( !driver )
  {
    return F_ERR_INITFUNC;
  }

  /* check if we have physical information function about media */
  if ( !driver->getphy )
  {
    return F_ERR_INITFUNC;
  }

  if ( driver->getstatus )
  {
    status = driver->getstatus( driver );


    /* checking if missing or removed (changed) - there may be other volumes
     * using this driver (different partitions) */
    if ( status & ( F_ST_MISSING | F_ST_CHANGED ) )
    {
      _f_setcardremoved( driver );
      if ( status == F_ST_MISSING )
      {
        return F_ERR_INVALIDMEDIA;
      }
    }
  }

  /* reset phy structure */
  (void)psp_memset( phy, 0, sizeof( F_PHY ) );

  /* call driver getphy function */
  ret = driver->getphy( driver, phy );
  if ( ret )
  {
    return F_ERR_INVALIDMEDIA;
  }

  /* check media descriptor it also supports multiple partition on removable media */
  if ( !phy->media_descriptor )
  {
    phy->media_descriptor = F_MEDIADESC_REMOVABLE;
  }

  if ( !phy->bytes_per_sector )
  {
    phy->bytes_per_sector = F_DEF_SECTOR_SIZE;
  }

  /* simple return with no error */
  return F_NO_ERROR;
} /* _f_drvgetphy */


/****************************************************************************
 *
 * _f_drvwritesector
 *
 * write a sector to a drive
 *
 * INPUTS
 *
 * driver - driver to get whom
 * data - where data is
 * sector - where to write it
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_drvwritesector ( F_DRIVER * driver, void * data, unsigned long sector )
{
  int  retry = RDWR_RETRY; /* set retry counter */
  int  ret = 0;

  if ( !driver )
  {
    return F_ERR_INITFUNC;
  }

  if ( !driver->writesector )
  {
    return F_ERR_INITFUNC;
  }

  while ( retry-- )
  {
    /* write sector */
    ret = driver->writesector( driver, data, sector );

    if ( !ret )
    {
      /* if success return with no error */
      return F_NO_ERROR;
    }

    /* -1 means media has been removed */
    if ( ret == -1 )
    {
      _f_setcardremoved( driver );

      return F_ERR_CARDREMOVED;
    }
  }

  /* any error */
  return F_ERR_ONDRIVE;
} /* _f_drvwritesector */


/****************************************************************************
 *
 * _f_drvreadsector
 *
 * read a sector from drive
 *
 * INPUTS
 *
 * driver - driver to get whom
 * data - where data is
 * sector - where to read it
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_drvreadsector ( F_DRIVER * driver, void * data, unsigned long sector )
{
  int  retry = RDWR_RETRY;

  while ( retry-- )
  {
    /* read sector */
    int  ret = driver->readsector( driver, data, sector );

    if ( !ret )
    {
      return F_NO_ERROR;
    }

    if ( ret == -1 )
    {
      _f_setcardremoved( driver );
      return F_ERR_CARDREMOVED;
    }
  }

  return F_ERR_ONDRIVE;     /* error after retrying finished */
} /* _f_drvreadsector */


/****************************************************************************
 *
 * _f_writesector
 *
 * write sector data on a volume, it calls low level driver function, it
 * writes a complete sector
 *
 * INPUTS
 *
 * vi - volume pointer
 * data - data pointer where the data is
 * sector - which physical sector
 * cnt - number of sectors to write (max. 256)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_writesector ( F_VOLUME * vi, void * data, unsigned long sector, int cnt )
{
  F_DRIVER * driver;
  int        ret;
  int        ret_st;

  /* check volumeinfo if it is exist */
  if ( !vi )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* get driver pointer */
  driver = vi->driver;

  /* check if driver exist */
  if ( !driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* check if driver function is available */
  if ( !driver->writesector )
  {
    return F_ERR_ACCESSDENIED;
  }

  if ( ( cnt == 1 ) || ( !driver->writemultiplesector ) )
  {
    int  i;

    /* check write protecting */
    if ( vi->state == F_STATE_WORKING_WP )
    {
      return F_ERR_WRITEPROTECT;
    }

    /* simple sector write */
    for ( i = 0 ; i < cnt ; i++, sector++ )
    {
      /* write data */
      ret = _f_drvwritesector( driver, (char *)data + i * ( vi->bootrecord.bytes_per_sector ), sector );

      if ( ret )
      {
        /* check its status why it fails */
        ret_st = _f_checkstatus( vi, 0 );
        if ( ret_st != F_NO_ERROR )
        {
          return ret_st;
        }

        if ( vi->state == F_STATE_WORKING_WP )
        {
          return F_ERR_WRITEPROTECT;
        }

        return ret;
      }
    }

    return F_NO_ERROR;
  }
  else
  {
    int  retry = RDWR_RETRY;

    /* Multiple sector write */
    while ( retry-- )
    {
      /* check write protecting */
      if ( vi->state == F_STATE_WORKING_WP )
      {
        return F_ERR_WRITEPROTECT;
      }

      /* write multiple sector */
      ret = driver->writemultiplesector( driver, data, sector, cnt );
      if ( !ret )
      {
        return F_NO_ERROR;
      }

      /* check its status why it fails */
      ret_st = _f_checkstatus( vi, 0 );
      if ( ret_st != F_NO_ERROR )
      {
        return ret_st;
      }

      if ( vi->state == F_STATE_WORKING_WP )
      {
        return F_ERR_WRITEPROTECT;
      }

      /* Check if card has been removed */
      if ( ret == -1 )
      {
        _f_setcardremoved( driver );
        return F_ERR_CARDREMOVED;
      }
    }
  }

  return F_ERR_ONDRIVE;
} /* _f_writesector */


/****************************************************************************
 *
 * _f_readsector
 *
 * read sector data from a volume, it calls low level driver function, it
 * reads a complete sector
 *
 * INPUTS
 *
 * vi - volume pointer
 * data - data pointer where store data
 * sector - which physical sector is read
 * cnt - number of sectors to read (max. 256)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_readsector ( F_VOLUME * vi, void * data, unsigned long sector, int cnt )
{
  F_DRIVER * driver;
  int        ret;
  int        ret_st;

  /* check volumeinfo if it is exist */
  if ( !vi )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* gets it driver */
  driver = vi->driver;

  /* check if driver exist */
  if ( !driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* Check if read driver function is exist */
  if ( !driver->readsector )
  {
    return F_ERR_ACCESSDENIED;
  }

  if ( ( cnt == 1 ) || ( !driver->readmultiplesector ) )
  {
    int  i;

    /* simple sector read */
    for ( i = 0 ; i < cnt ; i++, sector++ )
    {
      ret = _f_drvreadsector( driver, (char *)data + i * ( vi->bootrecord.bytes_per_sector ), sector );

      if ( ret )
      {
        /* check its status why it fails */
        ret_st = _f_checkstatus( vi, 0 );
        if ( ret_st != F_NO_ERROR )
        {
          return ret_st;
        }

        return ret;
      }
    }

    return F_NO_ERROR;
  }
  else
  {
    int  retry = RDWR_RETRY;

    /* multiple sector read */
    while ( retry-- )
    {
      /* multiple sector read */
      ret = driver->readmultiplesector( driver, data, sector, cnt );
      if ( !ret )
      {
        return F_NO_ERROR;
      }

      /* check its status why it fails */
      ret_st = _f_checkstatus( vi, 0 );
      if ( ret_st != F_NO_ERROR )
      {
        return ret_st;
      }

      /* Check if card has been removed */
      if ( ret == -1 )
      {
        _f_setcardremoved( driver );
        return F_ERR_CARDREMOVED;
      }
    }
  }

  return F_ERR_ONDRIVE;
} /* _f_readsector */


/****************************************************************************
 *
 * _f_getmaxcluster
 *
 * calculate the maximum cluster number from boot record
 *
 * INPUTS
 *
 * vi - volume info
 *
 * RETURNS
 *
 * maximum number of clusters
 *
 ***************************************************************************/
unsigned long _f_getmaxcluster ( const F_VOLUME * vi )
{
  unsigned long  maxcluster = vi->bootrecord.number_of_sectors_less32; /* get the number of sector <32MB */

  /* if its 0 then get the number of sectors from >32MB */
  if ( !maxcluster )
  {
    maxcluster = vi->bootrecord.number_of_sectors;
  }

  /* if we have sector number then convert data sectors to cluster number */
  if ( maxcluster )
  {
    maxcluster += vi->bootrecord.number_of_hidden_sectors;   /* translation to last sector position */
    maxcluster -= vi->data.sector;                           /* substract the 1st data sector position */
    maxcluster /= vi->bootrecord.sector_per_cluster;         /* divide by the sector per cluster */
  }

  return maxcluster;
} /* _f_getmaxcluster */


/****************************************************************************
 *
 * _getsectorfromcluster
 *
 * retreives sector number from cluster
 * It doesn't check if cluster number is valid
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - cluster number
 *
 * RETURNS
 *
 * sector number
 *
 ***************************************************************************/
static unsigned long _getsectorfromcluster ( const F_VOLUME * vi, unsigned long cluster )
{
  unsigned long  sector;

  sector = cluster;                             /* get the value */
  sector -= 2;                                  /* 1st 2 cluster is reserved */
  sector *= vi->bootrecord.sector_per_cluster;  /* multiple with sector per cluster */
  sector += vi->data.sector;                    /* translation to data sector start */

  return sector;                                /* returns with the sector number */
}


/****************************************************************************
 *
 * _f_buildsectors
 *
 * calculate relative sector position from boot record
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 ***************************************************************************/
static void _f_buildsectors ( F_VOLUME * vi )
{
  F_BOOTRECORD * bootrecord = &vi->bootrecord;
  uint32_t       entry_per_sector;

#if F_MAXSEEKPOS
  uint32_t  sz_sector;
#endif

  vi->mediatype = F_UNKNOWN_MEDIA;

  vi->firstfat.sector = bootrecord->reserved_sectors;
  vi->firstfat.sector += bootrecord->number_of_hidden_sectors; /* maybe partioned */

  if ( bootrecord->sector_per_FAT )
  {
    vi->firstfat.num = bootrecord->sector_per_FAT;

    /* calculating starting sector of root directory */
    vi->root.sector = vi->firstfat.sector;
    vi->root.sector += vi->firstfat.num * bootrecord->number_of_FATs;

    /* calculating number of sectors of root directory */
    entry_per_sector = (uint32_t)bootrecord->bytes_per_sector / sizeof( F_DIRENTRY );
    vi->root.num = ( (uint32_t)bootrecord->max_root_entry + entry_per_sector - 1u ) / entry_per_sector;

    /* calculating starting sector of data area */
    vi->data.sector = vi->root.sector + vi->root.num;
    vi->data.num = 0;   /* number of data sector is not used */
  }
  else
  {   /* FAT 32 */
    vi->firstfat.num = bootrecord->sector_per_FAT32;

    /* calculating starting sector of data area */
    vi->data.sector = vi->firstfat.sector;
    vi->data.sector += vi->firstfat.num * bootrecord->number_of_FATs;
    vi->data.num = 0;   /* number of data sector is not used */

    /* calculating starting sector of root directory */
    vi->root.sector = _getsectorfromcluster( vi, bootrecord->rootcluster );
    vi->root.num = bootrecord->sector_per_cluster;
  }

  /* support always smaller FAT */
  if ( _f_getmaxcluster( vi ) < F_FAT12_MAX_CLUSTER )
  {
    vi->mediatype = F_FAT12_MEDIA;
  }
  else if ( _f_getmaxcluster( vi ) < F_FAT16_MAX_CLUSTER )
  {
    vi->mediatype = F_FAT16_MEDIA;
  }
  else
  {
    vi->mediatype = F_FAT32_MEDIA;
  }

#if F_MAXSEEKPOS

  /* enable seekpos feature only of the sector size is power of 2 */
  vi->seekpos_enabled = 0u;
  sz_sector = (uint32_t)bootrecord->bytes_per_sector;
  if ( ( sz_sector & ( sz_sector - 1u ) ) == 0u )
  {
    vi->seekpos_enabled = 1u;
  }

#endif /* if F_MAXSEEKPOS */
} /* _f_buildsectors */


/****************************************************************************
 *
 * _f_getbootrecord
 *
 * searching and reading requested partition and get BootRecrord from it
 *
 * INPUTS
 *
 * vi - volume pointer
 * ptr - where to read it
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_getbootrecord ( F_VOLUME * vi, unsigned char * ptr )
{
  unsigned long  extpartsec = 0;
  unsigned long  extpartsecrel = 0;
  unsigned long  sectorstart;
  unsigned long  sectornum;
  int            partition = vi->partition;
  int            ret;
  int            found;

  /* set 1st sector position */
  vi->sectorstart = 0;

  /* check if driver exist */
  if ( !vi->driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* get its physical */
  ret = _f_drvgetphy( vi->driver, &vi->phy );
  if ( ret )
  {
    return ret;
  }

  if ( ( vi->phy.bytes_per_sector > vi->sz_max_sector ) || ( vi->phy.bytes_per_sector < F_MIN_SECTOR_SIZE ) )
  {
    return F_ERR_NOTSUPPSECTORSIZE;
  }

  /* set number of sector */
  vi->sectornum = vi->phy.number_of_sectors;
  if ( !vi->sectornum )
  {
    return F_ERR_INVALIDMEDIA;
  }

  /* read BootRecord or MasterBootRecord */
  ret = _f_readsector( vi, ptr, vi->sectorstart, 1 );
  if ( ret )
  {
    return ret;
  }

  /* 0x55aa must be at the end of sector */
  if ( ( ptr[0x1fe] != 0x55 ) || ( ptr[0x1ff] != 0xaa ) )
  {
    if ( !partition )
    {
      return F_ERR_NOTFORMATTED;   /* if we found it */
    }

    return F_ERR_INVALIDMEDIA;   /* can't find requested partition */
  }

  /* we suppose we found a MasterBootRecord, we need to look for partitions */
  partition++;

  for ( ; ; )
  {
    found = 0;

    if ( !extpartsec )
    {
      /* we're still in the MBR but we don't know yet if this is a valid partition table */
      int  iPartIndex;

      for ( iPartIndex = 0 ; iPartIndex < 0x40 ; iPartIndex += 0x10 )
      {
        unsigned char  bootable = ptr[iPartIndex + 0x1be];
        unsigned char  cSysInd = ptr[iPartIndex + 0x04 + 0x1be];

        sectorstart = _f_get32bitl( &ptr[iPartIndex + 0x08 + 0x1be] );
        sectornum = _f_get32bitl( &ptr[iPartIndex + 0x0C + 0x1be] );

        /* sanity check */
        if ( ( ( bootable != 0x80u ) && ( bootable != 0x00u ) ) || ( sectorstart >= vi->phy.number_of_sectors )
            || ( sectornum > vi->phy.number_of_sectors ) || ( ( sectorstart + sectornum ) > vi->phy.number_of_sectors ) )
        {
          /* invalid entry found -> this is not an MBR */
          /* check if a boot record found */
          if ( ( ( ptr[0] == 0xeb ) || ( ptr[0] == 0xe9 ) ) && !vi->partition )
          {
            return F_NO_ERROR;          /* we found a normal FAT volume boot record */
          }
          else
          {
            return F_ERR_INVALIDMEDIA;  /* neither MBR nor VBR found */
          }
        }

        if ( !cSysInd )
        {
          continue;
        }

        if ( ( cSysInd != F_SYSIND_EXTWIN ) && ( cSysInd != F_SYSIND_EXTDOS ) )
        {
          partition--;
          if ( !partition )
          {
            found = 1;

            /* start,sizein sector for partition */
            vi->sectorstart = _f_get32bitl( &ptr[iPartIndex + 0x08 + 0x1be] );
            vi->sectornum = _f_get32bitl( &ptr[iPartIndex + 0x0C + 0x1be] );
            break;
          }
        }   /* if( !extended ) */
        else
        {
          if ( !extpartsec )
          {
            extpartsec = _f_get32bitl( &ptr[iPartIndex + 0x08 + 0x1be] );       /* 1st extended partition */
            extpartsecrel = 0;                                                  /* current relative position */
          }
        }
      }   /* for( iPartIndex ... ) */

      if ( !found )
      {
        if ( !extpartsec )
        {
          /* can't find requested partition - check for FAT VBR again */
          if ( ( ( ptr[0] == 0xeb ) || ( ptr[0] == 0xe9 ) ) && !vi->partition )
          {
            return F_NO_ERROR;          /* FAT VBR found */
          }
          else
          {
            return F_ERR_INVALIDMEDIA;
          }
        }
        else
        {
          vi->sectorstart = extpartsec;
        }
      }
    }   /* if( !extpartsec ) */
    else
    {
      /* we're in the Extended Partition */
      unsigned long  lSectorStart;

      partition--;
      if ( partition )
      {
        /* check system type */
        if ( !ptr[0x10 + 0x04 + 0x1be] )
        {
          /* no more logical drives left */
          return F_ERR_INVALIDMEDIA;        /* can't find requested partition */
        }

        /* start,sizein sector for partition */
        lSectorStart = _f_get32bitl( &ptr[0x10 + 0x08 + 0x1be] );
        vi->sectorstart = lSectorStart + extpartsec;
        vi->sectornum = _f_get32bitl( &ptr[0x10 + 0x0C + 0x1be] );
        extpartsecrel = lSectorStart;
      }
      else
      {
        /* check system type */
        if ( !ptr[0 + 0x04 + 0x1be] )
        {
          /* no filesystem on current logical drive */
          return F_ERR_INVALIDMEDIA;        /* can't find requested partition */
        }

        lSectorStart = _f_get32bitl( &ptr[0 + 0x08 + 0x1be] );
        vi->sectorstart = lSectorStart + extpartsec + extpartsecrel;     /* add relativ */
        vi->sectornum = _f_get32bitl( &ptr[0 + 0x0C + 0x1be] );
        found = 1;
      }
    }

    /* read BootRecord or MasterBootRecord */
    ret = _f_readsector( vi, ptr, vi->sectorstart, 1 );
    if ( ret )
    {
      return ret;
    }

    /* 0x55aa must be at the end of sector */
    if ( ( ptr[0x1fe] != 0x55 ) || ( ptr[0x1ff] != 0xaa ) )
    {
      if ( found )
      {
        return F_ERR_NOTFORMATTED;      /* if we found it */
      }
      else
      {
        return F_ERR_INVALIDMEDIA;      /* invalid partition table */
      }
    }

    if ( found )
    {
      break;
    }
  }   /* for(;;) */

  /* check if a boot record found */
  if ( ( ptr[0] == 0xeb ) || ( ptr[0] == 0xe9 ) )
  {
    return F_NO_ERROR;              /* we found it */
  }
  else
  {
    return F_ERR_INVALIDMEDIA;      /* can't find requested partition */
  }
} /* _f_getbootrecord( ... ) */


#if USE_MALLOC


/****************************************************************************
 *
 * _alloc_partition_buffer
 *
 * allocates or reallocates atleast sz_buffer bytes for p_filesystem->p_partition_buffer
 *
 * INPUTS
 *
 * sz_buffer  - minimum size for *p_partition_buffer
 *
 ***************************************************************************/
static void _alloc_partition_buffer ( uint32_t sz_buffer )
{
  if ( ( p_filesystem->p_partition_buffer != NULL )
      && ( p_filesystem->sz_partition_buffer < sz_buffer ) )
  {
    /* free up p_partition_buffer if it was too small
     * we'll allocate a new buffer later */
    psp_free( p_filesystem->p_partition_buffer );
    p_filesystem->p_partition_buffer = NULL;
    p_filesystem->sz_partition_buffer = 0u;
  }

  if ( p_filesystem->p_partition_buffer == NULL )
  {
    /* allocate new p_partition_buffer */
    p_filesystem->p_partition_buffer = psp_malloc( sz_buffer );
    if ( p_filesystem->p_partition_buffer != NULL )
    {
      p_filesystem->sz_partition_buffer = sz_buffer;
    }
  }
} /* _alloc_partition_buffer */

#endif /* USE_MALLOC */


/****************************************************************************
 *
 * fn_getpartition
 *
 * getting partition info from drive
 *
 * INPUTS
 *
 * driver - driver structure
 * parnum - number of partition entry in par parameter
 * par - F_PARTITION structure where the result goes to
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_getpartition ( F_DRIVER * driver, int parnum, F_PARTITION * par )
{
#if !USE_MALLOC
  unsigned char   sectorbuffer[F_MAX_SECTOR_SIZE];
#endif
  unsigned char * ptr;
  unsigned long   extpartsec = 0;
  unsigned long   extpartsecrel = 0;
  unsigned long   sectorstart;
  unsigned long   sectornum;
  F_PHY           phy;
  int             ret;
  F_PARTITION   * ps_par_orig;
  int             parnum_orig;

#if !USE_MALLOC
  ptr = sectorbuffer;
#endif

  if ( ( parnum <= 0 ) || !par )
  {
    return F_ERR_MEDIATOOLARGE;                /* not enough space in par structure */
  }

  /* set 1st sector position */
  sectorstart = 0;

  /* check if driver exist */
  if ( !driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  /* get its physical */
  ret = _f_drvgetphy( driver, &phy );
  if ( ret )
  {
    return ret;
  }

  /* set number of sector */
  sectornum = phy.number_of_sectors;
  if ( !sectornum )
  {
    return F_ERR_INVALIDMEDIA;
  }

#if USE_MALLOC
  if ( F_MUTEX_GET( &g_fatmutex ) )
  {
    return F_ERR_BUSY;
  }

  _alloc_partition_buffer( (uint32_t)phy.bytes_per_sector );
  ptr = p_filesystem->p_partition_buffer;
  if ( ptr == NULL )
  {
    (void)F_MUTEX_PUT( &g_fatmutex );
    return F_ERR_ALLOCATION;
  }

#endif /* USE_MALLOC */

  /* reset each entry to zero */
  ps_par_orig = par;
  parnum_orig = parnum;
  (void)psp_memset( par, 0, parnum * sizeof( F_PARTITION ) );

  /* read BootRecord or MasterBootRecord */
  ret = _f_drvreadsector( driver, ptr, sectorstart );
  if ( ret )
  {
#if USE_MALLOC
    (void)F_MUTEX_PUT( &g_fatmutex );
#endif
    return ret;
  }

  /* 0x55aa must be at the end of sector */
  if ( ( ptr[0x1fe] != 0x55 ) || ( ptr[0x1ff] != 0xaa ) )
  {
#if USE_MALLOC
    (void)F_MUTEX_PUT( &g_fatmutex );
#endif
    return F_NO_ERROR;  /* no signature found */
  }

  for ( ; ; )
  {
    if ( !extpartsec )
    {
      /* we're still in the MBR but we don't know yet if this is a valid partition table */
      int  iPartIndex;

      for ( iPartIndex = 0 ; iPartIndex < 0x40 ; iPartIndex += 0x10 )
      {
        unsigned char  bootable = ptr[iPartIndex + 0x1be];
        unsigned char  cSysInd = ptr[iPartIndex + 0x04 + 0x1be];

        sectorstart = _f_get32bitl( &ptr[iPartIndex + 0x08 + 0x1be] );
        sectornum = _f_get32bitl( &ptr[iPartIndex + 0x0C + 0x1be] );

        /* sanity check */
        if ( ( ( bootable != 0x80u ) && ( bootable != 0x00u ) ) || ( sectorstart >= phy.number_of_sectors )
            || ( sectornum > phy.number_of_sectors ) || ( ( sectorstart + sectornum ) > phy.number_of_sectors ) )
        {
          /* invalid entry found -> this is not an MBR */
          /* reset each entry to zero again before returning to caller */
          (void)psp_memset( ps_par_orig, 0, parnum_orig * sizeof( F_PARTITION ) );
#if USE_MALLOC
          (void)F_MUTEX_PUT( &g_fatmutex );
#endif
          return F_NO_ERROR;
        }

        if ( !cSysInd )
        {
          continue;
        }

        if ( ( cSysInd != F_SYSIND_EXTWIN ) && ( cSysInd != F_SYSIND_EXTDOS ) )
        {
          if ( sectornum )
          {
            if ( par )
            {
              par->secnum = sectornum;
              par->system_indicator = cSysInd;
              par->bootable = bootable;
              par++;
              parnum--;
              if ( !parnum )
              {
                par = 0;
              }
            }
            else
            {
#if USE_MALLOC
              (void)F_MUTEX_PUT( &g_fatmutex );
#endif
              return F_ERR_MEDIATOOLARGE; /* not enough space in par structure */
            }
          }
        } /* if( !extended ) */
        else
        {
          if ( !extpartsec )
          {
            extpartsec = _f_get32bitl( &ptr[iPartIndex + 0x08 + 0x1be] );     /* 1st extended partition */
            extpartsecrel = 0;                                                /* current relative position */
          }
        }
      } /* for( iPartIndex ... ) */

      if ( !extpartsec )
      {
#if USE_MALLOC
        (void)F_MUTEX_PUT( &g_fatmutex );
#endif
        return F_NO_ERROR;    /* no extended partition found */
      }
      else
      {
        sectorstart = extpartsec;
      }
    } /* if( !extpartsec ) */
    else
    {
      /* we're in the Extended Partition */
      unsigned long  lSectorStart;
      unsigned char  bootable = (unsigned char)( !!ptr[0u + 0x1beu] );
      unsigned char  cSysInd = ptr[0u + 0x04u + 0x1beu];

      lSectorStart = _f_get32bitl( &ptr[0 + 0x08 + 0x1be] );
      sectorstart = lSectorStart + extpartsec + extpartsecrel;   /* add relativ */
      sectornum = _f_get32bitl( &ptr[0 + 0x0C + 0x1be] );
      if ( par )
      {
        par->secnum = sectornum;
        par->system_indicator = cSysInd;
        par->bootable = bootable;
        par++;
        parnum--;
        if ( !parnum )
        {
          par = 0;
        }
      }
      else
      {
#if USE_MALLOC
        (void)F_MUTEX_PUT( &g_fatmutex );
#endif
        return F_ERR_MEDIATOOLARGE; /* not enough space in par structure */
      }

      /* see if there are more logical drives */
      if ( ptr[0x10 + 0x04 + 0x1be] )
      {
        lSectorStart = _f_get32bitl( &ptr[0x10 + 0x08 + 0x1be] );
        sectorstart = lSectorStart + extpartsec;
        sectornum = _f_get32bitl( &ptr[0x10 + 0x0C + 0x1be] );
        extpartsecrel = lSectorStart;
      }
      else
      {
#if USE_MALLOC
        (void)F_MUTEX_PUT( &g_fatmutex );
#endif
        return F_NO_ERROR;    /* no more logical drives */
      }
    } /* else( !extpartsec ) */

    /* read next logical drive in the chain */
    ret = _f_drvreadsector( driver, ptr, sectorstart );
    if ( ret )
    {
#if USE_MALLOC
      (void)F_MUTEX_PUT( &g_fatmutex );
#endif
      return ret;
    }

    /* 0x55aa must be at the end of sector */
    if ( ( ptr[0x1fe] != 0x55 ) || ( ptr[0x1ff] != 0xaa ) )
    {
#if USE_MALLOC
      (void)F_MUTEX_PUT( &g_fatmutex );
#endif
      return F_NO_ERROR; /* no signature found */
    }
  } /* for(;;) */
}   /* fn_getpartition */


/****************************************************************************
 *
 * _f_readbootrecord
 *
 * read boot record from a volume, it detects if there is MBR on the media
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_readbootrecord ( F_VOLUME * vi )
{
  unsigned char * ptr = vi->sectorbuffer;
  F_BOOTRECORD  * f_bootrecord = &vi->bootrecord;
  unsigned short  bytes_per_sector;
  int             ret;

  (void)psp_memset( f_bootrecord, 0, sizeof( F_BOOTRECORD ) );

  ret = _f_getbootrecord( vi, ptr );
  if ( ret )
  {
    return ret;
  }

  ptr = _get8bit( f_bootrecord->jump_code, sizeof( f_bootrecord->jump_code ), ptr );
  ptr = _get8bit( f_bootrecord->OEM_name, sizeof( f_bootrecord->OEM_name ), ptr );
  ptr = _get16bitl( &f_bootrecord->bytes_per_sector, ptr );

  bytes_per_sector = f_bootrecord->bytes_per_sector;


  /* Treat VBR as valid only in case sector size is the power of two and
     not smaller than F_MIN_SECTOR_SIZE */
  if ( ( ( bytes_per_sector & ( bytes_per_sector - 1u ) ) != 0u )
      || ( bytes_per_sector < F_MIN_SECTOR_SIZE ) )
  {
    vi->mediatype = F_UNKNOWN_MEDIA;
    return F_ERR_NOTFORMATTED;
  }
  else if ( bytes_per_sector > vi->sz_max_sector )
  {
    vi->mediatype = F_UNKNOWN_MEDIA;
    return F_ERR_NOTSUPPSECTORSIZE;
  }

  f_bootrecord->sector_per_cluster = *ptr++;
  ptr = _get16bitl( &f_bootrecord->reserved_sectors, ptr );
  f_bootrecord->number_of_FATs = *ptr++;
  ptr = _get16bitl( &f_bootrecord->max_root_entry, ptr );
  ptr = _get16bitl( &f_bootrecord->number_of_sectors_less32, ptr ); /* get sector number <32MB */
  f_bootrecord->media_descriptor = *ptr++;
  ptr = _get16bitl( &f_bootrecord->sector_per_FAT, ptr );
  ptr = _get16bitl( &f_bootrecord->sector_per_Track, ptr );
  ptr = _get16bitl( &f_bootrecord->number_of_heads, ptr );
  ptr = _get32bitl( &f_bootrecord->number_of_hidden_sectors, ptr );


  /* We override the reported number_of_hidden_sectors because we know exactly
   * where the partition starts. number_of_hidden_sectors is only valid when
   * the media driver can read the whole partitioned media (eg. hard-disk,
   * pendrive or SD-card) and not only a partition of it (eg. a block device
   * mapped to a partition of the SD-card). */
  f_bootrecord->number_of_hidden_sectors = vi->sectorstart;

  ptr = _get32bitl( &f_bootrecord->number_of_sectors, ptr ); /* get sector number >32MB */

  if ( f_bootrecord->sector_per_FAT )
  {   /* this is 0 on FAT32, but better to check */
    _f_buildsectors( vi );
  }
  else
  {
    if ( f_bootrecord->number_of_sectors )
    {
      vi->mediatype = F_FAT32_MEDIA;
    }
    else
    {       /* NTFS sets number_of_sectors also to 0 */
      vi->mediatype = F_UNKNOWN_MEDIA;
      return F_ERR_INVALIDMEDIA;
    }
  }

  if ( vi->mediatype == F_FAT32_MEDIA )
  {
    ptr = _get32bitl( &f_bootrecord->sector_per_FAT32, ptr );
    ptr = _get16bitl( &f_bootrecord->extflags, ptr );
    ptr = _get16bitl( &f_bootrecord->fsversion, ptr );
    ptr = _get32bitl( &f_bootrecord->rootcluster, ptr );
    ptr = _get16bitl( &f_bootrecord->fsinfo, ptr );
    ptr = _get16bitl( &f_bootrecord->bkbootsec, ptr );
    ptr = _get8bit( f_bootrecord->reserved, sizeof( f_bootrecord->reserved ), ptr );

    ptr = _get16bitl( &f_bootrecord->logical_drive_num, ptr );
    f_bootrecord->extended_signature = *ptr++;
    ptr = _get32bitl( &f_bootrecord->serial_number, ptr );
    ptr = _get8bit( f_bootrecord->volume_name, sizeof( f_bootrecord->volume_name ), ptr );
    ptr = _get8bit( f_bootrecord->FAT_name, sizeof( f_bootrecord->FAT_name ), ptr );
    ptr = _get8bit( 0, 448 - 28, ptr ); /* smaller!! */
    ptr = _get8bit( f_bootrecord->executable_marker, sizeof( f_bootrecord->executable_marker ), ptr );
  }
  else
  {
    ptr = _get16bitl( &f_bootrecord->logical_drive_num, ptr );
    f_bootrecord->extended_signature = *ptr++;
    ptr = _get32bitl( &f_bootrecord->serial_number, ptr );
    ptr = _get8bit( f_bootrecord->volume_name, sizeof( f_bootrecord->volume_name ), ptr );
    ptr = _get8bit( f_bootrecord->FAT_name, sizeof( f_bootrecord->FAT_name ), ptr );
    ptr = _get8bit( 0, 448, ptr );
    ptr = _get8bit( f_bootrecord->executable_marker, sizeof( f_bootrecord->executable_marker ), ptr );
  }

  if ( f_bootrecord->media_descriptor != 0xf8 ) /* fixdrive */
  {
    if ( f_bootrecord->media_descriptor != 0xf0 ) /* removable */
    {
      return F_ERR_NOTFORMATTED;       /* no other allowed */
    }
  }

  return F_NO_ERROR;
} /* _f_readbootrecord */


/****************************************************************************
 *
 * _f_writebootrecord
 *
 * writing boot record onto a volume, it uses number of hidden sector variable
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_writebootrecord ( F_VOLUME * vi )
{
  unsigned char * ptr = vi->sectorbuffer;
  F_BOOTRECORD  * f_bootrecord = &vi->bootrecord;
  int             ret;

  if ( vi->mediatype == F_FAT32_MEDIA )
  {   /* write FS_INFO */
    unsigned short  a;

    (void)psp_memset( (void *)( vi->sectorbuffer ), 0, sizeof( vi->sectorbuffer ) );

    for ( a = 0 ; a < f_bootrecord->reserved_sectors ; a++ )
    {
      ret = _f_writesector( vi, vi->sectorbuffer, f_bootrecord->number_of_hidden_sectors + a, 1 ); /* erase reserved area */
      if ( ret )
      {
        return ret;
      }
    }

    ptr = _set32bitl( 0x41615252UL, ptr ); /* signature */
    ptr = _set8bitzero( 480, ptr );        /* reserved */
    ptr = _set32bitl( 0x61417272UL, ptr ); /* signature   */
    ptr = _set32bitl( 0xffffffffUL, ptr ); /* no last */
    ptr = _set32bitl( 0xffffffffUL, ptr ); /* no hint */
    ptr = _set8bitzero( 12, ptr );         /* reserved */
    ptr = _set32bitl( 0xaa550000UL, ptr ); /* trail */

    ret = _f_writesector( vi, vi->sectorbuffer, f_bootrecord->number_of_hidden_sectors + f_bootrecord->fsinfo, 1 ); /* write FSINFO */
    if ( ret )
    {
      return ret;
    }

    ret = _f_writesector( vi, vi->sectorbuffer, f_bootrecord->number_of_hidden_sectors + f_bootrecord->fsinfo + f_bootrecord->bkbootsec, 1 ); /* write FSINFO */
    if ( ret )
    {
      return ret;
    }
  }


  ptr = vi->sectorbuffer;

  ptr = _set8bit( f_bootrecord->jump_code, sizeof( f_bootrecord->jump_code ), ptr );
  ptr = _set8bit( f_bootrecord->OEM_name, sizeof( f_bootrecord->OEM_name ), ptr );
  ptr = _set16bitl( f_bootrecord->bytes_per_sector, ptr );
  *ptr++ = f_bootrecord->sector_per_cluster;
  ptr = _set16bitl( f_bootrecord->reserved_sectors, ptr );
  *ptr++ = f_bootrecord->number_of_FATs;
  ptr = _set16bitl( f_bootrecord->max_root_entry, ptr );
  ptr = _set16bitl( f_bootrecord->number_of_sectors_less32, ptr ); /* set sector number <32MB */
  *ptr++ = f_bootrecord->media_descriptor;
  ptr = _set16bitl( f_bootrecord->sector_per_FAT, ptr );
  ptr = _set16bitl( f_bootrecord->sector_per_Track, ptr );
  ptr = _set16bitl( f_bootrecord->number_of_heads, ptr );
  ptr = _set32bitl( f_bootrecord->number_of_hidden_sectors, ptr );
  ptr = _set32bitl( f_bootrecord->number_of_sectors, ptr );      /* set sector number >32MB */

  if ( vi->mediatype == F_FAT32_MEDIA )
  {
    ptr = _set32bitl( f_bootrecord->sector_per_FAT32, ptr );
    ptr = _set16bitl( f_bootrecord->extflags, ptr );                                 /* ? */
    ptr = _set16bitl( f_bootrecord->fsversion, ptr );                                /* ? */
    ptr = _set32bitl( f_bootrecord->rootcluster, ptr );                              /* ? */
    ptr = _set16bitl( f_bootrecord->fsinfo, ptr );                                   /* ? */
    ptr = _set16bitl( f_bootrecord->bkbootsec, ptr );                                /* ? */
    ptr = _set8bit( f_bootrecord->reserved, sizeof( f_bootrecord->reserved ), ptr ); /* ? */

    ptr = _set16bitl( f_bootrecord->logical_drive_num, ptr );
    *ptr++ = f_bootrecord->extended_signature;
    ptr = _set32bitl( f_bootrecord->serial_number, ptr );
    ptr = _set8bit( f_bootrecord->volume_name, sizeof( f_bootrecord->volume_name ), ptr );
    ptr = _set8bit( f_bootrecord->FAT_name, sizeof( f_bootrecord->FAT_name ), ptr );
    ptr = _set8bit( 0, 448 - 28, ptr ); /* smaller!! */
    ptr = _set8bit( f_bootrecord->executable_marker, sizeof( f_bootrecord->executable_marker ), ptr );

    ret = _f_writesector( vi, vi->sectorbuffer, f_bootrecord->number_of_hidden_sectors + f_bootrecord->bkbootsec, 1 ); /* write backup */
    if ( ret )
    {
      return ret;
    }
  }
  else
  {
    ptr = _set16bitl( f_bootrecord->logical_drive_num, ptr );
    *ptr++ = f_bootrecord->extended_signature;
    ptr = _set32bitl( f_bootrecord->serial_number, ptr );
    ptr = _set8bit( f_bootrecord->volume_name, sizeof( f_bootrecord->volume_name ), ptr );
    ptr = _set8bit( f_bootrecord->FAT_name, sizeof( f_bootrecord->FAT_name ), ptr );
    ptr = _set8bit( 0, 448, ptr );
    ptr = _set8bit( f_bootrecord->executable_marker, sizeof( f_bootrecord->executable_marker ), ptr );
  }

  return _f_writesector( vi, vi->sectorbuffer, f_bootrecord->number_of_hidden_sectors, 1 ); /* write bootrecord */
} /* _f_writebootrecord */


/****************************************************************************
 *
 * _f_flushcffiles
 *
 * writing cf files to the volume
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/

#if SAFEFAT

static int _f_flushcffiles ( F_VOLUME * vi )
{
  int          drvnum = -1;
  int          a;
  int          ret;
  FN_FILEINT * file;

 #if USE_MALLOC
  drvnum = (int)vi->drivenum;
 #else

  for ( a = 0 ; a < FN_MAXVOLUME ; a++ )
  {
    if ( vi == &p_filesystem->volumes[a] )
    {
      drvnum = a;
      break;
    }
  }

 #endif /* #else USE_MALLOC */

  if ( drvnum == -1 )
  {
    return F_ERR_INVALIDDRIVE;
  }

  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
 #if USE_MALLOC
    file = p_filesystem->p_file_table[a].p_file;
    if ( file == NULL )
    {
      continue;
    }

 #else
    file = &p_filesystem->files[a];
 #endif

    if ( file->mode == FN_FILE_CLOSE )
    {
      continue;
    }

    if ( file->mode & FN_FILE_ABORT_FLAG )
    {
      continue;
    }

    if ( file->drivenum != drvnum )
    {
      continue;
    }

    /* if active then flush it */
    switch ( file->mode )
    {
      case FN_FILE_RDP:
      case FN_FILE_WR:
      case FN_FILE_A:
      case FN_FILE_AP:
      case FN_FILE_WRP:
        SAFEFILE( file )
        {
          ret = cf_flush( vi, file );
          if ( ret )
          {
            return ret;
          }
        }
    }
  }

  return F_NO_ERROR;
} /* _f_flushcffiles */

#endif /* if SAFEFAT */


/********************************************************************************
 *
 * _f_fatcache_flush
 * Flush the required amount of cached fat sectors.
 *
 * INPUT:
 *  vi - volume information
 *
 * OUTPUT:
 *  F_NO_ERROR - on success
 *  other - on error
 *
 *******************************************************************************/

#if FATCACHE_ENABLE

int _f_fatcache_flush ( F_VOLUME * vi )
{
  unsigned int  a;
  unsigned int  i, j;

  if ( vi->fatcache.N )
  {
 #if SAFEFAT
    SAFEVOLUME
    {
      int  ret;
      ret = _f_flushcffiles( vi );
      if ( ret )
      {
        return ret;
      }
    }
 #endif
    j = 0;
    do
    {
      for ( i = j ; i < vi->fatcache.N && ( vi->fatcache.dsc + i )->modified == 0 ; i++ )
      {
      }

      if ( i < vi->fatcache.N )
      {
        for ( j = i + 1 ; j < vi->fatcache.N && ( vi->fatcache.dsc + j )->modified
             && ( vi->fatcache.dsc + ( j - 1 ) )->sector + 1 == ( vi->fatcache.dsc + j )->sector ; j++ )
        {
        }

        {
          unsigned long  fatsector = ( vi->fatcache.dsc + i )->sector;

          for ( a = 0 ; a < vi->bootrecord.number_of_FATs ; a++ )
          {
            int  ret = _f_writesector( vi
                                      , ( vi->fatcache.data ) + ( i * ( vi->bootrecord.bytes_per_sector ) )
                                      , fatsector, (int)( j - i ) );
            if ( ret )
            {
              return ret;
            }

            fatsector += vi->firstfat.num;
          }
        }

        for ( a = i ; a < j ; ( vi->fatcache.dsc + a++ )->modified = 0 )
        {
        }
      }
    }
    while ( i < vi->fatcache.N );
  }

  vi->fatmodified = 0;

  return F_NO_ERROR;
} /* _f_fatcache_flush */


/****************************************************************************
 *
 * _f_writefatsector
 *
 * writing fat sector into volume, this function check if fat was modified
 * and writes data to the cache
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_writefatsector ( F_VOLUME * vi )
{
  unsigned int  pos;

  if ( vi->fatmodified )
  {
    unsigned long  fatsector;

    fatsector = vi->firstfat.sector + vi->fatsector;

    if ( vi->fatsector >= vi->firstfat.num )
    {
      return F_ERR_INVALIDSECTOR;
    }

    for ( pos = 0 ; pos < vi->fatcache.N && ( vi->fatcache.dsc + pos )->sector != fatsector ; pos++ )
    {
    }

    if ( pos == vi->fatcache.N )
    {
      return F_ERR_NOTFOUND;
    }

    ( vi->fatcache.dsc + pos )->modified = 1;
    vi->fatmodified = 0;
  }

  return F_NO_ERROR;
} /* _f_writefatsector */


/****************************************************************************
 *
 * _f_getfatsector
 *
 * read a fat sector from cache/media
 *
 * INPUTS
 *
 * vi - volume pointer
 * sector - which fat sector is needed, this sector number is zero based
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_getfatsector ( F_VOLUME * vi, unsigned long sector )
{
  unsigned int    i, a;
  unsigned int    pos;
  unsigned char * ptr;

  if ( vi->fatsector != sector )
  {
    if ( vi->fatmodified )
    {
      int  ret = _f_writefatsector( vi );
      if ( ret )
      {
        return ret;
      }
    }

    if ( sector >= vi->firstfat.num )
    {
      return F_ERR_INVALIDSECTOR;
    }

    for ( pos = 0 ; pos < vi->fatcache.N && ( vi->fatcache.dsc + pos )->sector != ( vi->firstfat.sector + sector ) ; pos++ )
    {
    }

    if ( pos == vi->fatcache.N )
    {
      unsigned long  readfrom;
      unsigned int   readahead = (unsigned int)( vi->n_fatcache_readahead
                                                * ( vi->sz_max_sector / vi->bootrecord.bytes_per_sector ) );
      unsigned int   readnum;

      if ( pos == ( readahead * vi->n_fatcache_blocks ) )
      {
        int  ret = _f_fatcache_flush( vi );
        if ( ret )
        {
          return ret;
        }

        if ( vi->fatcache.Npos == ( readahead * vi->n_fatcache_blocks ) )
        {
          vi->fatcache.Npos = 0;
        }

        pos = vi->fatcache.Npos;
      }

      vi->fatsector = sector;

      /* align readfrom into cache boundary */
      readfrom = ( sector / readahead ) * readahead;

      /* check whether number of sectors points still in FAT area */
      if ( readfrom + readahead > vi->firstfat.num )
      {
        readnum = (unsigned int)( vi->firstfat.num - readfrom );
      }
      else
      {
        readnum = readahead;
      }

      ptr = ( vi->fatcache.data ) + ( pos * ( vi->bootrecord.bytes_per_sector ) );
      for ( a = 0 ; a < vi->bootrecord.number_of_FATs ; a++ )
      {
        if ( !_f_readsector( vi, ptr, vi->firstfat.sector + readfrom + ( a * vi->firstfat.num )
                            , (int)readnum ) )
        {
          vi->fat = ptr + ( ( sector - readfrom ) * ( vi->bootrecord.bytes_per_sector ) );
          for ( i = 0 ; i < readahead ; i++ )
          {
            ( vi->fatcache.dsc + ( pos + i ) )->sector = vi->firstfat.sector + readfrom + (unsigned long)i;
          }

          if ( vi->fatcache.N < ( readahead * vi->n_fatcache_blocks ) )
          {
            vi->fatcache.N += readahead;
          }

          vi->fatcache.Npos += readahead;
          return F_NO_ERROR;
        }
      }

      vi->fatsector = (unsigned long)( -1 );
      return F_ERR_READ;
    }
    else
    {
      vi->fatsector = sector;
      vi->fat = ( vi->fatcache.data ) + ( pos * ( vi->bootrecord.bytes_per_sector ) );
    }
  }

  return F_NO_ERROR;
} /* _f_getfatsector */

#else /* FATCACHE_ENABLE */


/****************************************************************************
 *
 * _f_writefatsector
 *
 * writing fat sector into volume, this function check if fat was modified
 * and writes data
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_writefatsector ( F_VOLUME * vi )
{
  if ( vi->fatmodified )
  {
    unsigned long  fatsector;
    unsigned char  a;

 #if SAFEFAT
    SAFEVOLUME
    {
      int  ret;
      ret = _f_flushcffiles( vi );
      if ( ret )
      {
        return ret;
      }
    }
 #endif
    fatsector = vi->firstfat.sector + vi->fatsector;

    if ( vi->fatsector >= vi->firstfat.num )
    {
      return F_ERR_INVALIDSECTOR;
    }

    for ( a = 0 ; a < vi->bootrecord.number_of_FATs ; a++ )
    {
      int  ret = _f_writesector( vi, vi->fat, fatsector, 1 );
      if ( ret )
      {
        return ret;
      }

      fatsector += vi->firstfat.num;
    }

    vi->fatmodified = 0;
  }

  return F_NO_ERROR;
} /* _f_writefatsector */


/****************************************************************************
 *
 * _f_getfatsector
 *
 * read a fat sector from media
 *
 * INPUTS
 *
 * vi - volume pointer
 * sector - which fat sector is needed, this sector number is zero based
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_getfatsector ( F_VOLUME * vi, unsigned long sector )
{
  if ( vi->fatsector != sector )
  {
    unsigned long  fatsector;
    unsigned char  a;

    if ( vi->fatmodified )
    {
      int  ret = _f_writefatsector( vi );
      if ( ret )
      {
        return ret;
      }
    }

    vi->fatsector = sector;

    if ( vi->fatsector >= vi->firstfat.num )
    {
      return F_ERR_INVALIDSECTOR;
    }

    fatsector = vi->firstfat.sector + vi->fatsector;

    for ( a = 0 ; a < vi->bootrecord.number_of_FATs ; a++ )
    {
      if ( !_f_readsector( vi, vi->fat, fatsector, 1 ) )
      {
        return F_NO_ERROR;
      }

      fatsector += vi->firstfat.num;
    }

    return F_ERR_READ;
  }

  return F_NO_ERROR;
} /* _f_getfatsector */

#endif /* if FATCACHE_ENABLE */


/****************************************************************************
 *
 * _f_setclustervalue
 *
 * set a cluster value in the FAT
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - which cluster's value need to be modified
 * data - new value of the cluster
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_setclustervalue ( F_VOLUME * vi, unsigned long cluster, unsigned long data )
{
  int  ret;

  if ( vi->mediatype == F_FAT16_MEDIA )
  {
    unsigned long   sector = cluster;
    unsigned short  s_data = (unsigned short)( data & 0xffff ); /* keep 16 bit only */

    sector /= ( ( vi->bootrecord.bytes_per_sector ) / 2 );
    cluster -= sector * ( ( vi->bootrecord.bytes_per_sector ) / 2 );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    if ( _f_get16bitl( &vi->fat[cluster << 1] ) != s_data )
    {
      _f_set16bitl( &vi->fat[cluster << 1], s_data );
      vi->fatmodified = 1;
    }
  }
  else if ( vi->mediatype == F_FAT12_MEDIA )
  {
    unsigned char   f12new[2] =
    {
      0, 0
    };
    unsigned long   sector = cluster;
    unsigned long   pos;
    unsigned short  s_data = (unsigned short)( data & 0x0fff ); /* keep 12 bit only */

    if ( cluster & 1 )
    {
      s_data <<= 4;
    }

    _f_set16bitl( f12new, s_data );  /* create new data */

    sector += sector / 2;         /* 1.5 bytes */
    pos = sector % ( vi->bootrecord.bytes_per_sector );
    sector /= ( vi->bootrecord.bytes_per_sector );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    if ( cluster & 1 )
    {
      f12new[0] |= vi->fat[pos] & 0x0f;
    }

    if ( vi->fat[pos] != f12new[0] )
    {
      vi->fat[pos] = f12new[0];
      vi->fatmodified = 1;
    }

    pos++;
    if ( pos >= vi->bootrecord.bytes_per_sector )
    {
      ret = _f_getfatsector( vi, sector + 1 );
      if ( ret )
      {
        return ret;
      }

      pos = 0;
    }

    if ( !( cluster & 1 ) )
    {
      f12new[1] |= vi->fat[pos] & 0xf0;
    }

    if ( vi->fat[pos] != f12new[1] )
    {
      vi->fat[pos] = f12new[1];
      vi->fatmodified = 1;
    }

    return F_NO_ERROR;
  }
  else if ( vi->mediatype == F_FAT32_MEDIA )
  {
    unsigned long  sector = cluster;
    unsigned long  oldv;

    sector /= ( ( vi->bootrecord.bytes_per_sector ) / 4 );
    cluster -= sector * ( ( vi->bootrecord.bytes_per_sector ) / 4 );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    oldv = _f_get32bitl( &vi->fat[cluster << 2] );

    data &= 0x0fffffff;
    data |= oldv & 0xf0000000UL;   /* keep 4 top bits */

    if ( data != oldv )
    {
      _f_set32bitl( &vi->fat[cluster << 2], data );
      vi->fatmodified = 1;
    }

    return F_NO_ERROR;
  }
  else
  {
    return F_ERR_INVALIDMEDIA;
  }

  return F_NO_ERROR;
} /* _f_setclustervalue */


/****************************************************************************
 *
 * _f_getclustervalue
 *
 * get a cluster value from FAT
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - which cluster value is requested
 * pvalue - where to store data
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_getclustervalue ( F_VOLUME * vi, unsigned long cluster, unsigned long * pvalue )
{
  unsigned long  val;
  int            ret;

  if ( vi->mediatype == F_FAT16_MEDIA )
  {
    unsigned long  sector = cluster;
    sector /= ( ( vi->bootrecord.bytes_per_sector ) / 2 );
    cluster -= sector * ( ( vi->bootrecord.bytes_per_sector ) / 2 );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    val = _f_get16bitl( &( vi->fat[cluster << 1] ) );   /* 2bytes */
    if ( val >= 0xfff0 )
    {
      val |= 0x0ffff000;                    /* extends it */
    }
  }
  else if ( vi->mediatype == F_FAT12_MEDIA )
  {
    unsigned char  dataf12[2] =
    {
      0, 0
    };
    unsigned long  sector = cluster;
    unsigned long  pos;

    sector += sector / 2;         /* 1.5 bytes */
    pos = sector % ( vi->bootrecord.bytes_per_sector );
    sector /= ( vi->bootrecord.bytes_per_sector );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    dataf12[0] = vi->fat[pos++];

    if ( pos >= vi->bootrecord.bytes_per_sector )
    {
      ret = _f_getfatsector( vi, sector + 1 );
      if ( ret )
      {
        return ret;
      }

      pos = 0;
    }

    dataf12[1] = vi->fat[pos];

    val = _f_get16bitl( dataf12 );

    if ( cluster & 1 )
    {
      val = val >> 4;
    }
    else
    {
      val = val & 0xfff;
    }

    if ( val >= 0x0ff0 )
    {
      val |= 0x0ffff000;                    /* extends it */
    }
  }
  else if ( vi->mediatype == F_FAT32_MEDIA )
  {
    unsigned long  sector = cluster;
    sector /= ( ( vi->bootrecord.bytes_per_sector ) / 4 );
    cluster -= sector * ( ( vi->bootrecord.bytes_per_sector ) / 4 );

    ret = _f_getfatsector( vi, sector );
    if ( ret )
    {
      return ret;
    }

    val = _f_get32bitl( &vi->fat[cluster << 2] ) & 0x0fffffff;          /* 28bit */
  }
  else
  {
    return F_ERR_INVALIDMEDIA;
  }

  if ( ( val >= F_CLUSTER_LAST_MIN ) && ( val <= F_CLUSTER_LAST_MAX ) )
  {
    val = F_CLUSTER_LAST;
  }

  if ( pvalue )
  {
    *pvalue = val;
  }

  return F_NO_ERROR;
} /* _f_getclustervalue */


/****************************************************************************
 *
 * _f_close_drive_files
 *
 * Close all files that belongs to a drive.
 *
 * INPUTS
 *
 * drivenum - where to close all files
 *
 ***************************************************************************/
static void _f_close_drive_files ( int drivenum )
{
  uint32_t     idx;
  FN_FILEINT * p_file;

#if USE_MALLOC
  if ( !F_MUTEX_GET( &g_fatmutex ) )
#endif
  {
    for ( idx = 0 ; idx < (uint32_t)F_MAXFILES ; idx++ )
    {
#if USE_MALLOC
      p_file = p_filesystem->p_file_table[idx].p_file;
      if ( p_file == NULL )
      {
        continue;
      }

#else
      p_file = &p_filesystem->files[idx];
#endif

      if ( (int)p_file->drivenum == drivenum )
      {
        if ( ( p_file->mode != FN_FILE_CLOSE ) && ( p_file->mode != FN_FILE_LOCKED ) )
        {
          /* no cf_remove is necessary because drive is removed and another is mounted */
          /* forced to be closed (signal error on f_close drive is not exist below it)*/
          p_file->mode = FN_FILE_CLOSE;

          /* syncronized files are always on the same drive */
        }

#if USE_MALLOC
        p_filesystem->p_file_table[idx].p_file = NULL;
        psp_free( p_file );
#endif
      }
    } /* for( 0 .. F_MAXFILES ) */

#if USE_MALLOC
    (void)F_MUTEX_PUT( &g_fatmutex );
#endif
  }
} /* _f_close_drive_files */


/****************************************************************************
 *
 * _f_inc_mount_count
 *
 * Increments p_filesystem->drvbldnum avoiding saturation
 *
 * RETURNS
 *
 * 0 on success, 1 otherwise
 *
 * NOTES
 *
 * We use p_filesystem->drvbldnum to detect when a file handle gets obsolete.
 * This can happen when
 * - a removable media is unplugged and replugged
 * - another task deletes the affected volume and initializes it again
 * - another task closes the file and opens it again (or a different file) which
 *   would use the same FN_FILEINT structure
 *
 ***************************************************************************/
static int _f_inc_mount_count ( void )
{
  int  ret;

  ret = F_NO_ERROR;

  if ( F_MUTEX_GET( &g_fatmutex ) )
  {
    ret = F_ERR_BUSY;
  }
  else
  {
    p_filesystem->drvbldnum++;
    if ( ( p_filesystem->drvbldnum << F_MAXFILES_SHIFT ) == 0u )
    {
      p_filesystem->drvbldnum = 1u;
    }

    (void)F_MUTEX_PUT( &g_fatmutex );
  }

  return ret;
} /* _f_inc_mount_count */


#if USE_MALLOC


/****************************************************************************
 *
 * _f_get_pvol
 *
 * walks through *p_volumes and finds the element where drivenum matches
 * if it finds the correct pointer it also takes the volume's mutex
 *
 * INPUTS
 *
 * p_fm - multi structure
 * drivenum - return an F_VOLUME * pointer for this drive
 * pp_vi - where to put the pointer
 * take_mutex - if 1, the function will take the volume mutex
 *
 * RETURNS
 *
 * 0 - if the designated volume has been found
 *
 ***************************************************************************/
uint32_t _f_get_pvol ( F_MULTI * p_fm, int drivenum, F_VOLUME * * pp_vi, uint32_t take_mutex )
{
  uint32_t   ret;
  F_VOLUME * p_vi;

  ret = F_ERR_INVALIDDRIVE;

  if ( take_mutex && ( p_fm->p_vi != NULL ) )
  {
    if ( p_fm->p_vi->drivenum == (uint32_t)drivenum )
    {
      /* we already have the mutex */
      p_vi = p_fm->p_vi;
      ret = F_NO_ERROR;
    }
  }

  if ( ret != F_NO_ERROR )
  {
    (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );

    p_vi = p_filesystem->p_volumes;
    while ( p_vi != NULL )
    {
      if ( (int)p_vi->drivenum == drivenum )
      {
        break;
      }

      p_vi = p_vi->p_next;
    }

    if ( p_vi != NULL )
    {
      if ( take_mutex != 0u )
      {
        ret = (uint32_t)_f_mutex_get( p_fm, p_vi );
      }
      else
      {
        ret = F_NO_ERROR;
      }
    }

    (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );
  } /* if( ret != F_NO_ERROR ) */

  if ( ( ret == F_NO_ERROR ) && ( pp_vi != NULL ) )
  {
    *pp_vi = p_vi;
  }

  return ret;
} /* f_get_pvi */

#endif /* #if USE_MALLOC */


/****************************************************************************
 *
 * _f_getvolume
 *
 * returns the volume info structure (F_VOLUME) of a given drive
 * it also tries to mount the drive if it wasn't mounted yet
 *
 * INPUTS
 *
 * fm - multi structure
 * drivenum - number of volume for which the F_VOLUME structure is requested
 * pvi - where to store a pointer to the requested F_VOLUME structure (address of a pointer)
 *
 * RETURNS
 *
 * F_NO_ERROR on success or an error code otherwise
 *
 ***************************************************************************/
int _f_getvolume ( F_MULTI * fm, int drivenum, F_VOLUME * * pvi )
{
  F_VOLUME * vi;
  int32_t    ret;
  int32_t    drvstate;
  uint32_t   need_mount;

#if USE_TASK_SEPARATED_CWD && USE_MALLOC
  F_MULTI_VOLS * p_vols;
#endif

#if FATCACHE_ENABLE || USE_MALLOC
  uint32_t  idx;
#endif

#if USE_MALLOC
  uint32_t  sz_max_sector;
  uint32_t  sz_volume_buffer;
  uint8_t * p_buf;
 #if FATCACHE_ENABLE || F_DIRCACHE
  uint32_t  sector_entry;
 #endif
#endif

  ret = F_ERR_INVALIDDRIVE;
  need_mount = 1u;

  if ( ( drivenum >= 0 ) && ( drivenum < FN_MAXVOLUME ) )
  {
#if USE_MALLOC

    vi = NULL;
    ret = _f_get_pvol( fm, drivenum, &vi, 1u );

#else /* #if USE_MALLOC */

    vi = &p_filesystem->volumes[drivenum];
    ret = _f_mutex_get( fm, vi );

#endif /* #else USE_MALLOC */
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_TASK_SEPARATED_CWD
 #if USE_MALLOC
    p_vols = fm->f_vols;
    while ( p_vols != NULL )
    {
      if ( p_vols->drivenum == drivenum )
      {
        vi->cwd = p_vols->cwd;
        break;
      }

      p_vols = p_vols->p_next;
    }

 #else
    vi->cwd = fm->f_vols[drivenum].cwd;   /* safety uses of vi->cwd */
 #endif
#endif /* elif USE_TASK_SEPARATED_CWD */

    if ( pvi != NULL )
    {
      *pvi = vi;          /* set volumeinfo */
    }

    switch ( vi->state )
    {
      case F_STATE_NONE:
        _f_close_drive_files( drivenum );
        ret = F_ERR_INVALIDDRIVE;
        break;

      case F_STATE_WORKING:
      case F_STATE_WORKING_WP:
        if ( _f_checkstatus( vi, 0 ) == F_NO_ERROR )
        {
          need_mount = 0u;
        }

        break;

      case F_STATE_NEEDMOUNT:
        break;

      default:
        ret = F_ERR_INVALIDDRIVE;
        break;
    } /* switch */
  }   /* if ( ret == F_NO_ERROR ) */

  if ( ( ret == F_NO_ERROR ) && ( need_mount != 0u ) )
  {
    /* check if driver exist */
    if ( !vi->driver )
    {
      ret = F_ERR_INVALIDDRIVE;
    }
    else
    {
#if ( !USE_TASK_SEPARATED_CWD )
      vi->cwd[0] = 0;
#endif

      vi->fatmodified = 0;
      vi->fatsector = (unsigned long)( -1 );
      vi->direntrysector = (unsigned long)( -1 );
      vi->lastalloccluster = 0;
      vi->cspaceok = 0;

      _f_close_drive_files( drivenum );

      if ( vi->cwd )
      {
        vi->cwd[0] = 0;                  /* reset cwd */
      }

      vi->mediatype = F_UNKNOWN_MEDIA;

      /* checking the status 1st */
      ret = _f_checkstatus( vi, (long *)&drvstate );
    } /* elif ( !vi->driver ) */

#if USE_MALLOC
    if ( ret == F_NO_ERROR )
    {
      ret = _f_drvgetphy( vi->driver, &vi->phy );
    }

    if ( ret == F_NO_ERROR )
    {
      if ( vi->phy.bytes_per_sector < F_MIN_SECTOR_SIZE )
      {
        ret = F_ERR_NOTSUPPSECTORSIZE;
      }
    }

    if ( ret == F_NO_ERROR )
    {
      if ( vi->sz_max_sector < vi->phy.bytes_per_sector )
      {
        if ( vi->p_volume_buffer != NULL )
        {
          psp_free( vi->p_volume_buffer );
          vi->p_volume_buffer = NULL;
          vi->sz_max_sector = 0u;
        }
      }

      sz_max_sector = vi->phy.bytes_per_sector;

      if ( vi->p_volume_buffer == NULL )
      {
 #if FATCACHE_ENABLE || F_DIRCACHE
        sector_entry = 0u;
        while ( fat_cache_sectors[sector_entry + 1].n_sectors != 0u )
        {
          if ( fat_cache_sectors[sector_entry].n_sectors >= vi->phy.number_of_sectors )
          {
            break;
          }

          sector_entry++;
        } /* while ... */

 #endif

 #if FATCACHE_ENABLE
        vi->n_fatcache_blocks = fat_cache_sectors[sector_entry].n_fatcache_blocks;
        vi->n_fatcache_readahead = fat_cache_sectors[sector_entry].n_fatcache_readahead;
        vi->sz_fatcache = vi->n_fatcache_blocks * vi->n_fatcache_readahead;

        if ( ( vi->n_fatcache_blocks == 0u ) || ( vi->n_fatcache_readahead == 0u )
            || ( vi->n_fatcache_readahead * ( sz_max_sector / F_DEF_SECTOR_SIZE ) > 256u ) )
        {
          ret = F_ERR_ALLOCATION;
        }

 #endif

 #if F_DIRCACHE
        vi->n_dircache_sectors = fat_cache_sectors[sector_entry].n_dircache_sectors;

        if ( vi->n_dircache_sectors == 0u )
        {
          ret = F_ERR_ALLOCATION;
        }

 #endif

        /* allocate sector size dependent structures */
 #if FATCACHE_ENABLE
        sz_volume_buffer = sz_max_sector * ( FATCACHE_SIZE + 2u ) \
                           + sizeof( t_CacheDsc ) * FATCACHE_SIZE * ( sz_max_sector / F_DEF_SECTOR_SIZE );
 #else
        sz_volume_buffer = sz_max_sector * 3u;
 #endif

 #if F_DIRCACHE
        sz_volume_buffer += vi->n_dircache_sectors * sz_max_sector;
 #endif

 #if SAFEFAT
        SAFEVOLUME
        {
  #if F_CLUSTERBUFFER

          /* p_cmdbuffer, p_direntry + 4 times S_FILE.buffer */
          sz_volume_buffer += sz_max_sector * 6u;
  #else

          /* like above plus p_dbuffer */
          sz_volume_buffer += sz_max_sector * 7u;
  #endif
        }
 #endif
      } /* if ( vi->p_volume_buffer == NULL ) */

      if ( ( vi->p_volume_buffer == NULL ) && ( ret == F_NO_ERROR ) )
      {
        vi->p_volume_buffer = psp_malloc( sz_volume_buffer );
        if ( vi->p_volume_buffer == NULL )
        {
          ret = F_ERR_ALLOCATION;
        }
        else
        {
          vi->sz_max_sector = sz_max_sector;
          p_buf = vi->p_volume_buffer;
          psp_memset( p_buf, 0, sz_volume_buffer );

 #if FATCACHE_ENABLE
          vi->fatcache.data = (unsigned char *)p_buf;
          p_buf = &p_buf[FATCACHE_SIZE * sz_max_sector];

          vi->fatcache.dsc = (t_CacheDsc *)p_buf;
          p_buf = &p_buf[sizeof( t_CacheDsc ) * FATCACHE_SIZE * ( sz_max_sector / F_DEF_SECTOR_SIZE )];
 #else
          vi->fat = (unsigned char *)p_buf;
          p_buf = &p_buf[sz_max_sector];
 #endif    /* #elif FATCACHE_ENABLE */

          vi->direntry = (unsigned char *)p_buf;
          p_buf = &p_buf[sz_max_sector];

          vi->sectorbuffer = (unsigned char *)p_buf;
          p_buf = &p_buf[sz_max_sector];

 #if F_DIRCACHE
          vi->dircache = (unsigned char *)p_buf;
          p_buf = &p_buf[vi->n_dircache_sectors * sz_max_sector];
 #endif

 #if SAFEFAT
          SAFEVOLUME
          {
            vi->safe.s_filedir.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];

            vi->safe.s_filecluster.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];

            vi->safe.s_cfo.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];

            vi->safe.s_cfn.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];

  #if !F_CLUSTERBUFFER
            vi->safe.p_dbuffer = p_buf;
            p_buf = &p_buf[sz_max_sector];
  #endif

            vi->safe.p_cmdbuffer = p_buf;
            p_buf = &p_buf[sz_max_sector];

            vi->safe.p_direntry = p_buf;
            p_buf = &p_buf[sz_max_sector];
          }
 #endif    /* SAFEFAT */
        } /* elif ( vi->p_volume_buffer == NULL ) */
      } /* if ( ( vi->p_volume_buffer == NULL ) && ( ret == F_NO_ERROR ) ) */
    }   /* if ( ret == F_NO_ERROR ) */

    if ( ret == F_NO_ERROR )
    {
      (void)F_MUTEX_GET( &p_filesystem->g_resfile_mutex );

      /* now we check if a new res_files[] array needs to be allocated */
      if ( p_filesystem->sz_max_sector < sz_max_sector )
      {
        if ( p_filesystem->res_files != NULL )
        {
          psp_free( p_filesystem->res_files );
          p_filesystem->res_files = NULL;
        }
      }

      if ( p_filesystem->res_files == NULL )
      {
 #if SAFEFAT
        p_buf = psp_malloc( ( sizeof( FN_FILEINT ) + sizeof( F_POS ) * WR_DATACACHE_SIZE + 3u * sz_max_sector ) * F_RES_FILES );
 #else
        p_buf = psp_malloc( ( sizeof( FN_FILEINT ) + sizeof( F_POS ) * WR_DATACACHE_SIZE + sz_max_sector ) * F_RES_FILES );
 #endif

        if ( p_buf != NULL )
        {
          /* set up reserved files */
          p_filesystem->res_files = (FN_FILEINT *)p_buf;
          p_buf = &p_buf[sizeof( FN_FILEINT ) * F_RES_FILES];

          /* set up reserved files' buffers */
          for ( idx = 0u ; idx < F_RES_FILES ; idx++ )
          {
            p_filesystem->res_files[idx].data = (unsigned char *)p_buf;
            p_buf = &p_buf[sz_max_sector];

            p_filesystem->res_files[idx].WrDataCache.pos = (F_POS *)p_buf;
            p_buf = &p_buf[sizeof( F_POS ) * WR_DATACACHE_SIZE];

 #if SAFEFAT
            p_filesystem->res_files[idx].s_cfo.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];

            p_filesystem->res_files[idx].s_cfn.buffer = (uint8_t *)p_buf;
            p_buf = &p_buf[sz_max_sector];
 #endif
          }

          p_filesystem->sz_max_sector = sz_max_sector;
        } /* if( p_buf != NULL ) */
      }   /* if( p_filesystem->res_files == NULL ) */

      (void)F_MUTEX_PUT( &p_filesystem->g_resfile_mutex );
      if ( p_filesystem->res_files == NULL )
      {
        ret = F_ERR_ALLOCATION;
      }
    } /* if ( ret == F_NO_ERROR ) */

#endif /* USE_MALLOC */

    if ( ret == F_NO_ERROR )
    {
#if FATCACHE_ENABLE
      vi->fatcache.N = 0;
      vi->fatcache.Npos = 0;
      for ( idx = 0u ; idx < FATCACHE_SIZE * ( vi->sz_max_sector / F_DEF_SECTOR_SIZE ) ; idx++ )
      {
        ( vi->fatcache.dsc + idx )->modified = 0;
      }

#endif
#if F_DIRCACHE
      vi->dircache_start = (unsigned long)-1;
#endif

      /* read boot record */
      ret = _f_readbootrecord( vi );


      /* don't return F_ERR_NOTFORMATTED if there are partitions but the
       * requested one wasn't found
       * otherwise return F_ERR_NOTFORMATTED to signal that te volume can be
       * formatted */
      if ( ( ret != F_NO_ERROR ) && ( ret != F_ERR_NOTSUPPSECTORSIZE )
          && !( ( vi->partition > 0 ) && ( ret == F_ERR_INVALIDMEDIA ) ) )
      {
        vi->mediatype = F_UNKNOWN_MEDIA;
        ret = F_ERR_NOTFORMATTED;
      }
    } /* if ( ret == F_NO_ERROR ) */

#if USE_MALLOC && SAFEFAT && F_CLUSTERBUFFER
    if ( ret == F_NO_ERROR )
    {
      SAFEVOLUME
      {
        sz_volume_buffer = vi->sz_max_sector * (uint32_t)vi->bootrecord.sector_per_cluster;
        if ( ( vi->safe.sz_dbuffer < sz_volume_buffer ) || ( vi->safe.p_dbuffer == NULL ) )
        {
          if ( vi->safe.p_dbuffer != NULL )
          {
            (void)psp_free( vi->safe.p_dbuffer );
            vi->safe.sz_dbuffer = 0u;
          }

          vi->safe.p_dbuffer = psp_malloc( sz_volume_buffer );
          if ( vi->safe.p_dbuffer == NULL )
          {
            ret = F_ERR_ALLOCATION;
          }
          else
          {
            vi->safe.sz_dbuffer = sz_volume_buffer;
          }
        }

        vi->safe.n_dbuffer_secs = (uint32_t)vi->bootrecord.sector_per_cluster;
      }
    } /* if ( ret == F_NO_ERROR ) */

#endif /* #if USE_MALLOC && SAFEFAT && F_CLUSTERBUFFER */

    if ( ret == F_NO_ERROR )
    {
      ret = _f_inc_mount_count();
    }

    if ( ret == F_NO_ERROR )
    {
      _f_buildsectors( vi );

#if FATBITFIELD_ENABLE
      if ( vi->fatbitfield )
      {
        psp_free( vi->fatbitfield );
        vi->fatbitfield = 0;
      }

      if ( vi->mediatype == F_FAT32_MEDIA )
      {
        vi->fatbitfield = (unsigned char *)psp_malloc( ( vi->firstfat.num + 7 ) >> 3 );    /* number of sec / 8*/
        if ( vi->fatbitfield == NULL )
        {
          ret = F_ERR_ALLOCATION;
        }
        else
        {
          /* there is free sectors in all fatsector, this is at startup */
          (void)psp_memset( vi->fatbitfield, 0, ( vi->firstfat.num + 7 ) >> 3 );
        }
      }
    } /* if ( ret == F_NO_ERROR ) */

    if ( ret == F_NO_ERROR )
    {
#endif  /* if FATBITFIELD_ENABLE */

      if ( drvstate & F_ST_WRPROTECT )
      {
        vi->state = F_STATE_WORKING_WP;
      }
      else
      {
        vi->state = F_STATE_WORKING;
      }

#if SAFEFAT
      SAFEVOLUME
      {
        ret = safe_poweron( vi );

        if ( ret != F_NO_ERROR )
        {
          vi->state = F_STATE_NEEDMOUNT;
        }
      }
#endif
    } /* if ( ret == F_NO_ERROR ) */
  }   /* if ( ( ret == F_NO_ERROR ) && ( need_mount != 0u ) ) */

  return ret;
} /* _f_getvolume */


/****************************************************************************
 *
 * fn_createdriver
 *
 * Creating a driver, it calls driver init function
 *
 * INPUTS
 *
 * fm - multi structure
 * driver - where to store created driver
 * driver_init - driver init function
 * driver_param - parameter to pass to driver init
 *
 * RETURNS
 *
 * error code or zero if successful
 * *driver is always valid if the function returns successfully
 *
 ***************************************************************************/
int fn_createdriver ( F_MULTI * fm, F_DRIVER * * driver, F_DRIVERINIT driver_init, unsigned long driver_param )
{
#if !USE_MALLOC
  int        vcou;
#endif
  F_VOLUME * p_vi;

  if ( !driver_init )
  {
    return fn_setlasterror( fm, F_ERR_INITFUNC );
  }

  /* calling driver init function */
  *driver = driver_init( driver_param );
  if ( !( *driver ) )
  {
    return fn_setlasterror( fm, F_ERR_INITFUNC );
  }

  /* check if this is a new driver */
#if USE_MALLOC

  (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );
  p_vi = p_filesystem->p_volumes;
  while ( p_vi != NULL )
  {
    if ( p_vi->driver == *driver )
    {
      break;
    }

    p_vi = p_vi->p_next;
  }

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

  if ( p_vi != NULL )
  {
    return fn_setlasterror( fm, F_ERR_DUPLICATED );     /* a volume uses the same driver */
  }

#else /* #if USE_MALLOC */

  for ( vcou = 0 ; vcou < FN_MAXVOLUME ; vcou++ )
  {
    p_vi = &p_filesystem->volumes[vcou];

    if ( p_vi->driver == *driver )
    {
      return fn_setlasterror( fm, F_ERR_DUPLICATED );   /* a volume uses the same driver */
    }
  }

#endif /* #else USE_MALLOC */

  /* set as separated driver */
  ( *driver )->separated = 1;


  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_createdriver( ... ) */


/****************************************************************************
 *
 * fn_initvolume
 *
 * initiate a volume, this function has to be called 1st to set physical
 * driver function to a given volume
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver_init - driver init function
 * driver_param - parameter to pass to driver init
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_initvolume ( F_MULTI * fm, int drvnumber, F_DRIVERINIT driver_init, unsigned long driver_param )
{
  F_DRIVER * driver;
  int        ret;

#if USE_MALLOC

  if ( drvnumber < 0 )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  if ( _f_get_pvol( fm, drvnumber, NULL, 0u ) == 0u )
  {
    /* volume already exists */
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

#else /* #if USE_MALLOC */

  F_VOLUME * vi;

  if ( ( drvnumber < 0 ) || ( drvnumber >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  vi = &p_filesystem->volumes[drvnumber];
  if ( vi->state != F_STATE_NONE )
  {
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

#endif /* #else USE_MALLOC */

  if ( fn_createdriver( fm, &driver, driver_init, driver_param ) )
  {
    return fn_setlasterror( fm, F_ERR_INITFUNC );
  }

  /* fn_createdriver( ) returned successfully, driver pointer is valid */
  /* driver is not separated */
  driver->separated = 0;

  /* init volume as partition 0 as default partition */
  ret = fn_initvolumepartition( fm, drvnumber, driver, 0 );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_initvolume( ... ) */


#if ( SAFEFAT && NONSAFEFAT )

int fn_initvolume_nonsafe ( F_MULTI * fm, int drvnumber, F_DRIVERINIT driver_init, unsigned long driver_param )
{
  F_DRIVER * driver;
  int        ret;

 #if USE_MALLOC

  if ( drvnumber < 0 )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  if ( _f_get_pvol( fm, drvnumber, NULL, 0u ) == 0u )
  {
    /* volume already exists */
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

 #else /* #if USE_MALLOC */

  F_VOLUME * vi;

  if ( ( drvnumber < 0 ) || ( drvnumber >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  vi = &p_filesystem->volumes[drvnumber];
  if ( vi->state != F_STATE_NONE )
  {
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

 #endif /* #if USE_MALLOC */

  if ( fn_createdriver( fm, &driver, driver_init, driver_param ) )
  {
    return fn_setlasterror( fm, F_ERR_INITFUNC );
  }

  /* check if driver exist */
  if ( !driver )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  /* driver is not separated */
  driver->separated = 0;

  /* init volume as partition 0 as default partition */
  ret = fn_initvolumepartition_nonsafe( fm, drvnumber, driver, 0 );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_initvolume_nonsafe( ... ) */

#endif /* if ( SAFEFAT && NONSAFEFAT ) */


/****************************************************************************
 *
 * fn_releasedriver
 *
 * releasing a driver
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * driver - driver structure
 *
 * RETURNS
 *
 * errorcode
 *
 ***************************************************************************/
int fn_releasedriver ( F_MULTI * fm, F_DRIVER * driver )
{
#if USE_MALLOC
  F_VOLUME * p_vi;
  int        ret;

  ret = F_NO_ERROR;
  if ( driver != NULL )
  {
    (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );
    p_vi = p_filesystem->p_volumes;
    while ( p_vi != NULL )
    {
      if ( p_vi->driver == driver )
      {
        (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );
        ret = fn_delvolume( fm, (int)p_vi->drivenum );
        (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );
        if ( ret != F_NO_ERROR )
        {
          break;
        }
        else
        {
          p_vi = p_filesystem->p_volumes;
        }
      }
      else
      {
        p_vi = p_vi->p_next;
      }
    } /* while( p_vi != NULL ) */

    if ( ( ret == F_NO_ERROR ) && ( driver->release != NULL ) )
    {
      driver->release( driver );
    }

    (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );
  }

  return fn_setlasterror( fm, ret );

#else /* #if USE_MALLOC */

  if ( driver )
  {
    int  drvcou;

    /* delete all volumes belonging to this driver */
    for ( drvcou = 0 ; drvcou < FN_MAXVOLUME ; drvcou++ )
    {
      F_VOLUME * vi = &p_filesystem->volumes[drvcou];
      if ( vi->driver == driver )
      {
        int  ret = fn_delvolume( fm, drvcou );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        /* detach driver */
        vi->driver = 0;
      }
    }

    /* releasing the driver */
    if ( driver->release )
    {
      driver->release( driver );
    }
  }

  return fn_setlasterror( fm, F_NO_ERROR );

#endif /* #else USE_MALLOC */
} /* fn_releasedriver( ... ) */


/****************************************************************************
 *
 * fn_initvolumepartition_sub
 *
 * Does the real volume initialization, called by fn_initvolumepartition() and
 * fn_initvolumepartition_nonsafe()
 *
 * INPUTS
 *
 * vi - volume pointer
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver - driver to be used for this volume
 * partition - selected partition on the drive
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int fn_initvolumepartition_sub ( F_VOLUME * vi, F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition )
{
  int  ret;

#if USE_MALLOC
  F_VOLUME     * p_vol_prev;
  F_VOLUME     * p_vol_next;
 #if USE_TASK_SEPARATED_CWD
  F_MULTI      * p_multi;
  F_MULTI_VOLS * p_cwd;
  F_MULTI_VOLS * p_cwd_prev;
  F_MULTI_VOLS * p_cwd_new;
 #endif
#endif

#if !USE_MALLOC
  if ( vi->state != F_STATE_NONE )
  {
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

#endif

  /* creating mutex */
  ret = F_MUTEX_CREATE( &vi->mutex );
  if ( ret )
  {
#if USE_MALLOC
    (void)psp_free( vi );
#endif
    return fn_setlasterror( fm, F_ERR_INITFUNC );
  }

  vi->state = F_STATE_NONE;
  vi->partition = partition;    /* set partition */
  vi->driver = driver;          /* set driver to the volume */

#if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 )
  vi->task_id_valid = 0u;
#endif

#if FATBITFIELD_ENABLE
  vi->fatbitfield = 0;
#endif

#if USE_MALLOC


  /* now we append the new F_VOLUME structure to the p_volumes list
   * we keep the list sorted */
  ret = F_NO_ERROR;
  (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );
  p_vol_next = p_filesystem->p_volumes;
  p_vol_prev = NULL;
  while ( p_vol_next != NULL )
  {
    if ( (int)p_vol_next->drivenum >= drvnumber )
    {
      if ( (int)p_vol_next->drivenum == drvnumber )
      {
        ret = F_ERR_DRVALREADYMNT;
      }

      break;
    }

    p_vol_prev = p_vol_next;
    p_vol_next = p_vol_next->p_next;
  }

  if ( ret == F_NO_ERROR )
  {
    vi->drivenum = (uint32_t)drvnumber;

    if ( p_vol_prev != NULL )
    {
      p_vol_prev->p_next = vi;
    }
    else
    {
      /* this is the 1st element in the list */
      p_filesystem->p_volumes = vi;
    }

    vi->p_next = p_vol_next;
    if ( p_vol_next == NULL )
    {
      /* we note the highest index */
      p_filesystem->max_volumes = drvnumber + 1;
    }

 #if USE_TASK_SEPARATED_CWD

    /* now we add the new volume's CWD to each of the active tasks */
    p_multi = g_multi;

    /* outer loop - cycle through existing tasks */
    while ( ( p_multi != NULL ) && ( ret == F_NO_ERROR ) )
    {
      p_cwd = p_multi->f_vols;
      p_cwd_prev = NULL;

      /* skip all the volumes the number of which is less than drvnumber */
      while ( p_cwd != NULL )
      {
        if ( p_cwd->drivenum >= (uint32_t)drvnumber )
        {
          break;
        }

        p_cwd_prev = p_cwd;
        p_cwd = p_cwd->p_next;
      }

      if ( ( p_cwd != NULL ) && ( p_cwd->drivenum == (uint32_t)drvnumber ) )
      {
        p_cwd->cwd[0] = 0;
      }
      else
      {
        p_cwd_new = (F_MULTI_VOLS *)psp_malloc( sizeof( F_MULTI_VOLS ) );
        if ( p_cwd_new == NULL )
        {
          ret = F_ERR_ALLOCATION;
          break;
        }

        p_cwd_new->drivenum = (uint32_t)drvnumber;
        p_cwd_new->cwd[0] = 0;
        if ( p_cwd != NULL )
        {
          /* p_cwd points to a volume the number of which is bigger than drvnumber
           * we insert p_cwd_new before p_cwd */
          p_cwd_new->p_next = p_cwd;
        }
        else
        {
          /* we're at the end of the list */
          p_cwd_new->p_next = NULL;
        }

        if ( p_cwd_prev != NULL )
        {
          p_cwd_prev->p_next = p_cwd_new;
        }
        else
        {
          p_multi->f_vols = p_cwd_new;
        }
      } /* else( found the exact volume ) */

      p_multi = p_multi->p_next;
    } /* outer loop */

 #endif /* #if USE_TASK_SEPARATED_CWD */
  } /* if( ret == F_NO_ERROR ) */

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

  if ( ret != F_NO_ERROR )
  {
    (void)psp_free( vi );
    return fn_setlasterror( fm, F_ERR_DRVALREADYMNT );
  }

#endif /* #if USE_MALLOC */

  /* remove changed bit on removable devices */
  (void)_f_checkstatus( vi, 0 );

  vi->state = F_STATE_NEEDMOUNT;

  ret = _f_getvolume( fm, drvnumber, 0 );

/*  if (!ret && p_filesystem->volumes[fm->curdrive].state==F_STATE_NONE) fm->curdrive=drvnumber; */

  return fn_setlasterror( fm, ret );
} /* fn_initvolumepartition_sub */


#if USE_MALLOC


/****************************************************************************
 *
 * fn_initvolumepartition
 *
 * initialize a volume, this function has to be called 1st to set physical
 * driver function to a given volume and a given partition
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver - driver to be used for this volume
 * partition - selected partition on the drive
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_initvolumepartition ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition )
{
  F_VOLUME * p_vi;
  int        ret;

  ret = F_NO_ERROR;

  if ( drvnumber >= 0 )
  {
    if ( _f_get_pvol( fm, drvnumber, &p_vi, 0u ) == 0u )
    {
      ret = F_ERR_DRVALREADYMNT;
    }
  }
  else
  {
    ret = F_ERR_INVALIDDRIVE;
  }

  if ( ret == F_NO_ERROR )
  {
    p_vi = (F_VOLUME *)psp_malloc( sizeof( F_VOLUME ) );
    if ( p_vi == NULL )
    {
      ret = F_ERR_ALLOCATION;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    psp_memset( p_vi, 0u, sizeof( F_VOLUME ) );
 #if SAFEFAT
    p_vi->safe.state |= S_SAFE_VOLUME;
 #endif
    ret = fn_initvolumepartition_sub( p_vi, fm, drvnumber, driver, partition );
  }
  else
  {
    fn_setlasterror_noret( fm, ret );
  }

  return ret;
} /* fn_initvolumepartition */


 #if ( SAFEFAT && NONSAFEFAT )


/****************************************************************************
 *
 * fn_initvolumepartition_nonsafe
 *
 * initialize a volume in non-safe mode, this function has to be called 1st
 * to set physical driver function to a given volume and a given partition
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver - driver to be used for this volume
 * partition - selected partition on the drive
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_initvolumepartition_nonsafe ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition )
{
  F_VOLUME * p_vi;
  int        ret;

  ret = F_NO_ERROR;

  if ( drvnumber >= 0 )
  {
    if ( _f_get_pvol( fm, drvnumber, &p_vi, 0u ) == 0u )
    {
      ret = F_ERR_DRVALREADYMNT;
    }
  }
  else
  {
    ret = F_ERR_INVALIDDRIVE;
  }

  if ( ret == F_NO_ERROR )
  {
    p_vi = (F_VOLUME *)psp_malloc( sizeof( F_VOLUME ) );
    if ( p_vi == NULL )
    {
      ret = F_ERR_ALLOCATION;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    psp_memset( p_vi, 0u, sizeof( F_VOLUME ) );
    p_vi->safe.state &= ~S_SAFE_VOLUME;
    ret = fn_initvolumepartition_sub( p_vi, fm, drvnumber, driver, partition );
  }
  else
  {
    fn_setlasterror_noret( fm, ret );
  }

  return ret;
} /* fn_initvolumepartition_nonsafe */

 #endif /* #if ( SAFEFAT && NONSAFEFAT ) */

#else /* #if USE_MALLOC */


/****************************************************************************
 *
 * fn_initvolumepartition
 *
 * initialize a volume, this function has to be called 1st to set physical
 * driver function to a given volume and a given partition
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver - driver to be used for this volume
 * partition - selected partition on the drive
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_initvolumepartition ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition )
{
  F_VOLUME * vi;

  if ( ( drvnumber < 0 ) || ( drvnumber >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  vi = &p_filesystem->volumes[drvnumber];

 #if SAFEFAT
  vi->safe.state |= S_SAFE_VOLUME;
 #endif

  return fn_initvolumepartition_sub( vi, fm, drvnumber, driver, partition );
} /* fn_initvolumepartition */

 #if ( SAFEFAT && NONSAFEFAT )


/****************************************************************************
 *
 * fn_initvolumepartition_nonsafe
 *
 * initialize a volume in non-safe mode, this function has to be called 1st
 * to set physical driver function to a given volume and a given partition
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - which drive need to be initialized
 * driver - driver to be used for this volume
 * partition - selected partition on the drive
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_initvolumepartition_nonsafe ( F_MULTI * fm, int drvnumber, F_DRIVER * driver, int partition )
{
  F_VOLUME * vi;

  if ( ( drvnumber < 0 ) || ( drvnumber >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

  vi = &p_filesystem->volumes[drvnumber];

  vi->safe.state &= ~S_SAFE_VOLUME;

  return fn_initvolumepartition_sub( vi, fm, drvnumber, driver, partition );
}

 #endif /* if ( SAFEFAT && NONSAFEFAT ) */

#endif /* #elif USE_MALLOC */


/****************************************************************************
 *
 * fn_checkvolume
 *
 * Checking a volume about its state
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - number of drive to check
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_checkvolume ( F_MULTI * fm, int drvnumber )
{
  return fn_setlasterror( fm, _f_getvolume( fm, drvnumber, 0 ) );
}


/****************************************************************************
 *
 * fn_delvolume
 *
 * Deletes a previously initialized volume.
 *
 * INPUTS
 *
 * fm - multi structure
 * drvnumber - number of drive to delete
 *
 * RETURNS
 *
 * errorcode
 *
 ***************************************************************************/
int fn_delvolume ( F_MULTI * fm, int drvnumber )
{
  int        rc = F_NO_ERROR;
  F_DRIVER * p_driver;
  F_VOLUME * vi;

#if USE_MALLOC
  F_VOLUME * p_vol_prev;
#endif

  if ( ( drvnumber < 0 ) || ( drvnumber >= FN_MAXVOLUME ) )
  {
    rc = F_ERR_INVALIDDRIVE;
  }
  else
  {
#if USE_MALLOC
    vi = NULL;
    rc = _f_get_pvol( fm, drvnumber, &vi, 1u );
#else
    vi = &p_filesystem->volumes[drvnumber];
    rc = _f_mutex_get( fm, vi );
#endif

    if ( rc )
    {
      return fn_setlasterror( fm, rc );
    }

    if ( vi->state != F_STATE_NONE )
    {
      /* close files belong to this drive */
      _f_close_drive_files( drvnumber );

#if SAFEFAT
      SAFEVOLUME
      {
        (void)safe_fix_filelengths( vi );
      }
#endif

      /* set status back to none, volume is not working from this point */
      vi->state = F_STATE_NONE;

#if FATCACHE_ENABLE
      rc = _f_fatcache_flush( vi );
#endif

#if F_VOLNAME_SUPPORT
      vi->a_volname[0] = 0;
#endif
    } /* if ( vi->state != F_STATE_NONE ) */

    /* we'll need this later */
    p_driver = vi->driver;
    vi->driver = NULL;

    /* remove reference from fm */
#if USE_MALLOC
    fm->p_vi = NULL;
#else
    fm->pmutex = 0;
#endif

#if FATBITFIELD_ENABLE
    if ( vi->fatbitfield )
    {
      psp_free( vi->fatbitfield );
      vi->fatbitfield = 0;
    }

#endif

    /* delete mutex */
    (void)F_MUTEX_PUT( &vi->mutex );  /* this would allow another blocked task to run but vi->state is already F_STATE_NONE */
    (void)F_MUTEX_DELETE( &vi->mutex );

#if USE_MALLOC

    /* now we remove vi from the p_volumes list */
    (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );

    rc = F_ERR_INVALIDDRIVE;
    vi = p_filesystem->p_volumes;
    p_vol_prev = NULL;
    while ( vi != NULL )
    {
      if ( (int)vi->drivenum == drvnumber )
      {
        break;
      }

      p_vol_prev = vi;
      vi = vi->p_next;
    }

    if ( vi != NULL )
    {
      if ( p_vol_prev != NULL )
      {
        p_vol_prev->p_next = vi->p_next;
        if ( vi->p_next == NULL )
        {
          /* we've just deleted the last item -> update the highest index */
          p_filesystem->max_volumes = (int)p_vol_prev->drivenum + 1;
        }
      }
      else
      {
        p_filesystem->p_volumes = vi->p_next;
        if ( vi->p_next == NULL )
        {
          p_filesystem->max_volumes = 0;
        }
      }

      rc = F_NO_ERROR;
    } /* if( vi != NULL ) */

    (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

    /* free up allocated buffers */
    if ( vi->p_volume_buffer != NULL )
    {
      (void)psp_free( vi->p_volume_buffer );
    }

 #if SAFEFAT && F_CLUSTERBUFFER
    if ( vi->safe.p_dbuffer != NULL )
    {
      (void)psp_free( vi->safe.p_dbuffer );
    }

 #endif

    (void)psp_free( vi );

#endif /* #if USE_MALLOC */

    if ( p_driver )
    {
#if !USE_MALLOC

      /* simply detach driver */
      vi->driver = 0;
#endif

      /* if driver is not separated from volume, then release it as well */
      if ( !p_driver->separated )
      {
        if ( fn_releasedriver( fm, p_driver ) && ( rc == F_NO_ERROR ) )
        {
          rc = F_ERR_INITFUNC;
        }
      }
    } /* if ( p_driver ) */
  }

  return fn_setlasterror( fm, rc );
} /* fn_delvolume( ... ) */


/****************************************************************************
 *
 * fn_get_volume_count
 *
 * Returns the number of mounted volumes
 *
 * INPUTS
 *
 * fm - multi structure
 *
 * RETURNS
 *
 * number of mounted volumes
 *
 ***************************************************************************/
int fn_get_volume_count ( F_MULTI * fm )
{
  int        rc = 0;
  F_VOLUME * vi;

#if USE_MALLOC

  (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );

  vi = p_filesystem->p_volumes;
  while ( vi != NULL )
  {
    if ( ( vi->state != F_STATE_NONE ) && ( vi->state != F_STATE_NEEDMOUNT ) )
    {
      ++rc;
    }

    vi = vi->p_next;
  }

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

#else /* #if USE_MALLOC */

  int  i;

  for ( i = 0 ; i < FN_MAXVOLUME ; i++ )
  {
    vi = &p_filesystem->volumes[i];
    if ( ( vi->state != F_STATE_NONE ) && ( vi->state != F_STATE_NEEDMOUNT ) )
    {
      ++rc;
    }
  }

#endif /* #else USE_MALLOC */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return rc;
} /* fn_get_volume_count */


/****************************************************************************
 *
 * fn_get_volume_list
 *
 * get active volume list. It puts into the given buffer the active volumes
 * number
 *
 * INPUTS
 *
 * fm - multi structure
 * buf - where function puts active volumes number,
 *       buf size must be at least FN_MAXVOLUME integers
 *
 * RETURNS
 *
 * number of mounted volumes
 *
 ***************************************************************************/
int fn_get_volume_list ( F_MULTI * fm, int * buf )
{
  int        rc = 0;
  F_VOLUME * vi;

#if USE_MALLOC

  (void)F_MUTEX_GET( &p_filesystem->g_vol_mutex );

  vi = p_filesystem->p_volumes;
  while ( vi != NULL )
  {
    if ( ( vi->state != F_STATE_NONE ) && ( vi->state != F_STATE_NEEDMOUNT ) )
    {
      ++rc;
      *buf++ = (int)vi->drivenum;
    }

    vi = vi->p_next;
  }

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

#else /* #if USE_MALLOC */

  int  i;

  for ( i = 0 ; i < FN_MAXVOLUME ; i++ )
  {
    vi = &p_filesystem->volumes[i];
    if ( ( vi->state != F_STATE_NONE ) && ( vi->state != F_STATE_NEEDMOUNT ) )
    {
      ++rc;
      *buf++ = i;
    }
  }

#endif /* #else USE_MALLOC */

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return rc;
} /* fn_get_volume_list */


/****************************************************************************
 *
 * _f_clustertopos
 *
 * convert a cluster position into physical sector position
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - original cluster position
 * pos - position structure to fills the position
 *
 ***************************************************************************/
void _f_clustertopos ( const F_VOLUME * vi, unsigned long cluster, F_POS * pos )
{
  pos->prevcluster = pos->cluster;
  pos->cluster = cluster;

  if ( !cluster )
  {
    unsigned long  sectorcou = vi->root.num;
    pos->sector = vi->root.sector;
    pos->sectorend = pos->sector + sectorcou;
  }
  else
  {
    pos->sector = _getsectorfromcluster( vi, pos->cluster );
    pos->sectorend = pos->sector + vi->bootrecord.sector_per_cluster;
  }

  /* if invalid cluster then disable it to use */
  if ( cluster >= F_CLUSTER_RESERVED )
  {
    pos->sectorend = 0;
  }

  pos->sectorbegin = pos->sector;

  pos->pos = 0;
} /* _f_clustertopos */


/****************************************************************************
 *
 * _f_prepareformat
 *
 * preparing boot record for formatting, it sets and calculates values
 *
 * INPUTS
 *
 * phy - media physical descriptor
 * f_bootrecord - which bootrecord need to be prepare
 * number_of_hidden_sectors - where boot record starts
 * fattype - one of this definitions F_FAT12_MEDIA,F_FAT16_MEDIA,F_FAT32_MEDIA
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_prepareformat ( const F_VOLUME * vi, F_BOOTRECORD * f_bootrecord, long fattype )
{
  if ( !vi->sectornum )
  {
    return F_ERR_INVALIDSECTOR;
  }

  f_bootrecord->jump_code[0] = 0xeb;    /* standard jump instruction at start! */
  f_bootrecord->jump_code[1] = 0x3c;
  f_bootrecord->jump_code[2] = 0x90;

  (void)psp_memcpy( f_bootrecord->OEM_name, OEM_NAME, 8 ); /* Set OEM_NAME for Media */
  if ( vi->phy.bytes_per_sector > vi->sz_max_sector )
  {
    return F_ERR_NOTSUPPSECTORSIZE;
  }

  f_bootrecord->bytes_per_sector = vi->phy.bytes_per_sector;      /* force setting bytes per sector for the Media */

  f_bootrecord->number_of_FATs = 2;    /* minimum 2 Fat for safety reason */

  if ( fattype != F_FAT32_MEDIA )
  {
    f_bootrecord->reserved_sectors = 1;    /* reserved for boot record */

    if ( vi->sectornum <= 64 )
    {
      f_bootrecord->max_root_entry = 64;      /* maximum number of directory entry in root */
    }
    else if ( vi->sectornum <= 128 )
    {
      f_bootrecord->max_root_entry = 128;      /* maximum number of directory entry in root */
    }
    else
    {
      f_bootrecord->max_root_entry = 512;      /* maximum number of directory entry in root */
    }
  }
  else
  {
    f_bootrecord->reserved_sectors = 32 + 4; /* reserve some sector at start */
    f_bootrecord->max_root_entry = 0;        /* in fat32 root directory is chained as subdirectory! */
  }

  f_bootrecord->media_descriptor = vi->phy.media_descriptor; /* set media descriptor */

  f_bootrecord->sector_per_Track = vi->phy.sector_per_track;
  f_bootrecord->number_of_heads = vi->phy.number_of_heads;

  f_bootrecord->number_of_hidden_sectors = vi->sectorstart; /* if this is not partioned */
  f_bootrecord->logical_drive_num = 0;

  f_bootrecord->extended_signature = 0x29;

  (void)psp_memcpy( f_bootrecord->volume_name, "NO LABEL   ", 11 ); /* Set NO LABEL for media */

  f_bootrecord->executable_marker[0] = 0x55;     /* set sector end */
  f_bootrecord->executable_marker[1] = 0xaa;

  f_bootrecord->serial_number = psp_getrand( f_bootrecord->serial_number ^ vi->sectornum ); /* Serial number is a random number for Media*/


  if ( ( vi->sectornum < 0x10000UL ) && ( fattype != F_FAT32_MEDIA ) )
  {
    /* check if number of sectors fit in 16 bits */
    f_bootrecord->number_of_sectors_less32 = (unsigned short)( vi->sectornum );
    f_bootrecord->number_of_sectors = 0;
  }
  else
  {
    /* This is also default on FAT32 */
    f_bootrecord->number_of_sectors_less32 = 0;
    f_bootrecord->number_of_sectors = vi->sectornum;
  }

  if ( fattype == F_FAT12_MEDIA )
  {
    f_bootrecord->sector_per_cluster = 1;
    while ( f_bootrecord->sector_per_cluster )
    {     /* try FAT12 */
      if ( vi->sectornum / f_bootrecord->sector_per_cluster < F_FAT12_MAX_CLUSTER )
      {
        break;
      }

      f_bootrecord->sector_per_cluster <<= 1;
    }

    if ( !f_bootrecord->sector_per_cluster )
    {
      return F_ERR_MEDIATOOLARGE;                                          /* fat12 cannot be there */
    }
  }
  else if ( fattype == F_FAT16_MEDIA )
  {
    f_bootrecord->sector_per_cluster = 1;
    while ( f_bootrecord->sector_per_cluster )
    {     /* try FAT16 */
      if ( vi->sectornum / f_bootrecord->sector_per_cluster < F_FAT16_MAX_CLUSTER )
      {
        break;
      }

      f_bootrecord->sector_per_cluster <<= 1;
    }

    if ( !f_bootrecord->sector_per_cluster )
    {
      return F_ERR_MEDIATOOLARGE;                                          /* fat16 cannot be there */
    }
  }
  else if ( fattype == F_FAT32_MEDIA )
  {
    unsigned int  i;
    for ( i = 0 ; i<( sizeof( FAT32_CS ) / sizeof( t_FAT32_CS ) ) - 1 && vi->sectornum>FAT32_CS[i].max_sectors ; i++ )
    {
    }

    f_bootrecord->sector_per_cluster = FAT32_CS[i].sector_per_cluster;
  }
  else
  {
    return F_ERR_INVFATTYPE;
  }

  if ( f_bootrecord->sector_per_cluster )
  {
    long           secpercl = f_bootrecord->sector_per_cluster;
    long           nfat = f_bootrecord->number_of_FATs;
    uint32_t       roots, entry_per_sector;
    unsigned long  fatsec;

    entry_per_sector = (uint32_t)vi->phy.bytes_per_sector / sizeof( F_DIRENTRY );
    roots = ( (uint32_t)f_bootrecord->max_root_entry + entry_per_sector - 1u ) / entry_per_sector;

    if ( fattype == F_FAT12_MEDIA )
    {
      fatsec = (unsigned long)( 3 * ( ( ( vi->sectornum - f_bootrecord->reserved_sectors )
                                       - roots ) + 2 * secpercl ) );
      fatsec += ( 1024 * secpercl + 3 * nfat - 1 );
      fatsec /= ( 1024 * secpercl + 3 * nfat );

      f_bootrecord->sector_per_FAT = (unsigned short)( fatsec );

      /* align sectornumber to 4 */
      f_bootrecord->sector_per_FAT += 3;
      f_bootrecord->sector_per_FAT &= ~0x3u;
    }
    else if ( fattype == F_FAT16_MEDIA )
    {
      fatsec = (unsigned long)( ( ( vi->sectornum - f_bootrecord->reserved_sectors ) - roots )
                               + 2 * secpercl );
      fatsec += ( 256 * secpercl + nfat - 1 );
      fatsec /= ( 256 * secpercl + nfat );

      f_bootrecord->sector_per_FAT = (unsigned short)( fatsec );

      /* align sectornumber to 4 */
      f_bootrecord->sector_per_FAT += 3;
      f_bootrecord->sector_per_FAT &= ~0x3u;
    }
    else if ( fattype == F_FAT32_MEDIA )
    {
      fatsec = (unsigned long)( ( vi->sectornum - f_bootrecord->reserved_sectors ) + 2 * secpercl );
      fatsec += ( 128 * secpercl + nfat - 1 );
      fatsec /= ( 128 * secpercl + nfat );

      f_bootrecord->sector_per_FAT32 = (unsigned long)fatsec;
      f_bootrecord->sector_per_FAT = 0;

      f_bootrecord->extflags = 0;
      f_bootrecord->fsversion = 0;
      f_bootrecord->rootcluster = 2;
      f_bootrecord->fsinfo = 1;
      f_bootrecord->bkbootsec = 6;

      (void)psp_memset( (void *)( f_bootrecord->reserved ), 0, sizeof( f_bootrecord->reserved ) );

      /* align sectornumber to 4 */
      f_bootrecord->sector_per_FAT32 += 3;
      f_bootrecord->sector_per_FAT32 &= ~0x3u;
    }

    /* align Data start at 8K or cluster size align */
    {
      unsigned long  clustersize;
      unsigned long  datasector;
      unsigned long  remaining;

      clustersize = f_bootrecord->sector_per_cluster;
      clustersize *= f_bootrecord->bytes_per_sector;

      if ( clustersize < 8192 )
      {
        clustersize = 8192;
      }

      clustersize /= f_bootrecord->bytes_per_sector;

      /* calculate datsector start */
      datasector = f_bootrecord->reserved_sectors;
      datasector += f_bootrecord->number_of_hidden_sectors;

      if ( fattype == F_FAT32_MEDIA )
      {
        unsigned long  fatsectors;

        /* number if fatsectors */
        fatsectors = f_bootrecord->sector_per_FAT32;
        fatsectors *= f_bootrecord->number_of_FATs;

        /* calculate data sector start */
        datasector += fatsectors;
      }
      else
      {
        unsigned long  fatsectors;

        /* number if fatsectors */
        fatsectors = f_bootrecord->sector_per_FAT;
        fatsectors *= f_bootrecord->number_of_FATs;

        /* calculate data sector start */
        datasector += fatsectors;
        datasector += roots;
      }

      /* calculate reserved sector shifting */
      remaining =  datasector - ( datasector / clustersize ) * clustersize;

      if ( remaining )
      {
        remaining = clustersize - remaining;
        f_bootrecord->reserved_sectors += (unsigned short)remaining;
      }
    }

    return F_NO_ERROR;
  }

  return F_ERR_INVALIDMEDIA;
} /* _f_prepareformat */


/****************************************************************************
 *
 * _f_resetfatentries
 *
 * reset fat entries and write them
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_resetfatentries ( F_VOLUME * vi )
{
  unsigned char * ptr;
  unsigned char   cou;
  unsigned long   sector;
  unsigned long   seccou;

#if FATCACHE_ENABLE
  ptr = vi->fatcache.data;
#else
  ptr = vi->sectorbuffer;
#endif

  /* reset all bytes */
  (void)psp_memset( (void *)ptr, 0, vi->sz_max_sector );

  /* The 1st 2 entries in the FAT is always reserved */
  /* put media descriptor to the 1st byte */
  *ptr++ = vi->bootrecord.media_descriptor;

  if ( vi->mediatype == F_FAT12_MEDIA )
  {
    *ptr++ = 0xff;
    *ptr++ = 0xff;      /* fills 2 entries (2x12bit)*/
  }
  else if ( vi->mediatype == F_FAT16_MEDIA )
  {
    *ptr++ = 0xff;
    *ptr++ = 0xff;
    *ptr++ = 0xff;      /* fills 2 entries (2x16bit)*/
  }
  else if ( vi->mediatype == F_FAT32_MEDIA )
  {
    *ptr++ = 0xff;
    *ptr++ = 0xff;
    *ptr++ = 0xff;

    *ptr++ = 0xff;
    *ptr++ = 0xff;
    *ptr++ = 0xff;
    *ptr++ = 0xff;      /* fills 2 entries (2x32bit)*/

    *ptr++ = 0xf8;
    *ptr++ = 0xff;
    *ptr++ = 0xff;
    *ptr++ = 0x0f;      /* Root directory entry */
  }

  /* set back ptr to the buffer */
#if FATCACHE_ENABLE
  ptr = vi->fatcache.data;
#else
  ptr = vi->sectorbuffer;
#endif

  /* get the 1st FAT 1st sector*/
  sector = vi->firstfat.sector;

  /* write 1st entries of the FAT */
  for ( cou = 0 ; cou < vi->bootrecord.number_of_FATs ; cou++ )
  {
    int  ret = _f_writesector( vi, ptr, sector, 1 );

    if ( ret )
    {
      return ret;
    }

    sector += vi->firstfat.num;
  }

  /* write other FAT sectors if needed */
  if ( vi->firstfat.num )
  {
    unsigned long  lSectorWritten, lSectorTotal;

    /* reset all bytes */
#if FATCACHE_ENABLE
    (void)psp_memset( ptr, 0, FATCACHE_SIZE * vi->sz_max_sector );
#else
    (void)psp_memset( ptr, 0, vi->sz_max_sector );
#endif

    lSectorWritten = 0;
    lSectorTotal = vi->bootrecord.number_of_FATs * vi->firstfat.num;
    sector = vi->firstfat.sector;   /* get the 1st FAT 1st sector*/

    for ( cou = 0 ; cou < vi->bootrecord.number_of_FATs ; cou++ )
    {
      sector++;                          /* 1st FAT sector is already written */
      seccou = vi->firstfat.num - 1;     /* decreased by 1 */
      lSectorWritten++;


#if FATCACHE_ENABLE
      while ( seccou )
      {
        unsigned long  i;

        i = FATCACHE_SIZE;
        if ( i > seccou )
        {
          i = seccou;
        }

        if ( _f_writesector( vi, ptr, sector, (int)i ) )
        {
          return F_ERR_ONDRIVE;
        }

        sector += i;
        seccou -= i;
        lSectorWritten += i;
        if ( f_format_progress != NULL )
        {
          f_format_progress( lSectorWritten, lSectorTotal );
        }
      }

#else /* if FATCACHE_ENABLE */
      while ( seccou-- )
      {
        if ( _f_writesector( vi, ptr, sector++, 1 ) )
        {
          return F_ERR_ONDRIVE;
        }

        lSectorWritten++;
        if ( f_format_progress != NULL )
        {
          f_format_progress( lSectorWritten, lSectorTotal );
        }
      }

#endif /* if FATCACHE_ENABLE */
    }
  }

  return F_NO_ERROR;
} /* _f_resetfatentries */


/****************************************************************************
 *
 * _f_resetrootdir
 *
 * reset root directory entries and write them
 *
 * INPUTS
 *
 * vi - volume pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_resetrootdir ( F_VOLUME * vi )
{
  unsigned char * ptr = vi->sectorbuffer;
  unsigned long   sector, cou;

  /* reset all entries */
  (void)psp_memset( ptr, 0, vi->sz_max_sector );

  /* write all root directory sectors */
  sector = vi->root.sector;
  cou = vi->root.num;
  while ( cou-- )
  {   /* reset root direntries */
    int  ret = _f_writesector( vi, ptr, sector++, 1 );
    if ( ret )
    {
      return ret;
    }
  }

  return F_NO_ERROR;
} /* _f_resetrootdir */


/****************************************************************************
 *
 * _f_postformat
 *
 * erase fats, erase root directory, reset variables after formatting
 *
 * INPUTS
 *
 * vi - volume pointer
 * fattype - one of this definitions F_FAT12_MEDIA,F_FAT16_MEDIA,F_FAT32_MEDIA
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_postformat ( F_VOLUME * vi, long fattype )
{
  int  ret;

  _f_buildsectors( vi ); /* get sector positions */

  /* check if data sector is in valid range*/
  if ( ( vi->data.sector - vi->bootrecord.number_of_hidden_sectors ) >= vi->sectornum )
  {
    return F_ERR_MEDIATOOSMALL;
  }

  /* check if selected fattype is the proper*/
  if ( vi->mediatype != fattype )
  {
    return F_ERR_MEDIATOOSMALL;
  }

  /* set FAT name according to FAT type */
  if ( vi->mediatype == F_FAT12_MEDIA )
  {
    (void)psp_memcpy( vi->bootrecord.FAT_name, "FAT12   ", 8 );
  }
  else if ( vi->mediatype == F_FAT16_MEDIA )
  {
    (void)psp_memcpy( vi->bootrecord.FAT_name, "FAT16   ", 8 );
  }
  else if ( vi->mediatype == F_FAT32_MEDIA )
  {
    (void)psp_memcpy( vi->bootrecord.FAT_name, "FAT32   ", 8 );
  }
  else
  {
    return F_ERR_INVALIDMEDIA;
  }

  /* reset variables */
  vi->fatmodified = 0;
  vi->fatsector = (unsigned long)( -1 );
  vi->direntrysector = (unsigned long)( -1 );

  ret = _f_resetfatentries( vi );
  if ( ret )
  {
    return ret;
  }

  ret = _f_resetrootdir( vi );
  if ( ret )
  {
    return ret;
  }

  return _f_writebootrecord( vi );
} /* _f_postformat */


/****************************************************************************
 *
 * fn_createpartition_align
 *
 * creating aligned partition(s) on drive
 *
 * INPUTS
 *
 * fm - multistructure
 * p_drv - driver structure
 * n_pars - number of partitions in p_pars parameter
 * p_pars - partition descriptor, array of F_PARTITION elements
 * sec_align - align each partition to this number of sectors
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int32_t fn_createpartition_align ( F_MULTI * fm, F_DRIVER * p_drv, int32_t n_pars, const F_PARTITION * p_pars, int32_t sec_align )
{
#if !USE_MALLOC
  uint8_t   sectorbuffer[F_MAX_SECTOR_SIZE];
#else
  uint8_t * sectorbuffer;
  uint32_t  got_mutex;
#endif
  uint8_t * ptr;
  uint32_t  mbrsector;
  uint32_t  sectornum;
  uint32_t  real_sec_num;
  uint32_t  partstart;
  uint32_t  extpartstart;
  uint32_t  prevextstart;
  F_PHY     phy;
  uint32_t  parcou;
  int32_t   ret;
  uint8_t   extpar;

  ret = F_NO_ERROR;

  if ( ( p_drv == NULL ) || ( n_pars < 1 ) || ( sec_align < 1 ) )
  {
    ret = F_ERR_INVALIDDRIVE;
  }
  else
  {
    ret = _f_drvgetphy( p_drv, &phy );  /* get geometry */
  }

  if ( ret == F_NO_ERROR )
  {
    sectornum = phy.number_of_sectors;

    /* check if it fits */
    if ( sectornum < (uint32_t)sec_align )
    {
      ret = F_ERR_MEDIATOOSMALL;
    }
  }

#if USE_MALLOC

  got_mutex = 0u;
  if ( ret == F_NO_ERROR )
  {
    if ( F_MUTEX_GET( &g_fatmutex ) )
    {
      ret = F_ERR_BUSY;
    }
    else
    {
      got_mutex = 1u;
      _alloc_partition_buffer( (uint32_t)phy.bytes_per_sector );
      sectorbuffer = p_filesystem->p_partition_buffer;
      if ( sectorbuffer == NULL )
      {
        (void)F_MUTEX_PUT( &g_fatmutex );
        got_mutex = 0u;
        ret = F_ERR_ALLOCATION;
      }
    }
  }

#endif /* USE_MALLOC */

  if ( ret == F_NO_ERROR )
  {
    sectornum -= sec_align;
    parcou = 0u;
    mbrsector = 0u;
    partstart = sec_align;
    extpartstart = 0u;
    prevextstart = 0u;
    extpar = 0u;

    while ( ( ret == F_NO_ERROR ) && ( n_pars > 0 ) )
    {
      ptr = sectorbuffer;

      /* write zeros before partition table */
      ptr = _set8bitzero( 0x1be, ptr );

      /* Write partition table */
      for ( parcou = 0u ; ( parcou < 4u ) && ( ret == F_NO_ERROR ) ; parcou++ )
      {
        /* create empty BR or MBDR */
        sectorbuffer[0] = 0u;
        sectorbuffer[1] = 0u;
        sectorbuffer[0x1fe] = 0u;
        sectorbuffer[0x1ff] = 0u;

        /* 1st 2 bytes are zero and last byte is not 0x55aa that is ok */
        /* erase or write 1st sector into the new partition */
        ret = _f_drvwritesector( p_drv, sectorbuffer, extpartstart + partstart );
        if ( ret == F_NO_ERROR )
        {
          if ( ( parcou == 3u ) || ( extpar && ( parcou == 1u ) ) )
          {
            /* only 3 partition + an extended fits in primary */
            /* then only 1 partition + an extended fits in extended */

            /* create extended partition */
            *ptr++ = 0u;                                       /* non active partition */
            *ptr++ = 0xffu;                                    /* START H*/
            *ptr++ = 0xffu;                                    /* START S*/
            *ptr++ = 0xffu;                                    /* START C*/
            *ptr++ = (uint8_t)F_SYSIND_EXTDOS;                 /* SI */
            *ptr++ = 0xffu;                                    /* END H*/
            *ptr++ = 0xffu;                                    /* END S*/
            *ptr++ = 0xffu;                                    /* END C*/
            ptr = _set32bitl( partstart + prevextstart, ptr ); /* Start Sector */

            if ( !extpar )
            {
              ptr = _set32bitl( sectornum, ptr );       /* Num of Sectors */
            }
            else
            {
              ptr = _set32bitl( p_pars->secnum + sec_align, ptr );     /* Next partition size */
              prevextstart += partstart;
            }

            /* check if it is fit */
            if ( sectornum < (uint32_t)sec_align )
            {
              ret = F_ERR_MEDIATOOSMALL;
            }
            else
            {
              sectornum -= sec_align;
              extpartstart += partstart;          /* increase extended partition start */
              extpar = 1u;
              partstart = sec_align;              /* reset partition start */

              break;                /* no more entry after extended partition */
            }
          } /* if ( ( parcou == 3 ) || ( extpar && ( parcou == 1 ) ) ) */
          else
          {
            if ( p_pars->bootable )
            {
              *ptr++ = 0x80u;       /* active partition */
            }
            else
            {
              *ptr++ = 0u;          /* non active partition */
            }

            *ptr++ = 0xffu;                          /* START H*/
            *ptr++ = 0xffu;                          /* START S*/
            *ptr++ = 0xffu;                          /* START C*/
            *ptr++ = p_pars->system_indicator;       /* SI */
            *ptr++ = 0xffu;                          /* END H*/
            *ptr++ = 0xffu;                          /* END S*/
            *ptr++ = 0xffu;                          /* END C*/
            ptr = _set32bitl( partstart, ptr );      /* Start Sector */
            ptr = _set32bitl( p_pars->secnum, ptr ); /* Num of Sectors */

            real_sec_num = ( ( p_pars->secnum + sec_align - 1u ) / sec_align ) * sec_align; /* align it */
            partstart += real_sec_num;                                                      /* goto next partition */

            /* check if it is fit */
            if ( sectornum < real_sec_num )
            {
              ret = F_ERR_MEDIATOOSMALL;
            }
            else
            {
              sectornum -= real_sec_num;
              p_pars++;           /* goto next partition index */
              n_pars--;           /* decrease requested partition number */
              if ( !n_pars )
              {
                break;                    /* if no more partition then stop */
              }
            }
          }
        } /* if ( ret == F_NO_ERROR ) */
      }   /* for ... */

      if ( ret == F_NO_ERROR )
      {
        /* fills remaining if any with zeros */
        for ( parcou++ ; parcou < 4u ; parcou++ )
        {
          ptr = _set8bitzero( 0x10, ptr );
        }

        /* sector trail */
        ptr = _set16bitl( 0xaa55, ptr );

        /* write this master boot record */
        ret = _f_drvwritesector( p_drv, sectorbuffer, mbrsector );

        mbrsector = extpartstart + partstart - sec_align;   /* update new position */
      } /* if ( ret == F_NO_ERROR ) */
    } /* while ( n_pars ) */
  }   /* if ( ret == F_NO_ERROR ) */

#if USE_MALLOC
  if ( got_mutex )
  {
    (void)F_MUTEX_PUT( &g_fatmutex );
  }

#endif

  return fn_setlasterror( fm, ret );
} /* fn_createpartition_align */


/****************************************************************************
 *
 * fn_format
 *
 * format a media, 1st it checks existing formatting, then master boot record,
 * then media physical
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - which drive format is needed
 * fattype - one of this definitions F_FAT12_MEDIA,F_FAT16_MEDIA,F_FAT32_MEDIA
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_format ( F_MULTI * fm, int drivenum, long fattype )
{
  F_VOLUME * vi;
  int        ret;

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret && ( ret != F_ERR_NOTFORMATTED ) )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( vi->state == F_STATE_WORKING_WP )
  {
    return fn_setlasterror( fm, F_ERR_WRITEPROTECT );
  }

  vi->state = F_STATE_NEEDMOUNT;

  ret = _f_prepareformat( vi, &vi->bootrecord, fattype ); /* no partition */
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  ret = _f_postformat( vi, fattype );

#if SAFEFAT
  SAFEVOLUME
  {
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = _f_getvolume( fm, drivenum, &vi );
  }
#endif

  return fn_setlasterror( fm, ret );
} /* fn_format */


/****************************************************************************
 *
 * _f_getcurrsector
 *
 * read current sector according in file structure
 *
 * INPUTS
 *
 * vi - volume pointer
 * f - internal file pointer
 * ptr - where to store sector
 * cnt - number of sectors
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_getcurrsector ( F_VOLUME * vi, FN_FILEINT * f, char * ptr, unsigned int * pcnt )
{
  int            ret;
  unsigned long  cluster;
  unsigned int   N, cnt = 0;

  if ( pcnt )
  {
    /* get cnt */
    cnt = *pcnt;

    /* zero read sectors */
    *pcnt = 0;
  }

  while ( f->pos.cluster >= 2 && f->pos.cluster < F_CLUSTER_RESERVED )
  {
    if ( f->pos.sector < f->pos.sectorend )
    {
      unsigned long  fsector = f->pos.sector;

      if ( !ptr )
      {
        ptr = (char *)f->data;
        N = 1;
      }
      else
      {
        if ( cnt > 256 )
        {
          cnt = 256;
        }

        if ( (int)( cnt ) > (int)( f->pos.sectorend - f->pos.sector ) )
        {
          unsigned long  lsector = f->pos.sectorend;
          unsigned long  spc = vi->bootrecord.sector_per_cluster;
          F_POS          pos;

          N = (unsigned int)( f->pos.sectorend - f->pos.sector );
          f->pos.sector = lsector - 1;
          pos = f->pos;

#if ( F_MAXSEEKPOS && NONSAFEFAT )
          NONSAFEFILE( f )
          {
            _fn_updateseekpos( f, vi );
          }
#endif

          f->abspos += ( N - 1UL ) * ( vi->bootrecord.bytes_per_sector );

          for ( ; ; )
          {
#if SAFEFAT
            unsigned long  opos, npos;

            SAFEFILE( f )
            {
              if ( f->state & F_FILE_ST_SAFESEEK )
              {
                ret = cf_getpositions( vi, f, &opos, &npos );
                if ( ret )
                {
                  return ret;
                }

                ret = cf_setnextcluster( vi, f );
                if ( ret )
                {
                  return ret;
                }

                ret = cf_getcluster( vi, f, 0, (uint32_t *)&cluster );
                if ( ret )
                {
                  return ret;
                }
              }
              else
              {
                ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
                if ( ret )
                {
                  return ret;
                }
              }
            }
#endif      /* if SAFEFAT */

#if NONSAFEFAT
            NONSAFEFILE( f )
            {
              ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
              if ( ret )
              {
                return ret;
              }
            }
#endif


            if ( ( cluster >= 2 ) && ( cluster < F_CLUSTER_RESERVED ) )
            {
              _f_clustertopos( vi, cluster, &pos );

#if ( F_MAXSEEKPOS && NONSAFEFAT )
              NONSAFEFILE( f )
              {
                _fn_updateseekpos( f, vi );
              }
#endif
              if ( pos.sector == lsector )              /* prev.cluster last sector+1==curr.cluster first sector */
              {
                /* update f->pos */
                f->pos = pos;

                if ( N + spc >= cnt )               /* desired amount of sectors achieved */
                {
                  f->pos.sector += ( (unsigned long)( cnt ) - N ) - 1UL;
                  f->abspos += ( (unsigned long)( cnt ) - N ) * ( vi->bootrecord.bytes_per_sector );
                  N = cnt;
                  break;
                }
                else                                /* need more sectors */
                {
                  f->abspos += spc * ( vi->bootrecord.bytes_per_sector );
                  N += (unsigned int)spc;
                  lsector = pos.sectorend;
                  f->pos.sector = lsector - 1;
                }
              }
              else
              {
#if SAFEFAT
                SAFEFILE( f )
                {
                  if ( f->state & F_FILE_ST_SAFESEEK )
                  {
                    /* set position back because f->pos was not updated */
                    ret = cf_setpositions( vi, f, opos, npos );
                    if ( ret )
                    {
                      return ret;
                    }
                  }
                }
#endif
                break;                          /* sectors are not consecutive */
              }
            }
            else                            /* next cluster is last cluster */
            {
#if SAFEFAT
              SAFEFILE( f )
              {
                if ( f->state & F_FILE_ST_SAFESEEK )
                {
                  /* set position back because f->pos was not updated */
                  ret = cf_setpositions( vi, f, opos, npos );
                  if ( ret )
                  {
                    return ret;
                  }
                }
              }
#endif
              f->pos.sector = lsector - 1;
              break;
            }
          }

          cnt = N;
        }
        else
        {
#if ( F_MAXSEEKPOS && NONSAFEFAT )
          NONSAFEFILE( f )
          {
            _fn_updateseekpos( f, vi );
          }
#endif
          N = cnt;
          f->pos.sector += (unsigned long)N - 1;
          f->abspos += ( N - 1UL ) * ( vi->bootrecord.bytes_per_sector );
        }
      }

      ret = _f_readsector( vi, ptr, fsector, (int)N );
      if ( !ret )
      {
        /* set back read sectors only when read was success */
        if ( pcnt )
        {
          *pcnt = N;
        }
      }

      return ret;
    }

#if NONSAFEFAT
    NONSAFEFILE( f )
    {
      ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
      if ( ret )
      {
        return ret;
      }
    }
#endif

#if SAFEFAT
    SAFEFILE( f )
    {
      if ( f->state & F_FILE_ST_SAFESEEK )
      {
        ret = cf_setnextcluster( vi, f );
        if ( ret )
        {
          return ret;
        }

        ret = cf_getcluster( vi, f, 0, (uint32_t *)&cluster );
        if ( ret )
        {
          return ret;
        }
      }
      else
      {
        ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
        if ( ret )
        {
          return ret;
        }
      }
    }
#endif /* if SAFEFAT */

    if ( ( cluster < 2 ) || ( cluster >= F_CLUSTER_RESERVED ) )
    {
      return F_ERR_EOF;
    }

    _f_clustertopos( vi, cluster, &f->pos );
  }

  return F_ERR_EOF;
} /* _f_getcurrsector */


/****************************************************************************
 *
 * _f_getdecluster
 *
 * get a directory entry structure start cluster value
 *
 * INPUTS
 *
 * vi - volume pointer
 * de - directory entry
 *
 * RETURNS
 *
 * directory entry cluster value
 *
 ***************************************************************************/
unsigned long _f_getdecluster ( const F_VOLUME * vi, F_DIRENTRY * de )
{
  unsigned long  cluster;

  if ( vi->mediatype == F_FAT32_MEDIA )
  {
    cluster = _f_get16bitl( de->clusterhi );
    cluster <<= 16;
    cluster |= _f_get16bitl( de->clusterlo );
    return cluster;
  }

  return _f_get16bitl( de->clusterlo );
}


/****************************************************************************
 *
 * _f_setdecluster
 *
 * set a directory entry structure start cluster value
 *
 * INPUTS
 *
 * vi - volume pointer
 * de - directory entry
 * cluster - value of the start cluster
 *
 ***************************************************************************/
void _f_setdecluster ( const F_VOLUME * vi, F_DIRENTRY * de, unsigned long cluster )
{
  _f_set16bitl( de->clusterlo, (unsigned short)( cluster & 0xffff ) );

  if ( vi->mediatype == F_FAT32_MEDIA )
  {
    _f_set16bitl( de->clusterhi, (unsigned short)( ( cluster >> 16 ) & 0xffff ) );
  }
  else
  {
    _f_set16bitl( de->clusterhi, (unsigned short)0 );
  }
}


/****************************************************************************
 *
 * fn_getdrive
 *
 * Get current drive number
 *
 * INPUTS
 *
 * fm - multi structure pointer
 *
 * RETURNS
 *
 * with the current drive number (0-A, 1-B,...)
 *
 ***************************************************************************/
int fn_getdrive ( F_MULTI * fm )
{
  fn_setlasterror_noret( fm, F_NO_ERROR );

#if USE_TASK_SEPARATED_CWD
  return fm->f_curdrive;
#else
  return p_filesystem->f_curdrive;
#endif
}


/****************************************************************************
 *
 * fn_chdrive
 *
 * Change current drive
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - new current drive number (0-A, 1-B, ...)
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_chdrive ( F_MULTI * fm, int drivenum )
{
#if !USE_MALLOC
  F_VOLUME * vi;
#endif

  if ( ( drivenum < 0 ) || ( drivenum >= FN_MAXVOLUME ) )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

#if USE_MALLOC

  if ( _f_get_pvol( fm, drivenum, NULL, 0u ) != 0u )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

#else /* #if USE_MALLOC */

  vi = &p_filesystem->volumes[drivenum];

  if ( vi->state == F_STATE_NONE )
  {
    return fn_setlasterror( fm, F_ERR_INVALIDDRIVE );
  }

#endif /* #else USE_MALLOC */

#if USE_TASK_SEPARATED_CWD
  fm->f_curdrive = drivenum;
#else
  p_filesystem->f_curdrive = drivenum;
#endif

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_chdrive */


/****************************************************************************
 *
 * _f_getcurrenttimedate
 *
 * INPUTS
 *
 * pi_date - where to store current date (if not NULL)
 * pi_time - where to store current time (if not NULL)
 *
 ***************************************************************************/
void _f_getcurrenttimedate ( uint16_t * pi_time, uint16_t * pi_date )
{
  t_psp_timedate  timedate;

  psp_getcurrenttimedate( &timedate );
  if ( pi_time )
  {
    *pi_time = (uint16_t)( ( ( (uint16_t)timedate.hour << F_CTIME_HOUR_SHIFT ) & F_CTIME_HOUR_MASK )
                          | ( ( (uint16_t)timedate.min << F_CTIME_MIN_SHIFT )  & F_CTIME_MIN_MASK )
                          | ( ( ( (uint16_t)timedate.sec >> 1 ) << F_CTIME_SEC_SHIFT )  & F_CTIME_SEC_MASK ) );
  }

  if ( pi_date )
  {
    *pi_date = (uint16_t)( ( ( ( timedate.year - 1980 ) << F_CDATE_YEAR_SHIFT ) & F_CDATE_YEAR_MASK )
                          | ( ( (uint16_t)timedate.month << F_CDATE_MONTH_SHIFT ) & F_CDATE_MONTH_MASK )
                          | ( ( (uint16_t)timedate.day << F_CDATE_DAY_SHIFT ) & F_CDATE_DAY_MASK ) );
  }
} /* _f_getcurrenttimedate */


/****************************************************************************
 *
 * _f_initentry
 *
 * init directory entry, this function is called if a new entry is coming
 *
 * INPUTS
 *
 * de - directory entry which needs to be initialized
 * name - fil ename  (8)
 * ext - file extension (3)
 *
 ***************************************************************************/
void _f_initentry ( F_DIRENTRY * de, const char * name, const char * ext )
{
  uint16_t  time, date;

  (void)psp_memset( (void *)de, 0, sizeof( F_DIRENTRY ) ); /* reset all entries */

  (void)psp_memcpy( de->name, (void *)name, sizeof( de->name ) );
  (void)psp_memcpy( de->ext, (void *)ext, sizeof( de->ext ) );

  _f_getcurrenttimedate( &time, &date );
  _f_set16bitl( de->cdate, date ); /* if there is realtime clock then creation date could be set from */
  _f_set16bitl( de->ctime, time ); /* if there is realtime clock then creation time could be set from */

#if F_SHIFT_JIS_SUPPORT
  if ( de->name[0] == F_DELETED_CHAR )
  {
    de->name[0] = F_ALT_DELETED_CHAR;
  }

#endif
} /* _f_initentry */


/****************************************************************************
 *
 * _f_alloccluster
 *
 * allocate cluster from FAT
 *
 * INPUTS
 *
 * vi - volume pointer
 * pcluster - where to store the allocated cluster number
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_alloccluster ( F_VOLUME * vi, unsigned long * pcluster )
{
  unsigned long  maxcluster = _f_getmaxcluster( vi );
  unsigned long  cou;
  unsigned long  cou2;
  unsigned long  cluster = vi->lastalloccluster;
  unsigned long  value;
  int            ret;

  if ( vi->mediatype == F_FAT32_MEDIA )
  {
    unsigned long  sector = cluster;
    unsigned long  sectorperfat = vi->firstfat.num;
    sector /= ( ( vi->bootrecord.bytes_per_sector ) / 4 );
    cluster -= sector * ( ( vi->bootrecord.bytes_per_sector ) / 4 );

    for ( cou = 0 ; cou < sectorperfat ; cou++ )
    {
      unsigned char * cptr;

      if ( sector >= sectorperfat )
      {
        sector = 0;
      }

#if FATBITFIELD_ENABLE
      if ( !( vi->fatbitfield[sector >> 3] & (unsigned char)( 1 << ( sector & 7 ) ) ) )
#endif
      {
        ret = _f_getfatsector( vi, sector );
        if ( ret )
        {
          return ret;
        }

        cptr = vi->fat;           /* assigned here, bacuse of caching mechanism */
        cptr += ( cluster << 2 ); /* translation to start */

        for ( cou2 = cluster ; cou2 < (unsigned long)( ( vi->bootrecord.bytes_per_sector ) / 4 ) ; cou2++, cptr += 4 )
        {
          if ( _f_get32bitl( cptr ) == 0 )
          {
            cluster = sector * ( ( vi->bootrecord.bytes_per_sector ) / 4 ) + cou2;

            if ( cluster >= maxcluster + 2 )
            {
              continue;
            }

            vi->lastalloccluster = cluster + 1;         /* set next one */
            if ( pcluster )
            {
              *pcluster = cluster;
            }

            if ( vi->cspaceok )
            {
              vi->clspace.clfree--;
              vi->clspace.clused++;
            }

#if FATBITFIELD_ENABLE
            if ( cou2 + 1 == ( vi->bootrecord.bytes_per_sector ) / 4 )
            {
              cptr = vi->fat;             /* check again if its all used */
              for ( cou2 = 0 ; cou2 < ( ( vi->bootrecord.bytes_per_sector ) / 4u - 1u ) ; cou2++, cptr += 4 )
              {
                if ( _f_get32bitl( cptr ) == 0 )
                {
                  vi->lastalloccluster -= ( vi->bootrecord.bytes_per_sector ) / 4; /* set up back */
                  vi->lastalloccluster += cou2;                                    /* set to pos */
                  return F_NO_ERROR;
                }
              }

              /* last allocated there is no free cluster, set busy*/
              vi->fatbitfield[sector >> 3] |= (unsigned char)( 1 << ( sector & 7 ) );
            }

#endif      /* if FATBITFIELD_ENABLE */

            return F_NO_ERROR;
          }
        }

#if FATBITFIELD_ENABLE

        /* no free in this sector, set busy*/
        vi->fatbitfield[sector >> 3] |= (unsigned char)( 1 << ( sector & 7 ) );
#endif
      }

      cluster = 0;
      sector++;
    }

    return F_ERR_NOMOREENTRY;
  }


  for ( cou = 0 ; cou < maxcluster ; cou++ )
  {
    /* 1st 2 sectors are reserved */
    if ( cluster >= maxcluster + 2 )
    {
      cluster = 2;
    }

    ret = _f_getclustervalue( vi, cluster, &value );
    if ( ret )
    {
      return ret;
    }

    if ( !value )
    {
      vi->lastalloccluster = cluster + 1;   /* set next one */
      if ( pcluster )
      {
        *pcluster = cluster;
      }

      if ( vi->cspaceok )
      {
        vi->clspace.clfree--;
        vi->clspace.clused++;
      }

      return F_NO_ERROR;
    }

    cluster++;
  }

  return F_ERR_NOMOREENTRY;
} /* _f_alloccluster */


/****************************************************************************
 *
 * _f_dobadblock
 *
 * Bad block handler, if a given block is bad, this routine mark the cluster
 * as bad, and change the file pointer position values
 *
 * INPUTS
 *
 * vi - volume info
 * f - internal file pointer which contains bad block
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_dobadblock ( F_VOLUME * vi, FN_FILEINT * f )
{
  unsigned long  currdif = f->pos.sectorend - f->pos.sector; /* save current sector relative */
  F_POS          posold;
  F_POS          pos;
  unsigned long  cluster = F_CLUSTER_BAD;
  unsigned long  oldclustervalue;
  int            badblockswapdone = 0;
  int            ret;

  ret = _f_getclustervalue( vi, f->pos.cluster, &oldclustervalue ); /* get old value */
  if ( ret )
  {
    return ret;
  }

  ret = _f_setclustervalue( vi, f->pos.cluster, F_CLUSTER_BAD ); /* set signal as bad */
  if ( ret )
  {
    return ret;
  }

  /* creating a loop for writing new cluster */
  while ( !badblockswapdone )
  {
    badblockswapdone = 1;   /* set as done */

    if ( vi->cspaceok )     /* if space calculation optimalization is running */
    {
      vi->clspace.clused--;       /* decreased used clusters */
      vi->clspace.clbad++;        /* increase bad clusters */
    }

    ret = _f_alloccluster( vi, &cluster );  /* get a new cluster */
    if ( ret )
    {
      return ret;
    }

    ret = _f_setclustervalue( vi, cluster, oldclustervalue ); /* set old value back */
    if ( ret )
    {
      return ret;
    }

    pos.cluster = 0u;                           /* we don't use these values here but must init pos.cluster */
    posold.cluster = 0u;                        /*                                                          */

    _f_clustertopos( vi, cluster, &pos );           /* set new data position */
    _f_clustertopos( vi, f->pos.cluster, &posold ); /* set old data position */

    /* copy all original cluster data contents to the new cluster */
    for ( ; pos.sector < pos.sectorend ; pos.sector++, posold.sector++ )
    {
      /* read original */
      ret = _f_readsector( vi, vi->sectorbuffer, posold.sector, 1 );
      if ( ret )
      {
        return ret;              /* cannot read, bad block handling cannot be done !!! */
      }

      /* write into new cluster */
      ret = _f_writesector( vi, vi->sectorbuffer, pos.sector, 1 );
      if ( ret )
      {
        if ( vi->state != F_STATE_WORKING )
        {
          return ret;                                       /* not working */
        }

        ret = _f_setclustervalue( vi, cluster, F_CLUSTER_BAD );   /* set signal as bad also */
        if ( ret )
        {
          return ret;
        }

        badblockswapdone = 0;       /* reset back done */

        break;
      }
    }
  }


  /* recalc current sector according new cluster*/
  {
    unsigned long  prevcluster;

    prevcluster = f->pos.prevcluster;           /* save previous cluster */
    _f_clustertopos( vi, cluster, &f->pos );    /* reset all variables to new cluster */
    f->pos.prevcluster = prevcluster;           /* restore previous cluster */
    f->pos.sector = f->pos.sectorend - currdif; /* lets go back to current sector */
  }

  return F_NO_ERROR;
} /* _f_dobadblock */


/****************************************************************************
 *
 * _f_checklocked
 *
 * check if a given file is locked or not
 *
 * INPUTS
 *
 * drvnum - drive number
 * pos - pos structure contains directory entry pos
 *
 * RETURNS
 *
 * zero - if not locked
 * F_ERR_LOCKED - if locked
 *
 ***************************************************************************/
int _f_checklocked ( long drvnum, const F_POS * pos )
{
  int          a;
  FN_FILEINT * f;

  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
#if USE_MALLOC
    f = p_filesystem->p_file_table[a].p_file;
    if ( f == NULL )
    {
      continue;
    }

#else
    f = &p_filesystem->files[a];
#endif
    if ( ( f->mode != FN_FILE_CLOSE ) && ( f->mode != FN_FILE_LOCKED ) )
    {
      if ( ( drvnum == f->drivenum ) && ( f->dirpos.pos == pos->pos ) && ( f->dirpos.sector == pos->sector ) )
      {
        return F_ERR_LOCKED;
      }
    }
  }

  return F_NO_ERROR;
} /* _f_checklocked */


/****************************************************************************
 *
 * _f_check_apwr_locked
 *
 * check if a given file is locked for appending
 *
 * INPUTS
 *
 * drvnum - drive number
 * pos - pos structure contains directory entry pos
 * afile - original a+ file
 *
 * RETURNS
 *
 * zero - if not locked
 * F_ERR_LOCKED - if locked
 *
 ***************************************************************************/
int _f_check_apwr_locked ( long drvnum, const F_POS * pos, FN_FILEINT * afile )
{
  int          a;
  FN_FILEINT * f;

  /* check all opened files */
  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
#if USE_MALLOC
    f = p_filesystem->p_file_table[a].p_file;
    if ( f == NULL )
    {
      continue;
    }

#else
    f = &p_filesystem->files[a];
#endif

    if ( ( f->mode != FN_FILE_CLOSE ) && ( f->mode != FN_FILE_LOCKED ) ) /* if its not closed */
    {                                                                    /* same drive? same direntry? same dirsector? */
      if ( ( drvnum == f->drivenum ) && ( f->dirpos.pos == pos->pos ) && ( f->dirpos.sector == pos->sector ) )
      {
        if ( f->mode == FN_FILE_RD )     /* check if it is opened for read */
        {
          afile->state |= F_FILE_ST_SYNC;         /* set sync */
        }
        else
        {
          return F_ERR_LOCKED;           /* it is locked */
        }
      }
    }
  }

  return F_NO_ERROR;
} /* _f_check_apwr_locked */


/****************************************************************************
 *
 * _f_setsyncafile
 *
 *  find all r files and check if its the same as a+ file, if it is
 * set its afile into this
 *
 * INPUTS
 *
 * vi - volume info
 * afile - original a+ file
 *
 ***************************************************************************/
void _f_setsyncafile ( F_VOLUME * vi, FN_FILEINT * afile )
{
  int          a;
  FN_FILEINT * frd;

  (void)vi;

  /* check all opened files */
  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
#if USE_MALLOC
    frd = p_filesystem->p_file_table[a].p_file;
    if ( frd == NULL )
    {
      continue;
    }

#else
    frd = &p_filesystem->files[a];
#endif

    if ( frd->mode == FN_FILE_RD )
    {       /* same drive? same direntry? same dirsector? */
      if ( ( frd->drivenum == afile->drivenum ) && ( frd->dirpos.pos == afile->dirpos.pos ) && ( frd->dirpos.sector == afile->dirpos.sector ) )
      {
        frd->syncafile = afile;
#if SAFEFAT
        SAFEFILE( afile )
        {
          if ( cf_opensyncafile( vi, frd ) )
          {
            frd->mode |= FN_FILE_ABORT_FLAG;
          }
        }
#endif
      }
    }
  }
} /* _f_setsyncafile */


/****************************************************************************
 *
 * _f_syncfiles
 *
 * this function syncronizing file-s (appended and read files) filesizes
 *
 * INPUTS
 *
 * vi - volume info
 * fm - multi structure pointer
 * afile - original append file
 *
 ***************************************************************************/
void _f_syncfiles ( F_VOLUME * vi, F_MULTI * fm, const FN_FILEINT * afile )
{
  int          a;
  FN_FILEINT * frd;

  /* check all opened files */
  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
#if USE_MALLOC
    frd = p_filesystem->p_file_table[a].p_file;
    if ( frd == NULL )
    {
      continue;
    }

#else
    frd = &p_filesystem->files[a];
#endif

    if ( frd->mode == FN_FILE_RD )
    {       /* same drive? same direntry? same dirsector? */
      if ( frd->syncafile == afile )
      {
        frd->filesize = afile->filesize;       /* copy size to others */
        if ( !frd->startcluster )
        {
          if ( afile->startcluster )
          {
            frd->startcluster = afile->startcluster;
            _f_clustertopos( vi, frd->startcluster, &frd->pos );
            frd->abspos = 0;

            /* forcing seek to read sector */
            (void)_f_fseek( vi, fm, frd, 0u, 1u, 0u );
          }
        }
      }
    }
  }
} /* _f_syncfiles */


/****************************************************************************
 *
 * _f_syncfilescontent
 *
 * this function syncronizes file's (ap/wr + read files) content
 *
 * INPUTS
 *
 * file - original file
 * p_data - where the data is
 * start - start position in the updated area
 * wrsize - number of bytes in the updated area
 *
 ***************************************************************************/
static void _f_syncfilescontent ( FN_FILEINT * p_file, uint8_t * p_data, int32_t start, int32_t wrsize )
{
  int32_t      idx;
  FN_FILEINT * p_fint;

  if ( ( p_file->mode == FN_FILE_AP ) || ( p_file->mode == FN_FILE_A )
      || ( p_file->mode == FN_FILE_WR ) || ( p_file->mode == FN_FILE_WRP ) )
  {
    /* check all opened files */
    for ( idx = 0 ; idx < F_MAXFILES ; idx++ )
    {
#if USE_MALLOC
      p_fint = p_filesystem->p_file_table[idx].p_file;
      if ( p_fint == NULL )
      {
        continue;
      }

#else
      p_fint = &p_filesystem->files[idx];
#endif

      if ( p_fint == p_file )
      {
        continue;                  /* this is the same file */
      }

      if ( p_fint->mode != FN_FILE_CLOSE )  /* if its not closed */
      {                                     /* same drive? same direntry? same dirsector? */
        if ( ( p_file->drivenum == p_fint->drivenum ) && ( p_file->dirpos.pos == p_fint->dirpos.pos )
            && ( p_fint->dirpos.sector == p_file->dirpos.sector ) )
        {
          if ( p_fint->mode == FN_FILE_RD )
          {
            if ( p_fint->abspos == p_file->abspos )
            {
              /* copy updated data into read file data area */
              (void)psp_memcpy( &p_fint->data[start], &p_data[start], (uint32_t)wrsize );
            }
          }
        }
      }
    }
  }
} /* _f_syncfilescontent */


/****************************************************************************
 *
 * fn_getfreespace
 *
 * get total/free/used/bad diskspace
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - which drive free space is requested (0-A, 1-B, 2-C)
 * pspace - pointer where to store the information
 *
 * RETURNS
 * error code
 *
 ***************************************************************************/
int fn_getfreespace ( F_MULTI * fm, int drivenum, FN_SPACE * pspace )
{
  int            ret;
  F_VOLUME     * vi;
  unsigned long  clustersize;
  unsigned long  maxcluster;
  unsigned long  a;

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  maxcluster = _f_getmaxcluster( vi );

  pspace->total = maxcluster;
  pspace->free = 0;
  pspace->used = 0;
  pspace->bad = 0;

  if ( !vi->cspaceok )
  {   /* init time calculation */
    if ( vi->mediatype == F_FAT32_MEDIA )
    {
      unsigned long  sector = 0;
      unsigned long  sectorperfat = vi->firstfat.num;
      unsigned long  cluster = 0;
      unsigned long  cou;
      unsigned long  cou2;
      for ( cou = 0 ; cou < sectorperfat && cluster < maxcluster ; cou++ )
      {
#if FATBITFIELD_ENABLE
        char            allused = 1;
#endif
        unsigned long * lptr;
        ret = _f_getfatsector( vi, sector );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        lptr = (unsigned long *)( vi->fat );    /* assigned here, because of caching mechanism */

        if ( cou == 0 )
        {
          cou2 = 2;
        }
        else
        {
          cou2 = 0;
        }

        for ( ; cou2 < (unsigned long)( ( vi->bootrecord.bytes_per_sector ) / 4 ) && cluster < maxcluster ; cou2++, cluster++ )
        {
          unsigned long  value = _f_get32bitl( lptr + cou2 ) & 0x0fffffffUL;

          if ( !value )
          {
            ++( pspace->free );
#if FATBITFIELD_ENABLE
            allused = 0;
#endif
          }
          else
          {
            if ( value == F_CLUSTER_BAD )
            {
              ++( pspace->bad );
            }
            else
            {
              ++( pspace->used );
            }
          }
        }

#if FATBITFIELD_ENABLE
        if ( allused )
        {
          vi->fatbitfield[sector >> 3] |= (unsigned char)( 1 << ( sector & 7 ) );

          /* no free cluster, set busy */
        }

#endif
        sector++;
      }
    }
    else
    {
      for ( a = 0 ; a < maxcluster ; a++ )
      {
        unsigned long  value;

        ret = _f_getclustervalue( vi, a + 2, &value );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        if ( !value )
        {
          ++( pspace->free );
        }
        else
        {
          if ( value == F_CLUSTER_BAD )
          {
            ++( pspace->bad );
          }
          else
          {
            ++( pspace->used );
          }
        }
      }
    }

    vi->clspace.clfree = pspace->free;
    vi->clspace.clused = pspace->used;
    vi->clspace.clbad = pspace->bad;
    vi->cspaceok = 1;
  }
  else
  {   /* runtime calculeted */
    pspace->free = vi->clspace.clfree;
    pspace->used = vi->clspace.clused;
    pspace->bad = vi->clspace.clbad;
  }


  clustersize = vi->bootrecord.sector_per_cluster;
  clustersize *= ( vi->bootrecord.bytes_per_sector );

  for ( a = 0 ; ( clustersize & 1 ) == 0 ; a++ )
  {
    clustersize >>= 1;
  }

  pspace->total_high = ( pspace->total ) >> ( 32 - a );
  pspace->total <<= a;
  pspace->free_high = ( pspace->free ) >> ( 32 - a );
  pspace->free <<= a;
  pspace->used_high = ( pspace->used ) >> ( 32 - a );
  pspace->used <<= a;
  pspace->bad_high = ( pspace->bad ) >> ( 32 - a );
  pspace->bad <<= a;

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_getfreespace */


/****************************************************************************
 *
 * _f_emptywritecache
 *
 * Write all the entries in the cache to the volume.
 * Write caching only works with fn_write. The concept is that if fn_write
 * is called with big size, the continous sector size writes are done
 * in one step, except if the cache is full.
 * In this way the intermediate filesystem buffer is not used, so we save
 * a lot of memcpy-s and continous sectors are written at the same time.
 *
 * INPUTS
 *
 * vi - volume info
 * f - internal filepointer
 *
 * RETURN
 *
 * errorcode or zero if successful
 *
 ***************************************************************************/
static int _f_emptywritecache ( F_VOLUME * vi, FN_FILEINT * f )
{
  int  i, j;
  int  ret;

  i = 0;
  j = 0;
  ret = 0;

  while ( i < f->WrDataCache.N )
  {
    for ( j = i + 1 ;
         j < f->WrDataCache.N && ( ( f->WrDataCache.pos + ( j - 1 ) )->sector ) + 1 == ( f->WrDataCache.pos + j )->sector && (unsigned)( j - i ) < 256 ;
         j++ )
    {
    }

    ret = _f_writesector( vi, f->WrDataCache.ptr + i * ( vi->bootrecord.bytes_per_sector ), ( f->WrDataCache.pos + i )->sector, j - i );
    if ( ret )
    {
      break;
    }

    i = j;
  }

  if ( ret )
  {
    F_POS  act_pos = f->pos;  /* save current position */

    for ( ; i < f->WrDataCache.N ; i++ )
    {
      int  bad = 0;

      (void)psp_memcpy( &( f->pos ), f->WrDataCache.pos + i, sizeof( F_POS ) ); /* get data cache pos */

      for ( ; ; )    /* creating a forever loop because of bad block handling */
      {
        ret = _f_writesector( vi, f->WrDataCache.ptr + i * ( vi->bootrecord.bytes_per_sector ), f->pos.sector, 1 ); /* try to write it */
        if ( !ret )
        {
          break;                    /* if success then break the loop */
        }

        if ( vi->state != F_STATE_WORKING )
        {
          return ret;                                       /* check if still working volume */
        }

        /* doing bad block handling */
        ret = _f_dobadblock( vi, f );
        if ( ret )
        {
          return ret;
        }

        /* set cluster chain into new cluster from the previous */
        if ( !f->pos.prevcluster )       /* if this is the 1st cluster in the chain */
        {
          f->startcluster = f->pos.cluster;
        }
        else
        {           /* set previous to point to current */
          ret = _f_setclustervalue( vi, f->pos.prevcluster, f->pos.cluster );
          if ( ret )
          {
            return ret;
          }
        }

        bad = 1;
      }

      if ( bad )
      {
        F_POS * s = f->WrDataCache.pos + i;

        /* check if actual position was in this bad cluster */
        if ( act_pos.cluster == s->cluster )
        {           /* update information there */
          act_pos.cluster = f->pos.cluster;
          act_pos.sector = f->pos.sectorbegin + ( act_pos.sector - act_pos.sectorbegin );
          act_pos.sectorbegin = f->pos.sectorbegin;
          act_pos.sectorend = f->pos.sectorend;
        }

        /* check prev clusters also */
        if ( act_pos.prevcluster == s->cluster )
        {
          act_pos.prevcluster = f->pos.cluster;
        }

        for ( j = f->WrDataCache.N - 1 ; j > i ; j-- )
        {
          F_POS * d = f->WrDataCache.pos + j;

          /* check whether other cluster used this bad cluster */
          if ( d->cluster == s->cluster )
          {             /* update information there */
            d->cluster = f->pos.cluster;
            d->sector = f->pos.sectorbegin + ( d->sector - d->sectorbegin );
            d->sectorbegin = f->pos.sectorbegin;
            d->sectorend = f->pos.sectorend;
          }

          /* check prev clusters also */
          if ( d->prevcluster == s->cluster )
          {
            d->prevcluster = f->pos.cluster;
          }
        }
      }
    }

    f->pos = act_pos;    /* restore current position */
  }

  f->WrDataCache.N = 0;

  return F_NO_ERROR;
} /* _f_emptywritecache */


/****************************************************************************
 *
 * _f_allocnextcluster
 *
 * Allocates next cluster for a file if needed
 *
 * INPUT
 *
 * vi - volume pointer
 * f - FN_FILEINT structure which file position needed to be modified
 * gotonext - go to next cluster
 *
 * RETURN
 *
 * 0 - on success / other if error
 *
 ***************************************************************************/
static int _f_allocnextcluster ( F_VOLUME * vi, FN_FILEINT * f, char gotonext )
{
  int  ret;

#if SAFEFAT
  FN_FILEINT * rfile;
  uint32_t     clo;
  uint32_t     cln;
  uint32_t     cluster;
#endif

  (void)gotonext;
  if ( f->pos.sector >= f->pos.sectorend )  /* check if sector is still in current cluster */
  {                                         /* if not */
#if NONSAFEFAT
    NONSAFEFILE( f )
    {
      if ( !f->startcluster )                   /* check if cluster chain is existing */
      {
        ret = _f_alloccluster( vi, &f->startcluster );      /* if not, then allocate the 1st cluster */
        if ( ret )
        {
          return ret;
        }

        _f_clustertopos( vi, f->startcluster, &f->pos );    /* calculate new sector position */

        ret = _f_setclustervalue( vi, f->startcluster, F_CLUSTER_LAST );   /* set cluster value as last cluster */
        if ( ret )
        {
          return ret;
        }
      }
      else
      {
        unsigned long  value;

        ret = _f_getclustervalue( vi, f->pos.cluster, &value );   /* get the current cluster value */
        if ( ret )
        {
          return ret;
        }

        if ( value < F_CLUSTER_RESERVED )        /* check cluster value */
        {                                        /* we are in the middle chain */
          _f_clustertopos( vi, value, &f->pos ); /* go to next cluster */
        }
        else
        {           /* we are at the end of the chain */
          unsigned long  nextcluster;

          ret = _f_alloccluster( vi, &nextcluster );        /* alloc new cluster */
          if ( ret )
          {
            return ret;
          }

          ret = _f_setclustervalue( vi, nextcluster, F_CLUSTER_LAST );     /* set as last cluster */
          if ( ret )
          {
            return ret;
          }

          ret = _f_setclustervalue( vi, f->pos.cluster, nextcluster );     /* set cluster chain to point next */
          if ( ret )
          {
            return ret;
          }

          _f_clustertopos( vi, nextcluster, &f->pos );          /* calculate new sector position */
        }
      }
    }
#endif /* if NONSAFEFAT */
#if SAFEFAT
    SAFEFILE( f )
    {
      ret = cf_getcluster( vi, f, &clo, &cln );
      if ( ret )
      {
        return ret;
      }

      if ( gotonext && ( cln != 0u ) )
      {
        ret = cf_setnextcluster( vi, f );
        if ( ret )
        {
          return ret;
        }

        ret = cf_getcluster( vi, f, &clo, &cln );
        if ( ret )
        {
          return ret;
        }
      }

      /* allocate new cluster if there is no cluster or new one is equal with old one */
      if ( ( !cln ) || ( clo == cln ) )
      {
        ret = _f_alloccluster( vi, (unsigned long *)&cluster );     /* if not, then allocate the 1st cluster */
        if ( ret )
        {
          return ret;
        }

        ret = cf_setclusternew( vi, f, cluster );
        if ( ret )
        {
          return ret;
        }

        ret = _f_setclustervalue( vi, cluster, F_CLUSTER_LAST );   /* set cluster value as last cluster */
        if ( ret )
        {
          return ret;
        }

        if ( !f->startcluster )                     /* check if cluster chain is existing */
        {
          f->startcluster = cluster;
        }
        else if ( f->startcluster == clo )          /* update start cluster if necessary */
        {
          f->startcluster = cluster;
        }

        /* copy old cluster value into new cluster */
        if ( clo && ( clo == cln ) )
        {
          ret = cf_copyclustercontent( vi, cluster, clo );
          if ( ret )
          {
            return ret;
          }
        }

        /* check and update in other files */
        if ( f->state & F_FILE_ST_SYNC )
        {
          int  a;

          /* search all r files */
          for ( a = 0 ; a < F_MAXFILES ; a++ )
          {
 #if USE_MALLOC
            rfile = p_filesystem->p_file_table[a].p_file;
            if ( rfile == NULL )
            {
              continue;
            }

 #else
            rfile = &p_filesystem->files[a];
 #endif

            if ( rfile->mode == FN_FILE_RD )
            {
              if ( rfile->syncafile == f )
              {
                /* write direct into CFN abspos is the same */
                if ( rfile->s_cfn.abspos == f->s_cfn.abspos )
                {
                  /* set new cluster in r files */
                  _f_set32bitl( rfile->s_cfn.buffer + f->s_cfn.relpos, cluster );
                }

                if ( clo )
                {
                  /* recalc pos if cluster is equal with clo */
                  if ( rfile->pos.cluster == clo )
                  {
                    unsigned long  relsector = rfile->pos.sector - rfile->pos.sectorbegin;
                    unsigned long  prevcluster = rfile->pos.prevcluster;

                    _f_clustertopos( vi, cluster, &rfile->pos );                /* calculate new sector position */
                    rfile->pos.sector += relsector;
                    rfile->pos.prevcluster = prevcluster;
                  }

                  /* check whether startcluster is equal with old cluster */
                  if ( rfile->startcluster == clo )
                  {
                    rfile->startcluster = cluster;
                  }
                }
              }
            }
          }
        }
      }
      else
      {
        cluster = cln;
      }

      _f_clustertopos( vi, cluster, &f->pos );  /* calculate new sector position */
    }
#endif /* if SAFEFAT */
  }

  return F_NO_ERROR;
} /* _f_allocnextcluster */


/****************************************************************************
 *
 * _f_emptywritebuffer
 *
 * empty write buffer if it contains unwritten data
 *
 * INPUTS
 *
 * vi - volume pointer
 * f - internal file pointer
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_emptywritebuffer ( F_VOLUME * vi, FN_FILEINT * f, char * ptr )
{
  int  ret;

  if ( !f->modified )
  {
    return F_NO_ERROR;                      /* if not modified then nothing to do */
  }

  ret = _f_allocnextcluster( vi, f, 1 );
  if ( ret )
  {
    return ret;
  }

  if ( ptr )
  {
    if ( f->WrDataCache.N == WR_DATACACHE_SIZE )
    {
      ret = _f_emptywritecache( vi, f );
      if ( ret )
      {
        return ret;
      }
    }

    if ( f->WrDataCache.N == 0 )
    {
      f->WrDataCache.ptr = ptr;
    }

    (void)psp_memcpy( f->WrDataCache.pos + ( f->WrDataCache.N++ ), &( f->pos ), sizeof( F_POS ) );
  }
  else
  {
    for ( ; f->datawritten == 0 ; ) /* creating a forever loop because of bad block handling */
    {
      ret = _f_writesector( vi, f->data, f->pos.sector, 1 ); /* try to write it */
      if ( !ret )
      {
        break;                  /* if success then break the loop */
      }

      if ( vi->state != F_STATE_WORKING )
      {
        return ret;                                     /* check if still working volume */
      }

      /* doing bad block handling */
      ret = _f_dobadblock( vi, f );
      if ( ret )
      {
        return ret;
      }

      /* set cluster chain into new cluster from the previous */
      if ( !f->pos.prevcluster )     /* if this is the 1st cluster in the chain */
      {
        f->startcluster = f->pos.cluster;
      }
      else
      {         /* set previous to point to current */
        ret = _f_setclustervalue( vi, f->pos.prevcluster, f->pos.cluster );
        if ( ret )
        {
          return ret;
        }
      }
    }
  }

  f->modified = 0; /* reset modified bit for write buffer */

  return F_NO_ERROR;
} /* _f_emptywritebuffer */


/****************************************************************************
 *
 * _f_writezeros
 *
 * subfunction for seek and truncate to fill zeroes at the end
 *
 * INPUTS
 *
 * vi - volume info
 * fm - multiuser structure
 * f - FN_FILEINT structure which file position needed to be modified
 * num - number of zeroes to be written
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_writezeros ( F_VOLUME * vi, F_MULTI * fm, FN_FILEINT * f, unsigned long num )
{
  (void)psp_memset( vi->sectorbuffer, 0, ( vi->bootrecord.bytes_per_sector ) ); /* set zeroes to truncate */

  while ( num )
  {
    unsigned long  size = num;

    if ( size > ( vi->bootrecord.bytes_per_sector ) )
    {
      size = ( vi->bootrecord.bytes_per_sector );
    }

    if ( (long)size != fn_write( fm, vi->sectorbuffer, 1, (long)size, (FN_FILE *)( f->file.reference ) ) )
    {
      f->mode |= FN_FILE_ABORT_FLAG;
      return F_ERR_WRITE;
    }

    num -= size;
  }

  return F_NO_ERROR;
} /* _f_writezeros */


/****************************************************************************
 *
 * _f_extend_file
 *
 * subfunction for seek extending the file without writing out zeros
 *
 * INPUTS
 *
 * vi - volume info
 * fm - multiuser structure
 * f - FN_FILEINT structure which file position needed to be modified
 * n_bytes - number of bytes which the file needs to be extended by
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_extend_file ( F_VOLUME * vi, F_MULTI * fm, FN_FILEINT * f, uint32_t n_bytes )
{
  int32_t  i_ret;

  /* check modes where write is allowed w,w+,r+,a,a+ */
  if ( ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_A ) && ( f->mode != FN_FILE_RDP )
      && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_AP ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  /* _f_extend_file() mustn't be called with SYNC_A files */
  if ( f->state & F_FILE_ST_SYNC )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  /* check if new file size reach 4GB limit, if it does it returns with EOF */
  if ( ( f->filesize + n_bytes <= f->filesize ) || ( f->filesize + n_bytes == 0 ) )
  {
    return fn_setlasterror( fm, F_ERR_EOF );
  }

#if SAFEFAT
  SAFEFILE( f )
  {
    i_ret = _f_checkwritecluster( vi, f );
    if ( i_ret )
    {
      return fn_setlasterror( fm, i_ret );
    }
  }
#endif

  f->datawritten = 0;
  while ( n_bytes )
  {
    uint32_t  i_wrsize = n_bytes;

    /* check whether we reach the end of the file buffer */
    if ( f->relpos == ( vi->bootrecord.bytes_per_sector ) )
    {
      /* now it is full, so empty it */
      i_ret = _f_allocnextcluster( vi, f, 1u );
      if ( i_ret )
      {
#if NONSAFEFAT
        NONSAFEFILE( f )
        {
          if ( _f_abortwrite( vi, f ) == 0 )
          {
            return fn_setlasterror( fm, i_ret );
          }
        }
#endif

#if SAFEFAT
        SAFEFILE( f )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
        }
#endif

        return fn_setlasterror( fm, i_ret );
      }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
      NONSAFEFILE( f )
      {
        _fn_updateseekpos( f, vi );
      }
#endif

      /* increaseing positions */
      f->abspos += f->relpos;
      f->relpos = 0;

      /* goto next */
      f->pos.sector++;

      /* if remaining bytes are less then (vi->bootrecord.bytes_per_sector) then read the content of next sector */
      if ( i_wrsize < ( vi->bootrecord.bytes_per_sector ) )
      {
        i_ret = _f_getcurrsector( vi, f, NULL, 0 );

        if ( i_ret )
        {
          if ( i_ret != F_ERR_EOF )
          {
#if NONSAFEFAT
            NONSAFEFILE( f )
            {
              if ( _f_abortwrite( vi, f ) == 0 )
              {
                return fn_setlasterror( fm, i_ret );
              }
            }
#endif

#if SAFEFAT
            SAFEFILE( f )
            {
              f->mode |= FN_FILE_ABORT_FLAG;
            }
#endif
            return fn_setlasterror( fm, i_ret );
          }
        }
      }
    }

    /* limit datawrites up to sectorsize */
    if ( i_wrsize >= ( vi->bootrecord.bytes_per_sector ) - f->relpos )
    {
      i_wrsize = ( vi->bootrecord.bytes_per_sector ) - f->relpos;
    }

    /* check wheter whole sector is needed to be written*/
    if ( i_wrsize == ( vi->bootrecord.bytes_per_sector ) )
    {
      /* check if this is the last data write */
      if ( n_bytes == i_wrsize )
      {
        f->datawritten = 1;
        i_ret = _f_allocnextcluster( vi, f, 1u );
        if ( i_ret )
        {
#if NONSAFEFAT
          NONSAFEFILE( f )
          {
            if ( _f_abortwrite( vi, f ) == 0 )
            {
              return fn_setlasterror( fm, i_ret );
            }
          }
#endif
#if SAFEFAT
          SAFEFILE( f )
          {
            f->mode |= FN_FILE_ABORT_FLAG;
          }
#endif
          return fn_setlasterror( fm, i_ret );
        }
      }
    }
    else
    {
      /* alloc new cluster (allocation is done only when current sector is out of current cluster) */
      i_ret = _f_allocnextcluster( vi, f, 1 );
      if ( i_ret )
      {
#if NONSAFEFAT
        NONSAFEFILE( f )
        {
          if ( _f_abortwrite( vi, f ) == 0 )
          {
            return fn_setlasterror( fm, i_ret );
          }
        }
#endif
#if SAFEFAT
        SAFEFILE( f )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
        }
#endif
        return fn_setlasterror( fm, i_ret );
      }
    }


    n_bytes -= i_wrsize;

    f->relpos += i_wrsize;
    if ( f->filesize < f->abspos + f->relpos )
    {
      f->filesize = f->abspos + f->relpos;
    }
  } /* while( n_bytes ) */

  return fn_setlasterror( fm, F_NO_ERROR );
} /* _f_extend_file */


/****************************************************************************
 *
 * _f_fseek
 *
 * subfunction for f_seek it moves position into given offset and read
 * the current sector
 *
 * INPUTS
 *
 * vi - volume pointer
 * fm - multiuser structure
 * f - FN_FILEINT structure which file position needed to be modified
 * offset - position from start
 * forceread - forcing sector read
 * nowrite - don't write zeros when seeking beyond EOF
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int _f_fseek ( F_VOLUME * vi, F_MULTI * fm, FN_FILEINT * f, uint32_t offset, uint8_t forceread, uint8_t nowrite )
{
  unsigned long  remainingbytes;
  unsigned long  cluster;
  unsigned long  clustersize;
  int            ret;

  /* check whether we seeking beyond eof */
  if ( offset <= f->filesize )
  {
    remainingbytes = 0;
  }
  else
  {     /* yes we are seeking beyond eof */
    if ( ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_A ) && ( f->mode != FN_FILE_AP ) )
    {
      return F_ERR_NOTOPEN;
    }

    remainingbytes = offset - f->filesize;
    offset = f->filesize;
  }

  if ( !forceread )
  {
    /* check whether we are seeking in the current sector */
    if ( ( offset >= f->abspos ) && ( offset < f->abspos + ( vi->bootrecord.bytes_per_sector ) ) && ( !remainingbytes ) )
    {
      f->relpos = offset - f->abspos;
      return F_NO_ERROR;
    }
  }

  /* check if file buffer was modified last time */
  if ( f->modified )
  {
    ret = _f_emptywritebuffer( vi, f, NULL );
    if ( ret )
    {
      f->mode |= FN_FILE_ABORT_FLAG;     /* cant accessed any more */
      return ret;
    }

    ret = _f_writefatsector( vi );
    if ( ret )
    {
      f->mode |= FN_FILE_ABORT_FLAG;
      return ret;
    }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
    NONSAFEFILE( f )
    {
      _fn_updateseekpos( f, vi );
    }
#endif
  }

  if ( !f->filesize )
  {
    /* seeking in no filesize file */
    if ( remainingbytes )
    {
      if ( nowrite )
      {
        return _f_extend_file( vi, fm, f, remainingbytes );
      }
      else
      {
        return _f_writezeros( vi, fm, f, remainingbytes );
      }
    }

    return F_NO_ERROR;
  }

  clustersize = vi->bootrecord.sector_per_cluster;
  clustersize *= ( vi->bootrecord.bytes_per_sector );

  {
    unsigned long  seek_cluster = offset / clustersize;
    unsigned long  curr_cluster = f->abspos / clustersize;

/*  check offset in the seekpos table compared by f->abspos */
#if ( F_MAXSEEKPOS )
 #if NONSAFEFAT
    NONSAFEFILE( f )
    {
      if ( vi->seekpos_enabled )
      {
        char  set = 1;

        if ( seek_cluster >= curr_cluster )
        {
          f->abspos = curr_cluster * clustersize;
          set = 0;
        }
        else
        {
          f->abspos = 0;
          f->pos.prevcluster = 0;
          f->pos.cluster = f->startcluster;
        }

        {
          long  pos = (long)( offset >> f->seekshift );

          pos--;
          if ( pos >= F_MAXSEEKPOS )
          {
            pos = F_MAXSEEKPOS - 1;
          }

          for ( ; pos >= 0 ; pos-- )
          {
            if ( f->seekpos[pos] != -1 )
            {
              /* check whether new position is closer */
              if ( f->abspos < (unsigned long)( ( pos + 1 ) << f->seekshift ) )
              {
                f->abspos = (unsigned long)( ( pos + 1 ) << f->seekshift );
                offset -= ( pos + 1 ) << f->seekshift;
                f->pos.cluster = (unsigned long)f->seekpos[pos];
                f->pos.prevcluster = (unsigned long)f->seekprev[pos];
                set = 1;
              }
              else
              {
                offset -= curr_cluster * clustersize;
                set = 1;
              }

              break;
            }
          }

          /* check whether offset is calculated already */
          if ( !set )
          {
            offset -= curr_cluster * clustersize;
          }
        }
      } /* if( vi->seekpos_enabled ) */
      else
      {
        if ( seek_cluster >= curr_cluster )
        {
          /* Seek is in the current/following clusters */
          f->abspos = curr_cluster * clustersize;
          offset -= curr_cluster * clustersize;
        }
        else
        {
          f->abspos = 0;
          f->pos.prevcluster = 0;
          f->pos.cluster = f->startcluster;
        }
      } /* else( vi->seekpos_enabled ) */
    }   /* NONSAFEFILE */
 #endif /* if NONSAFEFAT */

 #if SAFEFAT
    SAFEFILE( f )
    {
      if ( seek_cluster >= curr_cluster )
      {
        /* Seek is in the current/following clusters */
        f->abspos = curr_cluster * clustersize;
        offset -= curr_cluster * clustersize;
      }
      else
      {
        f->abspos = 0;
        f->pos.prevcluster = 0;
        f->pos.cluster = f->startcluster;

        if ( f->state & F_FILE_ST_SAFESEEK )
        {
          ret = cf_seektozero( vi, f );
          if ( ret )
          {
            f->mode |= FN_FILE_ABORT_FLAG;           /* cant accessed any more */
            return ret;
          }
        }
      }
    }
 #endif /* if SAFEFAT */

#else /* if ( F_MAXSEEKPOS ) */
    if ( seek_cluster >= curr_cluster )
    {
      /* Seek is in the current/following clusters */
      f->abspos = curr_cluster * clustersize;
      offset -= curr_cluster * clustersize;
    }
    else
    {
      f->abspos = 0;
      f->pos.prevcluster = 0;
      f->pos.cluster = f->startcluster;
 #if SAFEFAT
      SAFEFILE( f )
      {
        if ( f->state & F_FILE_ST_SAFESEEK )
        {
          ret = cf_seektozero( vi, f );
          if ( ret )
          {
            f->mode |= FN_FILE_ABORT_FLAG;           /* cant accessed any more */
            return ret;
          }
        }
      }
 #endif
    }

#endif /* if ( F_MAXSEEKPOS ) */
    f->relpos = 0;
  }

  /* calc cluster */
  while ( offset >= clustersize )
  {
#if NONSAFEFAT
    NONSAFEFILE( f )
    {
      ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
      if ( ret )
      {
        f->mode |= FN_FILE_ABORT_FLAG;
        return ret;
      }
    }
#endif

#if SAFEFAT
    SAFEFILE( f )
    {
      if ( !( f->state & F_FILE_ST_SAFESEEK ) )
      {
        ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
        if ( ret )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
          return ret;
        }
      }
      else
      {
        ret = cf_setnextcluster( vi, f );
        if ( ret )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
          return ret;
        }

        ret = cf_getcluster( vi, f, 0, (uint32_t *)&cluster );
        if ( ret )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
          return ret;
        }
      }
    }
#endif /* if SAFEFAT */

    offset -= clustersize;
    f->abspos += clustersize;

    if ( ( cluster >= F_CLUSTER_RESERVED ) || ( cluster < 2 ) )
    {
      if ( !offset )
      {
        unsigned long  prev = f->pos.prevcluster;

        _f_clustertopos( vi, f->pos.cluster, &f->pos );
        f->pos.prevcluster = prev;

        f->pos.sector = f->pos.sectorend;

        if ( remainingbytes )
        {
          if ( nowrite )
          {
            return _f_extend_file( vi, fm, f, remainingbytes );
          }
          else
          {
            return _f_writezeros( vi, fm, f, remainingbytes );
          }
        }

        return F_NO_ERROR;         /* but eof! */
      }

      f->mode |= FN_FILE_ABORT_FLAG;
      return F_ERR_INVALIDSECTOR;
    }

    f->pos.prevcluster = f->pos.cluster;
    f->pos.cluster = cluster;

#if ( F_MAXSEEKPOS && NONSAFEFAT )
    NONSAFEFILE( f )
    {
      _fn_updateseekpos( f, vi );
    }
#endif
  }

  {
    unsigned long  prev = f->pos.prevcluster;
    _f_clustertopos( vi, f->pos.cluster, &f->pos );
    f->pos.prevcluster = prev;
  }

  while ( offset >= ( vi->bootrecord.bytes_per_sector ) )
  {
    f->pos.sector++;

    offset -= ( vi->bootrecord.bytes_per_sector );
    f->abspos += ( vi->bootrecord.bytes_per_sector );
  }

  f->relpos = offset;

  ret = _f_getcurrsector( vi, f, NULL, 0 );
  if ( ret )
  {
    return ret;
  }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
  NONSAFEFILE( f )
  {
    _fn_updateseekpos( f, vi );
  }
#endif

  if ( remainingbytes )
  {
    if ( nowrite )
    {
      return _f_extend_file( vi, fm, f, remainingbytes );
    }
    else
    {
      return _f_writezeros( vi, fm, f, remainingbytes );
    }
  }

  return F_NO_ERROR;
} /* _f_fseek */


/****************************************************************************
 *
 * _f_removechain
 *
 * remove cluster chain from fat
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - first cluster in the cluster chain
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/

#if NONSAFEFAT

int _f_removechain ( F_VOLUME * vi, unsigned long cluster )
{
  if ( cluster < vi->lastalloccluster )
  {   /* this could be the begining of alloc */
    vi->lastalloccluster = cluster;
  }

  while ( ( cluster < F_CLUSTER_RESERVED ) && ( cluster >= 2 ) )
  {
    unsigned long  nextcluster;

    int            ret = _f_getclustervalue( vi, cluster, &nextcluster );
    if ( ret )
    {
      return ret;
    }

    ret = _f_setclustervalue( vi, cluster, F_CLUSTER_FREE );
    if ( ret )
    {
      return ret;
    }

    if ( vi->cspaceok )
    {
      vi->clspace.clused--;
      vi->clspace.clfree++;
    }

 #if FATBITFIELD_ENABLE
    if ( vi->mediatype == F_FAT32_MEDIA )
    {
      unsigned long  sector = cluster / ( ( vi->bootrecord.bytes_per_sector ) / 4 );

      /* there is free cluster in this fatsector, release it */
      vi->fatbitfield[sector >> 3] &= ~(unsigned char)( 1 << ( sector & 7 ) );
    }

 #endif
    cluster = nextcluster;
  }

  return _f_writefatsector( vi );
} /* _f_removechain */

#endif /* if NONSAFEFAT */


/****************************************************************************
 *
 * _f_removechainandcontent
 *
 * remove cluster chain from fat and also reset cluster's sector content
 *
 * INPUTS
 *
 * vi - volume pointer
 * cluster - first cluster in the cluster chain
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/

#if NONSAFEFAT
 #if F_DELETE_CONTENT
int _f_removechainandcontent ( F_VOLUME * vi, unsigned long cluster )
{
  int  ret;

  if ( cluster < vi->lastalloccluster )
  {   /* this could be the begining of alloc */
    vi->lastalloccluster = cluster;
  }

  /* set 0xff into sectorbuffer */
  (void)psp_memset( vi->sectorbuffer, 0xff, ( vi->bootrecord.bytes_per_sector ) );

  while ( ( cluster < F_CLUSTER_RESERVED ) && ( cluster >= 2 ) )
  {
    unsigned long  nextcluster;

    ret = _f_getclustervalue( vi, cluster, &nextcluster );
    if ( ret )
    {
      return ret;
    }

    /* erase content of the clusters */
    {
      unsigned long  sector;
      int            sectorpercluster;
      F_POS          pos;
      _f_clustertopos( vi, cluster, &pos );

      /* do sector erase accelerated if possible, if not then do it manually */
      if ( _f_ioctl_multiplesectorerase( vi, pos.sectorbegin, vi->bootrecord.sector_per_cluster, vi->sectorbuffer ) )
      {
        sector = pos.sectorbegin;
        sectorpercluster = vi->bootrecord.sector_per_cluster;

        while ( sectorpercluster-- )
        {
          ret = _f_writesector( vi, vi->sectorbuffer, sector, 1 );

          if ( ret )
          {
            return ret;
          }

          sector++;
        }
      }
    }

    ret = _f_setclustervalue( vi, cluster, F_CLUSTER_FREE );
    if ( ret )
    {
      return ret;
    }

    if ( vi->cspaceok )
    {
      vi->clspace.clused--;
      vi->clspace.clfree++;
    }

  #if FATBITFIELD_ENABLE
    if ( vi->mediatype == F_FAT32_MEDIA )
    {
      unsigned long  sector = cluster / ( ( vi->bootrecord.bytes_per_sector ) / 4 );
      vi->fatbitfield[sector >> 3] &= ~(unsigned char)( 1 << ( sector & 7 ) );
    }

  #endif
    cluster = nextcluster;
  }

  ret = _f_ioctl_endofdelete( vi );
  if ( ret )
  {
    return ret;
  }

  return _f_writefatsector( vi );
} /* _f_removechainandcontent */
 #endif /* if F_DELETE_CONTENT */
#endif /* if NONSAFEFAT */


/****************************************************************************
 *
 * _f_updatefileentry
 *
 * Updated a file directory entry or removes the entry
 * and the fat chain belonging to it.
 *
 * INPUTS
 *
 * vi - volume info
 * f - internal file handler
 * remove - flag if remove is necessary
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
static int _f_updatefileentry ( F_VOLUME * vi, FN_FILEINT * f, int remove )
{
  uint16_t     time, date;
  F_DIRENTRY * de;
  int          ret;

  if ( remove )
  {
    f->mode |= FN_FILE_ABORT_FLAG;     /* file is aborted for further access */
  }

  de = (F_DIRENTRY *)( vi->direntry + sizeof( F_DIRENTRY ) * f->dirpos.pos );

  ret = _f_getdirsector( vi, f->dirpos.sector );
  if ( ret )
  {
    return ret;
  }

  _f_setdecluster( vi, de, f->startcluster );
  _f_set32bitl( de->filesize, f->filesize );

  _f_getcurrenttimedate( &time, &date );

  _f_set16bitl( de->cdate, date );          /* if there is realtime clock then creation date could be set from */
  _f_set16bitl( de->ctime, time );          /* if there is realtime clock then creation time could be set from */
  _f_set16bitl( de->lastaccessdate, date ); /* if there is realtime clock then lastaccess date could be set from */

#if F_FILE_CHANGED_EVENT
  if ( f_filechangedevent )
  {
    ST_FILE_CHANGED  fc;

    fc.action = FACTION_MODIFIED;

    fc.flags = FFLAGS_FILE_NAME | FFLAGS_LAST_WRITE | FFLAGS_SIZE;

    fc.attr = de->attr;
    fc.ctime = _f_get16bitl( de->ctime );
    fc.cdate = _f_get16bitl( de->cdate );
    fc.filesize = _f_get32bitl( de->filesize );

    psp_memcpy( fc.filename, f->filename, sizeof( fc.filename ) );

    f_filechangedevent( &fc );
  }

#endif /* if F_FILE_CHANGED_EVENT */

#if NONSAFEFAT
  NONSAFEVOLUME
  {
    ret = _f_writedirsector( vi );
  }
#endif

#if SAFEFAT
  SAFEVOLUME
  {
 #if LFN_ENABLE

    /* because of dircache update */
    ret = _f_writedirsector( vi );
    if ( ret )
    {
      return ret;
    }

 #endif

    /* check whether creation time needs to be modified */
    if ( f->state & F_FILE_ST_CRTTIME )
    {
      _f_set16bitl( de->crtdate, date );     /* if there is realtime clock then creation date could be set from */
      _f_set16bitl( de->crttime, time );     /* if there is realtime clock then creation time could be set from */
    }

    ret = safe_writede( vi, f->dirpos.sector, (unsigned short)( f->dirpos.pos ), de );
  }
#endif /* if SAFEFAT */

  return ret;
} /* _f_updatefileentry */


/****************************************************************************
 *
 * _f_checkreadlocked
 *
 * check if a given file is locked or not for reading
 *
 * INPUTS
 *
 * vi - volume info
 * drvnum - drive number
 * pos - pos structure contains directory entry pos
 * fapp - output filepointer if it finds file which appends
 *
 * RETURNS
 *
 * zero - if not locked
 * F_ERR_LOCKED - if locked
 *
 ***************************************************************************/
int _f_checkreadlocked ( F_VOLUME * vi, long drvnum, F_POS * pos, FN_FILEINT * * fapp )
{
  int32_t      ret;
  int32_t      idx;
  FN_FILEINT * f;

  ret = F_NO_ERROR;
  *fapp = 0; /* reset it */

  /* check all opened files */
  for ( idx = 0 ; idx < F_MAXFILES ; idx++ )
  {
#if USE_MALLOC
    f = p_filesystem->p_file_table[idx].p_file;
    if ( f == NULL )
    {
      continue;
    }

#else
    f = &p_filesystem->files[idx];
#endif

    if ( ( f->mode != FN_FILE_CLOSE ) && ( f->mode != FN_FILE_LOCKED ) ) /* if its not closed */
    {                                                                    /* same drive? same direntry? same dirsector? */
      if ( ( drvnum == f->drivenum ) && ( f->dirpos.pos == pos->pos ) && ( f->dirpos.sector == pos->sector ) )
      {
        if ( f->mode != FN_FILE_RD )     /* check if it is opened for read */
        {
          if ( ( f->mode == FN_FILE_A ) || ( f->mode == FN_FILE_AP )
              || ( f->mode == FN_FILE_WR ) || ( f->mode == FN_FILE_WRP ) )
          {
            if ( !( f->state & F_FILE_ST_SYNC ) )       /* check if already sync */
            {
              f->state |= F_FILE_ST_SYNC;             /* set sync */

              if ( _f_emptywritebuffer( vi, f, NULL ) )
              {
#if NONSAFEFAT
                NONSAFEFILE( f )
                {
                  (void)_f_updatefileentry( vi, f, 1 );
                }
#endif

                f->mode |= FN_FILE_ABORT_FLAG;
                break;
              }
            }

            /* append/write + read is allowed */
            *fapp = f;                  /* store current file */
          }
          else
          {
            ret = F_ERR_LOCKED;         /* it is locked */
            break;                      /* break out of the for() loop and return */
          }
        } /* if ( f->mode != FN_FILE_RD ) */
      }
    } /* if ( ( f->mode != FN_FILE_CLOSE ) && ( f->mode != FN_FILE_LOCKED ) ) */
  }   /* for( 0 .. F_MAXFILES ) */

  return ret;
} /* _f_checkreadlocked */


/****************************************************************************
 *
 * _f_check_handle
 *
 * internal function it checks if a file handler is valid and converts it
 * into internal file handler
 *
 * INPUTS
 *
 * filehandle - which filehandle needs to be checked
 *
 * RETURNS
 *
 * 0 - if filehandle is not correct
 * FN_FILEINT structure pointer if successfully
 *
 ***************************************************************************/
FN_FILEINT * _f_check_handle ( FN_FILE * filehandle )
{
  FN_FILEINT * f;
  long         a = ( ( 1 << F_MAXFILES_SHIFT ) - 1 );

  if ( ( (long)filehandle & a ) >= F_MAXFILES )
  {
    return 0;                                       /* out of range */
  }

#if USE_MALLOC
  f = p_filesystem->p_file_table[( (long)filehandle & a )].p_file;
  if ( f == NULL )
  {
    return 0;                                       /* not opened yet */
  }

#else
  f = &p_filesystem->files[( (long)filehandle & a )];
#endif
  if ( filehandle != f->file.reference )
  {
    return 0;
  }

  return f;
} /* _f_check_handle */


/****************************************************************************
 *
 * _f_removesyncafile
 *
 * function which removes syncafile pointed to current file (a+) or
 * (r) removes syncafile and checks if there is other r files connected to
 *
 * INPUTS
 *
 * f - a+ file which is closed
 * abortflag  - set abort to r files (e.g. close has error)
 *
 ***************************************************************************/
static void _f_removesyncafile ( FN_FILEINT * f, int abortflag )
{
  int          a;
  FN_FILEINT * rfile;

  (void)abortflag;

  /* if sync is set then remove connection with syncfiles */
  /* check if file is a+ */
  if ( f->state & F_FILE_ST_SYNC )
  {
    for ( a = 0 ; a < F_MAXFILES ; a++ )
    {
#if USE_MALLOC
      rfile = p_filesystem->p_file_table[a].p_file;
      if ( rfile == NULL )
      {
        continue;
      }

#else
      rfile = &p_filesystem->files[a];
#endif

      if ( rfile->mode == FN_FILE_RD )
      {
        if ( rfile->syncafile == f )
        {
          /* set disconnected */
          rfile->syncafile = 0;
#if SAFEFAT
          SAFEFILE( f )
          {
            /* if there is an error in a+ close then set abort on r files*/
            if ( abortflag )
            {
              rfile->mode |= FN_FILE_ABORT_FLAG;
            }

            /* remove safe seek flag */
            rfile->state &= ~F_FILE_ST_SAFESEEK;
          }
#endif
        }
      }
    }
  }

  else if ( f->syncafile )
  {
    /* is this file r then?*/
    /* find if there is any remaining on a+ after current is removed */
    FN_FILEINT * afile = f->syncafile;

    if ( ( afile->mode == FN_FILE_A ) || ( afile->mode == FN_FILE_AP )
        || ( afile->mode == FN_FILE_WR ) || ( afile->mode == FN_FILE_WRP ) )
    {
      int  found = 0;

      /* remove syncafile */
      f->syncafile = 0;

      /* check whether others connects to its afile */
      for ( a = 0 ; a < F_MAXFILES ; a++ )
      {
#if USE_MALLOC
        rfile = p_filesystem->p_file_table[a].p_file;
        if ( rfile == NULL )
        {
          continue;
        }

#else
        rfile = &p_filesystem->files[a];
#endif

        if ( rfile->mode == FN_FILE_RD )
        {
          if ( rfile->syncafile == afile )
          {
            found = 1;
            break;
          }
        }
      }

      /* if not found other connection then remove sync flag */
      if ( !found )
      {
        afile->state &= ~F_FILE_ST_SYNC;       /* remove sync from a+ file */
      }
    }
  }
} /* _f_removesyncafile */


/****************************************************************************
 *
 * fn_abortclose
 *
 * close a previously opened file, and abort all operation so restore file's
 * last valid state (flushed or closed state)
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - which file needs to be closed
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/

#if SAFEFAT

int fn_abortclose ( F_MULTI * fm, FN_FILE * filehandle )
{
  FN_FILEINT * f = _f_check_handle( filehandle );
  int          rc = F_NO_ERROR;
  F_VOLUME   * vi;

  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  rc = _f_getvolume( fm, f->drivenum, &vi );
 #if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
 #else
  if ( f->file.reference != filehandle )
 #endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    rc = F_ERR_NOTOPEN;
  }

  if ( !rc )
  {
    /* restore file's clusters */
    rc = _s_restoreclusters( vi, f->s_name );
    if ( rc )
    {
      /* removing cf file, rc is already signal error */
      cf_remove( vi, f->s_name );
    }
    else
    {
      /* removing cf file*/
      rc = cf_remove( vi, f->s_name );
    }

    /* make the file handle invalid */
    if ( !rc )
    {
      rc = _f_inc_mount_count();
    }
  }

  if ( rc != F_ERR_NOTOPEN )
  {
    /* removing sync afile connections */
    _f_removesyncafile( f, rc );

    /* release file */
    f->mode = FN_FILE_CLOSE;
  }

  return fn_setlasterror( fm, rc );
} /* fn_abortclose */

#endif /* if SAFEFAT */


/****************************************************************************
 *
 * fn_close
 *
 * close a previously opened file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - which file needs to be closed
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_close ( F_MULTI * fm, FN_FILE * filehandle )
{
  FN_FILEINT * f = _f_check_handle( filehandle );
  int          rc = F_NO_ERROR;
  F_VOLUME   * vi;

#if USE_MALLOC
  uint32_t  idx;
#endif

  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  rc = _f_getvolume( fm, f->drivenum, &vi );
#if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
#else
  if ( f->file.reference != filehandle )
#endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    rc = F_ERR_NOTOPEN;
  }

  if ( !rc )
  {
    /* check if it was aborted 1st */
    if ( f->mode & FN_FILE_ABORT_FLAG )
    {
#if SAFEFAT
      SAFEFILE( f )
      {
        rc = cf_flush( vi, f );

        if ( rc )
        {
          /* restore file's clusters - preserve rc */
          _s_restoreclusters( vi, f->s_name );
        }
        else
        {
          /* restore file's clusters */
          rc = _s_restoreclusters( vi, f->s_name );
        }

        if ( rc )
        {
          /* removing cf file, rc is already signal error */
          cf_remove( vi, f->s_name );
        }
        else
        {
          /* removing cf file*/
          rc = cf_remove( vi, f->s_name );
        }
      }
#endif /* if SAFEFAT */
    }
    else
    {
      switch ( f->mode )
      {
        case FN_FILE_CLOSE:
          return fn_setlasterror( fm, F_ERR_NOTOPEN );                  /* it was not open */

        case FN_FILE_RD:
          break;

        case FN_FILE_RDP:
        case FN_FILE_WR:
        case FN_FILE_A:
        case FN_FILE_AP:
        case FN_FILE_WRP:

#if SAFEFAT
          SAFEVOLUME
          {
            rc = safe_entercommand( vi );
            if ( rc )
            {
              break;
            }

            SAFEFILE( f )
            {
              rc = cf_flush( vi, f );
              if ( rc )
              {
                break;
              }
            }
          }
#endif  /* if SAFEFAT */

          if ( _f_emptywritebuffer( vi, f, NULL ) )
          {
#if NONSAFEFAT
            NONSAFEVOLUME
            {
              (void)_f_updatefileentry( vi, f, 1 );
            }
#endif
            rc = F_ERR_WRITE;
            break;
          }

          if ( _f_writefatsector( vi ) )
          {
#if NONSAFEFAT
            NONSAFEVOLUME
            {
              (void)_f_updatefileentry( vi, f, 1 );
            }
#endif
            rc = F_ERR_WRITE;
            break;
          }

#if FATCACHE_ENABLE
          if ( _f_fatcache_flush( vi ) )
          {
            rc = F_ERR_WRITE;
            break;
          }

#endif
          _f_syncfiles( vi, fm, f );       /* f->mode must be correct */

          rc = _f_updatefileentry( vi, f, 0 );

#if SAFEFAT
          SAFEVOLUME
          {
            SAFEFILE( f )
            {
              rc = safe_cfclose( vi, f );
              if ( rc )
              {
                break;
              }
            }

            rc = safe_ready( vi );
            if ( rc )
            {
              break;
            }

            rc = safe_docommands( vi );
            if ( rc )
            {
              break;
            }
          }           /* SAFEVOLUME */
#endif /* if SAFEFAT */
          break;
      } /* switch */
    }

    /* make the file handle invalid */
    if ( !rc )
    {
      rc = _f_inc_mount_count();
    }
  }

  if ( rc != F_ERR_NOTOPEN )
  {
    /* removing sync afile connections */
    _f_removesyncafile( f, rc );

    /* release file */
#if USE_MALLOC
    (void)F_MUTEX_GET( &g_fatmutex );
    idx = (uint32_t)filehandle & ( ( 1 << F_MAXFILES_SHIFT ) - 1 );
    p_filesystem->p_file_table[idx].p_file = NULL;
    psp_free( f );
    (void)F_MUTEX_PUT( &g_fatmutex );
#else
    f->mode = FN_FILE_CLOSE;
#endif
  }

  return fn_setlasterror( fm, rc );
} /* fn_close */


/****************************************************************************
 *
 * fn_flush_filebuffer
 *
 * flushes out f->writebuffer but doesn't update FAT or the drirectory entry
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - the buffer of which file needs to be flushed
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_flush_filebuffer ( F_MULTI * fm, FN_FILE * filehandle )
{
  F_VOLUME   * vi;
  FN_FILEINT * f = _f_check_handle( filehandle );
  int          ret;

  ret = F_ERR_NOTOPEN;

  if ( !!f )
  {
    ret = _f_getvolume( fm, f->drivenum, &vi );
  }

  if ( !ret )
  {
#if USE_MALLOC
    f = _f_check_handle( filehandle );
    if ( f == NULL )
#else
    if ( f->file.reference != filehandle )
#endif
    {
      /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( !ret )
  {
    switch ( f->mode )
    {
      case FN_FILE_RDP:
      case FN_FILE_WR:
      case FN_FILE_A:
      case FN_FILE_AP:
      case FN_FILE_WRP:

#if SAFEFAT
        SAFEFILE( f )
        {
          /* it's not allowed to call this function for safe files */
          ret = F_ERR_ACCESSDENIED;
        }
#endif /* if SAFEFAT */

        if ( f->state & F_FILE_ST_SYNC )
        {
          /* it's not allowed to call this function for A, AP files which are
           * also open in RD mode */
          ret = F_ERR_ACCESSDENIED;
        }

        if ( !ret )
        {
          if ( _f_emptywritebuffer( vi, f, NULL ) )
          {
            ret = F_ERR_WRITE;
          }
        }

        break;

      default:
        ret = F_ERR_NOTOPEN;
        break;
    } /* switch */
  }   /* if( !ret ) */

  return fn_setlasterror( fm, ret );
} /* fn_flush_filebuffer */


/****************************************************************************
 *
 * fn_flush
 *
 * flushing current content a file into physical.
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - which file needs to be flushed
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_flush ( F_MULTI * fm, FN_FILE * filehandle )
{
  F_VOLUME   * vi;
  FN_FILEINT * f = _f_check_handle( filehandle );
  int          ret;

  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  ret = _f_getvolume( fm, f->drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

#if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
#else
  if ( f->file.reference != filehandle )
#endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  switch ( f->mode )
  {
    case FN_FILE_RDP:
    case FN_FILE_WR:
    case FN_FILE_A:
    case FN_FILE_AP:
    case FN_FILE_WRP:

#if SAFEFAT
      SAFEVOLUME
      {
        ret = safe_entercommand( vi );
        if ( ret )
        {
          break;
        }

        SAFEFILE( f )
        {
          ret = cf_flush( vi, f );
          if ( ret )
          {
            return fn_setlasterror( fm, ret );
          }
        }
      }
#endif /* if SAFEFAT */

      if ( _f_emptywritebuffer( vi, f, NULL ) )
      {
#if NONSAFEFAT
        NONSAFEVOLUME
        {
          (void)_f_updatefileentry( vi, f, 1 );
        }
#endif
        return fn_setlasterror( fm, F_ERR_WRITE );
      }

      if ( _f_writefatsector( vi ) )
      {
#if NONSAFEFAT
        NONSAFEVOLUME
        {
          (void)_f_updatefileentry( vi, f, 1 );
        }
#endif
        return fn_setlasterror( fm, F_ERR_WRITE );
      }

#if FATCACHE_ENABLE
      if ( _f_fatcache_flush( vi ) )
      {
        return fn_setlasterror( fm, F_ERR_WRITE );
      }

#endif
      _f_syncfiles( vi, fm, f );

      ret = _f_updatefileentry( vi, f, 0 );

#if SAFEFAT
      SAFEVOLUME
      {
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        SAFEFILE( f )
        {
          ret = safe_cfflush( vi, f );
          if ( ret )
          {
            return fn_setlasterror( fm, ret );
          }
        }

        ret = safe_ready( vi );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        ret = safe_docommands( vi );
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }

        SAFEFILE( f )
        {
          /* reload CFO from new CFN */
          ret = cf_reloadcfo( vi, f );
        }
      }           /* SAFEVOLUME */
#endif /* if SAFEFAT */
      return fn_setlasterror( fm, ret );
  } /* switch */

  return fn_setlasterror( fm, F_ERR_NOTOPEN );          /* it was not open */
} /* fn_flush */


/****************************************************************************
 *
 * fn_read
 *
 * read data from file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * buf - where the store data
 * size - size of items to be read
 * size_st - number of items need to be read
 * filehandle - file where to read from
 *
 * RETURNS
 *
 * with the number of read items
 *
 ***************************************************************************/

#if F_SUPPORT_TI64K
long fn_read_sub ( F_MULTI * fm, void * buf, long size, long size_st, FN_FILE * filehandle )
#else
long fn_read ( F_MULTI * fm, void * buf, long size, long size_st, FN_FILE * filehandle )
#endif
{
  FN_FILEINT  * f;
  char        * buffer = (char *)buf;
  long          retsize = 0;
  long          rs = size;
  int           direct = 0;
  unsigned int  N = 0;
  F_VOLUME    * vi;
  int           ret;

  /* check if file is open */
  f = _f_check_handle( filehandle );
  if ( !f )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* getting volume information */
  ret = _f_getvolume( fm, f->drivenum, &vi );
  if ( ret )
  {
    fn_setlasterror_noret( fm, ret );
    return 0;     /* cant read any */
  }

#if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
#else
  if ( f->file.reference != filehandle )
#endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* check file mode validity only allowed for read r,r+,w+,a+ */
  if ( ( f->mode != FN_FILE_RD ) && ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_AP ) )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* calculate whole read size*/
  size *= size_st;

  /* size can be posititive number only, more than 2GB read is not allowed */
  if ( size < 0 )
  {
    fn_setlasterror_noret( fm, F_ERR_UNKNOWN );
    return 0;
  }

  /* check if size is zero */
  if ( size == 0 )
  {
    fn_setlasterror_noret( fm, F_NO_ERROR );
    return 0;
  }


  /* check whether read len longer than the file */
  if ( size + f->relpos + f->abspos >= f->filesize )
  {
    size = (long)( ( f->filesize ) - ( f->relpos ) - ( f->abspos ) ); /* calculate new size */

    if ( size <= 0 )
    {
      fn_setlasterror_noret( fm, F_NO_ERROR );
      return 0;
    }
  }

  while ( size )
  {
    unsigned long  rdsize = (unsigned long)size;

    /* check if we reach the end of the file buffer */
    if ( f->relpos == ( vi->bootrecord.bytes_per_sector ) )
    {
      /* file buffer was modified before (e.g. fn_write)*/
      if ( f->modified )
      {
        /* empty write buffer automatically goes to next sector */
        ret = _f_emptywritebuffer( vi, f, NULL );
        if ( ret )
        {
          f->mode |= FN_FILE_ABORT_FLAG;         /* no more read allowed */
          fn_setlasterror_noret( fm, ret );
          return retsize / rs;
        }

        ret = _f_writefatsector( vi );
        if ( ret )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
          fn_setlasterror_noret( fm, ret );
          return retsize / rs;
        }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
        NONSAFEFILE( f )
        {
          _fn_updateseekpos( f, vi );
        }
#endif
      }


      /* calculate new buffer positions */
      f->abspos += f->relpos;
      f->relpos = 0;

      /* goto next sector */
      f->pos.sector++;

      /* if size is bigger than a sector */
      if ( size > ( vi->bootrecord.bytes_per_sector ) )
      {
        direct = 1;

        /* calculate number of sector requested */
        N = (unsigned int)( size / ( vi->bootrecord.bytes_per_sector ) );

        /* get the number of sectors direct into the buffer */
        ret = _f_getcurrsector( vi, f, buffer, &N );

        /* N's value is re-set in _f_getcurrsector according how many sector is read */
        if ( N )
        {
          /* update last sector into file buffer if this was the last read sector */
          if ( size == (long)N * ( vi->bootrecord.bytes_per_sector ) )
          {
            (void)psp_memcpy( f->data, buffer + ( N - 1 ) * ( vi->bootrecord.bytes_per_sector ), ( vi->bootrecord.bytes_per_sector ) );
          }

          /* update size, buffer, and return size */
          --N;
          N *= ( vi->bootrecord.bytes_per_sector );
          buffer += N;
          size -= N;
          retsize += N;

          /* f->abspos+=N;*/ /* it is updated in getcurrsector in this case */
        }
      }
      else
      {
        direct = 0;

        /* get content from volume data into file data buffer */
        ret = _f_getcurrsector( vi, f, NULL, 0 );
      }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
      NONSAFEFILE( f )
      {
        _fn_updateseekpos( f, vi );
      }
#endif

      /* signal error if found eof before filesize */
      if ( ( ret == F_ERR_EOF ) && ( !size ) )
      {
        fn_setlasterror_noret( fm, F_NO_ERROR );
        return retsize / rs;
      }

      if ( ret )
      {
        f->mode |= FN_FILE_ABORT_FLAG;       /* no more read allowed */
        fn_setlasterror_noret( fm, ret );
        return retsize / rs;
      }
    }

    /* set rdsize lessthan or equal as (vi->bootrecord.bytes_per_sector) */
    if ( rdsize >= ( vi->bootrecord.bytes_per_sector ) - f->relpos )
    {
      rdsize = ( vi->bootrecord.bytes_per_sector ) - f->relpos;
    }

    /* if there wasn't direct copy then copy data */
    if ( !direct )
    {
      unsigned char * ptr = f->data;

      /* check if this file has a syncronization file (a,a+ paralell write)*/
      if ( f->syncafile )
      {
        char  mode = f->syncafile->mode;

        /* only this a,a+,w,w+ is allowed to be synced */
        if ( ( mode == FN_FILE_AP ) || ( mode == FN_FILE_A ) || ( mode == FN_FILE_WR ) || ( mode == FN_FILE_WRP ) )
        {
          /* check range */
          if ( f->abspos == f->syncafile->abspos )
          {
            ptr = f->syncafile->data;           /* set source to syncfile buffer */
          }
        }
        else
        {
          f->syncafile = 0;         /* other modes so disconnect */
#if SAFEFAT
          SAFEFILE( f )
          {
            /* remove safe seek flag */
            f->state &= ~F_FILE_ST_SAFESEEK;
          }
#endif
        }
      }

      (void)psp_memcpy( (void *)buffer, (void *)( ptr + f->relpos ), (unsigned int)rdsize );
    }

    /* update buffer, position in filebuffer, size and return size */
    buffer += rdsize;
    f->relpos += rdsize;
    size -= rdsize;
    retsize += rdsize;
  }

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return retsize / rs;
} /* fn_read */


/****************************************************************************
 *
 * fn_read
 *
 * read data from file, this is a TI extension   for handling 64K boundary
 * problem
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * buf - where the store data
 * size - size of items to be read
 * size_st - number of items need to be read
 * filehandle - file where to read from
 *
 * RETURNS
 *
 * with the number of read items
 *
 ***************************************************************************/

#if F_SUPPORT_TI64K
long fn_read ( F_MULTI * fm, void * buf, long size, long size_st, FN_FILE * filehandle )
{
  unsigned long  data = (unsigned long)buf;
  long           storedsize = 0;

  long           allsize = (long)( size * size_st );

  /* check if size is zero */
  if ( allsize == 0 )
  {
    fn_setlasterror_noret( fm, F_NO_ERROR );
    return 0;     /* size is zero */
  }

  /* check if size is negative more than 2 GB is not allowed */
  if ( allsize < 0 )
  {
    fn_setlasterror_noret( fm, F_ERR_UNKNOWN );
    return 0;     /* size is negative */
  }

  while ( allsize )
  {
    long  rsize;
    long  dsize = (long)( 0x10000 - ( data & 0xffff ) );

    if ( dsize > allsize )
    {
      dsize = allsize;
    }

    rsize = fn_read_sub( fm, (void *)data, 1, dsize, filehandle );
    storedsize += rsize;

    if ( rsize != dsize )
    {
      /* calculate all stored size divided by item size */
      return storedsize / size;
    }

    data += dsize;
    allsize -= dsize;
  }

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return size_st;
} /* fn_read */
#endif /* if F_SUPPORT_TI64K */


/****************************************************************************
 *
 * _f_abortwrite
 *
 * Aborts write, puts the file to closed state, empties cache and updates
 * file entry.
 *
 * INPUT
 *
 * vi - volume pointer
 * f - FN_FILEINT structure which file position needed to be modified
 *
 * RETURN
 *
 * error codes or zero if success
 *
 ***************************************************************************/

#if NONSAFEFAT

static int _f_abortwrite ( F_VOLUME * vi, FN_FILEINT * f )
{
  int  ret;

  f->mode |= FN_FILE_ABORT_FLAG;   /* file is aborted for further access */

  ret = _f_emptywritecache( vi, f );

 #if SAFEFAT
  SAFEVOLUME
  {
    if ( !ret )
    {
      ret = safe_entercommand( vi );
    }
  }
 #endif /* if SAFEFAT */

  if ( ( ret == F_NO_ERROR ) && f->startcluster )
  {
    ret = _f_updatefileentry( vi, f, 0 );
  }
  else
  {
    (void)_f_updatefileentry( vi, f, 1 );

    /* skip return value */
  }

 #if SAFEFAT
  SAFEVOLUME
  {
    if ( !ret )
    {
      ret = safe_ready( vi );
    }

    if ( !ret )
    {
      ret = safe_docommands( vi );
    }
  }
 #endif /* if SAFEFAT */

  return ret;
} /* _f_abortwrite */

#endif /* if NONSAFEFAT */


/****************************************************************************
 *
 * fn_write
 *
 * write data into file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * buf - where the store data
 * size - size of items to be read
 * size_st - number of items need to be read
 * filehandle - file where to write to
 *
 * RETURNS
 *
 * with the number of written items
 *
 ***************************************************************************/

#if SAFEFAT

static int _f_checkwritecluster ( F_VOLUME * vi, FN_FILEINT * f )
{
  uint32_t  clo;
  uint32_t  cln;
  int32_t   ret;

  ret = cf_getcluster( vi, f, &clo, &cln );
  if ( ret )
  {
    return ret;
  }

  /* check whether new cluster is needed */
  if ( ( cln ) && ( clo == cln ) )
  {
    if ( f->pos.cluster )
    {
      unsigned long  diff = f->pos.sector - f->pos.sectorbegin;

      /* set last position, force allocation */
      f->pos.sector = f->pos.sectorend;

      ret = _f_allocnextcluster( vi, f, 0 );
      if ( ret )
      {
        return ret;
      }

      /* set relative sector position back */
      f->pos.sector += diff;
    }
  }

  return F_NO_ERROR;
} /* _f_checkwritecluster */

#endif /* if SAFEFAT */


#if F_SUPPORT_TI64K
long fn_write_sub ( F_MULTI * fm, const void * buf, long size, long size_st, FN_FILE * filehandle )
#else
long fn_write ( F_MULTI * fm, const void * buf, long size, long size_st, FN_FILE * filehandle )
#endif
{
  F_VOLUME   * vi;
  FN_FILEINT * f = _f_check_handle( filehandle );
  char       * buffer = (char *)buf;
  long         retsize = 0;

#if NONSAFEFAT
  long           retsize2 = 0;
#endif
  unsigned long  filesize2;
  int            ret;
  char         * ptr = NULL;
  long           ws = size;

  /* check if file is open */
  if ( !f )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* checking if drive is exist and get the volume pointer */
  ret = _f_getvolume( fm, f->drivenum, &vi );
  if ( ret )
  {
    fn_setlasterror_noret( fm, ret );
    return 0;     /* can't write */
  }

#if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
#else
  if ( f->file.reference != filehandle )
#endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* check modes where write is allowed w,w+,r+,a,a+ */
  if ( ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_A ) && ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_AP ) )
  {
    fn_setlasterror_noret( fm, F_ERR_NOTOPEN );
    return 0;
  }

  /* get the whole size */
  size *= size_st;

  /* check if size is negative more than 2 GB is not allowed */
  if ( size < 0 )
  {
    fn_setlasterror_noret( fm, F_ERR_UNKNOWN );
    return 0;     /* size is negative */
  }

  /* check if size is zero */
  if ( size == 0 )
  {
    fn_setlasterror_noret( fm, F_NO_ERROR );
    return 0;     /* size is zero */
  }

  /* check if new file size reach 4GB limit, if it does it returns with EOF */
  if ( ( f->filesize + size <= f->filesize ) || ( f->filesize + size == 0 ) )
  {
    fn_setlasterror_noret( fm, F_ERR_EOF );
    return 0;     /* fn_write simple rejects write beyond 4GB of data */
  }

  if ( ( f->mode == FN_FILE_A ) || ( f->mode == FN_FILE_AP ) )
  {
    ret = _f_fseek( vi, fm, f, f->filesize, 0u, 0u );
    if ( ret != F_NO_ERROR )
    {
      fn_setlasterror_noret( fm, ret );
      return 0;
    }
  }

#if SAFEFAT
  SAFEFILE( f )
  {
    ret = _f_checkwritecluster( vi, f );
    if ( ret )
    {
      fn_setlasterror_noret( fm, ret );
      return 0;   /* fn_write simple rejects write beyond 4GB of data */
    }
  }
#endif

  f->datawritten = 0;
  filesize2 = f->filesize;
  while ( size )
  {
    unsigned long  wrsize = (unsigned long)size;

    /* check whether we reach the end of the file buffer */
    if ( f->relpos == ( vi->bootrecord.bytes_per_sector ) )
    {
      /* now it is full, so empty it */
      ret = _f_emptywritebuffer( vi, f, ptr );
      if ( ret )
      {
        f->filesize = filesize2;

#if NONSAFEFAT
        NONSAFEFILE( f )
        {
          if ( _f_abortwrite( vi, f ) == 0 )
          {
            fn_setlasterror_noret( fm, ret );
            return retsize2 / ws;
          }
        }
#endif

#if SAFEFAT
        SAFEFILE( f )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
        }
#endif

        fn_setlasterror_noret( fm, ret );
        return 0;
      }

#if ( F_MAXSEEKPOS && NONSAFEFAT )
      NONSAFEFILE( f )
      {
        _fn_updateseekpos( f, vi );
      }
#endif

      /* increaseing positions */
      f->abspos += f->relpos;
      f->relpos = 0;

      /* goto next */
      f->pos.sector++;

      /* if remaining bytes are less then (vi->bootrecord.bytes_per_sector) then read the content of next sector */
      if ( wrsize < ( vi->bootrecord.bytes_per_sector ) )
      {
        ret = _f_getcurrsector( vi, f, NULL, 0 );

        if ( ret )
        {
          if ( ret != F_ERR_EOF )
          {
#if NONSAFEFAT
            NONSAFEFILE( f )
            {
              if ( _f_abortwrite( vi, f ) == 0 )
              {
                fn_setlasterror_noret( fm, ret );
                return retsize / ws;
              }
            }
#endif

#if SAFEFAT
            SAFEFILE( f )
            {
              f->mode |= FN_FILE_ABORT_FLAG;
            }
#endif
            fn_setlasterror_noret( fm, ret );
            return 0;
          }
        }
      }
    }

    /* limit datawrites up to sectossize */
    if ( wrsize >= ( vi->bootrecord.bytes_per_sector ) - f->relpos )
    {
      wrsize = ( vi->bootrecord.bytes_per_sector ) - f->relpos;
    }

    /* file buffer is modified */
    f->modified = 1;

    /* check wheter whole sector is needed to be written*/
    if ( wrsize == ( vi->bootrecord.bytes_per_sector ) )
    {
      /* caching buffer for later storing */
      ptr = buffer;

      /* check if sync is needed for data content */
      if ( f->state & F_FILE_ST_SYNC )
      {
        _f_syncfilescontent( f, (unsigned char *)buffer, 0, ( vi->bootrecord.bytes_per_sector ) );
      }

      /* check if this is the last data write */
      if ( (unsigned long)size == wrsize )
      {
        (void)psp_memcpy( (void *)( f->data ), (void *)buffer, ( vi->bootrecord.bytes_per_sector ) );
        f->datawritten = 1;

        ret = _f_emptywritebuffer( vi, f, ptr );
        if ( ret )
        {
#if NONSAFEFAT
          NONSAFEFILE( f )
          {
            if ( _f_abortwrite( vi, f ) == 0 )
            {
              fn_setlasterror_noret( fm, ret );
              return retsize / ws;
            }
          }
#endif
#if SAFEFAT
          SAFEFILE( f )
          {
            f->mode |= FN_FILE_ABORT_FLAG;
          }
#endif
          fn_setlasterror_noret( fm, ret );
          return 0;
        }
      }
    }
    else
    {
      (void)psp_memcpy( (void *)( f->data + f->relpos ), (void *)buffer, (unsigned int)wrsize );

      /* check if sync is needed for data content */
      if ( f->state & F_FILE_ST_SYNC )
      {
        _f_syncfilescontent( f, f->data, (int)f->relpos, (int)wrsize );
      }

      /* alloc new cluster (allocation is done only when current sector is out of current cluster) */
      ret = _f_allocnextcluster( vi, f, 1 );
      if ( ret )
      {
#if NONSAFEFAT
        NONSAFEFILE( f )
        {
          if ( _f_abortwrite( vi, f ) == 0 )
          {
            fn_setlasterror_noret( fm, ret );
            return retsize / ws;
          }
        }
#endif
#if SAFEFAT
        SAFEFILE( f )
        {
          f->mode |= FN_FILE_ABORT_FLAG;
        }
#endif
        fn_setlasterror_noret( fm, ret );
        return 0;
      }
    }


    buffer += wrsize;
    size -= wrsize;

#if NONSAFEFAT
    retsize2 = retsize;
#endif
    retsize += wrsize;
    f->relpos += wrsize;
    filesize2 = f->filesize;
    if ( f->filesize < f->abspos + f->relpos )
    {
      f->filesize = f->abspos + f->relpos;
    }
  }

  ret = _f_emptywritecache( vi, f );
  if ( ret )
  {
    f->mode |= FN_FILE_ABORT_FLAG;

    fn_setlasterror_noret( fm, ret );
    return 0;
  }

  if ( f->state & F_FILE_ST_SYNC )
  {
    ret = _f_emptywritebuffer( vi, f, NULL );
    if ( ret )
    {
#if NONSAFEFAT
      NONSAFEFILE( f )
      {
        (void)_f_updatefileentry( vi, f, 1 );
      }
#endif

      f->mode |= FN_FILE_ABORT_FLAG;
      fn_setlasterror_noret( fm, ret );
      return 0;
    }

    _f_syncfiles( vi, fm, f );
  }

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return retsize / ws;
} /* fn_write */


/****************************************************************************
 *
 * fn_write
 *
 * write data int file, this is a TI extension   for handling 64K boundary
 * problem
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * buf - where the get data
 * size - size of items to be written
 * size_st - number of items need to be written
 * filehandle - file where to write to
 *
 * RETURNS
 *
 * with the number of read items
 *
 ***************************************************************************/

#if F_SUPPORT_TI64K
long fn_write ( F_MULTI * fm, const void * buf, long size, long size_st, FN_FILE * filehandle )
{
  unsigned long  data = (unsigned long)buf;
  long           readsize = 0;

  long           allsize = (long)( size * size_st );

  /* check if size is zero */
  if ( allsize == 0 )
  {
    fn_setlasterror_noret( fm, F_NO_ERROR );
    return 0;     /* size is zero */
  }

  /* check if size is negative more than 2 GB is not allowed */
  if ( allsize < 0 )
  {
    fn_setlasterror_noret( fm, F_ERR_UNKNOWN );
    return 0;     /* size is negative */
  }

  while ( allsize )
  {
    long  wsize;
    long  dsize = (long)( 0x10000 - ( data & 0xffff ) );

    if ( dsize > allsize )
    {
      dsize = allsize;
    }

    wsize = fn_write_sub( fm, (void *)data, 1, dsize, filehandle );
    readsize += wsize;

    if ( wsize != dsize )
    {
      /* calculate all read size divided by item size */
      return readsize / size;
    }

    data += dsize;
    allsize -= dsize;
  }

  fn_setlasterror_noret( fm, F_NO_ERROR );
  return size_st;
} /* fn_write */
#endif /* if F_SUPPORT_TI64K */


/****************************************************************************
 *
 * fn_seek
 *
 * moves position into given offset in given file
 *
 * INPUTS
 *
 * filehandle - FN_FILE structure which file position needed to be modified
 * offset - relative position
 * whence - where to calculate position (FN_SEEK_SET,FN_SEEK_CUR,FN_SEEK_END)
 *          FN_SEEK_NOWRITE is a flag which tells no to write zeros when seeking
 *          beyond EOF
 *
 * RETURNS
 *
 * 0 - if successfully
 * other - if any error
 *
 ***************************************************************************/
int fn_seek ( F_MULTI * fm, FN_FILE * filehandle, long offset, long whence )
{
  FN_FILEINT * f;
  F_VOLUME   * vi;
  int32_t      ret;
  uint32_t     pos;
  uint8_t      nowrite;

  ret = F_NO_ERROR;
  pos = 0u;
  nowrite = 0u;
  vi = 0;

  f = _f_check_handle( filehandle );
  if ( !f )
  {
    ret = F_ERR_NOTOPEN;
  }

  if ( ret == F_NO_ERROR )
  {
    ret = _f_getvolume( fm, f->drivenum, &vi );
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_MALLOC
    f = _f_check_handle( filehandle );
    if ( f == NULL )
#else
    if ( f->file.reference != filehandle )
#endif
    {
      /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( ( f->mode != FN_FILE_RD ) && ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_A )
        && ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_AP ) )
    {
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( whence & FN_SEEK_NOWRITE )
    {
      nowrite = 1u;
      whence &= ~FN_SEEK_NOWRITE;
    }

    switch ( whence )
    {
      case FN_SEEK_CUR:
        pos = f->abspos + f->relpos;
        break;

      case FN_SEEK_END:
        pos = f->filesize;
        break;

      case FN_SEEK_SET:
        pos = 0u;
        break;

      default:
        ret = F_ERR_NOTUSEABLE;
        break;
    } /* switch */
  }

  if ( ret == F_NO_ERROR )
  {
    if ( offset >= 0 )
    {
      if ( (uint32_t)( pos + offset ) < pos )
      {
        ret = F_ERR_INVALIDPOS;                             /* 4GB overrun on top */
      }
    }
    else
    {
      if ( (uint32_t)( pos + offset ) > pos )
      {
        ret = F_ERR_INVALIDPOS;                             /* 4GB overrun on bottom */
      }
    }
  }

  if ( ret == F_NO_ERROR )
  {
    ret = _f_fseek( vi, fm, f, pos + offset, 0u, nowrite );
  }

  return fn_setlasterror( fm, ret );
} /* fn_seek */


/****************************************************************************
 *
 * fn_tell
 *
 * Tells the current position of opened file
 *
 * INPUTS
 *
 * fm - multi structure
 * filehandle - which file needs the position
 *
 * RETURNS
 *
 * position in the file from start or -1 if any error
 *
 ***************************************************************************/
long fn_tell ( F_MULTI * fm, FN_FILE * filehandle )
{
  F_VOLUME   * vi;
  FN_FILEINT * f;
  long         ret;

  ret = F_NO_ERROR;
  f = _f_check_handle( filehandle );
  if ( !f )
  {
    ret = F_ERR_NOTOPEN;
  }

  if ( ret == F_NO_ERROR )
  {
    if ( ( f->drivenum < 0 ) || ( f->drivenum >= FN_MAXVOLUME ) )
    {
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_MALLOC

    ret = _f_get_pvol( fm, f->drivenum, &vi, 1u );

#else /* #if USE_MALLOC */

    vi = &p_filesystem->volumes[f->drivenum];
    ret = (long)_f_mutex_get( fm, vi );

#endif /* #else USE_MALLOC */
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_MALLOC
    f = _f_check_handle( filehandle );
    if ( f == NULL )
#else
    if ( f->file.reference != filehandle )
#endif
    {
      /* file handle became obsolete between previous _f_check_handle and _f_mutex_get */
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( ( f->mode != FN_FILE_RD ) && ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_A )
        && ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WRP ) && ( f->mode != FN_FILE_AP ) )
    {
      ret = F_ERR_NOTOPEN;
    }
  }

  fn_setlasterror_noret( fm, (int)ret );
  if ( ret == F_NO_ERROR )
  {
    ret = (long)( f->abspos + f->relpos );
  }
  else
  {
    ret = -1;
  }

  return ret;
} /* fn_tell */


/****************************************************************************
 *
 * fn_eof
 *
 * Tells if the current position is end of file or not
 *
 * INPUTS
 *
 * fm - multi structure
 * filehandle - which file needs the checking
 *
 * RETURNS
 *
 * 0 - if not EOF
 * other - if EOF or invalid file handle
 *
 ***************************************************************************/
int fn_eof ( F_MULTI * fm, FN_FILE * filehandle )
{
  FN_FILEINT * f = _f_check_handle( filehandle );
  int          ret;

  ret = F_NO_ERROR;
  if ( !f )
  {
    ret = F_ERR_NOTOPEN;
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_MALLOC

    ret = _f_get_pvol( fm, f->drivenum, NULL, 1u );

#else /* #if USE_MALLOC */

    ret = (long)_f_mutex_get( fm, &p_filesystem->volumes[f->drivenum] );

#endif /* #else USE_MALLOC */
  }

  if ( ret == F_NO_ERROR )
  {
#if USE_MALLOC
    f = _f_check_handle( filehandle );
    if ( f == NULL )
#else
    if ( f->file.reference != filehandle )
#endif
    {
      /* file handle became obsolete between previous _f_check_handle and _f_mutex_get */
      ret = F_ERR_NOTOPEN;
    }
  }

  if ( ret == F_NO_ERROR )
  {
    if ( f->abspos + f->relpos >= f->filesize )
    {
      ret = F_ERR_EOF;          /* EOF */
    }
  }

  return fn_setlasterror( fm, ret );
} /* fn_eof */


/****************************************************************************
 *
 * fn_rewind
 *
 * set the fileposition in the opened file to the begining
 *
 * INPUTS
 *
 * filehandle - which file needs to be rewinded
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_rewind ( F_MULTI * fm, FN_FILE * filehandle )
{
  /* fn_seek sets the last error code */
  return fn_seek( fm, filehandle, 0L, FN_SEEK_SET );
}


/****************************************************************************
 *
 * fn_putc
 *
 * write a character into file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * ch - what to write into file
 * filehandle - file where to write
 *
 * RETURNS
 *
 * with the written character or -1 if any error
 *
 ***************************************************************************/
int fn_putc ( F_MULTI * fm, int ch, FN_FILE * filehandle )
{
  unsigned char  tmpch = (unsigned char)( ch );

  /* fn_write sets the last error code */
  if ( fn_write( fm, &tmpch, 1, 1, filehandle ) == 1 )
  {
    return tmpch;
  }

  return -1;
}


/****************************************************************************
 *
 * fn_getc
 *
 * get a character from file
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - file where to read from
 *
 * RETURNS
 *
 * with the read character or -1 if read was not successfully
 *
 ***************************************************************************/
int fn_getc ( F_MULTI * fm, FN_FILE * filehandle )
{
  unsigned char  ch;

  /* fn_read sets the last error code */
  if ( fn_read( fm, &ch, 1, 1, filehandle ) == 1 )
  {
    return ch;
  }

  return -1;
}


#if ( !FN_CAPI_USED )

 #if USE_MALLOC


/****************************************************************************
 *
 * f_enterFS
 *
 * Put taskID into the task list, this function has to be called when a new
 * task wants to use FS (before call any FS function)
 *
 * RETURNS
 *
 * errorcode or 0 if successful
 *
 ***************************************************************************/
int f_enterFS ()
{
  int            ret;
  F_TASKID_TYPE  id;
  F_MULTI      * p_multi;
  F_MULTI      * p_multi_prev;
  uint32_t       insert;

  #if USE_TASK_SEPARATED_CWD
  F_MULTI_VOLS * p_vols;
  F_MULTI_VOLS * p_vols_prev;
  F_MULTI_VOLS * p_vols_free;
  F_VOLUME     * p_vi;
  #endif

  ret = F_ERR_ALLOCATION;

  /* check if taskid is exist */
  if ( !fnGetTask( NULL ) )
  {
    return F_NO_ERROR;                    /* already in */
  }

  /* wait until global mutex is released */
  for ( ; ; )
  {
    if ( !F_MUTEX_GET( &p_filesystem->g_vol_mutex ) )
    {
      break;
    }
  }

  /* alloc new taskid */
  id = F_GETTASK_ID();
  p_multi = g_multi;
  p_multi_prev = NULL;
  insert = 1u;
  while ( p_multi != NULL )
  {
    if ( !p_multi->used )
    {
      insert = 0u;      /* unused F_MULTI slot found */
      ret = F_NO_ERROR;
      break;
    }

    p_multi_prev = p_multi;
    p_multi = p_multi->p_next;
  }

  if ( p_multi == NULL )
  {
    p_multi = psp_malloc( sizeof( F_MULTI ) );
    if ( p_multi != NULL )
    {
      ret = F_NO_ERROR;
      psp_memset( p_multi, 0u, sizeof( F_MULTI ) );
    }
  }

  if ( ret == F_NO_ERROR )
  {
    p_multi->ID = id;
    p_multi->lasterror = 0;
    p_multi->p_vi = NULL;

  #if USE_TASK_SEPARATED_CWD
    p_multi->f_curdrive = FN_CURRDRIVE;

    p_vols = p_multi->f_vols;
    p_vols_prev = NULL;

    /* fisrt we walk the p_vols list up to p_filesystem->max_volumes elements */
    p_vi = p_filesystem->p_volumes;
    while ( ( p_vols != NULL ) && ( p_vi != NULL ) )
    {
      p_vols->cwd[0] = 0;
      p_vols->drivenum = p_vi->drivenum;
      p_vols_prev = p_vols;
      p_vols = p_vols->p_next;
      p_vi = p_vi->p_next;
    }

    /* if there weren't enough elements in the list, we allocate some new ones */
    while ( p_vi != NULL )
    {
      p_vols = psp_malloc( sizeof( F_MULTI_VOLS ) );
      if ( p_vols != NULL )
      {
        if ( p_vols_prev == NULL )
        {
          p_multi->f_vols = p_vols;
        }
        else
        {
          p_vols_prev->p_next = p_vols;
        }

        p_vols->cwd[0] = 0;
        p_vols->drivenum = p_vi->drivenum;
        p_vols_prev = p_vols;
        p_vols->p_next = NULL;
        p_vols = NULL;
        p_vi = p_vi->p_next;
      }
      else
      {
        p_vols = p_multi->f_vols;   /* go back to the start - the next loop will free up everything */
        p_vols_prev = NULL;
        ret = F_ERR_ALLOCATION;
        break;
      }
    } /* while( p_vi != NULL ) */

    /* then we free up the tail of the list */
    while ( p_vols != NULL )
    {
      p_vols_free = p_vols;
      p_vols = p_vols->p_next;
      if ( p_vols_prev != NULL )
      {
        p_vols_prev->p_next = p_vols;
      }
      else
      {
        p_multi->f_vols = p_vols;
      }

      psp_free( p_vols_free );
    } /* while( p_vols != NULL ) */

    if ( ret == F_NO_ERROR )

  #endif /* #if USE_TASK_SEPARATED_CWD */

    {
      /* if *p_multi is already an element of the list cuncurent fnGetTask() calls
       * will find the task and may check the ID from this moment */
      p_multi->used = 1u;
    }
  } /* if( ret == F_NO_ERROR ) */

  /* we insert p_multi into the chain if everything went OK */
  if ( ( p_multi != NULL ) && insert )
  {
    if ( ret == F_NO_ERROR )
    {
      if ( p_multi_prev == NULL )
      {
        g_multi = p_multi;
      }
      else
      {
        p_multi_prev->p_next = p_multi;
      }
    }
    else
    {
      psp_free( p_multi );
    }
  } /* if( ( p_multi != NULL ) && insert ) */

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

  return ret;
} /* f_enterFS */


/****************************************************************************
 *
 * f_releaseFS
 *
 * Release used task specified F_MULTI structure
 *
 ***************************************************************************/
void f_releaseFS ()
{
  F_TASKID_TYPE  id;
  F_MULTI      * p_multi;
  F_MULTI      * p_multi_prev;

  #if USE_TASK_SEPARATED_CWD
  F_MULTI_VOLS * p_vols_free;
  F_MULTI_VOLS * p_vols_free_next;
  #endif

  id = F_GETTASK_ID();

  /* wait until global mutex is released */
  for ( ; ; )
  {
    if ( !F_MUTEX_GET( &p_filesystem->g_vol_mutex ) )
    {
      break;
    }
  }

  p_multi = g_multi;
  p_multi_prev = NULL;
  while ( p_multi != NULL )
  {
    if ( p_multi->used && ( p_multi->ID == id ) )
    {
      p_multi->used = 0u;

  #if USE_TASK_SEPARATED_CWD
      p_vols_free = p_multi->f_vols;
      p_multi->f_vols = NULL;
      while ( p_vols_free != NULL )
      {
        p_vols_free_next = p_vols_free->p_next;
        (void)psp_free( p_vols_free );
        p_vols_free = p_vols_free_next;
      }

  #endif /* #if USE_TASK_SEPARATED_CWD */

      if ( p_multi_prev != NULL )
      {
        p_multi_prev->p_next = p_multi->p_next;
      }
      else
      {
        g_multi = p_multi->p_next;
      }

      (void)psp_free( p_multi );
      break;
    } /* if( p_multi->used && ( p_multi->ID == id ) ) */

    p_multi_prev = p_multi;
    p_multi = p_multi->p_next;
  } /* while( p_multi != NULL ) */

  (void)F_MUTEX_PUT( &p_filesystem->g_vol_mutex );

  return;
} /* f_releaseFS */


/****************************************************************************
 *
 * fnGetTask
 *
 * Searching for an entry where the task infos are
 *
 * INPUTS
 *
 * fm - where to store information
 *
 * RETURNS
 *
 * 0 - if found
 * 1 - if no more entry
 *
 ***************************************************************************/
int fnGetTask ( F_MULTI * * pp_fm )
{
  int            ret;
  F_TASKID_TYPE  id;
  F_MULTI      * p_multi;

  ret = 1;
  id = F_GETTASK_ID();
  (void)F_MUTEX_GET( &g_fatmutex );
  p_multi = g_multi;

  /* check if taskid exists */
  while ( p_multi != NULL )
  {
    if ( p_multi->used && ( p_multi->ID == id ) )
    {
      if ( pp_fm != NULL )
      {
        *pp_fm = p_multi;
        p_multi->p_vi = NULL;
      }

      ret = 0;      /* task found */
      break;
    }

    p_multi = p_multi->p_next;
  }

  (void)F_MUTEX_PUT( &g_fatmutex );

  return ret;
} /* fnGetTask */

 #else /* if USE_MALLOC */


/****************************************************************************
 *
 * f_enterFS
 *
 * Put taskID into the task list, this function has to be called when a new
 * task wants to use FS (before call any FS function)
 *
 * RETURNS
 *
 * errorcode or 0 if successful
 *
 ***************************************************************************/
int f_enterFS ()
{
  uint32_t       a;
  F_TASKID_TYPE  ID = F_GETTASK_ID();

  /* check if taskid is exist */
  if ( !fnGetTask( 0 ) )
  {
    return F_NO_ERROR;                    /* already in */
  }

  /* wait until global mutex is released */
  for ( ; ; )
  {
    if ( !F_MUTEX_GET( &g_fatmutex ) )
    {
      break;
    }
  }

  /* alloc new taskid */
  for ( a = 0 ; a < (uint32_t)( FN_MAXTASK ) ; a++ )
  {
    /* check for empty space*/
    if ( !g_multi[a].used )
    {
      g_multi[a].used = 1u;               /* take it in use */
      g_multi[a].ID = ID;                 /* set task ID */
  #if USE_TASK_SEPARATED_CWD
      g_multi[a].f_curdrive = FN_CURRDRIVE;
  #endif
      g_multi[a].lasterror = 0;

  #if USE_TASK_SEPARATED_CWD
      {
        int  b;

        for ( b = 0 ; b < FN_MAXVOLUME ; b++ )
        {
          g_multi[a].f_vols[b].cwd[0] = 0;
        }
      }
  #endif

      g_multi[a].pmutex = 0;

      (void)F_MUTEX_PUT( &g_fatmutex );
      return F_NO_ERROR;       /* free to use */
    }
  } /* for( 0 .. FN_MAXTASK ) */

  (void)F_MUTEX_PUT( &g_fatmutex );
  return F_ERR_NOMOREENTRY;   /* no space to set up new task */
} /* f_enterFS */


/****************************************************************************
 *
 * f_releaseFS
 *
 * Release used task specified F_MULTI structure
 *
 ***************************************************************************/
void f_releaseFS ()
{
  uint32_t       a;
  F_TASKID_TYPE  ID = F_GETTASK_ID();

  for ( a = 0 ; a < (uint32_t)( FN_MAXTASK ) ; a++ )
  {
    if ( g_multi[a].used && ( g_multi[a].ID == ID ) )
    {
      g_multi[a].used = 0u;
      return;
    }
  }
} /* f_releaseFS */


/****************************************************************************
 *
 * fnGetTask
 *
 * Searching for an entry where the task infos are
 *
 * INPUTS
 *
 * fm - where to store information
 *
 * RETURNS
 *
 * 0 - if found
 * 1 - if no more entry
 *
 ***************************************************************************/
int fnGetTask ( F_MULTI * * fm )
{
  int  ret;

  #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 )

  ret = 0;
  if ( fm )
  {
    *fm = &g_multi[0];
    g_multi[0].pmutex = 0;
  }

  #else

  uint32_t       a;
  F_TASKID_TYPE  ID = F_GETTASK_ID();

  ret = 1;

  /* check if taskid exists */
  for ( a = 0 ; a < (uint32_t)FN_MAXTASK ; a++ )
  {
    if ( g_multi[a].used && ( g_multi[a].ID == ID ) )
    {      /* check if exist */
      if ( fm )
      {
        *fm = &g_multi[a];
        g_multi[a].pmutex = 0;
      }

      ret = 0;
      break;        /* free to use */
    }
  }

  #endif /* #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 ) */

  return ret;
} /* fnGetTask */

 #endif /* elif USE_MALLOC */

#endif /* if ( !FN_CAPI_USED ) */


/****************************************************************************
 *
 * _f_mutex_get
 *
 * Requests for a mutex.
 *
 * fm - multi structure pointer
 * vi - volume info
 *
 * RETURNS
 *
 * 0 - if access granted
 * 1 - if busy
 *
 ***************************************************************************/
#if USE_MALLOC

int _f_mutex_get ( F_MULTI * fm, F_VOLUME * vi )
{
  /* check if driver exist */
  if ( !vi->driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  if ( fm )
  {
    /* check if we already locked it */
    if ( fm->p_vi == vi )
    {
      return F_NO_ERROR;
    }

    /* lock it */
    if ( !F_MUTEX_GET( &vi->mutex ) )
    {
      fm->p_vi = vi;            /* for releasing after having finished the whole access */
      return F_NO_ERROR;
    }
  }

  return F_ERR_BUSY;
} /* _f_mutex_get( ... ) */

#else /* #if USE_MALLOC */

 #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 )

int _f_mutex_get ( F_MULTI * fm, F_VOLUME * vi )
{
  F_TASKID_TYPE  task_id;
  uint32_t       got_mutex;
  int32_t        ret;

  (void)fm;
  ret = F_NO_ERROR;

  /* check if driver exist */
  if ( !vi->driver )
  {
    ret = F_ERR_INVALIDDRIVE;
  }
  else
  {
    got_mutex = 0u;
    task_id = F_GETTASK_ID();
    (void)F_MUTEX_GET( &g_fatmutex );
    if ( vi->task_id_valid && ( vi->task_id == task_id ) )
    {
      got_mutex = 1u;
    }

    (void)F_MUTEX_PUT( &g_fatmutex );

    if ( !got_mutex )
    {
      /* lock it */
      (void)F_MUTEX_GET( &vi->mutex );
      (void)F_MUTEX_GET( &g_fatmutex );
      vi->task_id = task_id;
      vi->task_id_valid = 1u;
      (void)F_MUTEX_PUT( &g_fatmutex );
    }
  }

  return ret;
} /* _f_mutex_get( ... ) */

 #else /* #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 ) */

int _f_mutex_get ( F_MULTI * fm, F_VOLUME * vi )
{
  F_MUTEX_TYPE * p_mutex;

  /* check if driver exist */
  if ( !vi->driver )
  {
    return F_ERR_INVALIDDRIVE;
  }

  if ( fm )
  {
    /* check if we already locked it */
    p_mutex = &vi->mutex;
    if ( fm->pmutex == p_mutex )
    {
      return F_NO_ERROR;
    }

    /* lock it */
    if ( !F_MUTEX_GET( p_mutex ) )
    {
      fm->pmutex = p_mutex;     /* for releasing after having finished the whole access */
      return F_NO_ERROR;
    }
  }

  return F_ERR_BUSY;
} /* _f_mutex_get( ... ) */

 #endif  /* #else ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 ) */

#endif /* #else USE_MALLOC */


/****************************************************************************
 *
 * _f_mutex_put
 *
 * Release used mutex
 *
 * INPUTS
 *
 * fm - multi structure pointer
 *
 ***************************************************************************/

#if ( !FN_CAPI_USED )
 #if USE_MALLOC

void _f_mutex_put ( F_MULTI * fm )
{
  if ( fm )
  {
    if ( fm->p_vi != NULL )
    {
      F_MUTEX_TYPE * p_mutex;

      p_mutex = &fm->p_vi->mutex;
      fm->p_vi = NULL;
      (void)F_MUTEX_PUT( p_mutex );     /* release it */
    }
  }
} /* _f_mutex_put */

 #else /* #if USE_MALLOC */

  #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 )

void _f_mutex_put ( F_MULTI * fm )
{
  uint32_t       idx;
  F_VOLUME     * p_vi;
  F_TASKID_TYPE  task_id;

  (void)fm;
  task_id = F_GETTASK_ID();
  (void)F_MUTEX_GET( &g_fatmutex );

  for ( idx = 0u ; idx < (uint32_t)FN_MAXVOLUME ; idx++ )
  {
    p_vi = &p_filesystem->volumes[idx];
    if ( p_vi->task_id_valid && ( p_vi->task_id == task_id ) )
    {
      p_vi->task_id_valid = 0u;
      (void)F_MUTEX_PUT( &p_vi->mutex );
      break;
    }
  }

  (void)F_MUTEX_PUT( &g_fatmutex );
} /* _f_mutex_put */

  #else /* #if ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 ) */

void _f_mutex_put ( F_MULTI * fm )
{
  if ( fm )
  {
    if ( fm->pmutex )
    {
   #if FN_MAXTASK != 1
      F_MUTEX_TYPE * p_mutex;

      p_mutex = fm->pmutex;
      fm->pmutex = 0;
      (void)F_MUTEX_PUT( p_mutex );     /* release it */
   #else
      fm->pmutex = 0;
   #endif
    }
  }
} /* _f_mutex_put */

  #endif /* #else ( FAT_MAXTASK == 1 ) && ( OAL_TASK_POLL_MODE == 0 ) */
 #endif  /* #else USE_MALLOC */
#endif   /* if ( !FN_CAPI_USED ) */


/****************************************************************************
 *
 * fn_get_oem
 *
 * Get OEM name
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * drivenum - drivenumber
 * str - where to store information
 * maxlen - length of the buffer
 *
 * RETURN
 *
 * errorcode or zero if successful
 *
 ***************************************************************************/
int fn_get_oem ( F_MULTI * fm, int drivenum, char * str, long maxlen )
{
  F_VOLUME * vi;
  int        ret;
  int        i;

  ret = _f_getvolume( fm, drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

  if ( maxlen )
  {
    if ( (int)maxlen > (int)sizeof( vi->bootrecord.OEM_name ) )
    {
      maxlen = sizeof( vi->bootrecord.OEM_name );
    }
    else
    {
      maxlen--;
    }

    for ( i = 0 ; i < maxlen ; i++ )
    {
      str[i] = (char)vi->bootrecord.OEM_name[i];
    }

    str[i] = 0;
  }

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_get_oem */


/****************************************************************************
 *
 * fn_ftruncate
 *
 * truncate a file to a specified length, filepointer will be set to the
 * end
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - which file need to be truncated
 * length - length of new file
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_ftruncate ( F_MULTI * fm, FN_FILE * filehandle, unsigned long length )
{
  /* fn_seek sets the last error code */
  int  ret = fn_seek( fm, filehandle, (long)length, FN_SEEK_SET );

  if ( ret )
  {
    return ret;
  }

  /* fn_seteof sets the last error code */
  return fn_seteof( fm, filehandle );
}


/****************************************************************************
 *
 * fn_seteof
 *
 * set end of file at the current position
 *
 * INPUTS
 *
 * fm - multi structure pointer
 * filehandle - file where to read from
 *
 * RETURNS
 *
 * errorcode or zero if successful
 *
 ***************************************************************************/
int fn_seteof ( F_MULTI * fm, FN_FILE * filehandle )
{
  FN_FILEINT * f = _f_check_handle( filehandle );
  F_VOLUME   * vi;
  int          ret;

  if ( !f )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  ret = _f_getvolume( fm, f->drivenum, &vi );
  if ( ret )
  {
    return fn_setlasterror( fm, ret );
  }

#if USE_MALLOC
  f = _f_check_handle( filehandle );
  if ( f == NULL )
#else
  if ( f->file.reference != filehandle )
#endif
  {
    /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  if ( ( f->mode != FN_FILE_WR ) && ( f->mode != FN_FILE_RDP ) && ( f->mode != FN_FILE_WRP ) )
  {
    return fn_setlasterror( fm, F_ERR_NOTOPEN );
  }

  /* if file is a+ and r is atached, don't allow seteof */
  if ( f->state & F_FILE_ST_SYNC )
  {
    return fn_setlasterror( fm, F_ERR_ACCESSDENIED );
  }

#if NONSAFEFAT
  NONSAFEFILE( f )
  {
    if ( f->startcluster )
    {
      unsigned long  cluster;

      ret = _f_getclustervalue( vi, f->pos.cluster, &cluster );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

 #if F_DELETE_CONTENT
      ret = _f_removechainandcontent( vi, cluster );
 #else
      ret = _f_removechain( vi, cluster );
 #endif
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

      ret = _f_setclustervalue( vi, f->pos.cluster, F_CLUSTER_LAST );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

      f->filesize = f->abspos + f->relpos;
    }

    if ( !f->filesize )
    {
      if ( ( f->startcluster >= 2 ) && ( f->startcluster < F_CLUSTER_RESERVED ) )
      {
 #if F_DELETE_CONTENT
        ret = _f_removechainandcontent( vi, f->startcluster );
 #else
        ret = _f_removechain( vi, f->startcluster );
 #endif
        if ( ret )
        {
          return fn_setlasterror( fm, ret );
        }
      }

      f->startcluster = 0;
      f->pos.sector = 0;
      f->pos.sectorend = 0;
      f->modified = 0;     /* no need to save */
    }
  }
#endif /* if NONSAFEFAT */

#if SAFEFAT
  SAFEFILE( f )
  {
    ret = safe_entercommand( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    f->filesize = f->abspos + f->relpos;

    if ( !f->filesize )
    {
      /* set eof remove all */
      ret = safe_seteof( vi, f, 1 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }

      f->startcluster = 0;
      f->pos.sector = 0;
      f->pos.sectorend = 0;
      f->modified = 0;     /* no need to save */
    }
    else
    {
      /* remove from next cluster */
      ret = safe_seteof( vi, f, 0 );
      if ( ret )
      {
        return fn_setlasterror( fm, ret );
      }
    }

    ret = safe_ready( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }

    ret = safe_docommands( vi );
    if ( ret )
    {
      return fn_setlasterror( fm, ret );
    }
  }
#endif /* if SAFEFAT */

#if ( F_MAXSEEKPOS && NONSAFEFAT )
  NONSAFEFILE( f )
  {
    _fn_removeseekpos( f, vi );
  }
#endif

  return fn_setlasterror( fm, F_NO_ERROR );
} /* fn_seteof */


/****************************************************************************
 *
 * _fn_initseekdivisor
 *
 * Initializing seek table with empty (-1) entries
 *
 * INPUTS
 *
 * f - file pointer
 * vi - volume pointer
 *
 ***************************************************************************/

#if ( F_MAXSEEKPOS && NONSAFEFAT )

void _fn_initseekdivisor ( FN_FILEINT * f, F_VOLUME * vi )
{
  long  clustersize;
  long  tmp;
  long  seekdivizor;
  int   a;

  if ( vi->seekpos_enabled )
  {
    clustersize = vi->bootrecord.sector_per_cluster;
    clustersize *= ( vi->bootrecord.bytes_per_sector );

    tmp = (long)( f->filesize / F_MAXSEEKPOS );
    tmp = ( tmp + ( clustersize >> 1 ) ) / clustersize;
    if ( !tmp )
    {
      tmp = 1;
    }

    seekdivizor = tmp * clustersize;

    f->seekshift = F_MIN_SECTOR_SHIFT;
    tmp = F_MIN_SECTOR_SIZE;
    for ( a = F_MIN_SECTOR_SHIFT ; a < 31 ; a++ )
    {
      if ( tmp >= seekdivizor )
      {
        break;
      }

      tmp <<= 1;
      f->seekshift++;
    }
  } /* if( vi->seekpos_enabled ) */

  for ( a = 0 ; a < F_MAXSEEKPOS ; a++ )
  {
    f->seekpos[a] = -1;      /* entry is not initiated */
  }
} /* _fn_initseekdivisor */

#endif /* if ( F_MAXSEEKPOS && NONSAFEFAT ) */


/****************************************************************************
 *
 * _fn_updateseekpos
 *
 * updating seek table according f->abspos
 *
 * INPUTS
 *
 * f - file pointer
 * vi - volume pointer
 *
 ***************************************************************************/

#if ( F_MAXSEEKPOS && NONSAFEFAT )

static void _fn_updateseekpos ( FN_FILEINT * f, F_VOLUME * vi )
{
  long  pos;

  if ( vi->seekpos_enabled )
  {
    pos = (long)( f->abspos >> f->seekshift );
    pos--;

    if ( ( pos >= 0 ) && ( pos < F_MAXSEEKPOS ) )
    {
      if ( f->seekpos[pos] == -1 )
      {
        f->seekpos[pos] = (long)f->pos.cluster;
        f->seekprev[pos] = (long)f->pos.prevcluster;
      }
    }
  } /* if( vi->seekpos_enabled ) */
}   /* _fn_updateseekpos */

#endif /* if ( F_MAXSEEKPOS && NONSAFEFAT ) */


/****************************************************************************
 *
 * _fn_removeseekpos
 *
 * removing entries from seek table
 *
 * INPUTS
 *
 * f - filepointer
 * vi - volume pointer
 *
 ***************************************************************************/

#if ( F_MAXSEEKPOS && NONSAFEFAT )

void _fn_removeseekpos ( FN_FILEINT * f, F_VOLUME * vi )
{
  long  pos;

  if ( vi->seekpos_enabled )
  {
    pos = (long)( f->filesize >> f->seekshift );

    if ( ( pos << f->seekshift ) == (long)f->filesize )
    {
      pos--;                                                   /* remove entry if its equal also */
    }

    if ( pos < 0 )
    {
      pos = 0;
    }

    for ( ; pos < F_MAXSEEKPOS ; pos++ )
    {
      f->seekpos[pos] = -1;
    }
  } /* if( vi->seekpos_enabled ) */
}   /* _fn_removeseekpos */

#endif /* if ( F_MAXSEEKPOS && NONSAFEFAT ) */


/****************************************************************************
 *
 * _f_findopensize
 *
 * finding file in opened file and return its size
 *
 * INPUTS
 *
 * osize - pointer where to store size of the opened file
 * drivenum - which drive on
 * pos - position structure
 *
 * RETURNS
 *
 * 1 - if found and osize is filled
 * 0 - not found
 *
 ***************************************************************************/
int _f_findopensize ( unsigned long * osize, int drivenum, F_POS * pos )
{
  /* set F_FINDOPENFILESIZE to 0 if filelength needs to return with 0 for an opened file  */
  /* other case filelength functions can return with opened file length also */
#if F_FINDOPENFILESIZE
  int          a;
  FN_FILEINT * f;

  for ( a = 0 ; a < F_MAXFILES ; a++ )
  {
 #if USE_MALLOC
    f = p_filesystem->p_file_table[a].p_file;
    if ( f == NULL )
    {
      continue;
    }

 #else
    f = &p_filesystem->files[a];
 #endif

    if ( f->mode != FN_FILE_CLOSE ) /* if its not closed */
    {                               /* same drive? same direntry? same dirsector? */
      if ( ( drivenum == f->drivenum ) && ( f->dirpos.pos == pos->pos ) && ( f->dirpos.sector == pos->sector ) )
      {
        if ( ( f->mode == FN_FILE_WR ) || ( f->mode == FN_FILE_WRP )
            || ( f->mode == FN_FILE_A ) || ( f->mode == FN_FILE_AP )
            || ( f->mode == FN_FILE_RDP ) )
        {
          *osize = f->filesize;         /* get from opened file */
          return 1;
        }
      }
    }
  }

#else /* if F_FINDOPENFILESIZE */
  (void)osize;
  (void)drivenum;
  (void)pos;
#endif /* if F_FINDOPENFILESIZE */

  return 0;
} /* _f_findopensize */


/****************************************************************************
 *
 * fm_fstat
 *
 * get status information of an opened file
 *
 * INPUTS
 *
 * filehandle - retreive the status of this file
 * stat - pointer where to store information
 *
 * RETURNS
 *
 * error code or zero if successful
 *
 ***************************************************************************/
int fn_fstat ( F_MULTI * p_fm, FN_FILE * p_filehandle, F_STAT * p_stat )
{
  FN_FILEINT * p_file;
  F_VOLUME   * p_vi;
  F_DIRENTRY * p_de;
  int          ret;

  ret = F_NO_ERROR;
  p_file =  _f_check_handle( p_filehandle );
  if ( p_file == NULL )
  {
    ret = F_ERR_NOTOPEN;
  }

  if ( p_stat != NULL )
  {
    if ( ret == F_NO_ERROR )
    {
      ret = _f_getvolume( p_fm, p_file->drivenum, &p_vi );
    }

    if ( ret == F_NO_ERROR )
    {
#if USE_MALLOC
      p_file = _f_check_handle( p_filehandle );
      if ( p_file == NULL )
#else
      if ( p_file->file.reference != p_filehandle )
#endif
      {
        /* file handle became obsolete between previous _f_check_handle and _f_getvolume */
        ret = F_ERR_NOTOPEN;
      }
    }

    if ( ret == F_NO_ERROR )
    {
      if ( ( p_file->mode != FN_FILE_RD ) && ( p_file->mode != FN_FILE_RDP )
          && ( p_file->mode != FN_FILE_WR ) && ( p_file->mode != FN_FILE_WRP )
          && ( p_file->mode != FN_FILE_A ) && ( p_file->mode != FN_FILE_AP ) )
      {
        ret = F_ERR_NOTOPEN;
      }
    }

    if ( ret == F_NO_ERROR )
    {
      p_de = (F_DIRENTRY *)( p_vi->direntry + sizeof( F_DIRENTRY ) * p_file->dirpos.pos );
      ret = _f_getdirsector( p_vi, p_file->dirpos.sector );
    }

    if ( ret == F_NO_ERROR )
    {
      p_stat->filesize = p_file->filesize;
      p_stat->createdate = _f_get16bitl( p_de->crtdate );
      p_stat->createtime = _f_get16bitl( p_de->crttime );
      p_stat->modifieddate = _f_get16bitl( p_de->cdate );
      p_stat->modifiedtime = _f_get16bitl( p_de->ctime );
      p_stat->lastaccessdate = _f_get16bitl( p_de->lastaccessdate );
      p_stat->attr = p_de->attr;
      p_stat->drivenum = p_file->drivenum;
    }
  } /* if( p_stat != NULL ) */

  return fn_setlasterror( p_fm, ret );
} /* fn_fstat */


/****************************************************************************
 *
 * fn_setlasterror
 *
 * setting errorcode in multi structure, maybe functions is not used
 * depending on thse settings in sfat_defs.h
 * fn_setlasterror differs only it has no return value.
 *
 * INPUTS
 *
 * fm - multi structure where to set
 * errorcode - errorcode to be set
 *
 * RETURNS
 *
 * simple return with errorcode
 *
 ***************************************************************************/
int fn_setlasterror ( F_MULTI * fm, int errorcode )
{
  fm->lasterror = errorcode;
  return errorcode;
}

void fn_setlasterror_noret ( F_MULTI * fm, int errorcode )
{
  fm->lasterror = errorcode;
}


/****************************************************************************
 *
 * end of common.c
 *
 ***************************************************************************/

