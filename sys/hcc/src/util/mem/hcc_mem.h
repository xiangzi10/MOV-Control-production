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
#ifndef _HCC_MEM_H
#define _HCC_MEM_H

#include "../../psp/include/psp_types.h"
#include "../../config/config_hcc_mem.h"
#include "../../api/api_hcc_mem.h"
#if HCC_MEM_ALLOW_DATA_CACHE
 #include "../../psp/target/mem/psp_hcc_mem.h"
#endif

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

#ifdef __cplusplus
extern "C" {
#endif

/* memory handle type */
typedef uint8_t  t_hcc_mem_hdl;

/* default available memory handles */
#define HCC_MEM_INVALID     0xff
#define HCC_MEM_DEFAULT     0xfe
#define HCC_MEM_UNCACHED    0xfd

/* lock modes */
#define HCC_MEM_LOCK_NORMAL 0
#define HCC_MEM_LOCK_FORCE  1

/* transfer directions (for hcc_mem_lock_tr) */
#define HCC_MEM_DIR_UNKNOWN 1
#define HCC_MEM_DIR_RX      2
#define HCC_MEM_DIR_TX      4

/* memory buffer descriptor (for hcc_mem_lock_tr) */
typedef struct
{
  uint8_t * p_buf;
  uint32_t  size;
  uint32_t  psize;
  uint8_t   dir;
  uint8_t   b_match;
}
t_hcc_mem_trb_dsc;


int hcc_mem_lock_tr ( t_hcc_mem_hdl mem_hdl, t_hcc_mem_trb_dsc * p_trb_dsc, uint8_t * * pp_lptr, uint32_t * p_lsize, int force );
void * hcc_mem_lock ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t rsize, uint32_t * lsize, int force );
void hcc_mem_unlock ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t size );
void hcc_mem_unlock_int ( t_hcc_mem_hdl mem_hdl, void * ptr, uint32_t size );
void * hcc_mem_alloc ( t_hcc_mem_hdl mem_hdl, uint32_t size, uint32_t align );
void hcc_mem_free ( t_hcc_mem_hdl mem_hdl, void * ptr );
t_hcc_mem_hdl hcc_mem_add ( void * addr, uint32_t size, uint8_t allow_lock );
t_hcc_mem_hdl hcc_mem_get_hdl ( void * addr );

#if HCC_MEM_ALLOW_DATA_CACHE == 0
 #define hcc_mem_phy_addr( addr )      ( addr )
 #define hcc_mem_uncached_addr( addr ) ( addr )
#endif

#ifdef __cplusplus
}
#endif

#endif /* ifndef _HCC_MEM_H */

