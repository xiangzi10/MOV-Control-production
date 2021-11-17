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

#include <stm32f2xx_gpio.h>
#include <stm32f2xx_rcc.h>
#include "mmcsd_hw.h"
#include "../../../media-drv/mmcsd/mmcsd_init.h"

#include "../../../version/ver_psp_mmcsd_hw.h"
#if VER_PSP_MMCSD_HW_MAJOR != 3 || VER_PSP_MMCSD_HW_MINOR != 0
 #error Incompatible PSP_MMCSD_HW version number!
#endif



/*****************************************************************************
 * Name:
 *    mmcsd_hw_get_wp
 * In:
 *    n/a
 * Out:
 *    0 - card is not write protected
 *    1 - card is write protected
 *
 * Description:
 *    Return state of WP pin.
 *
 * Assumptions:
 *
 *****************************************************************************/
int mmcsd_hw_get_wp ( void )
{
  /* Return write protect inactive status. */
  return 0;
}


/*****************************************************************************
 * Name:
 *    mmcsd_hw_get_cd
 * In:
 *    n/a
 * Out:
 *    0 - card is not connected
 *    1 - card is connected
 *
 * Description:
 *    Return state of CD pin.
 *
 * Assumptions:
 *
 *****************************************************************************/
int mmcsd_hw_get_cd ( void )
{
  /* Return card connected state allways. */
  return 1;
}


/*****************************************************************************
 * Name:
 *    mmcsd_hw_power
 * In:
 *    on - on or off
 * Out:
 *    n/a
 *
 * Description:
 *    Turn on card power. Shall only return after power level is ok.
 *
 * Assumptions:
 *
 *****************************************************************************/
void mmcsd_hw_power ( int on )
{
  (void)on;
}


/*****************************************************************************
 * Name:
 *    mmcsd_hw_init
 * In:
 *    n/a
 * Out:
 *    n/a
 *
 * Description:
 *    Initialize the HW for MMC/SD.
 *
 * Assumptions:
 *
 *****************************************************************************/
int mmcsd_hw_init ( void )
{
  GPIO_InitTypeDef  GPIO_InitStructure;

#if MMCSD1_ALLOW_8BIT
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOB | RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOD, ENABLE );
#else
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOD, ENABLE );
#endif
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_DMA2, ENABLE );

#if MMCSD1_ALLOW_8BIT
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_25MHz;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_Init( GPIOB, &GPIO_InitStructure );

  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6 | GPIO_Pin_7 | GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 | GPIO_Pin_11 | GPIO_Pin_12;
#else
#if MMCSD1_ALLOW_4BIT
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10 | GPIO_Pin_11 | GPIO_Pin_12;
#else
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_12;
#endif
#endif
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_25MHz;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_Init( GPIOC, &GPIO_InitStructure );

  /* SDIO_CMD starts is open-drain mode */
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_25MHz;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_OD;
  GPIO_Init( GPIOD, &GPIO_InitStructure );

#if MMCSD1_ALLOW_8BIT
  GPIO_PinAFConfig( GPIOB, GPIO_PinSource8, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOB, GPIO_PinSource9, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource6, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource7, GPIO_AF_SDIO );
#endif
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource8, GPIO_AF_SDIO );
#if MMCSD1_ALLOW_4BIT
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource9, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource10, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource11, GPIO_AF_SDIO );
#endif
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource12, GPIO_AF_SDIO );
  GPIO_PinAFConfig( GPIOD, GPIO_PinSource2, GPIO_AF_SDIO );

  RCC_APB2PeriphClockCmd( RCC_APB2Periph_SDIO, ENABLE ); /* enable SDIO peripheral */

  HCC_SDIO_DTIMER = 0xffffffff;

  return 0;
} /* mmcsd_hw_init */


/*****************************************************************************
 * Name:
 *    mmcsd_hw_delete
 * In:
 *    n/a
 * Out:
 *    0
 *
 * Description:
 *    De-initialize hardware (clocks, GPIO, etc...).
 *
 * Assumptions:
 *
 *****************************************************************************/
int mmcds_hw_delete ( void )
{
  return 0;
}


/*****************************************************************************
 * Name:
 *    mmcsd_hw_drive_cmd
 * In:
 *    uid       - SDIO unit ID (ignored in this implementation)
 *    push-pull - open-drain or push-pull mode
 *
 * Out:
 *    n/a
 *
 * Description:
 *    Configures the driver circuit if the SDIO_CMD pin to open-drain or push-pull mode
 *
 * Assumptions:
 *    mmcsd_hw_init() has been already called
 *****************************************************************************/
void mmcsd_hw_drive_cmd ( uint32_t uid, uint32_t push_pull )
{
  GPIO_InitTypeDef  GPIO_InitStructure;

  (void)uid;

  /* SDIO_CMD is on PD.2 */
  if ( push_pull )
  {
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_25MHz;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_Init( GPIOD, &GPIO_InitStructure );
  }
  else
  {
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_25MHz;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_OD;
    GPIO_Init( GPIOD, &GPIO_InitStructure );
  }
} /* mmcsd_hw_drive_cmd */


/*****************************************************************************
 * Name:
 *    delay_sysclk
 * In:
 *    n_cycles - cycles to wait for.
 *
 * Description:
 *    Waits at least n_cycles SYSCLK cyles.
 *    Works even at highest optimization.
 *
 *****************************************************************************/
static void delay_sysclk ( uint32_t n_cycles )
{
  volatile uint32_t  n_cycles_v;

  n_cycles_v = n_cycles >> 2;
  while ( n_cycles_v > 0u )
  {
    --n_cycles_v;
  }
} /* delay_sysclk */


/*****************************************************************************
 * Name:
 *    mmcsd_hw_reset
 * In:
 *    uid - ignored
 *
 * Description:
 *    Will be called by mmcsd_initcard() but has no function in this driver
 *
 *****************************************************************************/
void mmcsd_hw_reset ( uint32_t uid )
{
  (void)uid;
}


/*****************************************************************************
 * Name:
 *    mmcsd_hw_set_speed
 * In:
 *    uid - ignored
 *    khz - desired freq in KHz
 *
 * Description:
 *    Configure SDIO to generate a specific clock frequency.
 *
 *****************************************************************************/
void mmcsd_hw_set_speed ( uint32_t uid, uint32_t khz )
{
  uint32_t  d = 0;
  uint32_t  mclk = MMCSD_CCLK_KHZ;
  uint32_t  hpre;

  (void)uid;
  HCC_SDIO_CLKCR &= ~HCC_SDIO_CLKCR_EN;

  hpre = 1u;
  switch ( HCC_RCC_CFGR & HCC_HPRE_512 )
  {
    case HCC_HPRE_512:
      mclk >>= 9;
      hpre = 512u;
      break;

    case HCC_HPRE_256:
      mclk >>= 8;
      hpre = 256u;
      break;

    case HCC_HPRE_128:
      mclk >>= 7;
      hpre = 128u;
      break;

    case HCC_HPRE_64:
      mclk >>= 6;
      hpre = 64u;
      break;

    case HCC_HPRE_16:
      mclk >>= 4;
      hpre = 32u;
      break;

    case HCC_HPRE_8:
      mclk >>= 3;
      hpre = 8u;
      break;

    case HCC_HPRE_4:
      mclk >>= 2;
      hpre = 4u;
      break;

    case HCC_HPRE_2:
      mclk >>= 1;
      hpre = 2u;
      break;
  } /* switch */

  if ( khz >= mclk )
  {
    d = 0;
  }
  else
  {
    d = ( mclk / khz ) - 2;

    /* Ensure clock speed is less than the specified value. */
    if ( mclk % khz != 0 )
    {
      d++;
    }
  }

  if ( d > 0xff )
  {
    /* In this case we should use slower clock (change PCLKSEL1). */
    d = 0xff;
  }

  HCC_SDIO_CLKCR = ( HCC_SDIO_CLKCR & ~HCC_SDIO_CLKCR_CLKDIV( 0xffu ) ) | HCC_SDIO_CLKCR_CLKDIV( d );


  /* we must wait 3 * SDIOCLK + 2 * PCLK2
   * we assume PPRE2 prescaler to be the maximum (16) therefore we wait
   * 3*HCLK + 32*HCLK = 35*HCLK (SDIOCLK = HCLK) */
  delay_sysclk( hpre * 35u );
  HCC_SDIO_CLKCR |= HCC_SDIO_CLKCR_EN;

  /* return mclk / ( d + 2 ); */
} /* mmcsd_hw_set_speed */


/*****************************************************************************
 * Name:
 *    mmcsd_hw_get_speed
 * In:
 *    uid - ignored
 *
 * Out:
 *    SDIO clock frequency in kHz
 *
 *****************************************************************************/
uint32_t mmcsd_hw_get_speed ( uint32_t uid )
{
  uint32_t  spd, mclk, clkdiv;

  (void)uid;
  mclk = MMCSD_CCLK_KHZ;
  switch ( HCC_RCC_CFGR & HCC_HPRE_512 )
  {
    case HCC_HPRE_512:
      mclk >>= 9;
      break;

    case HCC_HPRE_256:
      mclk >>= 8;
      break;

    case HCC_HPRE_128:
      mclk >>= 7;
      break;

    case HCC_HPRE_64:
      mclk >>= 6;
      break;

    case HCC_HPRE_16:
      mclk >>= 4;
      break;

    case HCC_HPRE_8:
      mclk >>= 3;
      break;

    case HCC_HPRE_4:
      mclk >>= 2;
      break;

    case HCC_HPRE_2:
      mclk >>= 1;
      break;
  } /* switch */

  clkdiv = HCC_SDIO_CLKCR & HCC_SDIO_CLKCR_CLKDIV( 0xffu );
  spd = mclk / ( clkdiv + 2u );

  return spd;
} /* mmcsd_hw_get_speed */


/*****************************************************************************
 * Name:
 *    mmcsd_hw_dwidth
 * In:
 *    uid - ignored
 *    n_bits - width of the data bus
 *
 * Description:
 *    Configure SDIO for the desired data bus width
 *
 *****************************************************************************/
void mmcsd_hw_dwidth ( uint32_t uid, uint32_t n_bits )
{
  uint32_t  sdio_clkcr;

  (void)uid;

  sdio_clkcr = HCC_SDIO_CLKCR & ~( HCC_SDIO_CLKCR_WIDBUS( 0x03u ) );
  switch ( n_bits )
  {
    case 8u:
      sdio_clkcr |= HCC_SDIO_CLKCR_WIDBUS( 0x02u );
      break;

    case 4u:
      sdio_clkcr |= HCC_SDIO_CLKCR_WIDBUS( 0x01u );
      break;

    case 1u:
    default:
      sdio_clkcr |= HCC_SDIO_CLKCR_WIDBUS( 0u );
      break;
  } /* switch( n_bits ) */

  HCC_SDIO_CLKCR = sdio_clkcr;
  delay_sysclk( 10u );
} /* mmcsd_hw_dwidth */

