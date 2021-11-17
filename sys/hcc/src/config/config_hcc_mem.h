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
#ifndef _CONFIG_HCC_MEM_H
#define _CONFIG_HCC_MEM_H

#include "../version/ver_hcc_mem.h"
#if VER_HCC_MEM_MAJOR != 1 || VER_HCC_MEM_MINOR != 21
 #error Incompatible HCC_MEM version number!
#endif

// >>>CONFIG original: Was (4*1024).  06-Jul-2016 GJS.
#define HCC_MEM_DEFAULT_BUF_SIZE        ( 4 * 1024 ) /* default buffer size */
// >>> CONFIG END

#define HCC_MEM_ALLOW_DATA_CACHE        0            /* allow data cache */
#define HCC_MEM_UNCACHED_BUF_SIZE       ( 0 * 1024 ) /* uncached buffer size */

#define HCC_MEM_DYNAMIC_BUFFERS         0            /* additional no. supported buffers */

#define HCC_MEM_BUF_ALIGN               32           /* alignment of the default and possible uncached buffer */


/************************************************************
** PLEASE CONSULT THE MANUAL BEFORE CHANGING THESE OPTIONS
************************************************************/
#define HCC_MEM_ALLOW_DEFAULT_BUF_LOCK  1            /* allow lock in default buffer */
#define HCC_MEM_ALLOW_UNCACHED_BUF_LOCK 1            /* allow lock in uncached buffer */

#define HCC_MEM_PAGE_PER_BLOCK          2            /* pages / block */
#define HCC_MEM_LOCK_BLOCKS             4            /* no. lock blocks */

// >>>CONFIG original: Was 8.  08-Mar-2017 RLH.
#define HCC_MEM_MAX_LOCK_COUNT          3            /* max. no. simultaneous locks */
// >>> CONFIG END

#define HCC_MEM_MAX_LOCK_PAGES          2            /* max. no. pages one lock can use */

#endif /* ifndef _CONFIG_HCC_MEM_H */

