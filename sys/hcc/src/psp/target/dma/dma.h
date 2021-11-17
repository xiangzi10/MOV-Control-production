/***************************************************************************
 *
 *            Copyright (c) 2011-2013 by HCC Embedded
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
#ifndef _DMA_H_
#define _DMA_H_

#include "../../../version/ver_psp_dma.h"
#if VER_PSP_DMA_MAJOR != 1 || VER_PSP_DMA_MINOR != 1
 #error Incompatible PSP_DMA version number!
#endif

/* DMA transfer widths */
#define DMA_TR_WIDTH8  0u
#define DMA_TR_WIDTH16 1u
#define DMA_TR_WIDTH32 2u

/* DMA peripheral IDs */
#define DMA_PI_SSP0_TX 0u
#define DMA_PI_SSP0_RX 1u
#define DMA_PI_SSP1_TX 2u
#define DMA_PI_SSP1_RX 3u
#define DMA_PI_MCI     4u
#define DMA_PI_I2S0    5u
#define DMA_PI_I2S1    6u
#define DMA_PI_SD      7u

/* DMA burst sizes */
#define DMA_BS_1       0u
#define DMA_BS_4       1u
#define DMA_BS_8       2u
#define DMA_BS_16      3u
#define DMA_BS_32      4u
#define DMA_BS_64      5u
#define DMA_BS_128     6u
#define DMA_BS_256     7u

typedef struct
{
  void   * addr;         /* address */
  uint8_t  burst_size;   /* burst size (DMA_BS_XXX) */
  uint8_t  width;        /* transfer width to be used (DMA_TR_XXX)*/
  uint8_t  increment;    /* set to one if address shall be incremented */
  uint8_t  peripheral;   /* peripheral id (DMA_PI_XXXX) */
  uint8_t  secondary_id; /* on stm32f2xx to select channel */
} dma_periph_info_t;


extern void dma_init ( void );


/* DMA flow control and transfer types.
   decode transfer type as:
          MM=memory to memory, MP= memory toperipheral
          PM= peripheral to memory, PP= peripheral to peripheral,
   decode flow control type as:
          DM= DMA controller
          DP= desttination peripheral
          SP= source peripheral
          P=  peripheral */
#define DMA_FW_MM_DM 0u
#define DMA_FW_MP_DM 1u
#define DMA_FW_PM_DM 2u
#define DMA_FW_PP_DM 3u
#define DMA_FW_PP_DP 4u
#define DMA_FW_MP_P  5u
#define DMA_FW_PM_P  6u
#define DMA_FW_PP_SP 7u
extern uint8_t dma_start_transfer ( uint8_t stream /* 0 or 1 */
                                   , dma_periph_info_t * src
                                   , dma_periph_info_t * dst
                                   , uint16_t t_size /* number of transfers to do */
                                   , uint8_t flow ); /* DMA_FW_XX_YYY */

#define DMA_CHNST_IDLE  0
#define DMA_CHNST_ERROR 1
#define DMA_CHNST_BUSY  2
extern uint8_t dma_get_status ( uint8_t stream );
extern void dma_stop_transfer ( uint8_t stream, uint8_t destructive );
extern void dma_stop ( void );
#endif /* ifndef _DMA_H_ */
