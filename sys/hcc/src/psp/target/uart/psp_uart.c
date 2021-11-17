/****************************************************************************
 *
 *            Copyright (c) 2014 by HCC Embedded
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
 * Vaci ut 76.
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/


/************************************************************************
 *
 * Module Description:
 * This module implements UART.
 *
 ************************************************************************/


/************************************************************************
*  Include section
*************************************************************************/
#include "../../include/psp_types.h"
#include "../../include/psp_uart.h"
#include "stm32f2xx_conf.h"


/************************************************************************
*  Defines section
*************************************************************************/

#define PORT_USART1 1
#define PORT_USART2 2
#define PORT_USART3 3
#define PORT_USART6 6
#define USART_PORT  PORT_USART3


/************************************************************************
* TYPEDEFS
*************************************************************************/


/************************************************************************
* Function Prototype Section
*************************************************************************/


/************************************************************************
* LOCAL VARIABLES
*************************************************************************/


/************************************************************************
* Function Declaration Section
*************************************************************************/


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_rx ( const uint8_t uid
*                               , uint8_t * const p_buf
*                               , const uint32_t buf_len
*                               , uint32_t * const p_read_len )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid     : unit ID
*   p_buf   : pointer to the buffer to read to
*   buf_len : buffer length
*
* Output :
*   p_read_len : where to write the no. read bytes
*
* Description :
*   Receive data over the UART.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_rx ( const uint8_t uid
                            , uint8_t * const p_buf
                            , const uint32_t buf_len
                            , uint32_t * const p_read_len )
{
  t_psp_uart_ret  ret_val;
  USART_TypeDef * usart = USART1;
  uint32_t        i;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( p_buf );
  HCC_UNUSED_ARG( buf_len );
  HCC_UNUSED_ARG( p_read_len );

#if USART_PORT == PORT_USART1
  usart = USART1;
#elif USART_PORT == PORT_USART2
  usart = USART2;
#elif USART_PORT == PORT_USART3
  usart = USART3;
#else /* USART_PORT == PORT_USART6 */
  usart = USART6;
#endif

  ret_val = PSP_UART_ERROR;

  for ( i = 0 ; i < buf_len ; i++ )
  {
    if ( USART_GetFlagStatus( usart, USART_FLAG_RXNE ) )
    {
      p_buf[i] = (uint16_t)USART_ReceiveData( usart );
      ret_val = PSP_UART_SUCCESS;
    }
  }

  if ( ret_val == PSP_UART_SUCCESS )
  {
    *p_read_len = i;
  }

  return ret_val;
} /* psp_uart_rx */


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_tx ( const uint8_t uid
   *                            , uint8_t * const p_buf
*                               , const uint32_t buf_len )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid     : unit ID
*   p_buf   : pointer to the buffer to write from
*   buf_len : buffer length
*
* Output :
*
* Description :
*   Send data over the UART.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_tx ( const uint8_t uid
                            , const uint8_t * const p_buf
                            , const uint32_t buf_len )
{
  t_psp_uart_ret  ret_val;
  uint32_t        i;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( p_buf );
  HCC_UNUSED_ARG( buf_len );

  ret_val = PSP_UART_SUCCESS;

  for ( i = 0 ; i < buf_len ; i++ )
  {
    ret_val = psp_uart_tx_ch( uid, p_buf[i] );
  }

  return ret_val;
} /* psp_uart_tx */


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_tx_ch ( const uint8_t uid
*                                  , const uint8_t ch )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid : unit ID
*   ch  : character to write
*
* Output :
*   none
*
* Description :
*   Write one character over the UART.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_tx_ch ( const uint8_t uid
                               , const uint8_t ch )
{
  t_psp_uart_ret  ret_val;
  USART_TypeDef * usart;

  HCC_UNUSED_ARG( uid );

#if USART_PORT == PORT_USART1
  usart = USART1;
#elif USART_PORT == PORT_USART2
  usart = USART2;
#elif USART_PORT == PORT_USART3
  usart = USART3;
#else /* USART_PORT == PORT_USART6 */
  usart = USART6;
#endif

  /* Write a character to the USART */
  USART_SendData( usart, ch );

  /* Loop until the end of transmission */
  while ( USART_GetFlagStatus( usart, USART_FLAG_TXE ) == RESET )
  {
  }

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
} /* psp_uart_tx_ch */


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_isr_disable ( const uint8_t uid
*                                        , const uint8_t flags )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid   : unit ID
*   flags : defines the interrupt to disable (PSP_UART_FLAG_RX or
*           PSP_UART_FLAG_TX)
*
* Output :
*   none
*
* Description :
*   Disable RX and/or TX interrupts on a UART channel.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_isr_disable ( const uint8_t uid
                                     , const uint8_t flags )
{
  t_psp_uart_ret  ret_val;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( flags );

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
}


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_isr_enable ( const uint8_t uid
*                                       , const uint8_t flags )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid   : unit ID
*   flags : defines the interrupt to enable (PSP_UART_FLAG_RX or
*           PSP_UART_FLAG_TX)
*
* Output :
*   none
*
* Description :
*   Enable RX and/or TX interrupts on a UART channel.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_isr_enable ( const uint8_t uid
                                    , const uint8_t flags )
{
  t_psp_uart_ret  ret_val;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( flags );

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
}


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_init ( const uint8_t uid
*                                 , const t_psp_uart_dsc * const p_dsc )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid   : unit ID
*   p_dsc : pointer to the UART descriptor
*
* Output :
*   none
*
* Description :
*   Initialize UART port.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_init ( const uint8_t uid
                              , const t_psp_uart_dsc * const p_dsc )
{
  t_psp_uart_ret     ret_val;
  USART_InitTypeDef  USART_InitStructure;
  GPIO_InitTypeDef   GPIO_InitStructure;
  uint32_t           baudrate;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( p_dsc );

  ret_val = PSP_UART_SUCCESS;
  baudrate = p_dsc->baudrate;

#if USART_PORT == PORT_USART1

  /* Enable GPIO clock */
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOA, ENABLE );

  /* Enable USART1 clock */
  RCC_APB2PeriphClockCmd( RCC_APB2Periph_USART1, ENABLE );

  /* Connect PA9 to USART1_Tx*/
  GPIO_PinAFConfig( GPIOA, GPIO_PinSource9, GPIO_AF_USART1 );

  /* Connect PA10 to USART1_Rx*/
  GPIO_PinAFConfig( GPIOA, GPIO_PinSource10, GPIO_AF_USART1 );


  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

  /* Configure USART1 Tx*/
  GPIO_Init( GPIOA, &GPIO_InitStructure );        /* PA9 */
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;

  /* Configure USART1 Rx */
  GPIO_Init( GPIOA, &GPIO_InitStructure );       /* PA10 */


  /* configured as follow:
        - BaudRate = 115200 baud
        - Word Length = 8 Bits
        - One Stop Bit
        - No parity
        - Receive and transmit enabled
  */
  USART_InitStructure.USART_BaudRate = baudrate;
  USART_InitStructure.USART_WordLength = USART_WordLength_8b;
  USART_InitStructure.USART_StopBits = USART_StopBits_1;
  USART_InitStructure.USART_Parity = USART_Parity_No;
  USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
  USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
  USART_Init( USART1, &USART_InitStructure );

  /* Enable USART1 */
  USART_Cmd( USART1, ENABLE );
#elif USART_PORT == PORT_USART2

  /* Enable GPIO clock */
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOA, ENABLE );

  /* Enable USART2 clock */
  RCC_APB1PeriphClockCmd( RCC_APB1Periph_USART2, ENABLE );

  /* Connect PA2 to USART2_Tx*/
  GPIO_PinAFConfig( GPIOA, GPIO_PinSource2, GPIO_AF_USART2 );

  /* Connect PA3 to USART2_Rx*/
  GPIO_PinAFConfig( GPIOA, GPIO_PinSource3, GPIO_AF_USART2 );


  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

  /* Configure USART2 Tx*/
  GPIO_Init( GPIOA, &GPIO_InitStructure );        /* PA2 */
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;

  /* Configure USART2 Rx */
  GPIO_Init( GPIOA, &GPIO_InitStructure );       /* PA3 */


  /* configured as follow:
        - BaudRate = 115200 baud
        - Word Length = 8 Bits
        - One Stop Bit
        - No parity
        - Receive and transmit enabled
  */
  USART_InitStructure.USART_BaudRate = baudrate;
  USART_InitStructure.USART_WordLength = USART_WordLength_8b;
  USART_InitStructure.USART_StopBits = USART_StopBits_1;
  USART_InitStructure.USART_Parity = USART_Parity_No;
  USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
  USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
  USART_Init( USART2, &USART_InitStructure );

  /* Enable USART2 */
  USART_Cmd( USART2, ENABLE );
#elif USART_PORT == PORT_USART3

  /* Enable GPIO clock */
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOC, ENABLE );

  /* Enable USART3 clock */
  RCC_APB1PeriphClockCmd( RCC_APB1Periph_USART3, ENABLE );

  /* Connect PC10 to USART3_Tx*/
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource10, GPIO_AF_USART3 );

  /* Connect PC11 to USART3_Rx*/
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource11, GPIO_AF_USART3 );


  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

  /* Configure USART3 Tx*/
  GPIO_Init( GPIOC, &GPIO_InitStructure );        /* PC10 */

  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;

  /* Configure USART3 Rx */
  GPIO_Init( GPIOC, &GPIO_InitStructure );       /* PC11 */


  /* configured as follow:
        - BaudRate = 115200 baud
        - Word Length = 8 Bits
        - One Stop Bit
        - No parity
        - Receive and transmit enabled
  */
  USART_InitStructure.USART_BaudRate = baudrate;
  USART_InitStructure.USART_WordLength = USART_WordLength_8b;
  USART_InitStructure.USART_StopBits = USART_StopBits_1;
  USART_InitStructure.USART_Parity = USART_Parity_No;
  USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
  USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
  USART_Init( USART3, &USART_InitStructure );

  /* Enable USART3 */
  USART_Cmd( USART3, ENABLE );
#else /* USART_PORT == PORT_USART6 */
  /* Enable GPIO clock */
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOC, ENABLE );
  RCC_AHB1PeriphClockCmd( RCC_AHB1Periph_GPIOG, ENABLE );

  /* Enable USART6 clock */
  RCC_APB2PeriphClockCmd( RCC_APB2Periph_USART6, ENABLE );

  /* Connect PC6 to USART6_Tx*/
  GPIO_PinAFConfig( GPIOC, GPIO_PinSource6, GPIO_AF_USART6 );

  /* Connect PG9 to USART6_Rx*/
  GPIO_PinAFConfig( GPIOG, GPIO_PinSource9, GPIO_AF_USART6 );


  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
  GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
  GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
  GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
  GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

  /* Configure USART6 Tx*/
  GPIO_Init( GPIOC, &GPIO_InitStructure );        /* PD8 */
  GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;

  /* Configure USART6 Rx */
  GPIO_Init( GPIOG, &GPIO_InitStructure );       /* PD9 */


  /* configured as follow:
        - BaudRate = 115200 baud
        - Word Length = 8 Bits
        - One Stop Bit
        - No parity
        - Receive and transmit enabled
  */
  USART_InitStructure.USART_BaudRate = baudrate;
  USART_InitStructure.USART_WordLength = USART_WordLength_8b;
  USART_InitStructure.USART_StopBits = USART_StopBits_1;
  USART_InitStructure.USART_Parity = USART_Parity_No;
  USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
  USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
  USART_Init( USART6, &USART_InitStructure );

  /* Enable USART6 */
  USART_Cmd( USART6, ENABLE );
#endif /* if USART_PORT == PORT_USART1 */

  return ret_val;
} /* psp_uart_init */


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_start ( const uint8_t uid )
*                                  , const t_psp_uart_cb cb
*                                  , const uint32_t cb_param )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid      : unit ID
*   cb       : callback function
*   cb_param : callback parameter
*
* Output :
*   none
*
* Description :
*   Start UART port.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_start ( const uint8_t uid
                               , const t_psp_uart_cb cb
                               , const uint32_t cb_param )
{
  t_psp_uart_ret  ret_val;

  HCC_UNUSED_ARG( uid );
  HCC_UNUSED_ARG( cb );
  HCC_UNUSED_ARG( cb_param );

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
}


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_stop ( const uint8_t uid )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid : unit ID
*
* Output :
*   none
*
* Description :
*   Stop UART port.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_stop ( const uint8_t uid )
{
  t_psp_uart_ret  ret_val;

  HCC_UNUSED_ARG( uid );

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
}


/*************************************************************************
* Function name :
*   t_psp_uart_ret psp_uart_delete ( const uint8_t uid )
*
* Return :
*   PSP_UART_SUCCESS or PSP_UART_ERROR
*
* Input :
*   uid : unit ID
*
* Output :
*   none
*
* Description :
*   Delete UART port.
*
* Notes :
*   none
**************************************************************************/
t_psp_uart_ret psp_uart_delete ( const uint8_t uid )
{
  t_psp_uart_ret  ret_val;

  HCC_UNUSED_ARG( uid );

  ret_val = PSP_UART_SUCCESS;

  return ret_val;
}






