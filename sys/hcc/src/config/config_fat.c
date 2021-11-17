/***************************************************************************
 *
 *            Copyright (c) 2013-2016 by HCC Embedded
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
#include "../version/ver_fat.h"
#if VER_FAT_MAJOR != 8 || VER_FAT_MINOR != 17
 #error "VER_FAT invalid"
#endif

#include "config_fat.h"
#include "../api/api_fat.h"


#if USE_MALLOC && ( FATCACHE_ENABLE || F_DIRCACHE )


/****************************************************************************
 * fat_cache_sectors
 *
 * The fat_cache_sectors[] configuration array is used only when USE_MALLOC is
 * set to 1. Otherwise static memory buffers will be used, the
 * size of which is configured in config_fat.h
 *
 * Set up this array to configure FATCACHE and DIRCACHE for various volume
 * sizes. The array contains volume sizes in increasing order, FAT will take the
 * best matching entry when allocating space for CACHE.
 *
 * It is valid for the array to contain only a single non-zero element but the
 * trailing element must be all-zero.
 ***************************************************************************/
const F_CACHE_CONFIG  fat_cache_sectors[]  =
{
  { 1024u
 #if FATCACHE_ENABLE
    , 2u, 4u
 #endif
 #if F_DIRCACHE
    , 1u
 #endif
  },

  { 16384u
 #if FATCACHE_ENABLE
    , 4u, 8u
 #endif
 #if F_DIRCACHE
    , 8u
 #endif
  },

  { 1048576u
 #if FATCACHE_ENABLE
    , 8u, 8u
 #endif
 #if F_DIRCACHE
    , 8u
 #endif
  },

  { 0xffffffffu
 #if FATCACHE_ENABLE
    , 16u, 8u
 #endif
 #if F_DIRCACHE
    , 8u
 #endif
  },

  /* the last entry shall be all-zero */
  { 0u
 #if FATCACHE_ENABLE
    , 0u, 0u
 #endif
 #if F_DIRCACHE
    , 0u
 #endif
  }
}; /* fat_cache_sectors[] */


#endif /* USE_MALLOC && ( FATCACHE_ENABLE || F_DIRCACHE ) */

