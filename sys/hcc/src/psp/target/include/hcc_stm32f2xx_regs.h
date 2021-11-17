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
#ifndef _HCC_STM32F2XX_REGS_H_
#define _HCC_STM32F2XX_REGS_H_

#include "../../../version/ver_psp_proc_reg.h"
#if VER_PSP_PROC_REG_MAJOR != 2 || VER_PSP_PROC_REG_MINOR != 1
 #error Incompatible PSP_PROC_REG version number!
#endif

#define BIT0              ( 1u << 0 )
#define BIT1              ( 1u << 1 )
#define BIT2              ( 1u << 2 )
#define BIT3              ( 1u << 3 )
#define BIT4              ( 1u << 4 )
#define BIT5              ( 1u << 5 )
#define BIT6              ( 1u << 6 )
#define BIT7              ( 1u << 7 )
#define BIT8              ( 1u << 8 )
#define BIT9              ( 1u << 9 )
#define BIT10             ( 1u << 10 )
#define BIT11             ( 1u << 11 )
#define BIT12             ( 1u << 12 )
#define BIT13             ( 1u << 13 )
#define BIT14             ( 1u << 14 )
#define BIT15             ( 1u << 15 )
#define BIT16             ( 1u << 16 )
#define BIT17             ( 1u << 17 )
#define BIT18             ( 1u << 18 )
#define BIT19             ( 1u << 19 )
#define BIT20             ( 1u << 20 )
#define BIT21             ( 1u << 21 )
#define BIT22             ( 1u << 22 )
#define BIT23             ( 1u << 23 )
#define BIT24             ( 1u << 24 )
#define BIT25             ( 1u << 25 )
#define BIT26             ( 1u << 26 )
#define BIT27             ( 1u << 27 )
#define BIT28             ( 1u << 28 )
#define BIT29             ( 1u << 29 )
#define BIT30             ( 1u << 30 )
#define BIT31             ( 1u << 31 )

#define HCC_SCB_BASE      0xE000ED00
#define HCC_VTOR          *(volatile uint32_t *)( HCC_SCB_BASE + 0x08 )

/********************************** RCC **********************************/
#define HCC_RCC_BASE      0x40023800

#define HCC_HPRE_2        BIT7
#define HCC_HPRE_4        ( BIT7 | BIT4 )
#define HCC_HPRE_8        ( BIT7 | BIT5 )
#define HCC_HPRE_16       ( BIT7 | BIT5 | BIT4 )
#define HCC_HPRE_64       ( BIT7 | BIT6 )
#define HCC_HPRE_128      ( BIT7 | BIT6 | BIT4 )
#define HCC_HPRE_256      ( BIT7 | BIT6 | BIT5 )
#define HCC_HPRE_512      ( BIT7 | BIT6 | BIT5 | BIT4 )

#define HCC_RCC_CFGR      *(volatile uint32_t *)( HCC_RCC_BASE + 0x08 )
#define HCC_HPRE_m        0xfu
#define HCC_HPRE_s        4
#define HCC_CFGR_DIV1     0u
#define HCC_CFGR_DIV2     8u

#define HCC_RCC_AHB2ENR   *(volatile uint32_t *)( HCC_RCC_BASE + 0x34 )
#define HCC_OTGFSEN_m     1u
#define HCC_OTGFSEN_s     7

#define HCC_RCC_AHB1ENR   *(volatile uint32_t *)( HCC_RCC_BASE + 0x30 )
#define HCC_IOPA_m        1u
#define HCC_IOPA_s        0

#define HCC_IOPB_m        1u
#define HCC_IOPB_s        1

#define HCC_IOPC_m        1u
#define HCC_IOPC_s        2

#define HCC_IOPD_m        1u
#define HCC_IOPD_s        3

#define HCC_IOPE_m        1u
#define HCC_IOPE_s        4

#define HCC_IOPF_m        1u
#define HCC_IOPF_s        5

#define HCC_IOPG_m        1u
#define HCC_IOPG_s        6

#define HCC_IOPH_m        1u
#define HCC_IOPH_s        7

#define HCC_OTGHSEN_m     1u
#define HCC_OTGHSEN_s     29

#define HCC_OTGHSULPIEN_m 1u
#define HCC_OTGHSULPIEN_s 30

#define HCC_RCC_AHB1RSTR  *(volatile uint32_t *)( HCC_RCC_BASE + 0x10 )
#define HCC_OTGHSRST_m    1u
#define HCC_OTGHSRST_s    29

#define HCC_RCC_AHB2RSTR  *(volatile uint32_t *)( HCC_RCC_BASE + 0x14 )
#define HCC_OTGFSRST_m    1u
#define HCC_OTGFSRST_s    7


#define HCC_RCC_APB1ENR   *(volatile uint32_t *)( HCC_RCC_BASE + 0x40 )
#define HCC_TIM6_EN_m     1u
#define HCC_TIM6_EN_s     4

#define HCC_SPI2_EN_m     1u
#define HCC_SPI2_EN_s     14
#define HCC_SPI3_EN_m     1u
#define HCC_SPI3_EN_s     15

#define HCC_RCC_APB1RSTR  *(volatile uint32_t *)( HCC_RCC_BASE + 0x20 )

/********************************* DMA ***************************************/
#define HCC_DMA_1         0x40026000u
#define HCC_DMA_2         0x40026400u

#define HCC_DMA_STREAM_0  0x0u
#define HCC_DMA_STREAM_1  0x18u
#define HCC_DMA_STREAM_2  0x30u
#define HCC_DMA_STREAM_3  0x48u
#define HCC_DMA_STREAM_4  0x60u
#define HCC_DMA_STREAM_5  0x78u
#define HCC_DMA_STREAM_6  0x90u
#define HCC_DMA_STREAM_7  0xA8u

#define HCC_DMA_LISR( base )       ( *(volatile uint32_t *)( base + 0x0u ) )
#define HCC_DMA_HISR( base )       ( *(volatile uint32_t *)( base + 0x4u ) )
#define HCC_DMA_LIFCR( base )      ( *(volatile uint32_t *)( base + 0x8u ) )
#define HCC_DMA_HIFCR( base )      ( *(volatile uint32_t *)( base + 0xCu ) )

#define HCC_DMA_SxCR( base, ch )   ( *(volatile uint32_t *)( base + ch + 0x10u ) )
#define HCC_SET_DMA_SxCR_CHSEL( base, ch, chsel ) \
  HCC_DMA_SxCR( base, ch ) &= ~( 0x7u << 25 ); \
  HCC_DMA_SxCR( base, ch ) |= ( chsel << 25 );


#define HCC_DMA_SxNDTR( base, ch ) ( *(volatile uint32_t *)( base + ch + 0x14u ) )
#define HCC_DMA_SxPAR( base, ch )  ( *(volatile uint32_t *)( base + ch + 0x18u ) )
#define HCC_DMA_SxM0AR( base, ch ) ( *(volatile uint32_t *)( base + ch + 0x1Cu ) )
#define HCC_DMA_SxM1AR( base, ch ) ( *(volatile uint32_t *)( base + ch + 0x20u ) )
#define HCC_DMA_SxFCR( base, ch )  ( *(volatile uint32_t *)( base + ch + 0x24u ) )


#define HCC_DMA_SxCR_MINC BIT10
#define HCC_DMA_SxCR_PINC BIT9

#define HCC_SET_DMA_SxCR_MEM_TO_PERIPH( base, ch ) \
  HCC_DMA_SxCR( base, ch ) &= ~( 0x3u << 6 ); \
  HCC_DMA_SxCR( base, ch ) |= ( 0x1u << 6 );
#define HCC_SET_DMA_SxCR_PERIPH_TO_MEM( base, ch ) HCC_DMA_SxCR( base, ch ) &= ~( 0x3u << 6 );

#define HCC_DMA_SxCR_EN               BIT0

#define HCC_DMA_ISR_TCIF_0            BIT5
#define HCC_DMA_ISR_TCIF_1            BIT11
#define HCC_DMA_ISR_TCIF_2            BIT21
#define HCC_DMA_ISR_TCIF_3            BIT27
#define HCC_DMA_ISR_TCIF_4            BIT5
#define HCC_DMA_ISR_TCIF_5            BIT11
#define HCC_DMA_ISR_TCIF_6            BIT21
#define HCC_DMA_ISR_TCIF_7            BIT27

#define HCC_DMA_ISR_TEIF_0            BIT3
#define HCC_DMA_ISR_TEIF_1            BIT9
#define HCC_DMA_ISR_TEIF_2            BIT19
#define HCC_DMA_ISR_TEIF_3            BIT25
#define HCC_DMA_ISR_TEIF_4            BIT3
#define HCC_DMA_ISR_TEIF_5            BIT9
#define HCC_DMA_ISR_TEIF_6            BIT19
#define HCC_DMA_ISR_TEIF_7            BIT25

#define HCC_DMA_ISR_HTIF_0            BIT4
#define HCC_DMA_ISR_HTIF_1            BIT10
#define HCC_DMA_ISR_HTIF_2            BIT20
#define HCC_DMA_ISR_HTIF_3            BIT26
#define HCC_DMA_ISR_HTIF_4            BIT4
#define HCC_DMA_ISR_HTIF_5            BIT10
#define HCC_DMA_ISR_HTIF_6            BIT20
#define HCC_DMA_ISR_HTIF_7            BIT26

/***************************** SDIO *********************************/
#define HCC_SDIO_BASE                 0x40012C00u
#define HCC_SDIO_POWER                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x0 ) )
#define HCC_MCIPOWER_PWR_OFF          ( 0u << 0 )
#define HCC_MCIPOWER_PWR_UP           ( 2u << 0 )
#define HCC_MCIPOWER_PWR_ON           ( 3u << 0 )

#define HCC_SDIO_CLKCR                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x4u ) )
#define HCC_SDIO_CLKCR_CLKDIV( v )    ( ( v ) & 0xffu )
#define HCC_SDIO_CLKCR_EN             BIT8
#define HCC_SDIO_CLKCR_PWRSAVE        BIT9
#define HCC_SDIO_CLKCR_BYPASS         BIT10
#define HCC_SDIO_CLKCR_WIDEBUS_4      BIT11
#define HCC_SDIO_CLKCR_NEGEDGE        BIT13
#define HCC_SDIO_CLKCR_HWFC_EN        BIT14

#define HCC_SDIO_ARG                  ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x8u ) )
#define HCC_SDIO_CMD                  ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0xCu ) )
#define HCC_MCICOMMAND_RESP           BIT6
#define HCC_MCICOMMAND_LONGRESP       ( BIT6 | BIT7 )
#define HCC_MCICOMMAND_INTERRUPT      BIT8
#define HCC_MCICOMMAND_PENDING        BIT9
#define HCC_MCICOMMAND_ENABLE         BIT10

#define HCC_SDIO_RESPCMD              ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x10u ) )
#define HCC_SDIO_RESP1                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x14u ) )
#define HCC_SDIO_RESP2                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x18u ) )
#define HCC_SDIO_RESP3                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x1cu ) )
#define HCC_SDIO_RESP4                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x20u ) )
#define HCC_SDIO_DTIMER               ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x24u ) )
#define HCC_SDIO_DLEN                 ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x28u ) )
#define HCC_SDIO_DCTRL                ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x2cu ) )
#define HCC_MCIDATACTRL_ENABLE        BIT0
#define HCC_MCIDATACTRL_FROM_CARD     BIT1
#define HCC_MCIDATACTRL_STREAM        BIT2
#define HCC_MCIDATACTRL_DMAEN         BIT3

#define HCC_SDIO_DCOUNT               ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x30u ) )
#define HCC_SDIO_STA                  ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x34u ) )

#define HCC_MCISTATUS_CMDCRCFAIL      BIT0
#define HCC_MCISTATUS_DATACRCFAIL     BIT1
#define HCC_MCISTATUS_CMDTIMEOUT      BIT2
#define HCC_MCISTATUS_DATATIMEOUT     BIT3
#define HCC_MCISTATUS_TXUNDERRUN      BIT4
#define HCC_MCISTATUS_RXOVERRUN       BIT5
#define HCC_MCISTATUS_CMDREND         BIT6
#define HCC_MCISTATUS_CMDSENT         BIT7
#define HCC_MCISTATUS_DATAEND         BIT8
#define HCC_MCISTATUS_STARTBITERR     BIT9
#define HCC_MCISTATUS_DATABLOCKEND    BIT10
#define HCC_MCISTATUS_CMDACTIVE       BIT11
#define HCC_MCISTATUS_TXACTIVE        BIT12
#define HCC_MCISTATUS_RXACTIVE        BIT13
#define HCC_MCISTATUS_TXFIFOHALFEMPTY BIT14
#define HCC_MCISTATUS_RXFIFOHALFFULL  BIT15
#define HCC_MCISTATUS_TXFIFOFULL      BIT16
#define HCC_MCISTATUS_RXFIFOFULL      BIT17
#define HCC_MCISTATUS_TXFIFOEMPTY     BIT18
#define HCC_MCISTATUS_RXFIFOEMPTY     BIT19
#define HCC_MCISTATUS_TXDATAAVLBL     BIT20
#define HCC_MCISTATUS_RXDATAAVLBL     BIT21

#define HCC_CEATAEND                  BIT23
#define HCC_SDIOIT                    BIT22
#define HCC_DBCKENDC                  BIT10
#define HCC_STBITERRC                 BIT9
#define HCC_DATAENDC                  BIT8
#define HCC_CMDSENTC                  BIT7
#define HCC_CMDRENDC                  BIT6
#define HCC_RXOVERRC                  BIT5
#define HCC_TXUNDERRC                 BIT4
#define HCC_DTIMEOUTC                 BIT3
#define HCC_CTIMEOUTC                 BIT2
#define HCC_DCRCFAILC                 BIT1
#define HCC_DCRCFAIL                  BIT0


#define HCC_SDIO_ICR                  ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x38u ) )

#define HCC_MCICLEAR_CMDCRCFAILCLR    BIT0
#define HCC_MCICLEAR_DATACRCFAILCLR   BIT1
#define HCC_MCICLEAR_CMDTIMEOUTCLR    BIT2
#define HCC_MCICLEAR_DATATIMEOUTCLR   BIT3
#define HCC_MCICLEAR_TXUNDERRUNCLR    BIT4
#define HCC_MCICLEAR_RXOVERRUNCLR     BIT5
#define HCC_MCICLEAR_CMDRESPENDCLR    BIT6
#define HCC_MCICLEAR_CMDSENTCLR       BIT7
#define HCC_MCICLEAR_DATAENDCLR       BIT8
#define HCC_MCICLEAR_STARTBITERRCLR   BIT9
#define HCC_MCICLEAR_DATABLOCKENDCLR  BIT10

#define HCC_SDIO_MASK                 ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x3cu ) )
#define HCC_SDIO_FIFOCNT              ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x48u ) )
#define HCC_SDIO_FIFO                 ( *(volatile uint32_t *)( HCC_SDIO_BASE + 0x80u ) )

/********************************** TIMERS (BASIC) **********************************/
#define HCC_TIM_1_BASE                0x40012c00
#define HCC_TIM_2_BASE                0x40000000
#define HCC_TIM_3_BASE                0x40000400
#define HCC_TIM_4_BASE                0x40000800
#define HCC_TIM_5_BASE                0x40000c00
#define HCC_TIM_6_BASE                0x40001000
#define HCC_TIM_7_BASE                0x40001400
#define HCC_TIM_8_BASE                0x40013400

#define HCC_TIM_CR1( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x00 )
#define HCC_TIM_CR2( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x04 )
#define HCC_TIM_DIER( n ) *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x0c )
#define HCC_TIM_SR( n )   *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x10 )
#define HCC_TIM_EGR( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x14 )
#define HCC_TIM_CNT( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x24 )
#define HCC_TIM_PSC( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x28 )
#define HCC_TIM_ARR( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x2c )


/********************************** AFIO **********************************/
#define HCC_AFIO_BASE        0x40010000

#define HCC_AFIO_MAPR        *(volatile uint32_t *)( HCC_AFIO_BASE + 0x04 )
#define HCC_SPI3_REMAP_m     1u
#define HCC_SPI3_REMAP_s     28

/********************************** GPIO **********************************/
#define HCC_GPIO_PORT_A_BASE 0x40020000
#define HCC_GPIO_PORT_B_BASE 0x40020400
#define HCC_GPIO_PORT_C_BASE 0x40020800
#define HCC_GPIO_PORT_D_BASE 0x40020C00
#define HCC_GPIO_PORT_E_BASE 0x40021000
#define HCC_GPIO_PORT_F_BASE 0x40021400
#define HCC_GPIO_PORT_G_BASE 0x40021800
#define HCC_GPIO_PORT_H_BASE 0x40021C00
#define HCC_GPIO_PORT_I_BASE 0x40022000

#define HCC_GPIO_MODER( p )   *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x00 )
#define HCC_GPIO_OTYPER( p )  *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x04 )
#define HCC_GPIO_OSPEEDR( p ) *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x08 )
#define HCC_GPIO_PUPDR( p )   *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x0C )

#define HCC_GPIO_IDR( p )     *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x10 )
#define HCC_GPIO_ODR( p )     *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x14 )

#define HCC_GPIO_BSRR( p )    *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x18 )

#define HCC_GPIO_LCKR( p )    *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x1C )

#define HCC_GPIO_AFRL( p )    *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x20 )
#define HCC_GPIO_AFRH( p )    *(volatile uint32_t *)( HCC_GPIO_PORT_##p##_BASE + 0x24 )

#define HCC_GPIOB_EN_m 1u
#define HCC_GPIOB_EN_s 1
#define HCC_GPIOC_EN_m 1u
#define HCC_GPIOC_EN_s 2
#define HCC_GPIOD_EN_m 1u
#define HCC_GPIOD_EN_s 3
#define HCC_GPIOE_EN_m 1u
#define HCC_GPIOE_EN_s 4
#define HCC_GPIOF_EN_m 1u
#define HCC_GPIOF_EN_s 5
#define HCC_GPIOG_EN_m 1u
#define HCC_GPIOG_EN_s 6
#define HCC_GPIOH_EN_m 1u
#define HCC_GPIOH_EN_s 7
#define HCC_GPIOI_EN_m 1u
#define HCC_GPIOI_EN_s 8

/********************************** SPI **********************************/
#define HCC_SPI_1_BASE 0x40013000
#define HCC_SPI_2_BASE 0x40003800
#define HCC_SPI_3_BASE 0x40003c00

#define HCC_SPI_CR1( s ) *(volatile uint32_t *)( HCC_SPI_##s##_BASE + 0x00 )
#define HCC_BR_m       0x7
#define HCC_BR_s       3

#define HCC_SPI_CR2( s ) *(volatile uint32_t *)( HCC_SPI_##s##_BASE + 0x04 )

#define HCC_SPI_SR( s )  *(volatile uint32_t *)( HCC_SPI_##s##_BASE + 0x08 )
#define HCC_RXNE_m 1u
#define HCC_RXNE_s 0

#define HCC_TXNE_m 1u
#define HCC_TXNE_s 1

#define HCC_SPI_DR( s ) *(volatile uint32_t *)( HCC_SPI_##s##_BASE + 0x0c )

/********************************** TIMERS (BASIC) **********************************/
#define HCC_TIM_1_BASE 0x40012c00
#define HCC_TIM_2_BASE 0x40000000
#define HCC_TIM_3_BASE 0x40000400
#define HCC_TIM_4_BASE 0x40000800
#define HCC_TIM_5_BASE 0x40000c00
#define HCC_TIM_6_BASE 0x40001000
#define HCC_TIM_7_BASE 0x40001400
#define HCC_TIM_8_BASE 0x40013400

#define HCC_TIM_CR1( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x00 )
#define HCC_TIM_CR2( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x04 )
#define HCC_TIM_DIER( n ) *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x0c )
#define HCC_TIM_SR( n )   *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x10 )
#define HCC_TIM_EGR( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x14 )
#define HCC_TIM_CNT( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x24 )
#define HCC_TIM_PSC( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x28 )
#define HCC_TIM_ARR( n )  *(volatile uint16_t *)( HCC_TIM_##n##_BASE + 0x2c )




#define HCC_M( f )       ( HCC_##f##_m << HCC_##f##_s )                /* mask */
#define HCC_V( f, v )    ( v << HCC_##f##_s )                          /* value */
#define HCC_R( r, f )    ( ( r >> HCC_##f##_s ) & HCC_##f##_m )        /* read */
#define HCC_W( r, f, v ) r = ( ( r & ~HCC_M( f ) ) | HCC_V( f, v ) )   /* write */
#define HCC_S( r, f )    r |= HCC_M( f )                               /* set */
#define HCC_C( r, f )    r &= ~HCC_M( f )                              /* clear */
#define HCC_T( r, f )    r ^= HCC_M( f )                               /* toggle */
#define HCC_Sb( r, b )   r |= ( 1u << b )                              /* set bit */
#define HCC_Cb( r, b )   r &= ~( 1u << b )                             /* clear bit */

/*----------------------------------*/
/*----------------------------------*/
/* ------- OTG_FS / OTG_HS -------- */
/*----------------------------------*/
/*----------------------------------*/

/*----------------------------------*/
/* - Register Address Definitions - */
/*----------------------------------*/
#define HCC_OTG_GOTGCTL( base ) *(volatile uint32_t *)( base + 0x0000 )
#define HCC_SRQSCS    ( 1u << 0 )
#define HCC_SRQ       ( 1u << 1 )
#define HCC_HNGSCS    ( 1u << 8 )
#define HCC_HNPRQ     ( 1u << 9 )
#define HCC_HSHNPEN   ( 1u << 10 )
#define HCC_DHNPEN    ( 1u << 11 )
#define HCC_CIDSTS    ( 1u << 16 )
#define HCC_DBCT      ( 1u << 17 )
#define HCC_ASVLD     ( 1u << 18 )
#define HCC_BSVLD     ( 1u << 19 )

#define HCC_OTG_GOTGINT( base ) *(volatile uint32_t *)( base + 0x0004 )
#define HCC_SEDET     ( 1u << 2 )
#define HCC_SRSSCHG   ( 1u << 8 )
#define HCC_HNSSCHG   ( 1u << 9 )
#define HCC_HNGDET    ( 1u << 17 )
#define HCC_ADTOCHG   ( 1u << 18 )
#define HCC_DBCDNE    ( 1u << 19 )

#define HCC_OTG_GAHBCFG( base ) *(volatile uint32_t *)( base + 0x0008 )
#define HCC_GINT      ( 1u << 0 )
#define HCC_TXFELVL   ( 1u << 7 )
#define HCC_PTXFELVL  ( 1u << 8 )

#define HCC_OTG_GUSBCFG( base ) *(volatile uint32_t *)( base + 0x000C )
#define HCC_TOCAL_SET( base, val ) \
  HCC_OTG_GUSBCFG( base ) &= ~( 0x7 ); \
  HCC_OTG_GUSBCFG( base ) |= ( val & 0x7 );
#define HCC_SRPCAP    ( 1u << 8 )
#define HCC_HNPCAP    ( 1u << 9 )
#define HCC_TRDT_SET( base, val ) \
  HCC_OTG_GUSBCFG( base ) &= ~( 0xF << 10 ); \
  HCC_OTG_GUSBCFG( base ) |= ( ( val & 0xF ) << 10 );
#define HCC_NPTXRWEN  ( 1u << 14 )
#define HCC_FHMOD     ( 1u << 29 )
#define HCC_FDMOD     ( 1u << 30 )
#define HCC_CTXPKT    ( 1u << 31 )

#define HCC_OTG_GRSTCTL( base ) *(volatile uint32_t *)( base + 0x0010 )
#define HCC_CSRST     ( 1u << 0 )
#define HCC_HSRST     ( 1u << 1 )
#define HCC_FCRST     ( 1u << 2 )
#define HCC_RXFFLSH   ( 1u << 4 )
#define HCC_TXFFLSH   ( 1u << 5 )
#define HCC_TXFNUM_SET( base, val ) \
  HCC_OTG_GRSTCTL( base ) &= ~( 0x1F << 6 ); \
  HCC_OTG_GRSTCTL( base ) |= ( ( val & 0x1F ) << 6 );
#define HCC_AHBIDL    ( 1u << 31 )

#define HCC_OTG_GINTSTS( base ) *(volatile uint32_t *)( base + 0x0014 )
#define HCC_CMOD      ( 1u << 0 )
#define HCC_MMIS      ( 1u << 1 )
#define HCC_OTGINT    ( 1u << 2 )
#define HCC_SOF       ( 1u << 3 )
#define HCC_RXFLVL    ( 1u << 4 )
#define HCC_GINAKEFF  ( 1u << 6 )
#define HCC_GONAKEFF  ( 1u << 7 )
#define HCC_ESUSP     ( 1u << 10 )
#define HCC_USBSUSP   ( 1u << 11 )
#define HCC_USBRST    ( 1u << 12 )
#define HCC_ENUMDNE   ( 1u << 13 )
#define HCC_ISOODRP   ( 1u << 14 )
#define HCC_EOPF      ( 1u << 15 )
#define HCC_IEPINT    ( 1u << 18 )
#define HCC_OEPINT    ( 1u << 19 )
#define HCC_IISOIXFR  ( 1u << 20 )
#define HCC_IPXFR     ( 1u << 21 )
#define HCC_HPRTINT   ( 1u << 24 )
#define HCC_HCINT     ( 1u << 25 )
#define HCC_PTXFE     ( 1u << 26 )
#define HCC_CIDSCHG   ( 1u << 28 )
#define HCC_DISCINT   ( 1u << 29 )
#define HCC_SRQINT    ( 1u << 30 )
#define HCC_WKUINT    ( 1u << 31 )

#define HCC_OTG_GINTMSK( base ) *(volatile uint32_t *)( base + 0x0018 )
#define HCC_CMODM     ( 1u << 0 )
#define HCC_MMISM     ( 1u << 1 )
#define HCC_OTGINTM   ( 1u << 2 )
#define HCC_SOFM      ( 1u << 3 )
#define HCC_RXFLVLM   ( 1u << 4 )
#define HCC_GINAKEFFM ( 1u << 6 )
#define HCC_GONAKEFFM ( 1u << 7 )
#define HCC_ESUSPM    ( 1u << 10 )
#define HCC_USBSUSPM  ( 1u << 11 )
#define HCC_USBRSTM   ( 1u << 12 )
#define HCC_ENUMDNEM  ( 1u << 13 )
#define HCC_ISOODRPM  ( 1u << 14 )
#define HCC_EOPFM     ( 1u << 15 )
#define HCC_IEPINTM   ( 1u << 18 )
#define HCC_OEPINTM   ( 1u << 19 )
#define HCC_IISOIXFRM ( 1u << 20 )
#define HCC_IPXFRM    ( 1u << 21 )
#define HCC_HPRTINTM  ( 1u << 24 )
#define HCC_HCINTM    ( 1u << 25 )
#define HCC_PTXFEM    ( 1u << 26 )
#define HCC_CIDSCHGM  ( 1u << 28 )
#define HCC_DISCINTM  ( 1u << 29 )
#define HCC_SRQINTM   ( 1u << 30 )
#define HCC_WKUINTM   ( 1u << 31 )

#define HCC_OTG_GRXSTSP( base )           *(volatile uint32_t *)( base + 0x0020 )
#define HCC_GET_GRXSTSP_CHNUM( base )     ( HCC_OTG_GRXSTSP( base ) & 0xF )
#define HCC_GET_GRXSTSP_BCNT( base )      ( ( HCC_OTG_GRXSTSP( base ) & ( 0x7FF << 4 ) ) >> 4 )
#define HCC_GET_GRXSTSP_DPID( base )      ( ( HCC_OTG_GRXSTSP( base ) & ( 0x3 << 15 ) ) >> 15 )
#define HCC_GET_GRXSTSP_PKTSTS( base )    ( ( HCC_OTG_GRXSTSP( base ) & ( 0xF << 17 ) ) >> 17 )

#define HCC_OTG_GRXFSIZ( base )           *(volatile uint32_t *)( base + 0x0024 )
#define HCC_SET_GRXFSIZ_RXFD( base, val ) HCC_OTG_GRXFSIZ( base ) = ( val & 0xFFFF );
#define HCC_GET_GRXFSIZ_RXFD( base )      ( HCC_OTG_GRXSTSR( base ) & 0xFFFF )

#define HCC_OTG_GNPTXFSIZ( base )         *(volatile uint32_t *)( base + 0x0028 )
#define HCC_SET_NPTXFSA( base, val ) \
  HCC_OTG_GNPTXFSIZ( base ) &= ~0xFFFF; \
  HCC_OTG_GNPTXFSIZ( base ) |= ( val & 0xFFFF );
#define HCC_GET_NPTXFSA( base )           ( HCC_OTG_GNPTXFSIZ( base ) & 0xFFFF )

#define HCC_SET_NPTXFD( base, val ) \
  HCC_OTG_GNPTXFSIZ( base ) &= ~( 0xFFFF << 16 ); \
  HCC_OTG_GNPTXFSIZ( base ) |= ( ( val & 0xFFFF ) << 16 );
#define HCC_GET_NPTXFD( base )            ( ( HCC_OTG_GNPTXFSIZ( base ) & ( 0xFFFF << 16 ) ) >> 16 )

#define HCC_OTG_GNPTXSTS( base )          *(volatile uint32_t *)( base + 0x002C )
#define HCC_GET_NPTXFSAV( base )          ( HCC_OTG_GNPTXSTS( base ) & 0xFFFF )
#define HCC_GET_NPTQXSAV( base )          ( ( HCC_OTG_GNPTXSTS( base ) & ( 0xFF << 16 ) ) >> 16 )
#define HCC_GET_NPTXQTOP( base )          ( ( HCC_OTG_GNPTXSTS( base ) & ( 0x7F << 24 ) ) >> 24 )

#define HCC_OTG_GCCFG( base )             *(volatile uint32_t *)( base + 0x0038 )
#define HCC_PWRDWN   ( 1u << 16 )
#define HCC_VBUSASEN ( 1u << 18 )
#define HCC_VBUSBSEN ( 1u << 19 )
#define HCC_SOFOUTEN ( 1u << 20 )

#define HCC_OTG_DIEPTXF1( base )                     *(volatile uint32_t *)( base + 0x0104 )
#define HCC_OTG_DIEPTXF2( base )                     *(volatile uint32_t *)( base + 0x0108 )
#define HCC_OTG_DIEPTXF3( base )                     *(volatile uint32_t *)( base + 0x010c )
#define HCC_OTG_DIEPTXF4( base )                     *(volatile uint32_t *)( base + 0x0110 )
#define HCC_OTG_DIEPTXF5( base )                     *(volatile uint32_t *)( base + 0x0114 )

#define HCC_SET_DIEPTXF( base_dieptxf, depth, addr ) base_dieptxf = ( ( depth << 16 ) | ( addr ) );

#define HCC_OTG_DIEPTXF_N( base, N )                 *(volatile uint32_t *)( base + 0x0104 + ( ( N - 1 ) * 0x4 ) )
#define HCC_SET_INEPTXSA( base, N, val ) \
  HCC_OTG_DIEPTXF_N( base, N ) &= ~0xFFFF; \
  HCC_OTG_DIEPTXF_N( base, N ) |= ( val & 0xFFFF );
#define HCC_GET_INEPTXSA( base, N )                  ( HCC_OTG_DIEPTXF_N( base, N ) & 0xFFFF )

#define HCC_SET_INEPTXFD( base, N, val ) \
  HCC_OTG_DIEPTXF_N( base, N ) &= ~( 0xFFFF << 16 ); \
  HCC_OTG_DIEPTXF_N( base, N ) |= ( ( val & 0xFFFF ) << 16 );
#define HCC_GET_INEPTXFD( base, N )                  ( ( HCC_OTG_DIEPTXF_N( base, N ) & ( 0xFFFF << 16 ) ) >> 16 )

#define HCC_OTG_DCFG( base )                         *(volatile uint32_t *)( base + 0x0800 )
#define HCC_SET_DSPD( base, val ) \
  HCC_OTG_DCFG( base ) &= ~0x3; \
  HCC_OTG_DCFG( base ) |= ( val & 0x3 );
#define HCC_GET_DSPD( base )                         ( HCC_OTG_DCFG( base ) & 0x3 )

#define HCC_NZLSOHSK ( 1u << 2 )

#define HCC_SET_DAD( base, val ) \
  HCC_OTG_DCFG( base ) &= ~( 0x7F << 4 ); \
  HCC_OTG_DCFG( base ) |= ( ( val & 0x7F ) << 4 );
#define HCC_GET_DAD( base )   ( ( HCC_OTG_DCFG( base ) & ( 0x7F << 4 ) ) >> 4 )

#define HCC_SET_PFIVL( base, val ) \
  HCC_OTG_DCFG( base ) &= ~( 0x3 << 11 ); \
  HCC_OTG_DCFG( base ) |= ( ( val & 0x3 ) << 11 );
#define HCC_GET_PFIVL( base ) ( ( HCC_OTG_DCFG( base ) & ( 0x3 << 11 ) ) >> 11 )

#define HCC_OTG_DCTL( base )  *(volatile uint32_t *)( base + 0x0804 )
#define HCC_RWUSIG ( 1u << 0 )
#define HCC_SDIS   ( 1u << 1 )
#define HCC_GINSTS ( 1u << 2 )
#define HCC_GONSTS ( 1u << 3 )

#define HCC_SET_TCTL( base, val ) \
  HCC_OTG_DCTL( base ) &= ~( 0x7 << 4 ); \
  HCC_OTG_DCTL( base ) |= ( ( val & 0x7 ) << 4 );
#define HCC_GET_TCTL( base ) ( ( HCC_OTG_DCTL( base ) & ( 0x7 << 4 ) ) >> 4 )

#define HCC_SGINAK   ( 1u << 7 )
#define HCC_CGINAK   ( 1u << 8 )
#define HCC_SGONAK   ( 1u << 9 )
#define HCC_CGONAK   ( 1u << 10 )
#define HCC_POPRGDNE ( 1u << 11 )

#define HCC_OTG_DSTS( base )    *(volatile uint32_t *)( base + 0x0808 )
#define HCC_SUSPSTS  ( 1u << 0 )

#define HCC_SET_ENUMSPD( base, val ) \
  HCC_OTG_DSTS( base ) &= ~( 0x3 << 1 ); \
  HCC_OTG_DSTS( base ) |= ( ( val & 0x3 ) << 1 );
#define HCC_GET_ENUMSPD( base ) ( ( HCC_OTG_DSTS( base ) & ( 0x3 << 1 ) ) >> 1 )

#define HCC_EERR ( 1u << 3 )

#define HCC_SET_FNSOF( base, val ) \
  HCC_OTG_DSTS( base ) &= ~( 0x3fff << 8 ); \
  HCC_OTG_DSTS( base ) |= ( ( val & 0x3fff ) << 8 );
#define HCC_GET_FNSOF( base )   ( ( HCC_OTG_DSTS( base ) & ( 0x3fff << 8 ) ) >> 8 )

#define HCC_OTG_DIEPMSK( base ) *(volatile uint32_t *)( base + 0x0810 )
#define HCC_DIEPMSK_XFRCM     ( 1u << 0 )
#define HCC_DIEPMSK_EPDM      ( 1u << 1 )
#define HCC_DIEPMSK_TOM       ( 1u << 3 )
#define HCC_DIEPMSK_ITTXFEMSK ( 1u << 4 )
#define HCC_DIEPMSK_INEPNMM   ( 1u << 5 )
#define HCC_DIEPMSK_INEPNEM   ( 1u << 6 )
#define HCC_DIEPMSK_TXFURM    ( 1u << 8 )
#define HCC_DIEPMSK_BIM       ( 1u << 9 )

#define HCC_OTG_DOEPMSK( base ) *(volatile uint32_t *)( base + 0x0814 )
#define HCC_DOEPMSK_XFRCM     ( 1u << 0 )
#define HCC_DOEPMSK_EPDM      ( 1u << 1 )
#define HCC_DOEPMSK_STUPM     ( 1u << 3 )
#define HCC_DOEPMSK_OTEPDM    ( 1u << 4 )
#define HCC_DOEPMSK_B2BSTUP   ( 1u << 6 )
#define HCC_DOEPMSK_OPEM      ( 1u << 8 )
#define HCC_DOEPMSK_BOIM      ( 1u << 9 )

#define HCC_OTG_DAINT( base )          *(volatile uint32_t *)( base + 0x0818 )

#define HCC_OTG_DAINTMSK( base )       *(volatile uint32_t *)( base + 0x081C )

#define HCC_OTG_DVBUSDIS( base )       *(volatile uint32_t *)( base + 0x0828 )

#define HCC_OTG_DVBUSPULSE( base )     *(volatile uint32_t *)( base + 0x082C )

#define HCC_OTG_DIEPEMPMSK( base )     *(volatile uint32_t *)( base + 0x0834 )

#define HCC_OTG_DIEPCTL0( base )       *(volatile uint32_t *)( base + 0x0900 )

#define HCC_SET_DIEPCTL0_MPSIZ( base, val ) \
  HCC_OTG_DIEPCTL0( base ) &= ~0x3; \
  HCC_OTG_DIEPCTL0( base ) |= ( val & 0x3 );
#define HCC_GET_DIEPCTL0_MPSIZ( base ) ( HCC_OTG_DIEPCTL0( base ) & 0x3 )

#define HCC_DIEPCTL0_USBAEP ( 1u << 15 )
#define HCC_DIEPCTL0_NAKSTS ( 1u << 17 )

#define HCC_SET_DIEPCTL0_EPTYP( base, val ) \
  HCC_OTG_DIEPCTL0( base ) &= ~( 0x3 << 18 ); \
  HCC_OTG_DIEPCTL0( base ) |= ( ( val & 0x3 ) << 18 );
#define HCC_GET_DIEPCTL0_EPTYP( base ) ( ( HCC_OTG_DIEPCTL0( base ) & ( 0x3 << 18 ) ) >> 18 )

#define HCC_DIEPCTL0_STALL ( 1u << 21 )

#define HCC_SET_DIEPCTL0_TXFNUM( base, val ) \
  HCC_OTG_DIEPCTL0( base ) &= ~( 0xf << 22 ); \
  HCC_OTG_DIEPCTL0( base ) |= ( ( val & 0xf ) << 22 );
#define HCC_GET_DIEPCTL0_TXFNUM( base ) ( ( HCC_OTG_DIEPCTL0( base ) & ( 0xf << 22 ) ) >> 22 )

#define HCC_DIEPCTL0_CNAK  ( 1u << 26 )
#define HCC_DIEPCTL0_SNAK  ( 1u << 27 )
#define HCC_DIEPCTL0_EPDIS ( 1u << 30 )
#define HCC_DIEPCTL0_EPENA ( 1u << 31 )

#define HCC_OTG_DIEPCTL_N( base, N )       *(volatile uint32_t *)( base + 0x0900 + ( N * 0x20 ) )

#define HCC_SET_DIEPCTL_N_MPSIZ( base, N, val ) \
  HCC_OTG_DIEPCTL_N( base, N ) &= ~0x7ff; \
  HCC_OTG_DIEPCTL_N( base, N ) |= ( val & 0x7ff );
#define HCC_GET_DIEPCTL_N_MPSIZ( base, N ) ( HCC_OTG_DIEPCTL_N( base, N ) & 0x7ff )

#define HCC_DIEPCTL_N_USBAEP     ( 1u << 15 )
#define HCC_DIEPCTL_N_EONUM_DPID ( 1u << 16 )
#define HCC_DIEPCTL_N_NAKSTS     ( 1u << 17 )

#define HCC_SET_DIEPCTL_N_EPTYP( base, N, val ) \
  HCC_OTG_DIEPCTL_N( base, N ) &= ~( 0x3 << 18 ); \
  HCC_OTG_DIEPCTL_N( base, N ) |= ( ( val & 0x3 ) << 18 );
#define HCC_GET_DIEPCTL_N_EPTYP( base, N ) ( ( HCC_OTG_DIEPCTL_N( base, N ) & ( 0x3 << 18 ) ) >> 18 )

#define HCC_DIEPCTL_N_STALL ( 1u << 21 )

#define HCC_SET_DIEPCTL_N_TXFNUM( base, N, val ) \
  HCC_OTG_DIEPCTL_N( base, N ) &= ~( 0xf << 22 ); \
  HCC_OTG_DIEPCTL_N( base, N ) |= ( ( val & 0xf ) << 22 );
#define HCC_GET_DIEPCTL_N_TXFNUM( base, N ) ( ( HCC_OTG_DIEPCTL_N( base, N ) & ( 0xf << 22 ) ) >> 22 )

#define HCC_DIEPCTL_N_CNAK           ( 1u << 26 )
#define HCC_DIEPCTL_N_SNAK           ( 1u << 27 )

#define HCC_DIEPCTL_N_SD0PID_SEVNFRM ( 1u << 28 )
#define HCC_DIEPCTL_N_SODDFRM        ( 1u << 29 )

#define HCC_DIEPCTL_N_EPDIS          ( 1u << 30 )
#define HCC_DIEPCTL_N_EPENA          ( 1u << 31 )


#define HCC_OTG_DIEPINT_N( base, N ) *(volatile uint32_t *)( base + 0x0908 + ( N * 0x20 ) )
#define HCC_DIEPINT_NXFRC            ( 1u << 0 )
#define HCC_DIEPINT_NEPDISD          ( 1u << 1 )
#define HCC_DIEPINT_NTOC             ( 1u << 3 )
#define HCC_DIEPINT_NITTXFE          ( 1u << 4 )
#define HCC_DIEPINT_NINEPNE          ( 1u << 6 )
#define HCC_DIEPINT_NTXFE            ( 1u << 7 )

#define HCC_OTG_DIEPTSIZ0( base )              *(volatile uint32_t *)( base + 0x0910 )
#define HCC_SET_DIEPTSIZ0_XFRSIZ( base, val ) \
  HCC_OTG_DIEPTSIZ0( base ) &= ~0x7f; \
  HCC_OTG_DIEPTSIZ0( base ) |= ( val & 0x7f );
#define HCC_GET_DIEPTSIZ0_XFRSIZ( base )       ( HCC_OTG_DIEPTSIZ0( base ) & 0x7f )

#define HCC_SET_DIEPTSIZ0_PKTCNT( base, val ) \
  HCC_OTG_DIEPTSIZ0( base ) &= ~( 0x3 << 19 ); \
  HCC_OTG_DIEPTSIZ0( base ) |= ( ( (uint32_t)val & 0x3u ) << 19 );
#define HCC_GET_DIEPTSIZ0_PKTCNT( base )       ( ( HCC_OTG_DIEPTSIZ0( base ) & ( 0x3 << 19 ) ) >> 19 )

#define HCC_OTG_DIEPTSIZ_N( base, N )          *(volatile uint32_t *)( base + 0x0910 + ( N * 0x20 ) )
#define HCC_SET_DIEPTSIZ_N_XFRSIZ( base, N, val ) \
  HCC_OTG_DIEPTSIZ_N( base, N ) &= ~0x3ffff; \
  HCC_OTG_DIEPTSIZ_N( base, N ) |= ( val & 0x3ffff );
#define HCC_GET_DIEPTSIZ_N_XFRSIZ( base, N )   ( HCC_OTG_DIEPTSIZ_N( base, N ) & 0x3ffff )

#define HCC_SET_DIEPTSIZ_N_PKTCNT( base, N, val ) \
  HCC_OTG_DIEPTSIZ_N( base, N ) &= ~( 0x3ff << 19 ); \
  HCC_OTG_DIEPTSIZ_N( base, N ) |= ( ( val & 0x3ff ) << 19 );
#define HCC_GET_DIEPTSIZ_N_PKTCNT( base, n )   ( ( HCC_OTG_DIEPTSIZ_N( base, N ) & ( 0x3ff << 19 ) ) >> 19 )

#define HCC_SET_DIEPTSIZ_N_MCNT( base, N, val ) \
  HCC_OTG_DIEPTSIZ_N( base, N ) &= ~( 0x3 << 29 ); \
  HCC_OTG_DIEPTSIZ_N( base, N ) |= ( ( val & 0x3 ) << 29 );
#define HCC_GET_DIEPTSIZ_N_MCNT( base, n )     ( ( HCC_OTG_DIEPTSIZ_N( base, N ) & ( 0x3 << 19 ) ) >> 29 )

#define HCC_OTG_DTXFSTS_N( base, N )           *(volatile uint32_t *)( base + 0x0918 + ( N * 0x20 ) )
#define HCC_GET_DTXFSTS_N_INEPTFSAV( base, N ) ( HCC_OTG_DTXFSTS_N( base, N ) & 0xffff )

#define HCC_OTG_DOEPCTL0( base )               *(volatile uint32_t *)( base + 0x0B00 )
#define HCC_SET_DOEPCTL0_MPSIZ( base, val ) \
  HCC_OTG_DOEPCTL0( base ) &= ~0x3; \
  HCC_OTG_DOEPCTL0( base ) |= ( val & 0x3 );
#define HCC_GET_DOEPCTL0_MPSIZ( base )         ( HCC_OTG_DOEPCTL0( base ) & 0x3 )

#define HCC_DOEPCTL0_USBAEP ( 1u << 15 )
#define HCC_DOEPCTL0_NAKSTS ( 1u << 17 )

#define HCC_SET_DOEPCTL0_EPTYP( base, val ) \
  HCC_OTG_DOEPCTL0( base ) &= ~( 0x3 << 18 ); \
  HCC_OTG_DOEPCTL0( base ) |= ( ( val & 0x3 ) << 18 );
#define HCC_GET_DOEPCTL0_EPTYP( base ) ( ( HCC_OTG_DOEPCTL0( base ) & ( 0x3 << 18 ) ) >> 18 )

#define HCC_DOEPCTL0_SNPM  ( 1u << 20 )
#define HCC_DOEPCTL0_STALL ( 1u << 21 )
#define HCC_DOEPCTL0_CNAK  ( 1u << 26 )
#define HCC_DOEPCTL0_SNAK  ( 1u << 27 )
#define HCC_DOEPCTL0_EPDIS ( 1u << 30 )
#define HCC_DOEPCTL0_EPENA ( 1u << 31 )

#define HCC_OTG_DOEPCTL_N( base, N )       *(volatile uint32_t *)( base + 0x0B00 + ( N * 0x20 ) )

#define HCC_SET_DOEPCTL_N_MPSIZ( base, N, val ) \
  HCC_OTG_DOEPCTL_N( base, N ) &= ~0x7ff; \
  HCC_OTG_DOEPCTL_N( base, N ) |= ( val & 0x7ff );
#define HCC_GET_DOEPCTL_N_MPSIZ( base, N ) ( HCC_OTG_DOEPCTL_N( base, N ) & 0x7ff )

#define HCC_DOEPCTL_N_USBAEP     ( 1u << 15 )
#define HCC_DOEPCTL_N_EONUM_DPID ( 1u << 16 )
#define HCC_DOEPCTL_N_NAKSTS     ( 1u << 17 )

#define HCC_SET_DOEPCTL_N_EPTYP( base, N, val ) \
  HCC_OTG_DOEPCTL_N( base, N ) &= ~( 0x3 << 18 ); \
  HCC_OTG_DOEPCTL_N( base, N ) |= ( ( val & 0x3 ) << 18 );
#define HCC_GET_DOEPCTL_N_EPTYP( base, N ) ( ( HCC_OTG_DOEPCTL_N( base, N ) & ( 0x3 << 18 ) ) >> 18 )

#define HCC_DOEPCTL_N_SNPM           ( 1u << 20 )
#define HCC_DOEPCTL_N_STALL          ( 1u << 21 )
#define HCC_DOEPCTL_N_CNAK           ( 1u << 26 )
#define HCC_DOEPCTL_N_SNAK           ( 1u << 27 )
#define HCC_DOEPCTL_N_SD0PID_SEVNFRM ( 1u << 28 )
#define HCC_DOEPCTL_N_SD0PID_SODDFRM ( 1u << 29 )
#define HCC_DOEPCTL_N_EPDIS          ( 1u << 30 )
#define HCC_DOEPCTL_N_EPENA          ( 1u << 31 )


#define HCC_OTG_DOEPINT_N( base, N ) *(volatile uint32_t *)( base + 0x0B08 + ( N * 0x20 ) )
#define HCC_DOEPINT_N_XFRC           ( 1u << 0 )
#define HCC_DOEPINT_N_EPDISD         ( 1u << 1 )
#define HCC_DOEPINT_N_STUP           ( 1u << 3 )
#define HCC_DOEPINT_N_OTEPDIS        ( 1u << 4 )
#define HCC_DOEPINT_N_B2BSTUP        ( 1u << 6 )

#define HCC_OTG_DOEPTSIZ0( base )        *(volatile uint32_t *)( base + 0x0B10 )
#define HCC_SET_DOEPTSIZ0_XFRSIZ( base, val ) \
  HCC_OTG_DOEPTSIZ0( base ) &= ~0x7f; \
  HCC_OTG_DOEPTSIZ0( base ) |= ( val & 0x7f );
#define HCC_GET_DOEPTSIZ0_XFRSIZ( base ) ( HCC_OTG_DOEPTSIZ0( base ) & 0x7f )

#define HCC_DOEPTSIZ0_PKTCNT ( 1u << 19 )

#define HCC_SET_DOEPTSIZ0_STUPCNT( base, val ) \
  HCC_OTG_DOEPTSIZ0( base ) &= ~( 0x3 << 29 ); \
  HCC_OTG_DOEPTSIZ0( base ) |= ( ( val & 0x3 ) << 29 );
#define HCC_GET_DOEPTSIZ0_STUPCNT( base )            ( ( HCC_OTG_DOEPTSIZ0( base ) & ( 0x3 << 29 ) ) >> 29 )

#define HCC_OTG_DOEPTSIZ_N( base, N )                *(volatile uint32_t *)( base + 0x0b10 + ( N * 0x20 ) )
#define HCC_SET_DOEPTSIZ_N_XFRSIZ( base, N, val ) \
  HCC_OTG_DOEPTSIZ_N( base, N ) &= ~0x7ffff; \
  HCC_OTG_DOEPTSIZ_N( base, N ) |= ( val & 0x7ffff );
#define HCC_GET_DOEPTSIZ_N_XFRSIZ( base, N )         ( HCC_OTG_DOEPTSIZ_N( base, N ) & 0x7ffff )

#define HCC_SET_DOEPTSIZ_N_PKTCNT( base, N, val ) \
  HCC_OTG_DOEPTSIZ_N( base, N ) &= ~( 0x3ff << 19 ); \
  HCC_OTG_DOEPTSIZ_N( base, N ) |= ( ( val & 0x3ff ) << 19 );
#define HCC_GET_DOEPTSIZ_N_PKTCNT( base, N )         ( ( HCC_OTG_DOEPTSIZ_N( base, N ) & ( 0x3ff << 19 ) ) >> 19 )

#define HCC_SET_DOEPTSIZ_N_RXDPID_STUPCNT( base, N, val ) \
  HCC_OTG_DOEPTSIZ_N( base, N ) &= ~( 0x3 << 29 ); \
  HCC_OTG_DOEPTSIZ_N( base, N ) |= ( ( val & 0x3 ) << 29 );
#define HCC_GET_DOEPTSIZ_N_RXDPID_STUPCNT( base, N ) ( ( HCC_OTG_DOEPTSIZ_N( base, N ) & ( 0x3 << 29 ) ) >> 29 )


#define HCC_OTG_PCGCCTL( base )                      *(volatile uint32_t *)( base + 0x0E00 )
#define HCC_PCGCCTL_STPPCLK     ( 1u << 0 )
#define HCC_PCGCCTL_GATEHCLK    ( 1u << 1 )
#define HCC_PCGCCTL_PHYSUSP     ( 1u << 4 )

/*--- Received packet status codes ---*/
/* 0001: Global OUT NAK (triggers an interrupt) */
#define HCC_PKTSTS_OUTNAK       (uint32_t)0x1

/* 0010: OUT data packet received */
#define HCC_PKTSTS_OUTDATA      (uint32_t)0x2

/* 0011: OUT transfer completed (triggers an interrupt) */
#define HCC_PKTSTS_OUTTFERCOMPL (uint32_t)0x3

/* 0100: SETUP transaction completed (triggers an interrupt) */
#define HCC_PKTSTS_SETUPCOMPL   (uint32_t)0x4

/* 0110: SETUP data packet received */
#define HCC_PKTSTS_SETUPREC     (uint32_t)0x6

/******************************* USB OTG FS for HOST ******************************/

/***** OTG *****/
#define HCC_OTG_OTGCTL_HOST( base )  *(volatile uint32_t *)( base + 0x000 )

#define HCC_OTG_GOTGINT_HOST( base ) *(volatile uint32_t *)( base + 0x004 )

#define HCC_OTG_GAHBCFG_HOST( base ) *(volatile uint32_t *)( base + 0x008 )
#define HCC_GINT_m             1u
#define HCC_GINT_s             0

#define HCC_TXFELVL_m          1u
#define HCC_TXFELVL_s          7

#define HCC_PTXFELVL_m         1u
#define HCC_PTXFELVL_s         8

#define HCC_OTG_GUSBCFG_HOST( base ) *(volatile uint32_t *)( base + 0x00c )
#define HCC_FHMOD_m            1u
#define HCC_FHMOD_s            29

#define HCC_ULPIEVBUSD_m       1u
#define HCC_ULPIEVBUSD_s       20

#define HCC_TOCAL_m            3u
#define HCC_TOCAL_s            0

#define HCC_OTG_GRSTCTL_HOST( base ) *(volatile uint32_t *)( base + 0x010 )
#define HCC_CRST_m             1u
#define HCC_CRST_s             0

#define HCC_FCRST_m            1u
#define HCC_FCRST_s            2

#define HCC_RXFFLSH_m          1u
#define HCC_RXFFLSH_s          4

#define HCC_TXFFLSH_m          1u
#define HCC_TXFFLSH_s          5

#define HCC_TXFNUM_m           0x1f
#define HCC_TXFNUM_s           6

#define HCC_ULPIEVBUSD_m       1u
#define HCC_ULPIEVBUSD_s       20

#define HCC_AHBIDL_m           1u
#define HCC_AHBIDL_s           31

#define HCC_OTG_GINTSTS_HOST( base ) *(volatile uint32_t *)( base + 0x014 )
#define HCC_OTG_GINTMSK_HOST( base ) *(volatile uint32_t *)( base + 0x018 )
#define HCC_WKUPINT_m          1u
#define HCC_WKUPINT_s          31

#define HCC_HCINT_m            1u
#define HCC_HCINT_s            25

#define HCC_HPRTINT_m          1u
#define HCC_HPRTINT_s          24

#define HCC_RXFLVL_m           1u
#define HCC_RXFLVL_s           4

#define HCC_SOF_m              1u
#define HCC_SOF_s              3

#define HCC_OTG_GRXSTSR_HOST( base ) *(volatile uint32_t *)( base + 0x01c )
#define HCC_OTG_GRXSTSP_HOST( base ) *(volatile uint32_t *)( base + 0x020 )
#define HCC_PKTSTS_m           0xf
#define HCC_PKTSTS_s           17
#define HCC_PKTSTS_IN_RECEIVED 2

#define HCC_RDPID_m            0x3
#define HCC_RDPID_s            15

#define HCC_BCNT_m             0x7ff
#define HCC_BCNT_s             4

#define HCC_CHNUM_m            0xf
#define HCC_CHNUM_s            0

#define HCC_OTG_GRXFSIZ_HOST( base )   *(volatile uint32_t *)( base + 0x024 )
#define HCC_RXFD_m             0xffff
#define HCC_RXFD_s             0

#define HCC_OTG_GNPTXFSIZ_HOST( base ) *(volatile uint32_t *)( base + 0x028 )
#define HCC_NPTXFSA_m          0xffff
#define HCC_NPTXFSA_s          0

#define HCC_NPTXFD_m           0xffff
#define HCC_NPTXFD_s           16

#define HCC_OTG_GNPTXSTS_HOST( base ) *(volatile uint32_t *)( base + 0x02c )
#define HCC_NPTQXSAV_m         0xff
#define HCC_NPTQXSAV_s         16

#define HCC_NPTXFSAV_m         0xff
#define HCC_NPTXFSAV_s         0

#define HCC_OTG_GCCFG_HOST( base )    *(volatile uint32_t *)( base + 0x038 )
#define HCC_PWRDWN_m           1u
#define HCC_PWRDWN_s           16

#define HCC_OTG_CID_HOST( base )      *(volatile uint32_t *)( base + 0x03c )

#define HCC_OTG_HPTXFSIZ_HOST( base ) *(volatile uint32_t *)( base + 0x100 )
#define HCC_PTXSA_m   0xffff
#define HCC_PTXSA_s   0
#define HCC_PTXFSIZ_m 0xffff
#define HCC_PTXFSIZ_s 16


/***** HOST *****/
#define HCC_OTG_HCFG( base ) *(volatile uint32_t *)( base + 0x400 )
#define HCC_FSLSS_m    1
#define HCC_FSLSS_s    2

#define HCC_FSLSPCS_m  0x3
#define HCC_FSLSPCS_s  0

#define HCC_OTG_HFIR( base )  *(volatile uint32_t *)( base + 0x404 )
#define HCC_FRIVL_m    0xffff
#define HCC_FRIVL_s    0

#define HCC_OTG_HFNUM( base ) *(volatile uint32_t *)( base + 0x408 )
#define HCC_FRNUM_m    0x3fff
#define HCC_FRNUM_s    0

#define HCC_FTREM_m    0xffff
#define HCC_FTREM_s    16

#define HCC_OTG_HPTXSTS( base ) *(volatile uint32_t *)( base + 0x410 )
#define HCC_PTXQTOP_m  0xff
#define HCC_PTXQTOP_s  24

#define HCC_PTXQSAV_m  0xff
#define HCC_PTXQSAV_s  16

#define HCC_PTXFSAVL_m 0xffff
#define HCC_PTXFSAVL_s 0

#define HCC_OTG_HAINT( base )    *(volatile uint32_t *)( base + 0x414 )
#define HCC_OTG_HAINTMSK( base ) *(volatile uint32_t *)( base + 0x418 )

#define HCC_OTG_HPRT( base )     *(volatile uint32_t *)( base + 0x440 )
#define HCC_PSPD_m          0x3
#define HCC_PSPD_s          17
#define HCC_PSPD_HIGH       0
#define HCC_PSPD_FULL       1
#define HCC_PSPD_LOW        2

#define HCC_PTCTL_m         0xf
#define HCC_PTCTL_s         13

#define HCC_PPWR_m          1u
#define HCC_PPWR_s          12

#define HCC_PLSTS_m         0x3
#define HCC_PLSTS_s         10

#define HCC_PRST_m          1u
#define HCC_PRST_s          8

#define HCC_PSUSP_m         1u
#define HCC_PSUSP_s         7

#define HCC_PRES_m          1u
#define HCC_PRES_s          6

#define HCC_POCCHNG_m       1u
#define HCC_POCCHNG_s       5

#define HCC_POCA_m          1u
#define HCC_POCA_s          4

#define HCC_PENCHNG_m       1u
#define HCC_PENCHNG_s       3

#define HCC_PENA_m          1u
#define HCC_PENA_s          2

#define HCC_PCDET_m         1u
#define HCC_PCDET_s         1

#define HCC_PCSTS_m         1u
#define HCC_PCSTS_s         0

#define HCC_OTG_HCCHAR( base, x ) *(volatile uint32_t *)( base + 0x500 + ( x << 5 ) )
#define HCC_CHENA_m         1u
#define HCC_CHENA_s         31

#define HCC_CHDIS_m         1u
#define HCC_CHDIS_s         30

#define HCC_ODDFRM_m        1u
#define HCC_ODDFRM_s        29

#define HCC_DAD_m           0x7f
#define HCC_DAD_s           22

#define HCC_MC_m            0x3
#define HCC_MC_s            20

#define HCC_EPTYP_m         0x3
#define HCC_EPTYP_s         18
#define HCC_EPTYP_CONTROL   0
#define HCC_EPTYP_ISO       1
#define HCC_EPTYP_BULK      2
#define HCC_EPTYP_INTERRUPT 3

#define HCC_LSDEV_m         1u
#define HCC_LSDEV_s         17

#define HCC_EPDIR_m         1u
#define HCC_EPDIR_s         15

#define HCC_EPNUM_m         0xf
#define HCC_EPNUM_s         11

#define HCC_MPSIZ_m         0x7ff
#define HCC_MPSIZ_s         0

#define HCC_OTG_HCSPLT( base, x ) *(volatile uint32_t *)( base + 0x504 + ( x << 5 ) )
#define HCC_SPLITEN_m       1u
#define HCC_SPLITEN_s       31

#define HCC_COMPLSPLT_m     1u
#define HCC_COMPLSPLT_s     16

#define HCC_XACTPOS_m       0x3
#define HCC_XACTPOS_s       14

#define HCC_HUBADDR_m       0x7f
#define HCC_HUBADDR_s       7

#define HCC_PRTADDR_m       0x7f
#define HCC_PRTADDR_s       0

#define HCC_OTG_HCINT( base, x )    *(volatile uint32_t *)( base + 0x508 + ( x << 5 ) )
#define HCC_OTG_HCINTMSK( base, x ) *(volatile uint32_t *)( base + 0x50c + ( x << 5 ) )
#define HCC_DTERR_m         1u
#define HCC_DTERR_s         10

#define HCC_FRMOR_m         1u
#define HCC_FRMOR_s         9

#define HCC_BBERR_m         1u
#define HCC_BBERR_s         8

#define HCC_TXERR_m         1u
#define HCC_TXERR_s         7

#define HCC_NYET_m          1u
#define HCC_NYET_s          6

#define HCC_ACK_m           1u
#define HCC_ACK_s           5

#define HCC_NAK_m           1u
#define HCC_NAK_s           4

#define HCC_STALL_m         1u
#define HCC_STALL_s         3

#define HCC_CHH_m           1u
#define HCC_CHH_s           1

#define HCC_XFRC_m          1u
#define HCC_XFRC_s          0


#define HCC_OTG_HCTSIZ( base, x ) *(volatile uint32_t *)( base + 0x510 + ( x << 5 ) )
#define HCC_DPID_m          0x3
#define HCC_DPID_s          29
#define HCC_DPID_DATA0      0
#define HCC_DPID_DATA2      1
#define HCC_DPID_DATA1      2
#define HCC_DPID_SETUP      3

#define HCC_PKTCNT_m        0x3ff
#define HCC_PKTCNT_s        19

#define HCC_XFRSIZ_m        0x7ffff
#define HCC_XFRSIZ_s        0

#define HCC_OTG_PCGCCTL_HOST( base ) *(volatile uint32_t *)( base + 0xE00 )

/***** BUFFER ACCESS *****/
#define HCC_OTG_DFIFO( base, x )     (volatile uint32_t *)( base + 0x1000 + ( x << 12 ) )

/***************** FLASH INTERFACE *************************/
#define HCC_FLASH_BASE      0x40023C00
  
#define HCC_FLASH_ACR       *(volatile uint32_t *)( HCC_FLASH_BASE + 0x00 )
#define HCC_FLASH_KEYR      *(volatile uint32_t *)( HCC_FLASH_BASE + 0x04 )
#define HCC_FLASH_OPTKEYR   *(volatile uint32_t *)( HCC_FLASH_BASE + 0x08 )

#define HCC_FLASH_SR        *(volatile uint32_t *)( HCC_FLASH_BASE + 0x0C )
 #define HCC_FLASH_SR_ERROR_MASK   (uint32_t)0x000000F3
 #define HCC_FLASH_SR_BSY          ( 1u << 16 )

#define HCC_FLASH_CR        *(volatile uint32_t *)( HCC_FLASH_BASE + 0x10 )
 #define HCC_FLASH_CR_PG           ( 1u << 0 )
 #define HCC_FLASH_CR_SER          ( 1u << 1 )
 #define HCC_FLASH_CR_SNB_MASK     ( 0xF << 3 )
 #define HCC_FLASH_CR_PSIZE_MASK   ( 3u << 8 )
 #define HCC_FLASH_CR_PSIZE_8      ( 0u << 8 )
 #define HCC_FLASH_CR_PSIZE_16     ( 1u << 8 )
 #define HCC_FLASH_CR_PSIZE_32     ( 2u << 8 )
 #define HCC_FLASH_CR_PSIZE_64     ( 3u << 8 )
 #define HCC_FLASH_CR_STRT         ( 1u << 16 )
 #define HCC_FLASH_CR_LOCK         (uint32_t)( 1u << 31 )
  
#define HCC_FLASH_OPTCR     *(volatile uint32_t *)( HCC_FLASH_BASE + 0x14 )
  



#endif /* _HCC_STM32F20X_REGS_H_ */
