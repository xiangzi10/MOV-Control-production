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
#ifndef _USBH_HDL_H
#define _USBH_HDL_H

#include "../../../psp/include/psp_types.h"
#include "../../../api/api_usb_host.h"

#include "../../../version/ver_usb_host.h"
#if VER_USB_HOST_MAJOR != 3 || VER_USB_HOST_MINOR != 9
 #error Incompatible USB_HOST version number!
#endif

#ifdef __cplusplus
extern "C" {
#endif


#define PORT_IDX_BITS        8
#define IFC_IDX_BITS         8
#define MOUNT_COUNT_BITS     8
#define DRV_EPH_BITS         16                 /* Don't change this! */

#define PORT_IDX_MASK        ( ( 1ul << PORT_IDX_BITS ) - 1 )
#define IFC_IDX_MASK         ( ( 1ul << IFC_IDX_BITS ) - 1 )
#define MOUNT_COUNT_MASK     ( ( 1ul << MOUNT_COUNT_BITS ) - 1 )
#define DRV_EPH_MASK         ( ( 1ul << DRV_EPH_BITS ) - 1 )

typedef void * t_usbh_hub_hdl;      /* HUB handle */
#define USBH_HUB_HDL_INVALID NULL   /* invalid dev. hdl value */


/* port handle defined in api_usb_host.h - user API may use it for general USB function needing it
   as a parameter (usbh_suspend, usbh_resume, etc.) */


typedef uint32_t  t_usbh_ifc_hdl;   /* interface handle - port index, interface index and mount count */
#define USBH_IFC_HDL_INVALID   0    /* invalid IFC hdl value (mount count must be >0) */
#define IFCH_PORT_IDX_SHIFT    0
#define IFCH_PORT_IDX_SET( x )         ( ( x ) << IFCH_PORT_IDX_SHIFT )
#define IFCH_PORT_IDX_GET( x )         ( ( ( x ) >> IFCH_PORT_IDX_SHIFT ) & PORT_IDX_MASK )

#define IFCH_IFC_IDX_SHIFT     ( PORT_IDX_BITS )
#define IFCH_IFC_IDX_SET( x )          ( ( x ) << IFCH_IFC_IDX_SHIFT )
#define IFCH_IFC_IDX_GET( x )          ( ( ( x ) >> IFCH_IFC_IDX_SHIFT ) & IFC_IDX_MASK )

#define IFCH_MOUNT_COUNT_SHIFT ( PORT_IDX_BITS + IFC_IDX_BITS )
#define IFCH_MOUNT_COUNT_SET( x )      ( ( x ) << IFCH_MOUNT_COUNT_SHIFT )
#define IFCH_MOUNT_COUNT_GET( x )      ( ( ( x ) >> IFCH_MOUNT_COUNT_SHIFT ) & MOUNT_COUNT_MASK )

#define USBH_IFCH_VAL( port, ifc, mc ) (t_usbh_ifc_hdl)( IFCH_PORT_IDX_SET( port ) | IFCH_IFC_IDX_SET( ifc ) | IFCH_MOUNT_COUNT_SET( mc ) )


typedef uint32_t  t_usbh_ep_hdl;    /* endpoint handle - driver EP handle, port index and mount count */
#define USBH_EP_HDL_INVALID   0     /* invalid EP hdl value (mount count moust be >0) */
#define EPH_DRV_DEPH_SHIFT    0
#define EPH_DRV_DEPH_SET( x )          ( (t_usbh_ep_hdl)( x ) << EPH_DRV_DEPH_SHIFT )
#define EPH_DRV_DEPH_GET( x )          (uint16_t)( ( ( x ) >> EPH_DRV_DEPH_SHIFT ) & DRV_EPH_MASK )

#define EPH_PORT_IDX_SHIFT    ( DRV_EPH_BITS )
#define EPH_PORT_IDX_SET( x )          ( (t_usbh_ep_hdl)( x ) << EPH_PORT_IDX_SHIFT )
#define EPH_PORT_IDX_GET( x )          ( ( ( x ) >> EPH_PORT_IDX_SHIFT ) & PORT_IDX_MASK )

#define EPH_MOUNT_COUNT_SHIFT ( DRV_EPH_BITS + PORT_IDX_BITS )
#define EPH_MOUNT_COUNT_SET( x )       ( (t_usbh_ep_hdl)( x ) << EPH_MOUNT_COUNT_SHIFT )
#define EPH_MOUNT_COUNT_GET( x )       ( ( ( x ) >> EPH_MOUNT_COUNT_SHIFT ) & MOUNT_COUNT_MASK )

#define USBH_EPH_VAL( deph, port, mc ) (t_usbh_ep_hdl)( EPH_DRV_DEPH_SET( deph ) | EPH_PORT_IDX_SET( port ) | EPH_MOUNT_COUNT_SET( mc ) )

typedef void * t_usbh_dev_hdl;      /* device handle */
#define USBH_DEV_HDL_INVALID NULL   /* invalid dev. hdl value */


#ifdef __cplusplus
}
#endif

#endif /* ifndef _USBH_HDL_H */

