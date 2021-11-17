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
#ifndef _FAT_INIT_H_
#define _FAT_INIT_H_

#include "../../config/config_fat.h"

#include "../../version/ver_fat.h"
#if VER_FAT_MAJOR != 8
 #error "VER_FAT_MAJOR invalid"
#endif
#if VER_FAT_MINOR != 17
 #error "VER_FAT_MINOR invalid"
#endif


#if !USE_MALLOC
 #if FATCACHE_ENABLE
  #define FATCACHE_SECTORS( x ) ( F_N_FATCACHE_BLOCKS##x * F_N_FATCACHE_READAHEAD##x )
 #else
  #define FATCACHE_SECTORS( x ) 0
  #define T_CACHE_DSC_SIZE 0
 #endif

 #if F_DIRCACHE
  #define DIRCACHE_SIZE( x ) ( F_N_DIRCACHE_SECTORS##x * F_SZ_MAX_SECTOR##x )
 #else
  #define DIRCACHE_SIZE( x ) 0
 #endif

 #if F_CLUSTERBUFFER
  #define DBUFFER_SIZE( x )  ( F_N_CLUSTERBUFFER##x * F_SZ_MAX_SECTOR##x )
 #else
  #define DBUFFER_SIZE( x )  F_SZ_MAX_SECTOR##x
 #endif

 #define SZ_FS_BUF( x ) \
  ( DIRCACHE_SIZE( x ) \
   + ( FATCACHE_SECTORS( x ) + 2 ) * F_SZ_MAX_SECTOR##x \
   + T_CACHE_DSC_SIZE * FATCACHE_SECTORS( x ) * ( F_SZ_MAX_SECTOR##x / F_DEF_SECTOR_SIZE )  \
   + !FATCACHE_ENABLE * F_SZ_MAX_SECTOR##x \
   + SAFEFAT * ( 2 * F_SZ_MAX_SECTOR##x + DBUFFER_SIZE( x ) ) )


 #if FAT_MAXVOLUME == 1
  #if FATCACHE_ENABLE

/* check whether FATCACHE_READAHEAD is set properly */
   #if F_N_FATCACHE_READAHEAD1 * ( F_SZ_MAX_SECTOR1 / F_DEF_SECTOR_SIZE ) > 256
    #error The expression above cannot be more than 256
   #endif
  #endif /* #if FATCACHE_ENABLE */

  #if F_CLUSTERBUFFER
   #if F_N_CLUSTERBUFFER1 < 1
    #error F_N_CLUSTERBUFFERx needs to be bigger than 0
   #endif
  #endif

  #define SZ_FILESYSTEM_BUFFER SZ_FS_BUF( 1 )

 #else /* #if FAT_MAXVOLUME == 1 */
  #if FAT_MAXVOLUME == 2
   #if FATCACHE_ENABLE

/* check whether FATCACHE_READAHEAD is set properly */
    #if F_N_FATCACHE_READAHEAD2 * ( F_SZ_MAX_SECTOR2 / F_DEF_SECTOR_SIZE ) > 256
     #error The expression above cannot be more than 256
    #endif
   #endif /* #if FATCACHE_ENABLE */

   #if F_CLUSTERBUFFER
    #if F_N_CLUSTERBUFFER2 < 1
     #error F_N_CLUSTERBUFFERx needs to be bigger than 0
    #endif
   #endif

   #define SZ_FILESYSTEM_BUFFER ( SZ_FS_BUF( 1 ) + SZ_FS_BUF( 2 ) )

  #else /* #if FAT_MAXVOLUME == 2 */
   #if FAT_MAXVOLUME == 3
    #if FATCACHE_ENABLE

/* check whether FATCACHE_READAHEAD is set properly */
     #if F_N_FATCACHE_READAHEAD3 * ( F_SZ_MAX_SECTOR3 / F_DEF_SECTOR_SIZE ) > 256
      #error The expression above cannot be more than 256
     #endif
    #endif /* #if FATCACHE_ENABLE */

    #if F_CLUSTERBUFFER
     #if F_N_CLUSTERBUFFER3 < 1
      #error F_N_CLUSTERBUFFERx needs to be bigger than 0
     #endif
    #endif

    #define SZ_FILESYSTEM_BUFFER ( SZ_FS_BUF( 1 ) + SZ_FS_BUF( 2 ) + SZ_FS_BUF( 3 ) )

   #else /* #if FAT_MAXVOLUME == 3 */
    #if FAT_MAXVOLUME == 4
     #if FATCACHE_ENABLE

/* check whether FATCACHE_READAHEAD is set properly */
      #if F_N_FATCACHE_READAHEAD4 * ( F_SZ_MAX_SECTOR4 / F_DEF_SECTOR_SIZE ) > 256
       #error The expression above cannot be more than 256
      #endif
     #endif /* #if FATCACHE_ENABLE */

     #if F_CLUSTERBUFFER
      #if F_N_CLUSTERBUFFER4 < 1
       #error F_N_CLUSTERBUFFERx needs to be bigger than 0
      #endif
     #endif

     #define SZ_FILESYSTEM_BUFFER ( SZ_FS_BUF( 1 ) + SZ_FS_BUF( 2 ) + SZ_FS_BUF( 3 ) + SZ_FS_BUF( 4 ) )

    #else /* #if FAT_MAXVOLUME == 4 */
     #error "FAT_MAXVOLUME too big! Please complete filesystem initialization!"
    #endif /* if FAT_MAXVOLUME == 4 */
   #endif  /* if FAT_MAXVOLUME == 3 */
  #endif   /* if FAT_MAXVOLUME == 2 */
 #endif   /* if FAT_MAXVOLUME == 1 */

#endif /* #if !USE_MALLOC */

#endif /* _FAT_INIT_H_ */

