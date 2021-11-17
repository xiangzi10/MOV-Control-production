/***************************************************************************
 *
 *            Copyright (c) 2003-2013 by HCC Embedded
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
#include <stdint.h>

#include "../include/hcc_stm32f20x_regs.h"
#include "dma.h"

#include "../../../version/ver_psp_dma.h"
#if VER_PSP_DMA_MAJOR != 1 || VER_PSP_DMA_MINOR != 1
 #error Incompatible PSP_DMA version number!
#endif

static uint8_t              last_dma_id;

static const unsigned long  dma_id[] =
{
  HCC_DMA_STREAM_0, HCC_DMA_STREAM_1, HCC_DMA_STREAM_2, HCC_DMA_STREAM_3
  , HCC_DMA_STREAM_4, HCC_DMA_STREAM_5, HCC_DMA_STREAM_6, HCC_DMA_STREAM_7
};

void dma_init ( void )
{
  /* Configure DMA channel */
  HCC_DMA_SxCR( HCC_DMA_2, HCC_DMA_STREAM_3 ) = 0;
  HCC_DMA_SxNDTR( HCC_DMA_2, HCC_DMA_STREAM_3 ) = 0;
  HCC_DMA_SxPAR( HCC_DMA_2, HCC_DMA_STREAM_3 ) = 0;
  HCC_DMA_SxNDTR( HCC_DMA_2, HCC_DMA_STREAM_3 ) = 512;
  HCC_DMA_SxCR( HCC_DMA_2, HCC_DMA_STREAM_3 ) = 0;
}


void dma_stop_transfer ( uint8_t id, uint8_t destructive )
{
  /* If channel is not enabled nothing to do. */
  if ( !( HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) & HCC_DMA_SxCR_EN ) )
  {
    return;
  }

  /* If data in the fifo is allowed to be lost. */
  if ( destructive )
  {
    /* Disable channel. */
    HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) &= ~HCC_DMA_SxCR_EN;
    while ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TCIF_1 )
    {
    }

    HCC_DMA_LIFCR( HCC_DMA_2 ) = HCC_DMA_LISR( HCC_DMA_2 );
    HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) = 0;
    return;
  }

  while ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TCIF_1 )
  {
  }

  HCC_DMA_LIFCR( HCC_DMA_2 ) = HCC_DMA_LISR( HCC_DMA_2 );
  HCC_DMA_SxCR( HCC_DMA_2, id ) = 0;
} /* dma_stop_transfer */

/* id is stream / ch number: 0,1,2,3,4,5,6,7 */
uint8_t dma_start_transfer ( uint8_t id, dma_periph_info_t * mem_dsc
                            , dma_periph_info_t * per_dsc
                            , uint16_t t_size
                            , uint8_t flow )
{
  (void)t_size;

  /* Check parameters */
  if ( ( mem_dsc->peripheral > DMA_PI_SD ) || ( per_dsc->peripheral > DMA_PI_SD )
      || ( mem_dsc->burst_size > 7 ) || ( mem_dsc->width > DMA_TR_WIDTH32 ) || ( mem_dsc->increment > 1 )
      || ( per_dsc->burst_size > 7 ) || ( per_dsc->width > DMA_TR_WIDTH32 ) || ( per_dsc->increment > 1 )
      || ( flow > DMA_FW_PP_SP ) )
  {
    return 1;
  }

  last_dma_id = id;

  HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) &= ~( 1u << 0 );
  HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) = 0;
  HCC_DMA_SxNDTR( HCC_DMA_2, dma_id[id] ) = 0;
  HCC_DMA_SxPAR( HCC_DMA_2, dma_id[id] ) = 0;
  HCC_DMA_SxM0AR( HCC_DMA_2, dma_id[id] ) = 0;
  HCC_DMA_SxFCR( HCC_DMA_2, dma_id[id] ) = 0x00000021;

  /* Clear interrupt status flags. */
  switch ( id )
  {
    case 0:
      HCC_DMA_LIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_0 |  HCC_DMA_ISR_TCIF_0 );
      break;

    case 1:
      HCC_DMA_LIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_1  | HCC_DMA_ISR_TCIF_1 );
      break;

    case 2:
      HCC_DMA_LIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_2  | HCC_DMA_ISR_TCIF_2 );
      break;

    case 3:
      HCC_DMA_LIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_3  | HCC_DMA_ISR_TCIF_3 );
      break;

    case 4:
      HCC_DMA_HIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_4  | HCC_DMA_ISR_TCIF_4 );
      break;

    case 6:
      HCC_DMA_HIFCR( HCC_DMA_2 ) = ( HCC_DMA_ISR_TEIF_6  | HCC_DMA_ISR_TCIF_6 );
      break;

    default:
      break;
  } /* switch */

  HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) &= ~( 1u << 0 );

  HCC_DMA_SxM0AR( HCC_DMA_2, dma_id[id] ) = (uint32_t)mem_dsc->addr;
  HCC_DMA_SxPAR( HCC_DMA_2, dma_id[id] ) = (uint32_t)per_dsc->addr;

  HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) = ( 1 << 10 ) | ( 1 << 12 ) | ( 1 << 14 ) | ( 1 << 21 ) | ( 1 << 23 ) | ( 1 << 5 );
  if ( flow ==  DMA_FW_MP_P )
  {
    HCC_DMA_SxNDTR( HCC_DMA_2, dma_id[id] ) = 0;
    HCC_SET_DMA_SxCR_MEM_TO_PERIPH( HCC_DMA_2, dma_id[id] );
  }
  else if ( flow ==  DMA_FW_PM_P )
  {
    HCC_DMA_SxNDTR( HCC_DMA_2, dma_id[id] ) = 512 / 4;
    HCC_SET_DMA_SxCR_PERIPH_TO_MEM( HCC_DMA_2, dma_id[id] );
  }

  HCC_DMA_SxFCR( HCC_DMA_2, dma_id[id] ) = 3 | ( 1 << 2 );

  HCC_SET_DMA_SxCR_CHSEL( HCC_DMA_2, dma_id[id], per_dsc->secondary_id );
  HCC_DMA_SxCR( HCC_DMA_2, dma_id[id] ) |= ( 1 << 0 );

  return 0;
} /* dma_start_transfer */

uint8_t dma_get_status ( uint8_t id )
{
  uint32_t  err = 0, busy = 0;
  uint8_t   ret = DMA_CHNST_IDLE;

  switch ( id )
  {
    case 0:
      err = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_0 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_0  ) ) ? 0 : 1 );
      break;

    case 1:
      err = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_1 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_1  ) ) ? 0 : 1 );
      break;

    case 2:
      err = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_2 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_2  ) ) ? 0 : 1 );
      break;

    case 3:
      err = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_3 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_LISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_3  ) ) ? 0 : 1 );
      break;

    case 4:
      err = ( ( HCC_DMA_HISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_4 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_HISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_4 ) ) ? 0 : 1 );
      break;

    case 6:
      err = ( ( HCC_DMA_HISR( HCC_DMA_2 ) & HCC_DMA_ISR_TEIF_6 ) ? 1 : 0 );
      busy = ( ( HCC_DMA_HISR( HCC_DMA_2 ) & ( HCC_DMA_ISR_TCIF_6 ) ) ? 0 : 1 );
      break;

    default:
      break;
  } /* switch */

  if ( err )
  {
    ret = DMA_CHNST_ERROR;
  }
  else if ( busy )
  {
    ret = DMA_CHNST_BUSY;
  }

  return ret;
} /* dma_get_status */

void dma_stop ( void )
{
  dma_stop_transfer( last_dma_id, 1 );
}
