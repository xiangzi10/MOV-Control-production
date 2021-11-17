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
#ifndef _PSP_HCC_MEM_H
#define _PSP_HCC_MEM_H

#include "../../include/psp_types.h"
#include "../../../api/api_hcc_mem.h"
#include "../../../config/config_hcc_mem.h"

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

#ifdef __cplusplus
extern "C" {
#endif

int hcc_mem_buf_alloc ( uint8_t b_uncached, uint32_t size, uint32_t align, uint8_t * * pp_buf );
int hcc_mem_buf_free ( uint8_t b_uncached, uint8_t * p_buf );

#if HCC_MEM_ALLOW_DATA_CACHE
void * hcc_mem_phy_addr ( void * addr );
void * hcc_mem_uncached_addr ( void * addr );
int hcc_mem_flush_cache ( void * addr, uint32_t size );
int hcc_mem_invalidate_cache ( void * addr, uint32_t size );
#endif

#ifdef __cplusplus
}
#endif

#endif /* ifndef _PSP_HCC_MEM_H */

