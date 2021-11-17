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
 * Vaci Ut 76
 * Hungary
 *
 * Tel:  +36 (1) 450 1302
 * Fax:  +36 (1) 450 1303
 * http: www.hcc-embedded.com
 * email: info@hcc-embedded.com
 *
 ***************************************************************************/
#ifndef _PSP_UART_H
#define _PSP_UART_H

#include "psp_types.h"

#include "../../version/ver_psp_uart.h"
#if VER_PSP_UART_MAJOR != 3
 #error Incompatible PSP_UART version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PSP_UART_SUCCESS      0
#define PSP_UART_ERROR        1

#define PSP_UART_FLAG_RX      1u
#define PSP_UART_FLAG_TX      2u
#define PSP_UART_FLAG_RXERR   4u
#define PSP_UART_FLAG_TXERR   8u

#define PSP_UART_BITS_5       0u
#define PSP_UART_BITS_6       1u
#define PSP_UART_BITS_7       2u
#define PSP_UART_BITS_8       3u

#define PSP_UART_PARITY_NONE  0u
#define PSP_UART_PARITY_ODD   1u
#define PSP_UART_PARITY_EVEN  2u
#define PSP_UART_PARITY_MARK  3u
#define PSP_UART_PARITY_SPACE 4u

#define PSP_UART_STOP_1       0u
#define PSP_UART_STOP_1_5     1u
#define PSP_UART_STOP_2       2u


typedef int      t_psp_uart_ret;

/*
** Callback function prototype registered at psp_uart_start()
** and called by the USRT driver when any of PSP_UART_FLAG_...
** event occurs.
** Parameters:
**   param  - parameter provided at psp_uart_start()
**   uid    - unit ID
**   flags  - PSP_UART_FLAG_...
**   b_isr  - 1:if called from ISR, 0:if not
*/
typedef void ( * t_psp_uart_cb )( const uint32_t param
                                 , const uint8_t uid
                                 , const uint8_t flags
                                 , const uint8_t b_isr );

typedef struct
{
  uint32_t  baudrate;       /* required baudrate */
  uint8_t   bits;           /* bits: PSP_UART_BITS_... */
  uint8_t   parity;         /* parity: PSP_UART_PARITY_... */
  uint8_t   stop;           /* stop bits: PSP_UART_STOP_... */
}
t_psp_uart_dsc;

t_psp_uart_ret psp_uart_rx ( const uint8_t uid
                            , uint8_t * const p_buf
                            , const uint32_t buf_len
                            , uint32_t * const p_read_len );

t_psp_uart_ret psp_uart_tx ( const uint8_t uid
                            , const uint8_t * const p_buf
                            , const uint32_t buf_len );

t_psp_uart_ret psp_uart_tx_ch ( const uint8_t uid
                               , const uint8_t ch );

t_psp_uart_ret psp_uart_isr_disable ( const uint8_t uid
                                     , const uint8_t flags );

t_psp_uart_ret psp_uart_isr_enable ( const uint8_t uid
                                    , const uint8_t flags );

t_psp_uart_ret psp_uart_init ( const uint8_t uid
                              , const t_psp_uart_dsc * const p_dsc );

t_psp_uart_ret psp_uart_start ( const uint8_t uid
                               , const t_psp_uart_cb cb
                               , const uint32_t cb_param );

t_psp_uart_ret psp_uart_stop ( const uint8_t uid );

t_psp_uart_ret psp_uart_delete ( const uint8_t uid );


#ifdef __cplusplus
}
#endif

#endif /* ifndef _PSP_UART_H */

