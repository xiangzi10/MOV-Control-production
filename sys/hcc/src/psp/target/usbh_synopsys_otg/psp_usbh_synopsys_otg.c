/***************************************************************************
 *
 *            Copyright (c) 2003-2015 by HCC Embedded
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

#include "../../../usb-host/usb-driver/common/usb_host.h"
#include "../../../config/config_usbh_synopsys_otg.h"
#include "psp_usbh_synopsys_otg.h"

#if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
 #include <stm32f2xx_tim.h>

// >>>CONFIG: TIM3 was already used, so choose another on APB1, such as TIM7.  GJS 06-Jul-2016.
	#define CHECK_FS_TIMER TIM7
	#define CHECK_FS_TIMER_RCC_APB RCC_APB1Periph_TIM7
#ifdef DEBUG_
	#define CHECK_FS_TIMER_DEBUG_STOP DBGMCU_TIM7_STOP
#endif
// >>>CONFIG END.
#endif

#include "../../../version/ver_psp.h"
#if ( !defined ( PSP_PROC_STM32F2 ) && !defined ( PSP_PROC_STM32F4 ) )
 #error Incompatible processor!
#endif
#if ( !defined ( PSP_BOARD_STM3220GEVAL ) && !defined ( PSP_BOARD_STM32F2DISCOVERY ) \
  && !defined ( PSP_BOARD_STM3240GEVAL ) && !defined ( PSP_BOARD_STM32F4DISCOVERY ) )
 #error Incompatible board!
#endif

#include "../../../version/ver_psp_usbh_synopsys_otg.h"
#if VER_PSP_USBH_SYNOPSYS_OTG_MAJOR != 5 || VER_PSP_USBH_SYNOPSYS_OTG_MINOR != 2
 #error Incompatible PSP_USBH_SYNOPSYS_OTG version number!
#endif

static int  _suspend = USBH_SUCCESS;

int synopsys_uh_hw_init ( t_usbh_unit_id unit )
{
  GPIO_InitTypeDef  GPIO_InitStructure;

#if ( SYNOPSYS_UH_FS_USED )

 #if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
  TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
  uint16_t                 prescaler = 0;
 #endif

  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    /* ------------------------------------------------------------------------ */
    /* ------------------------OTG-FS HOST MODE CONFIG------------------------- */
    /* ------------------------------------------------------------------------ */

    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOA, ENABLE ); /* Enable GPIOA */

    /* Configure DM DP Pins */
    GPIO_InitStructure.GPIO_Pin =   GPIO_Pin_11
                                  | GPIO_Pin_12;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_DOWN;
    GPIO_Init( GPIOA, &GPIO_InitStructure );

    GPIO_PinAFConfig( GPIOA, GPIO_PinSource11, GPIO_AF_OTG1_FS );
    GPIO_PinAFConfig( GPIOA, GPIO_PinSource12, GPIO_AF_OTG1_FS );

    /* --------------------------OTG-FS VBUS ENABLE---------------------------- */



    /* Configure OTG_FS VBUS enabling pin. */

 #if ( defined ( PSP_BOARD_STM3240GEVAL ) || defined ( PSP_BOARD_STM3220GEVAL ) )

// >>>CONFIG: VBus enable is on a different port pin from the eval board.  GJS 06-Jul-2016.
#if 0
    /* PH5 is used here (this is where the
       OTG_FS_PowerSwitchOn signal is connected to on the STM3240G-EVAL board).
       Modify this section in case your power switch enabling signal is connected
       to an other pin. */
    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOH, ENABLE );
    HCC_GPIO_BSRR( H ) = ( ( 1u << 5 ) ); /* set PH5 - set VBUS off */

    GPIO_InitStructure.GPIO_Pin =  GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_OUT;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_OD;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOH, &GPIO_InitStructure );
#endif

// Moved from PortH,b5 to PortA,b8.
// NOTE:  Original code is commented out directly above this comment block.
	GPIOA->BSRRL = 0x0100; // Set pin high to disable VBUS power switch output.

	GPIO_InitStructure.GPIO_Pin =  GPIO_Pin_8;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_OD;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
// >>>CONFIG End.

 #elif ( defined ( PSP_BOARD_STM32F4DISCOVERY ) || defined ( PSP_BOARD_STM32F2DISCOVERY ) )

    /* PC0 on Discovery board */
    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOC, ENABLE );

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_OUT;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_DOWN;
    GPIO_Init( GPIOC, &GPIO_InitStructure );

    /* Set PC0 high (VBUS off) */
    GPIO_SetBits( GPIOC, GPIO_Pin_0 );

 #endif /* ifdef PSP_BOARD_STM3240GEVAL */

    /* -----------------------ENDOF OTG-FS VBUS ENABLE------------------------- */

    /* ------------------------------OTG-FS ID--------------------------------- */
    /* Configure OTG_FS ID pin is used. It is not used by default. */
    /* ----------------------------ENDOF OTG-FS ID----------------------------- */

    /* ------------------------------------------------------------------------ */
    /* --------------------ENDOF OTG-FS HOST MODE CONFIG----------------------- */
    /* ------------------------------------------------------------------------ */
  }

 #if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
// >>>CONFIG: TIM3 was already used, so choose another on APB1, such as TIM7.  GJS 06-Jul-2016.
// The original code is compiled out just below; the update is below that.

#if 0
  /* Initialize timer which will be used to verify the internal frame counter */
  /* of the Synopsys core. 1ms tick is required. */
  RCC_APB1PeriphClockCmd( RCC_APB1Periph_TIM3, ENABLE );

  /* Calculate the prescaler value to have a 1ms tick. */
  prescaler = (uint16_t)( ( SystemCoreClock / 2 ) / 1000 ) - 1;

  /* Time base configuration */
  TIM_TimeBaseStructure.TIM_Period = 65535;
  TIM_TimeBaseStructure.TIM_Prescaler = 0;
  TIM_TimeBaseStructure.TIM_ClockDivision = 0;
  TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;

  TIM_TimeBaseInit( TIM3, &TIM_TimeBaseStructure );

  /* Prescaler configuration */
  TIM_PrescalerConfig( TIM3, prescaler, TIM_PSCReloadMode_Immediate );
#endif

  /* Initialize timer which will be used to verify the internal frame counter */
  /* of the Synopsys core. 1ms tick is required. */
  RCC_APB1PeriphClockCmd(CHECK_FS_TIMER_RCC_APB, ENABLE);

  /* Calculate the prescaler value to have a 1ms tick. */
  prescaler = (uint16_t)( ( SystemCoreClock / 2 ) / 1000 ) - 1;

  /* Time base configuration */
  TIM_TimeBaseStructure.TIM_Period = 65535;
  TIM_TimeBaseStructure.TIM_Prescaler = prescaler;
  TIM_TimeBaseStructure.TIM_ClockDivision = 0;
  TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;

  TIM_TimeBaseInit(CHECK_FS_TIMER, &TIM_TimeBaseStructure);

#ifdef DEBUG_
	DBGMCU_APB1PeriphConfig(CHECK_FS_TIMER_DEBUG_STOP, ENABLE);
#endif

// >>>CONFIG End.
 #endif /* if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) */

#endif /* if ( SYNOPSYS_UH_FS_USED ) */

#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    /* ------------------------------------------------------------------------ */
    /* ------------------------OTG-HS HOST MODE CONFIG------------------------- */
    /* ------------------------------------------------------------------------ */

 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )

    /* =======================OTG-HS, HW FS MODE CONFIG======================== */


    /* This section configures the OTG-HS peripheral when it is operating in
       "hardware full-speed" mode. This means that it does not use an external HS
       ULPI PHY but its internal FS PHY. */

    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOB, ENABLE );

    /* D- D+ */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_14 | GPIO_Pin_15;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd  = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOB, &GPIO_InitStructure );

    GPIO_PinAFConfig( GPIOB, GPIO_PinSource14, GPIO_AF_OTG2_FS );  /* D- */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource15, GPIO_AF_OTG2_FS );  /* D+ */

    /* --------------------OTG-HS, HW FS MODE VBUS ENABLE---------------------- */


    /* Configure OTG_FS VBUS enabling pin. The demo does NOT control VBUS, it
       assumes that only self-powered devices are connected. */

    /* -----------------ENDOF OTG-HS, HW FS MODE VBUS ENABLE------------------- */

    /* ------------------------OTG-HS, HW FS MODE ID--------------------------- */
    /* Configure OTG_HS ID pin is used. It is not used by default. */
    /* ----------------------ENDOF OTG-HS, HW FS MODE ID----------------------- */

    /* ==================ENDOF OTG-HS, HW FS MODE CONFIG======================= */
 #else /* if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY ) */

    /* =======================OTG-HS, HW HS MODE CONFIG======================== */

    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB
                           |  RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOH
                           |  RCC_AHB1Periph_GPIOI, ENABLE );

    GPIO_PinAFConfig( GPIOA, GPIO_PinSource3, GPIO_AF_OTG2_HS );  /* D0 */
    GPIO_PinAFConfig( GPIOA, GPIO_PinSource5, GPIO_AF_OTG2_HS );  /* CLK */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource0, GPIO_AF_OTG2_HS );  /* D1 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource1, GPIO_AF_OTG2_HS );  /* D2 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource5, GPIO_AF_OTG2_HS );  /* D7 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource10, GPIO_AF_OTG2_HS ); /* D3 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource11, GPIO_AF_OTG2_HS ); /* D4 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource12, GPIO_AF_OTG2_HS ); /* D5 */
    GPIO_PinAFConfig( GPIOB, GPIO_PinSource13, GPIO_AF_OTG2_HS ); /* D6 */
    GPIO_PinAFConfig( GPIOH, GPIO_PinSource4, GPIO_AF_OTG2_HS );  /* NXT */
    GPIO_PinAFConfig( GPIOI, GPIO_PinSource11, GPIO_AF_OTG2_HS ); /* DIR */
    GPIO_PinAFConfig( GPIOC, GPIO_PinSource0, GPIO_AF_OTG2_HS );  /* STP */

    /* CLK */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOA, &GPIO_InitStructure );

    /* D0 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOA, &GPIO_InitStructure );

    /* D1 D2 D3 D4 D5 D6 D7 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1
                                  | GPIO_Pin_5 | GPIO_Pin_10
                                  | GPIO_Pin_11 | GPIO_Pin_12
                                  | GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOB, &GPIO_InitStructure );

    /* STP */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOC, &GPIO_InitStructure );

    /* NXT */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOH, &GPIO_InitStructure );

    /* DIR */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_100MHz;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init( GPIOI, &GPIO_InitStructure );

    /* ==================ENDOF OTG-HS, HW HS MODE CONFIG======================= */
 #endif /* if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY ) */
  }

#endif /* if ( SYNOPSYS_UH_HS_USED ) */

  return 0;
} /* synopsys_uh_hw_init */

int synopsys_uh_hw_delete ( t_usbh_unit_id unit )
{
  HCC_UNUSED_ARG( unit );

  return USBH_SUCCESS;
} /* synopsys_uh_hw_delete */

void synopsys_uh_hw_reset_start ( t_usbh_unit_id unit )
{
#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    RCC_AHB2PeriphResetCmd( RCC_AHB2Periph_OTG_FS, ENABLE ); /* Reset OTG_FS */
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    RCC_AHB1PeriphResetCmd( RCC_AHB1Periph_OTG_HS, ENABLE );      /* Reset OTG_HS */
    RCC_AHB1PeriphResetCmd( RCC_AHB1Periph_OTG_HS_ULPI, ENABLE ); /* Reset OTG_HS */
  }

#endif
} /* synopsys_uh_hc_reset_start */

void synopsys_uh_hw_reset_end ( t_usbh_unit_id unit )
{
#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    RCC_AHB2PeriphResetCmd( RCC_AHB2Periph_OTG_FS, DISABLE ); /* End reset */
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    RCC_AHB1PeriphResetCmd( RCC_AHB1Periph_OTG_HS, DISABLE );      /* End reset */
    RCC_AHB1PeriphResetCmd( RCC_AHB1Periph_OTG_HS_ULPI, DISABLE ); /* End reset */
  }

#endif
} /* synopsys_uh_hw_reset_end */


/*
** Enable VBUS on the port used as host
*/
static void synopsys_uh_enable_vbus ( t_usbh_unit_id unit )
{
#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    /* VBUS enabling on OTG_FS - modify this according to your configuration */
 #if ( defined ( PSP_BOARD_STM3240GEVAL ) || defined ( PSP_BOARD_STM3220GEVAL ) )
	// >>>CONFIG 06-Jul-2016 GJS.
	//	This code uses PortA,b8 for the VBUS (renamed at HP as USB POWER SWITCH)
	// The power switch used is a STMPS2141STR which has an active low enable.
	// The high 16 bits of the 32 bit BSRR perform atomic clears on the port pins.
	// So, clear pin to enable.
	HCC_GPIO_BSRR(A) = ( ( 1u << (16 + 8) ) ); /* reset PA8 - set VBUS on */

//Originally:	HCC_GPIO_BSRR( H ) = ( ( 1u << ( 16 + 5 ) ) ); /* reset PH5 - set VBUS on */
	// >>>CONFIG END.

 #elif ( defined ( PSP_BOARD_STM32F4DISCOVERY ) || defined ( PSP_BOARD_STM32F2DISCOVERY ) )
    GPIO_ResetBits( GPIOC, GPIO_Pin_0 ); /* reset PC0 - set VBUS on */
 #endif
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )


    /* VBUS enabling on OTG_HS when used in HW FS mode - modify this according to
       your configuration */


    /*
       no VBUS control in this demo. Connected devices must be self powered.
    */

 #endif
  }

#endif
} /* synopsys_uh_enable_vbus */


/*
** Disable VBUS on the port used as host
*/
static void synopsys_uh_disable_vbus ( t_usbh_unit_id unit )
{
#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    /* VBUS disabling on OTG_FS - modify this according to your configuration */
 #if ( defined ( PSP_BOARD_STM3240GEVAL ) || defined ( PSP_BOARD_STM3220GEVAL ) )
	// >>>CONFIG 06-Jul-2016 GJS.
	//	This code uses PortA,b8 for the VBUS (renamed at HP as USB POWER SWITCH)
	// The power switch used is a STMPS2141STR which has an active low enable.
	// The low 16 bits of the 32 bit BSRR perform atomic sets on the port pins.
	// So, set pin to disable.
	HCC_GPIO_BSRR(A) = ( (1u << 8) ); 			/* set PA8 - set VBUS off */

//Originally:    HCC_GPIO_BSRR( H ) = ( ( 1u << 5 ) ); /* set PH5 - set VBUS off */
	// >>>CONFIG END.

#elif ( defined ( PSP_BOARD_STM32F4DISCOVERY ) || defined ( PSP_BOARD_STM32F2DISCOVERY ) )
    GPIO_SetBits( GPIOC, GPIO_Pin_0 ); /* set PC0 - set VBUS off */
 #endif
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )


    /* VBUS disabling on OTG_HS when used in HW FS mode - modify this according to
       your configuration */


    /*
       no VBUS control in this demo. Connected devices must be self powered.
    */

 #endif
  }

#endif
} /* synopsys_uh_disable_vbus */

int synopsys_uh_hw_start ( t_usbh_unit_id unit )
{
#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    RCC_AHB2PeriphClockCmd( RCC_AHB2Periph_OTG_FS, ENABLE ); /* Enable OTG_FS */
 #if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
// >>>CONFIG: Changed TIM3 to a macro defined at the top of this file so it only has to be changed in
// one place.  GJS 06-Jul-2016.
    TIM_Cmd(CHECK_FS_TIMER, ENABLE );
// >>>CONFIG END.
 #endif
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_OTG_HS       /* Enable OTG_HS... */
 #if ( USE_INTERNAL_FS_PHY == 0 )
                           | RCC_AHB1Periph_OTG_HS_ULPI /* ..and ULPI if needed */
 #endif
                           , ENABLE );
  }

 #if ( USE_INTERNAL_FS_PHY != 0 )

  /* In low power mode, ULPI clock is enabled by default. This leads to  */
  /* faulty behaviour when switching to low power mode and back to normal*/
  /* mode, in case no ULPI but the internal FS PHY is used. Disable it.  */
  RCC_AHB1PeriphClockLPModeCmd( RCC_AHB1Periph_OTG_HS_ULPI, DISABLE );
 #endif

#endif /* if ( SYNOPSYS_UH_HS_USED ) */

  synopsys_uh_enable_vbus( unit );
  return 0;
} /* synopsys_uh_hw_start */

int synopsys_uh_hw_stop ( t_usbh_unit_id unit )
{
  synopsys_uh_disable_vbus( unit );

#if ( SYNOPSYS_UH_FS_USED )
  if ( unit == SYNOPSYS_UH_IDX_FS )
  {
    RCC_AHB2PeriphClockCmd( RCC_AHB2Periph_OTG_FS, DISABLE ); /* Disable OTG_FS */
 #if ( SYNOPSYS_UH_CHECK_FS_RESET != 0 )
// >>>CONFIG: Changed TIM3 to a macro defined at the top of this file so it only has to be changed in
// one place.  GJS 06-Jul-2016.
    TIM_Cmd(CHECK_FS_TIMER, DISABLE );
// >>>CONFIG END.
 #endif
  }

#endif
#if ( SYNOPSYS_UH_HS_USED )
  if ( unit == SYNOPSYS_UH_IDX_HS )
  {
 #if ( FORCE_FSLS_ON_HS && USE_INTERNAL_FS_PHY )


    /* VBUS enabling on OTG_HS when used in HW FS mode - modify this according to
       your configuration */


    /*
       no VBUS control in this demo. Connected devices must be self powered.
    */

 #endif

    RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_OTG_HS       /* Disable OTG_HS... */
 #if ( USE_INTERNAL_FS_PHY == 0 )
                           | RCC_AHB1Periph_OTG_HS_ULPI /* ..and ULPI if needed */
 #endif
                           , DISABLE );
  }

#endif /* if ( SYNOPSYS_UH_HS_USED ) */

  return 0;
} /* synopsys_uh_hw_stop */

void synopsys_uh_hw_resume ( t_usbh_unit_id unit )
{
  _suspend = USBH_SUCCESS;
}

void synopsys_uh_hw_suspend ( t_usbh_unit_id unit )
{
  _suspend = USBH_ERR_SUSPENDED;
}

int synopsys_uh_hw_state ( t_usbh_unit_id unit )
{
  return _suspend;
}

#if ( ( SYNOPSYS_UH_CHECK_FS_RESET != 0 ) && ( SYNOPSYS_UH_FS_USED != 0 ) )
uint16_t synopsys_uh_hw_get_ms ( t_usbh_unit_id unit )
{
  (void)unit;

// >>>CONFIG: Changed TIM3 to a macro defined at the top of this file so it only has to be changed in
// one place.  GJS 06-Jul-2016.
  return TIM_GetCounter(CHECK_FS_TIMER);
// >>>CONFIG END.
}
#endif
