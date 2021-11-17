/***************************************************************************
 *
 *            Copyright (c) 2010-2016 by HCC Embedded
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
#ifndef _SCSI_COM_H_
#define _SCSI_COM_H_

#include <stdint.h>
#include <stddef.h>
#include "../../../config/config_scsi.h"
#include "../../../api/api_scsi.h"

#include "../../../version/ver_usbh_mst.h"
#if VER_USBH_MST_MAJOR != 3 || VER_USBH_MST_MINOR != 7
 #error Incompatible USBH_MST version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Error codes returned by the lower layer communication driver. */
#define ERR_IO_NONE      0
#define ERR_IO_CHECK     1
#define ERR_IO_REMOVED   2
#define ERR_IO_NOT_SUPP  3

/* Transfer directions. */
#define DIR_NONE         0
#define DIR_IN           1
#define DIR_OUT          2

/* Invalid SCSI hdl */
#define SCSI_HDL_INVALID NULL

typedef void  * t_scsi_hdl;
typedef int ( * t_scsi_com_transfer )( t_scsi_com_unit_id ifc_uid
                                      , uint8_t lun_id
                                      , uint8_t dir
                                      , uint8_t * cmd
                                      , uint8_t cmd_length
                                      , uint8_t * buf
                                      , uint32_t buf_length );
typedef uint8_t ( * t_scsi_com_state )( t_scsi_com_unit_id ifc_uid );

typedef struct
{
  char               * name;
  t_scsi_com_transfer  transfer;
  t_scsi_com_state     state;
} t_scsi_com;

t_scsi_hdl scsi_open_device ( uint8_t nlun, const t_scsi_com * ifc, t_scsi_com_unit_id ifc_uid );
int scsi_close_device ( t_scsi_hdl hdl );

#ifdef __cplusplus
}
#endif

#endif /* ifndef _SCSI_COM_H_ */


